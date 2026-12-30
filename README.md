# GTA VI Real Vehicles Pack (157 Vehicles — WIP) — PengVIn Port

![Views](https://hits.sh/github.com/Politohh/gta6-real-vehicles-pack.svg?style=for-the-badge&label=Views&color=0e75b6)
[![Downloads](https://img.shields.io/github/downloads/Politohh/gta6-real-vehicles-pack/total?style=for-the-badge&logo=github&label=Downloads&color=2ea44f)](https://github.com/Politohh/gta6-real-vehicles-pack/releases)

![Lamborghini Huracán LP 610-4 in GTA VI](screenshots/03-huracan-mountain.jpg)

An experimental, work-in-progress **157 real-world vehicle replacement pack** for **GTA VI** running natively on Linux with **[PengVIn](https://git.gtahub.st/Panzanella/PengVIn)** (with custom private rims, converted lighting/glass/interiors, and the BMW M5 E60 V10 audio swap).

This fork adapts the original Vodka/OpenSix Lite release to **PengVIn's native Linux mod ABI**. It does not need Vodka, Wine, the Windows `xinput1_4.dll` loader, or Kerosene to replace the vehicles.

> **⚠️ Work-in-Progress / Known Bugs**
> This pack was built as a personal project and archived here so it isn't lost. Expect bugs and rough edges:
> - Some vehicles still have visual, collision, LOD, or door-physics quirks in motion.
> - **Game build requirement:** built against the **Xbox Series 1.0.2.1** base archives (`levels.rpf` / `packs.rpf`) under PengVIn. Because the overlay metadata pins the exact base archive size/header, it may not mount on a different GTA VI build.
> - Original GTA VI game files are **not** included — the included release files are only the vehicle overlay, metadata, E60 audio block, and Kerosene spawn list.
> - The old Windows/Vodka PowerShell scripts (`scripts/*.ps1`) are kept untouched for the original release; they are not used by the PengVIn installer.

---

## In-Game Screenshots

| | |
|---|---|
| ![Ferrari Portofino](screenshots/01-ferrari-portofino.jpg)<br>**Ferrari Portofino** *(Carbonizzare)* | ![Lamborghini Huracán LP 610-4](screenshots/02-lamborghini-huracan.jpg)<br>**Lamborghini Huracán LP 610-4** *(Tempesta)* |
| ![Porsche 911 GT3 (992)](screenshots/05-porsche-911-gt3-992.jpg)<br>**Porsche 911 GT3 (992)** *(Comet S2)* | ![Chevrolet Corvette C7 Stingray](screenshots/06-corvette-c7-stingray.jpg)<br>**Chevrolet Corvette C7 Stingray** *(Coquette)* |
| ![Ford Mustang Convertible (1965)](screenshots/07-mustang-1965-conv.jpg)<br>**Ford Mustang Convertible (1965)** *(Dominator Classic)* | ![Dodge Charger SRT Hellcat (2020)](screenshots/08-charger-hellcat-2020.jpg)<br>**Dodge Charger SRT Hellcat (2020)** *(Buffalo)* |
| ![BMW M3 CS G80](screenshots/09-bmw-m3-cs-g80.jpg)<br>**BMW M3 CS G80** *(Cypher)* | ![Audi RS5 Coupe (2018)](screenshots/10-audi-rs5-coupe.jpg)<br>**Audi RS5 Coupe (2018)** *(8F Drafter)* |
| ![Audi RS7 Sportback C8](screenshots/04-audi-rs7-c8.jpg)<br>**Audi RS7 Sportback C8** *(Animus)* | ![BMW M4 Competition Convertible G83](screenshots/14-bmw-m4-g83-conv.jpg)<br>**BMW M4 Competition Convertible G83** *(APOC)* |
| ![BMW M5 E60](screenshots/11-bmw-m5-e60.jpg)<br>**BMW M5 E60** *(Schafter V12)* | ![Mercedes-AMG S63 W222](screenshots/12-mercedes-s63-w222.jpg)<br>**Mercedes-AMG S63 W222** *(Schafter S)* |
| ![Ford F-150 Raptor (2018)](screenshots/15-ford-f150-raptor.jpg)<br>**Ford F-150 Raptor (2018)** *(Caracara 4x4)* | ![Mercedes-Benz G 63 AMG](screenshots/16-mercedes-g63-amg.jpg)<br>**Mercedes-Benz G 63 AMG** *(Dubsta)* |
| ![BMW X5 G05 (2024)](screenshots/13-bmw-x5-g05.jpg)<br>**BMW X5 G05 (2024)** *(Rebla GTS)* | |

---

## Included Vehicles (157)

| Category | Count |
|---|---:|
| Sedans (Original Pair: BMW M5 E60 & Mercedes-AMG S63) | 2 |
| Super | 6 |
| Sports | 11 |
| Sports Classics | 14 |
| Muscle | 15 |
| Coupes & Sedans | 44 |
| SUVs & Pickups | 42 |
| Off-Road | 10 |
| Motorcycles | 13 |
| **Total** | **157** |

👉 **[See the full list of all 157 vehicles and original mod author credits in VEHICLES.md](VEHICLES.md)**

---

## How to Install (PengVIn / Linux)

### Requirements
- **GTA VI** (`1.0.2.1`, Xbox Series files) configured in **PengVIn** (`~/.config/PengVIn/config.toml`), with `levels.rpf` and `packs.rpf`
- **PengVIn 0.3.3 or newer** (native mod ABI `1.8` or newer)
- **Python 3.11+**, **g++** with **zlib** headers (`zlib.h`), and **curl**
- **Close GTA VI** before installing (the PengVIn launcher can stay open)
- About **4 GB** of free disk space with a CoW filesystem such as **btrfs** or **XFS** (the installer reflinks the game archives and only stores the overlay tail). On other filesystems the installer falls back to full archive copies and needs ~85 GB free.

### Steps
1. Clone/download this repository anywhere.
2. Run:
   ```sh
   ./install.sh
   ```
   If your release files are already downloaded somewhere (for example `~/Downloads`), the installer reuses and verifies them automatically. You can also pass `--source-dir /path/to/folder`, or `--game` / `--mods` to override PengVIn's configured folders.
3. Launch GTA VI through **PengVIn**. **GTA VI Real Vehicles Pack** appears in the launcher's **Mods** tab.

The installer automatically:
- Downloads the release files from GitHub if needed (~3.7 GB total) and verifies every **SHA-256 checksum**
- Builds the native Linux mod (`libgta6_real_vehicles.so`) against PengVIn's ABI
- Creates two reflinked overlay archives in `~/.local/share/PengVIn/mods/real-vehicles-pack/overlay/` with the `levels.o6tail` / `packs.o6tail` data embedded before the archive trailer
- Installs the 157-vehicle overlay manifest (`opensix-lite.txt`), metadata, and E60 audio block into the mod package
- Syncs the `.o6meta` timestamps with your local `levels.rpf` / `packs.rpf`
- Copies the 157-vehicle Kerosene spawn list into `.pengvin/data/Kerosene/vehicles_captured.txt` when Kerosene is installed
- Never changes your original game archives

### Recommended PengVIn Setting
In PengVIn's graphics settings, raise **Vehicle HD Count** (or equivalent maximum vehicle texture quality) if your GPU VRAM allows. Leaving it low can force nearby traffic and parked cars onto lower-detail models even up close.

---

## How the Port Works
- **`mod/real_vehicles_pack.cpp`** is a native PengVIn mod (C++17, PengVIn Mod ABI `1.8`).
- It exposes `overlay/levels.rpf` and `overlay/packs.rpf` through PengVIn's `files.overlay` API, so the title reads the prepared archives instead of its originals.
- It hooks the title's archive table setup/mount functions to apply the 689 OpenSix redirects and 402 added entries from `opensix-lite.txt` to the game's decrypted in-memory tables, and raises store capacities for the added files.
- It serves the BMW M5 E60 engine audio block by substituting the `audio.rpf` read through PengVIn's `FileWatcher` API.
- A single toggle in PengVIn's mod state switches between the 157 real vehicles and stock traffic.

---

## Toggling Off / Uninstalling

- **Temporarily disable / re-enable all 157 cars:** Close GTA VI and run **`./toggle.sh`**. This changes the mod's enabled state in PengVIn without deleting any files.
- **Uninstall completely:** Close GTA VI and run **`./uninstall.sh`**. This removes the mod package and restores any Kerosene `vehicles_captured.txt` backup. Your original game files remain untouched.
- **Launcher alternative:** You can also enable/disable/uninstall the mod directly from PengVIn's **Mods** tab.

---

## Manual Build (Optional)
If you want to rebuild the mod library only:
```sh
g++ -std=c++17 -O2 -fPIC -shared -I mod mod/real_vehicles_pack.cpp \
    -o ~/.local/share/PengVIn/mods/real-vehicles-pack/libgta6_real_vehicles.so -lz -pthread
```
The package needs `mod.toml`, the built library, `opensix-lite.txt`, `e60.engine`, the synced `.o6meta` files, and `overlay/levels.rpf` + `overlay/packs.rpf`.

---

## Credits & Acknowledgements

- **Tools:** [PengVIn](https://git.gtahub.st/Panzanella/PengVIn), [OpenSix](https://github.com/mybugga/OpenSix), [Vodka](https://github.com/skuza-oss/vodka), [Kerosene](https://github.com/ACDevkit/Kerosene), and [ViceHook](https://github.com/0x000NULL/vicehook).
- **Vehicle Models:** All 157 real-world vehicle models were created by talented GTA V modding community authors on GTA5-Mods.com and GTAinside.com. Individual links are listed in [VEHICLES.md](VEHICLES.md). If you are an original author and would like your model credited differently or removed, please open an issue.
- **Porting:** The runtime archive redirect/additions logic is adapted from OpenSix's larp plugin (GPL-3.0-or-later); PengVIn's native mod header is MIT-licensed (see `mod/pengvin_mod.h` and `mod/LICENSE`).
