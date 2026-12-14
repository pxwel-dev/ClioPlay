# ClioPlay desktop setup and distribution

The single `ClioPlay-5.0.0.zip` publication contains the source, ARM vehicle
programs, bootstrap, maps tooling and documentation, **not** a redistributed
Python/Conda environment, Osmium, 7-Zip or prebuilt desktop compiler helpers.
Desktop dependencies are acquired locally from their providers, with consent.
Original TomTom firmware is downloaded and verified locally as before.

## One-time prerequisites

Install [Miniforge](https://github.com/conda-forge/miniforge/releases/latest)
for your OS and architecture, or use an existing compatible Python 3.11+ and
system tools. Miniforge includes Python and a package manager. Install it for
just your user, in its default location (custom locations can launch from its
activated prompt or set `CLIOPLAY_PYTHON` and `CONDA_EXE`). No global Python
registration is necessary. On macOS or Linux, the installer prefers existing
compatible Osmium, CAB extraction and C++17 tools; otherwise it offers a
private Conda environment. `--managed` explicitly selects Conda for map builds.

| Platform | Additional toolchain for map building only |
| --- | --- |
| Windows 10 1903+ / 11 x64 | Visual Studio **2022** Build Tools, Desktop development with C++ (MSVC v143 x64/x86 and Windows SDK). [Windows guide](../../WINDOWS.md) |
| macOS x64 / arm64 | Xcode Command Line Tools: `xcode-select --install` |
| Linux x64 / arm64 | A C++17 compiler; Debian/Ubuntu: `sudo apt install build-essential` |

Users who already prefer system package managers on macOS/Linux can skip Conda
by installing the full system tool set (Python 3.11–3.13 recommended for the
pinned wheels). Examples:

```sh
# macOS, after installing Homebrew and Xcode Command Line Tools
brew install python@3.12 osmium-tool sevenzip
# Ubuntu 24.04+, with a suitable Python available
sudo apt update
sudo apt install python3 python3-venv python3-pip build-essential osmium-tool cabextract
```

Then launch normally; the installer reuses a compatible active interpreter or
creates a private Python venv and installs pinned libraries after approval. Advanced users can supply an existing
fully provisioned environment with `--system` (no third-party package installs).
On Linux distributions other than Debian/Ubuntu, install equivalent packages
using your distribution's package manager. Do not install global Python packages
with elevated privileges. Windows native setup uses the tested MSVC toolchain;
other native compilers are not promised to be supported by the guided path.

## Start the installer

Download the shared ZIP and its `.zip.sha256` file from the official ClioPlay
release. Verify before extracting (`shasum -a 256 -c ClioPlay-5.0.0.zip.sha256` on
macOS, `sha256sum -c ClioPlay-5.0.0.zip.sha256` on Linux, or the Windows guide).
Extract the entire archive. Open `Install.cmd` on Windows, `Install.command`
on macOS, or `./Install.sh` on Linux. If your unzip tool discards Unix permissions,
run `chmod +x Install.command Install.sh` **inside the extracted ClioPlay folder**.
These are text launchers; no unsigned third-party executable tree is distributed.
If macOS blocks the text launcher, verify its origin and use the normal macOS
Open Anyway control for that file, or run `/bin/bash ./Install.sh` in Terminal.
Do not disable Gatekeeper or recursively remove quarantine from unrelated files.
Provider-installed tools are subject to their own security policies.

For subsequent compatible software releases, a card provisioned with the
Bluetooth updater can also accept [signed updates from Link](updating.md#bluetooth-runtime-updates-from-link).
Use the desktop installer to provision older cards and change maps or signing keys.

Choose an action before dependency installation. The guided software updater
requires Python and `psutil` only. The direct `python3 install.py --update PATH`
command needs only Python. For map builds, the launcher checks the tools,
asks before downloading a private environment, and verifies Python versions and
actual Unicode PBF read/write. Windows locally compiles the two C++ helpers via
CMake/MSVC and caches them with source/binary checksums. Unix helpers compile on
first use and use the existing private native-helper cache. On Windows, the SDK
manifest tool enables UTF-8 in private copies of Python/Osmium; this preserves
international paths without changing the system code page or provider caches.
This changes executable signatures; the local modification and hashes are
recorded in `clioplay-windows-utf8.json`. `--system` never patches external
executables and requires compatible Unicode paths already. Do not bypass the
Unicode probe. Windows 10 1903+ is required for the UTF-8 application manifest.

## Selecting an SD card or local installation folder

Fresh installation checks the target before downloading or building maps. You
can still build maps with no card inserted and select the target afterwards.
The installer lists compatible mounted FAT32 volumes and provides these options:

- **R** — rescan drives after inserting or mounting a card.
- **P** — enter the mounted volume's root manually. On Windows, `E`, `E:` or
  `E:\` are equivalent; an actual mounted-volume folder such as
  `C:\Mounts\SDCard` is also supported when Windows can identify its volume.
  On macOS use e.g. `/Volumes/SANDISK`, on Linux `/media/user/SANDISK` or a
  custom mount point. Quoted paths and spaces are accepted. Do not select a
  subdirectory within a card.
- **D** — see why detected volumes were excluded, including incompatible
  filesystems, read-only volumes, capacity or identification errors.
- **S** — for fresh installation, export the complete verified installation to
  an existing empty local folder. Afterwards copy its **contents** to a
  compatible FAT32 card root. For software-only update, select an existing
  local ClioPlay card copy instead; it must pass the normal update checks.
- **Q** or Enter — cancel target selection without writing to a card.

Windows combines native drive discovery with general mounted-volume discovery.
A USB reader may report a fixed rather than removable drive; its volume still
needs to pass the FAT32, capacity and identity checks. Manual paths do not
bypass these checks, and the installer never formats a drive. If an exFAT card
is rejected, back up its contents and use a compatible FAT32 card; the installer
will not reformat it for you. A card must be mounted and writable in the OS.
All targets require explicit confirmation before files are written.

If a card disappears or a build is finished without installation, select
**Resume previous build** to reuse the previous map selection. A complete bundle
is verified by the current installer before reuse, including compatible output
from an earlier release. Only incomplete or invalid output needs rebuilding
(and then the original PBFs are needed). Keep your map workspace until the card
has been installed successfully. Use a separate empty export folder, not the
publication directory or the map/dependency workspace.

## Commands and storage

Use `Install.cmd` instead of `./Install.sh` on Windows:

```sh
./Install.sh --setup           # request one-time map dependency setup
./Install.sh --doctor          # verify, never install dependencies
./Install.sh --repair          # reinstall/repair local map dependencies after approval
./Install.sh --self-test       # Unicode PBF and deterministic CPR2/QAD7 fixture
./Install.sh --software-only   # card updater without map dependencies
./Install.sh --sequential      # serial build diagnostics
./Install.sh --managed         # prefer Conda for map setup
./Install.sh --system          # already-provisioned tools only
./Install.sh --env-dir /path/to/local/deps --data-dir /path/to/map/workspace
```

`--yes` approves local dependency installation and local helper compilation
for automation, **never** SD-card writes. The default user directory is
`~/Library/Application Support/ClioPlay` on macOS, `%LOCALAPPDATA%/ClioPlay` on
Windows and `$XDG_DATA_HOME/clioplay` (or `~/.local/share/clioplay`) on Linux.
The `desktop` subfolder stores dependencies separately from map `jobs`,
`downloads` and `cache`. Reuse it across release updates. `--env-dir` and
`CLIOPLAY_ENV_DIR` select a different dependency location; `--data-dir` controls
only map storage. Keep both outside the extracted publication and off the SD
card. If Conda has restrictions on a particular prefix name, choose a short
writable local path. Unicode/space paths for the release and map data are
explicitly tested; this is not a promise about every third-party installer path.
If setup is interrupted, rerun it or use `--repair` if a ready environment no
longer works; an incomplete non-Conda prefix may need to
be renamed before retrying. Do not remove map caches or change system security
settings to fix a dependency problem. Card writes are separately confirmed.

## Release workflow and validation

1. Keep ARM build reports and the version current. Run host tests and refresh
   publication using the documented `--reuse-previews` option if appropriate.
2. `python3 src/tools/package_desktop.py --output /path/outside/checkout`
   creates the manifest-verified shared ZIP and checksum. Only managed files
   are included, with Unix launcher executable permissions retained.
3. The **Desktop installer candidates** workflow builds one shared ZIP and
   downloads it on each of Windows x64, macOS x64/arm64, Linux x64/arm64.
   Each runner uses a user-installed-equivalent Miniforge, verifies that
   diagnostics do not install dependencies, provisions the private environment,
   repeats the native Unicode fixture twice and checks that the environment is
   reused. The aggregate job requires byte-identical CPR2 and QAD7 hashes matching
   the previously validated v4.4 fixture. Pull requests and manual workflow
   dispatches produce candidate artifacts only.
4. After review and merge to `main`, push a matching stable version tag (e.g.
   `v5.0.0`). The tagged workflow requires the tag to match `src/VERSION`, be
   reachable from `main`, pass full release verification and all five platform
   jobs, and pass routing parity. It creates a draft GitHub Release, uploads
   the shared ZIP and its checksum, verifies the hosted assets and publishes
   the release with notes from the matching changelog section. It will not
   overwrite conflicting assets. Update ClioPlay Link after
   the release is available. Actual regional maps, cancellation/recovery, physical
   FAT32 cards and Carminat operation remain separate release validation gates;
   do not claim that a successful fixture establishes physical validation.

## Redistribution and trust

No desktop third-party runtime is distributed by this workflow. Conda/PyPI and
system package managers deliver tools directly to the user's machine under their
own terms. Do not attach earlier self-contained candidate archives or local
`desktop`, `runtime`, helper caches or dependency environments to the release.
Existing third-party obligations for the ClioPlay publication (vehicle programs,
legacy helpers, font and map-related assets, etc.) still apply; see
[third-party notices](../THIRD_PARTY_NOTICES.md). Removing desktop runtime bundling
is not a legal determination that all other redistribution obligations are met.
Official checksums detect corruption but are not a substitute for a trusted,
signed distribution channel.
