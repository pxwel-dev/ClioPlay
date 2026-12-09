# Install from Windows

Download **ClioPlay-4.4.0.zip** and its checksum from the [official release](https://github.com/pxwel-dev/ClioPlay/releases). Verify it in PowerShell:

```powershell
Get-FileHash .\ClioPlay-4.4.0.zip -Algorithm SHA256
Get-Content .\ClioPlay-4.4.0.zip.sha256
```

Compare the hashes, extract the complete archive to a local folder (for example
`C:\ClioPlay`), and double-click **Install.cmd**. Windows x64 (Windows 10 1903+
or Windows 11) is the target; Windows ARM64 native support is not validated.

## One-time prerequisites

1. Install [Miniforge for Windows x86-64](https://github.com/conda-forge/miniforge/releases/latest)
   with the default Just Me installation. Do not need to change the global Python
   registration. If installed elsewhere, use the Miniforge Prompt, navigate to the
   extracted directory and run `Install.cmd`.
2. For fresh map builds only, install **Visual Studio 2022 Build Tools** from
   [Microsoft](https://aka.ms/vs/17/release/vs_BuildTools.exe) (or use an
   existing Visual Studio 2022 installation). Select **Desktop development with
   C++**, including MSVC v143 x64/x86 build tools and a Windows 10/11 SDK.
   CMake is installed locally by ClioPlay. A software-only update does not need
   Visual Studio, Osmium, CMake or 7-Zip.
3. Open `Install.cmd`. Choose your action. For map builds, approve the private
   environment download and local helper compilation when prompted. The installer
   fetches Python, Osmium, 7-Zip and Python libraries directly via Conda/PyPI.
   ClioPlay enables UTF-8 application manifests in its **private** Python and
   Osmium executable copies to support international filenames; it does not change
   the system locale, Conda base, or provider package cache. These modified local
   copies are not distributed and their original signatures may no longer apply.

Dependencies live under `%LOCALAPPDATA%\ClioPlay\desktop` by default, separate
from the source folder. Existing environments and locally built helpers are reused
on subsequent runs. No WSL is required for the native path.

## Install or update a card

1. Turn off Carminat and back up the entire existing card to a private folder.
2. Insert a FAT32-formatted SDHC card (2–32 GB recommended) mounted in Windows.
3. Choose Fresh installation / replace maps, then search Geofabrik or choose
   an existing `.osm.pbf`. Review coverage. Parallel builds are enabled by default.
4. Select the actual card by drive letter, label and capacity, then confirm.
5. Safely eject after completion. Insert it with the car off.

For compatible existing maps choose Software-only update. No new firmware or
map build is needed. See [update guide](src/docs/updating.md).

## Troubleshooting

In Command Prompt from the extracted folder:

```bat
Install.cmd --setup
Install.cmd --doctor
Install.cmd --repair
Install.cmd --self-test
Install.cmd --sequential
Install.cmd --data-dir D:\ClioPlay-work
```

`--doctor` never installs dependencies; `--setup` asks before installing. For
unusual Conda prefix issues (spaces, special characters or path length), choose
an existing writable local location outside the release with `--env-dir`, or set
`CLIOPLAY_ENV_DIR`. Keep that setting consistent. Use a short path for the
Miniforge installation itself. Do not disable antivirus or security features.

Resume from the main menu after interruptions. Do not use the SD card as map
scratch storage. For advanced users, an existing correctly configured native
Python/Osmium/CMake/Visual Studio environment can use `--system`; it is not
modified by ClioPlay. The Unicode tool probe must pass.

## Optional WSL source fallback

If you prefer WSL 2 with Ubuntu 24.04, open Ubuntu directly and run:

```sh
sudo apt update
sudo apt install python3 python3-venv python3-pip build-essential osmium-tool cabextract
cd /mnt/c/ClioPlay/ClioPlay-4.4.0
CLIOPLAY_PIPELINE=1 python3 src/install.py
```

Use Linux paths, including manually mounted FAT32 card roots. This is a separate
legacy CLI path, not required for native Windows. See [desktop distribution](src/docs/desktop-distribution.md).
