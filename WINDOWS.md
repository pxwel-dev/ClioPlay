# Install from Windows

For v4.4, download the matching **Windows-x64** native installer archive from the
[ClioPlay release page](https://github.com/pxwel-dev/ClioPlay/releases), not the
GitHub-generated source ZIP. Extract it fully to a short local path on your PC
(for example `C:\ClioPlay`). Double-click **Install.cmd**. No WSL, Ubuntu, system
Python, package manager, or compiler is needed in the validated native archive.
Windows on ARM can try the x64 package under Windows x64 emulation; it is not a
separately validated ARM64 Windows target.

1. Switch off Carminat and back up the entire existing card to a private folder.
2. Insert a FAT32-formatted SDHC card (2–32 GB recommended). Keep it mounted in Windows.
3. Choose **Fresh installation / replace maps**, then search Geofabrik for a
   region or provide an existing `.osm.pbf` file. Confirm the displayed coverage.
4. Allow the automatic parallel build to finish. Choose the actual card by its
   Windows drive letter, label and capacity, and confirm before any writes.
5. Safely eject the card after the completion message. Insert it with the car off.

For an existing compatible card choose **Software-only update**. No map rebuild
or new firmware download is required. See [the updater guide](src/docs/updating.md).
The installer does not format a drive, automatically select a target or write to
an unconfirmed volume. If a card is absent, mount it in Windows and rescan.

The first run relocates the bundled environment. Keep the extracted folder in
place; if you need to move it, re-extract the original archive at the new path.
Use a short local path if Windows long-path support is unavailable. Windows may
show an unsigned-code reputation warning; verify the official archive SHA-256
and origin rather than disabling security protections.

## Troubleshooting and developer fallback

Run `Install.cmd --doctor` from Command Prompt to check the local package.
Use `Install.cmd --sequential` for a conservative serial build; use
`Install.cmd --data-dir D:\ClioPlay-work` for a larger local workspace. Resume
from the menu after interruptions; completed verified regions and downloads are
retained. Map builds can require many GB of scratch space. Do not use the SD card
as the workspace.

The source checkout is separate from the native package. Native source builds
need Python 3.11+, the pinned Python dependencies, psutil, osmium-tool, a suitable
CAB extractor and C++17 native helpers. Prefer the validated release package.
For the older WSL source path, install Ubuntu 24.04 in WSL 2, then in Ubuntu run:

```sh
sudo apt update
sudo apt install python3 python3-venv python3-pip build-essential osmium-tool cabextract
CLIOPLAY_PIPELINE=1 python3 src/install.py
```

That legacy CLI accepts WSL paths, including manually mounted card roots. It is
not required for the native package. Never run concurrent builds against the
same workspace. See the [desktop distribution notes](src/docs/desktop-distribution.md)
for release targets and testing limits.
