#!/usr/bin/env python3
"""Remove the 157-vehicle pack from PengVIn and restore its optional Kerosene list."""

from __future__ import annotations

import argparse
import shutil
import sys

import pengvin_common as common


def main() -> int:
    parser = argparse.ArgumentParser(description="Uninstall the GTA VI Real Vehicles Pack from PengVIn")
    parser.add_argument("--mods", help="PengVIn mods folder")
    args = parser.parse_args()

    common.ensure_game_closed()
    mods_root = common.resolve_mods_root(args.mods)
    package = common.package_dir(mods_root)
    removed = False
    if package.exists():
        shutil.rmtree(package)
        print(f"Removed {package}")
        removed = True
    for leftover in mods_root.glob(f".{common.MOD_ID}.install-*"):
        if leftover.is_dir():
            shutil.rmtree(leftover, ignore_errors=True)

    # Restore the Kerosene vehicles_captured.txt if this pack replaced it.
    kdir = common.kerosene_data_dir(mods_root)
    dst = kdir / "vehicles_captured.txt"
    bak = kdir / "vehicles_captured.txt.real-vehicles-pack.bak"
    marker = kdir / "vehicles_captured.txt.real-vehicles-pack-added"
    if bak.is_file():
        shutil.copyfile(bak, dst)
        bak.unlink(missing_ok=True)
        marker.unlink(missing_ok=True)
        print("Restored Kerosene's previous vehicles_captured.txt.")
    elif marker.is_file():
        if dst.is_file():
            dst.unlink()
        marker.unlink(missing_ok=True)
        print("Removed the Kerosene vehicle list added by this pack.")

    common.remove_state_override(mods_root)
    if not removed:
        print("The pack was not installed; nothing else to remove.")
    else:
        print("Uninstall complete. The original GTA VI archives were never changed.")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except KeyboardInterrupt:
        print("\nAborted.", file=sys.stderr)
        sys.exit(130)
    except Exception as exc:  # noqa: BLE001
        print(f"error: {exc}", file=sys.stderr)
        sys.exit(1)
