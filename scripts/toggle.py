#!/usr/bin/env python3
"""Temporarily switch the 157-vehicle pack on or off in PengVIn."""

from __future__ import annotations

import argparse
import sys

import pengvin_common as common


def main() -> int:
    parser = argparse.ArgumentParser(description="Toggle the GTA VI Real Vehicles Pack in PengVIn")
    parser.add_argument("--mods", help="PengVIn mods folder")
    args = parser.parse_args()

    common.ensure_game_closed()
    mods_root = common.resolve_mods_root(args.mods)
    package = common.package_dir(mods_root)
    if not package.is_dir():
        raise SystemExit(
            f"The pack is not installed in {mods_root}. Run ./install.sh first."
        )
    enabled = common.effective_enabled(mods_root, package)
    new_value = not enabled
    common.set_state_enabled(mods_root, new_value)
    if new_value:
        print("157-vehicle pack is now ON.")
    else:
        print("157-vehicle pack is now OFF (stock GTA VI vehicles restored).")
    print("Changes take effect the next time you launch the game through PengVIn.")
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
