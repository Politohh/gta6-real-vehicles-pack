#!/usr/bin/env python3
"""Install the 157-vehicle pack as a native PengVIn mod (Linux)."""

from __future__ import annotations

import argparse
import fcntl
import hashlib
import os
import shutil
import struct
import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path

import pengvin_common as common

REPO_SLUG = "Politohh/gta6-real-vehicles-pack"
BASE_URL = f"https://github.com/{REPO_SLUG}/releases/latest/download"
FICLONE = 0x40049409  # _IOW(0x94, 9, int)

# Pinned checksums for v1.0.0-wip, used if SHA256SUMS.txt cannot be fetched.
EMBEDDED_SUMS = {
    "levels.o6tail.part1": "852E4857CC4B3E60CC366B01DDA606D5C17666E8ED3079C587AF1BEF0970653A",
    "levels.o6tail.part2": "EDCF6A5B56037D62E33D402005CA5572BA1C914ED86ACA123B5851C8966619A8",
    "levels.o6tail": "1F2EE2C5028F9FB1D64744ACCC9848D760E529BA1558183E68C0BCF997068AF9",
    "pack-extras.zip": "EDC24D148E3FE94E4DED4D342AB831C5E22DE7DC30016B6B9E344034C1A59424",
    "mods/packs.o6tail": "EB56A26B3849CD4423C67B0054C39CBD4FEF26E585361542DFADF9C51218A988",
    "mods/levels.o6meta": "A41C941CD5B6BDF85870FBB2080CE8137A1D2A8284B9D52EE9B194DE63D5F08C",
    "mods/packs.o6meta": "81B43D1C973B4F32135DE215FFCC4A5639277EA94A5A6C3126FB4C96CEAF9328",
    "mods/opensix-lite.txt": "6FDB86F402C2D4ABB4E6EB7438D20C4F7782C7024B1D2C8A0C34589197DEB75A",
    "mods/e60.engine": "271486027BAB2F2BCF12B89E2A94B78E1B9A50F2643B333672B01F84AE6C8D48",
    "vodka/mods/Kerosene/vehicles_captured.txt": "2BBC2BA081D4448A5CF3A8224AE6D06F0D5A545F9A0123DEEC15B4C765E5EDCC",
}

MOD_TOML = """name = "GTA VI Real Vehicles Pack"
version = "1.0.0"
author = "Politohh; PengVIn port"
description = "157 real-world vehicle replacements for GTA VI 1.0.2.1: OpenSix Lite archive overlay, new vehicle entries and the BMW M5 E60 engine audio swap."
library = "libgta6_real_vehicles.so"
enabled = true
abi = "1.8"
"""


def sha256_file(path: Path) -> str:
    with path.open("rb") as f:
        return hashlib.file_digest(f, "sha256").hexdigest().upper()


def manifest_name(rel: str) -> str:
    return rel.replace("\\", "/")


def fetch_sums(temp_dir: Path) -> dict[str, str]:
    sums = dict(EMBEDDED_SUMS)
    sums_path = temp_dir / "SHA256SUMS.txt"
    print("Fetching SHA256SUMS.txt...")
    try:
        subprocess.run(
            ["curl", "-sSL", "--fail", "--retry", "3", "--connect-timeout", "20", "-o", str(sums_path),
             f"{BASE_URL}/SHA256SUMS.txt"],
            check=True,
        )
        parsed: dict[str, str] = {}
        for line in sums_path.read_text(encoding="utf-8").splitlines():
            parts = line.split(None, 1)
            if len(parts) == 2 and len(parts[0]) == 64:
                parsed[manifest_name(parts[1].strip())] = parts[0].upper()
        if parsed:
            sums.update(parsed)
    except Exception as exc:  # noqa: BLE001
        print(f"warning: could not fetch release checksums ({exc}); using built-in checksums", file=sys.stderr)
    return sums


def download_file(name: str, dest: Path) -> None:
    dest.parent.mkdir(parents=True, exist_ok=True)
    print(f"Downloading {name}...")
    subprocess.run(
        ["curl", "-L", "--fail", "--retry", "3", "--progress-bar", "-o", str(dest), f"{BASE_URL}/{name}"],
        check=True,
    )


def find_or_download_asset(name: str, source_dirs: list[Path], temp_dir: Path, expected: str) -> Path:
    for directory in source_dirs:
        candidate = directory / name
        if candidate.is_file():
            print(f"Found {name} in {directory}; verifying checksum...")
            if sha256_file(candidate).upper() == expected.upper():
                return candidate
            print(f"warning: {candidate} has the wrong checksum; ignoring it", file=sys.stderr)
    dest = temp_dir / name
    download_file(name, dest)
    print(f"Verifying {name}...")
    actual = sha256_file(dest).upper()
    if actual != expected.upper():
        raise SystemExit(f"Checksum mismatch for {name}: expected {expected}, got {actual}")
    return dest


def extract_extras(zip_path: Path, extract_dir: Path, sums: dict[str, str]) -> None:
    wanted = [
        "mods/packs.o6tail",
        "mods/levels.o6meta",
        "mods/packs.o6meta",
        "mods/opensix-lite.txt",
        "mods/e60.engine",
        "vodka/mods/Kerosene/vehicles_captured.txt",
    ]
    extract_dir.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(zip_path) as zf:
        names = set(zf.namelist())
        for rel in wanted:
            if rel not in names:
                raise SystemExit(f"{zip_path.name} is missing {rel}")
            dest = extract_dir / rel
            dest.parent.mkdir(parents=True, exist_ok=True)
            with zf.open(rel) as src, dest.open("wb") as dst:
                shutil.copyfileobj(src, dst, 1024 * 1024)
        print("Verifying extracted pack files...")
        for rel in wanted:
            if rel == "vodka/mods/Kerosene/vehicles_captured.txt":
                continue
            expected = sums.get(rel)
            if expected and sha256_file(extract_dir / rel) != expected.upper():
                raise SystemExit(f"Checksum mismatch after extracting {rel}")


def parse_meta(path: Path) -> dict:
    data = path.read_bytes()
    if len(data) != 168 or data[:8] != b"O6LITE1\0":
        raise SystemExit(f"Unsupported overlay metadata: {path}")
    base_size, filetime, data_end, tail_size = struct.unpack_from("<QQQQ", data, 8)
    return {
        "bytes": bytearray(data),
        "base_size": base_size,
        "filetime": filetime,
        "data_end": data_end,
        "tail_size": tail_size,
        "tail_sha256": data[0x28:0x48].hex().upper(),
        "manifest_sha256": data[0x48:0x68].hex().upper(),
        "header": bytes(data[0x68:0xA8]),
    }


def clone_or_copy(src: Path, dst: Path) -> bool:
    dst.parent.mkdir(parents=True, exist_ok=True)
    with src.open("rb") as s, dst.open("wb") as d:
        try:
            fcntl.ioctl(d.fileno(), FICLONE, s.fileno())
            return True
        except OSError:
            pass
    dst.unlink(missing_ok=True)
    return False


def make_overlay(base_path: Path, out_path: Path, meta: dict, tail_files: list[Path],
                 expected_tail_sha: str) -> None:
    base_stat = base_path.stat()
    base_size = base_stat.st_size
    if base_size != meta["base_size"]:
        raise SystemExit(
            f"{base_path.name} is {base_size} bytes but the overlay expects {meta['base_size']} bytes "
            "(unsupported game build)."
        )
    with base_path.open("rb") as f:
        header = f.read(64)
    if header != meta["header"]:
        raise SystemExit(f"{base_path.name} header does not match the overlay metadata (unsupported game build).")
    trailer_size = struct.unpack_from("<I", header, 0x0C)[0]
    data_end = meta["data_end"]
    if data_end + trailer_size != base_size:
        raise SystemExit(f"{base_path.name} trailer does not line up with the overlay metadata.")
    tail_size = sum(p.stat().st_size for p in tail_files)
    if tail_size != meta["tail_size"]:
        raise SystemExit(f"Tail size mismatch for {base_path.name}: expected {meta['tail_size']}, got {tail_size}.")

    reflinked = clone_or_copy(base_path, out_path)
    if not reflinked:
        free = shutil.disk_usage(out_path.parent).free
        if free < base_size + tail_size + (512 << 20):
            raise SystemExit(
                f"Cannot reflink {base_path.name} on this filesystem and there is not enough free space "
                f"for a full copy ({base_size / (1 << 30):.1f} GiB). Use btrfs or XFS for the mods folder."
            )
        print(f"warning: filesystem cannot reflink; copying {base_path.name} ({base_size / (1 << 30):.1f} GiB)...",
              file=sys.stderr)
        shutil.copyfile(base_path, out_path)

    with base_path.open("rb") as f:
        f.seek(data_end)
        trailer = f.read(trailer_size)
    if len(trailer) != trailer_size:
        raise SystemExit(f"Could not read the trailer of {base_path.name}.")

    hasher = hashlib.sha256()
    with out_path.open("r+b") as out:
        out.seek(data_end)
        for tail in tail_files:
            with tail.open("rb") as tf:
                while True:
                    chunk = tf.read(8 * 1024 * 1024)
                    if not chunk:
                        break
                    out.write(chunk)
                    hasher.update(chunk)
        if hasher.hexdigest().upper() != expected_tail_sha.upper():
            raise SystemExit(f"Reassembled tail checksum mismatch for {base_path.name}.")
        out.write(trailer)
        out.truncate(data_end + tail_size + trailer_size)
    os.utime(out_path, ns=(base_stat.st_atime_ns, base_stat.st_mtime_ns))
    print(f"Prepared overlay/{out_path.name} ({base_size + tail_size:,} bytes, tail embedded).")


def build_mod(repo_root: Path, output_so: Path) -> None:
    if not shutil.which("g++"):
        raise SystemExit("g++ is required to build the native PengVIn mod.")
    source = repo_root / "mod" / "real_vehicles_pack.cpp"
    cmd = [
        "g++", "-std=c++17", "-O2", "-fPIC", "-shared", "-Wall", "-Wextra",
        "-I", str(repo_root / "mod"), str(source), "-o", str(output_so), "-lz", "-pthread",
    ]
    print("Building native PengVIn mod...")
    subprocess.run(cmd, check=True)


def for_update_filetime(base_path: Path) -> int:
    st = base_path.stat()
    return st.st_mtime_ns // 100 + 11644473600 * 10_000_000


def main() -> int:
    parser = argparse.ArgumentParser(description=common.DISPLAY_NAME + " installer for PengVIn")
    parser.add_argument("--game", help="GTA VI 'game' folder (containing levels.rpf and packs.rpf)")
    parser.add_argument("--mods", help="PengVIn mods folder (default: from config or ~/.local/share/PengVIn/mods)")
    parser.add_argument("--source-dir", help="folder containing levels.o6tail.part1/2 and pack-extras.zip")
    parser.add_argument("--keep-downloads", action="store_true", help="keep downloaded release files in temp-download/")
    args = parser.parse_args()

    common.ensure_game_closed()
    config = common.load_config()
    game = common.resolve_game_dir(args.game, config)
    mods_root = common.resolve_mods_root(args.mods, config)
    print(f"GTA VI game folder: {game}")
    print(f"PengVIn mods folder: {mods_root}")

    if args.source_dir:
        source_dirs = [Path(os.path.expanduser(args.source_dir)).resolve()]
    else:
        source_dirs = [common.REPO_ROOT, Path.cwd(), Path.home() / "Downloads"]

    temp_dl = common.REPO_ROOT / "temp-download"
    temp_dl.mkdir(parents=True, exist_ok=True)
    temp_dir = Path(tempfile.mkdtemp(prefix="install-", dir=temp_dl))
    staging = mods_root / f".{common.MOD_ID}.install-{os.getpid()}"
    try:
        sums = fetch_sums(temp_dir)
        part1 = find_or_download_asset("levels.o6tail.part1", source_dirs, temp_dir,
                                       sums["levels.o6tail.part1"])
        part2 = find_or_download_asset("levels.o6tail.part2", source_dirs, temp_dir,
                                       sums["levels.o6tail.part2"])
        extras_zip = find_or_download_asset("pack-extras.zip", source_dirs, temp_dir,
                                            sums["pack-extras.zip"])
        extras = temp_dir / "extras"
        extract_extras(extras_zip, extras, sums)

        levels_meta = parse_meta(extras / "mods" / "levels.o6meta")
        packs_meta = parse_meta(extras / "mods" / "packs.o6meta")
        manifest_data = (extras / "mods" / "opensix-lite.txt").read_bytes()
        if hashlib.sha256(manifest_data).hexdigest().upper() != levels_meta["manifest_sha256"]:
            raise SystemExit("opensix-lite.txt does not match the overlay metadata.")
        if levels_meta["manifest_sha256"] != packs_meta["manifest_sha256"]:
            raise SystemExit("levels and packs overlay metadata disagree on opensix-lite.txt.")

        # Check base archives before doing the large copy.
        for name, meta in (("levels", levels_meta), ("packs", packs_meta)):
            base = game / f"{name}.rpf"
            if not base.is_file():
                raise SystemExit(f"Missing base archive: {base}")
            if base.stat().st_size != meta["base_size"]:
                raise SystemExit(
                    f"{base.name} size does not match the overlay's expected GTA VI 1.0.2.1 archive size."
                )
            with base.open("rb") as f:
                if f.read(64) != meta["header"]:
                    raise SystemExit(f"{base.name} header does not match the overlay (unsupported game build).")

        mods_root.mkdir(parents=True, exist_ok=True)
        tail_total = levels_meta["tail_size"] + packs_meta["tail_size"]
        free = shutil.disk_usage(mods_root).free
        if free < tail_total + (256 << 20):
            raise SystemExit(
                f"Not enough free space in {mods_root}: need about {tail_total / (1 << 30):.1f} GiB, "
                f"only {free / (1 << 30):.1f} GiB free."
            )
        if staging.exists():
            shutil.rmtree(staging)
        overlay_dir = staging / "overlay"
        overlay_dir.mkdir(parents=True, exist_ok=True)

        packs_tail = extras / "mods" / "packs.o6tail"
        if sha256_file(packs_tail).upper() != packs_meta["tail_sha256"].upper():
            raise SystemExit("mods/packs.o6tail does not match packs.o6meta.")
        make_overlay(game / "packs.rpf", overlay_dir / "packs.rpf", packs_meta, [packs_tail],
                     packs_meta["tail_sha256"])
        make_overlay(game / "levels.rpf", overlay_dir / "levels.rpf", levels_meta, [part1, part2],
                     levels_meta["tail_sha256"])

        # Copy the small overlay files and write metadata with the local archive timestamps.
        shutil.copyfile(extras / "mods" / "opensix-lite.txt", staging / "opensix-lite.txt")
        shutil.copyfile(extras / "mods" / "e60.engine", staging / "e60.engine")
        for name, meta in (("levels", levels_meta), ("packs", packs_meta)):
            raw = bytearray(meta["bytes"])
            struct.pack_into("<Q", raw, 0x10, for_update_filetime(game / f"{name}.rpf"))
            (staging / f"{name}.o6meta").write_bytes(raw)
        (staging / "mod.toml").write_text(MOD_TOML, encoding="utf-8")

        build_mod(common.REPO_ROOT, staging / "libgta6_real_vehicles.so")

        # Optional Kerosene spawn list: the native port's data folder.
        kerosene_list = extras / "vodka" / "mods" / "Kerosene" / "vehicles_captured.txt"
        kerosene_installed = (mods_root / "kerosene").is_dir() or (mods_root / "Kerosene.so").exists()
        if kerosene_installed:
            kdir = common.kerosene_data_dir(mods_root)
            kdir.mkdir(parents=True, exist_ok=True)
            dst = kdir / "vehicles_captured.txt"
            bak = kdir / "vehicles_captured.txt.real-vehicles-pack.bak"
            marker = kdir / "vehicles_captured.txt.real-vehicles-pack-added"
            if dst.exists() and not bak.exists() and not marker.exists():
                shutil.copy2(dst, bak)
            shutil.copyfile(kerosene_list, dst)
            marker.write_text("added by GTA VI Real Vehicles Pack\n", encoding="utf-8")
            print("Installed 157-vehicle Kerosene spawn list.")
        else:
            print("Note: Kerosene is not installed in PengVIn; skipped its optional spawn list.")

        target = common.package_dir(mods_root)
        if target.exists():
            shutil.rmtree(target)
        staging.rename(target)
        common.set_state_enabled(mods_root, True)

        print()
        print("SUCCESS! The 157-vehicle pack is installed as a native PengVIn mod.")
        print("Start GTA VI through PengVIn. The mod is listed in the launcher's Mods tab as")
        print("'GTA VI Real Vehicles Pack'.")
        print("Use ./toggle.sh to switch between stock and modded vehicles, and ./uninstall.sh to remove it.")
        if not args.keep_downloads:
            shutil.rmtree(temp_dir, ignore_errors=True)
            try:
                temp_dl.rmdir()
            except OSError:
                pass
        return 0
    finally:
        if staging.exists():
            shutil.rmtree(staging, ignore_errors=True)


if __name__ == "__main__":
    try:
        sys.exit(main())
    except subprocess.CalledProcessError as exc:
        print(f"error: command failed with exit code {exc.returncode}", file=sys.stderr)
        sys.exit(exc.returncode or 1)
    except KeyboardInterrupt:
        print("\nAborted.", file=sys.stderr)
        sys.exit(130)
    except Exception as exc:  # noqa: BLE001
        print(f"error: {exc}", file=sys.stderr)
        sys.exit(1)
