#!/usr/bin/env python3
"""Shared helpers for the PengVIn port's installer, toggle and uninstall scripts."""

from __future__ import annotations

import json
import os
import re
import sys
import tomllib
from pathlib import Path

MOD_ID = "real-vehicles-pack"
DISPLAY_NAME = "GTA VI Real Vehicles Pack (157 Vehicles)"
REPO_ROOT = Path(__file__).resolve().parent.parent


def config_dir() -> Path:
    xdg = os.environ.get("XDG_CONFIG_HOME")
    base = Path(xdg) if xdg else Path.home() / ".config"
    return base / "PengVIn"


def config_path() -> Path:
    return config_dir() / "config.toml"


def data_root() -> Path:
    xdg = os.environ.get("XDG_DATA_HOME")
    base = Path(xdg) if xdg else Path.home() / ".local" / "share"
    return base / "PengVIn"


def load_config() -> dict:
    path = config_path()
    if not path.is_file():
        return {}
    try:
        with path.open("rb") as f:
            return tomllib.load(f)
    except Exception as exc:  # noqa: BLE001
        print(f"warning: could not read {path}: {exc}", file=sys.stderr)
        return {}


def default_game_dir(config: dict | None = None) -> Path | None:
    config = load_config() if config is None else config
    game = config.get("game") or config.get("title", {}).get("game")
    if not game:
        return None
    return Path(os.path.expanduser(str(game)))


def default_mods_root(config: dict | None = None) -> Path:
    config = load_config() if config is None else config
    mods = config.get("title", {}).get("mods")
    if mods:
        return Path(os.path.expanduser(str(mods)))
    return data_root() / "mods"


def resolve_game_dir(arg: str | None, config: dict | None = None) -> Path:
    config = load_config() if config is None else config
    if arg:
        return Path(os.path.expanduser(arg)).resolve()
    game = default_game_dir(config)
    if game and (game / "levels.rpf").is_file() and (game / "packs.rpf").is_file():
        return game.resolve()
    if game is None:
        raise SystemExit(
            "Could not find the GTA VI game folder in PengVIn's config. "
            "Pass --game /path/to/Grand Theft Auto VI/game"
        )
    if not game.is_dir():
        raise SystemExit(
            f"The game folder in PengVIn's config does not exist: {game}\n"
            "Pass --game /path/to/Grand Theft Auto VI/game"
        )
    if not (game / "levels.rpf").is_file() or not (game / "packs.rpf").is_file():
        raise SystemExit(
            f"levels.rpf and packs.rpf were not found in {game}\n"
            "Pass --game /path/to/Grand Theft Auto VI/game"
        )
    return game.resolve()


def resolve_mods_root(arg: str | None, config: dict | None = None) -> Path:
    config = load_config() if config is None else config
    if arg:
        return Path(os.path.expanduser(arg)).resolve()
    return default_mods_root(config).expanduser().resolve()


def pengvin_is_running() -> bool:
    proc = Path("/proc")
    if not proc.is_dir():
        return False
    for entry in proc.iterdir():
        if not entry.name.isdigit():
            continue
        try:
            raw = (entry / "cmdline").read_bytes()
        except OSError:
            continue
        if not raw:
            continue
        parts = [p.decode("utf-8", "replace") for p in raw.split(b"\0") if p]
        if not parts:
            continue
        joined = " ".join(parts)
        if "game_scarlett_master" in joined:
            return True
        if "pengvin" in parts[0].lower() and " run" in " " + joined:
            return True
    return False


def ensure_game_closed() -> None:
    if pengvin_is_running():
        raise SystemExit(
            "GTA VI is running under PengVIn. Close the game first (the PengVIn launcher may stay open)."
        )


def state_path(mods_root: Path) -> Path:
    return mods_root / ".pengvin" / "state.toml"


def load_state(mods_root: Path) -> dict:
    path = state_path(mods_root)
    if not path.is_file():
        return {}
    try:
        with path.open("rb") as f:
            return tomllib.load(f)
    except Exception:  # noqa: BLE001
        return {}


def state_override(mods_root: Path) -> bool | None:
    enabled = load_state(mods_root).get("enabled", {})
    if not isinstance(enabled, dict):
        return None
    value = enabled.get(MOD_ID)
    return bool(value) if isinstance(value, bool) else None


def set_state_enabled(mods_root: Path, enabled: bool) -> None:
    path = state_path(mods_root)
    path.parent.mkdir(parents=True, exist_ok=True)
    state = load_state(mods_root)
    old = state.get("enabled", {})
    values: dict[str, bool] = {}
    if isinstance(old, dict):
        for key, value in old.items():
            if isinstance(value, bool):
                values[str(key)] = value
    values[MOD_ID] = bool(enabled)
    lines = ["[enabled]"]
    for key in sorted(values):
        safe = key if re.fullmatch(r"[A-Za-z0-9_-]+", key) else json.dumps(key, ensure_ascii=False)
        lines.append(f"{safe} = {'true' if values[key] else 'false'}")
    tmp = path.with_name(f".{path.name}.tmp.{os.getpid()}")
    tmp.write_text("\n".join(lines) + "\n", encoding="utf-8")
    os.replace(tmp, path)


def remove_state_override(mods_root: Path) -> None:
    path = state_path(mods_root)
    if not path.is_file():
        return
    state = load_state(mods_root)
    old = state.get("enabled", {})
    values: dict[str, bool] = {}
    if isinstance(old, dict):
        for key, value in old.items():
            if isinstance(value, bool) and str(key) != MOD_ID:
                values[str(key)] = value
    lines = ["[enabled]"]
    for key in sorted(values):
        safe = key if re.fullmatch(r"[A-Za-z0-9_-]+", key) else json.dumps(key, ensure_ascii=False)
        lines.append(f"{safe} = {'true' if values[key] else 'false'}")
    tmp = path.with_name(f".{path.name}.tmp.{os.getpid()}")
    tmp.write_text("\n".join(lines) + "\n", encoding="utf-8")
    os.replace(tmp, path)


def read_mod_enabled(package_dir: Path) -> bool:
    manifest = package_dir / "mod.toml"
    if not manifest.is_file():
        return False
    try:
        with manifest.open("rb") as f:
            data = tomllib.load(f)
        return bool(data.get("enabled", False))
    except Exception:  # noqa: BLE001
        return False


def effective_enabled(mods_root: Path, package_dir: Path) -> bool:
    override = state_override(mods_root)
    if override is not None:
        return override
    return read_mod_enabled(package_dir)


def package_dir(mods_root: Path) -> Path:
    return mods_root / MOD_ID


def kerosene_data_dir(mods_root: Path) -> Path:
    return mods_root / ".pengvin" / "data" / "Kerosene"
