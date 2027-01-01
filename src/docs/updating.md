# Update an existing ClioPlay installation

Version 6 uses Split, Dashboard Only and Full Map on every installation. Old pill-order, panel-size and Bluetooth control preferences no longer select a driving layout. After updating, review **Settings → Dashboard** and the [new controls](../README.md#remote-and-console-controls).

**Updating from your phone?** See [Bluetooth updates from Link](#bluetooth-runtime-updates-from-link).
If your card predates the Bluetooth updater, install the compatible software
from a computer first. Keep a private backup of the card.

Use **Sync from Car** to check whether Link offers a compatible Bluetooth update for your installation. Link offers changes only when the installed files match, with a full download available. For older versions or the no-antialiasing build, use the desktop SD updater. Leave your history files in place. See [driving history after upgrading](#driving-history-after-upgrading).

## Desktop SD-card update

Use the software-only updater if ClioPlay is already installed on your SD card
and you want the latest version while retaining your existing navigation maps,
settings and personal data. You do **not** need to rebuild maps, download an
OSM extract, download Navcore again, compile anything or regenerate previews.

### Driving history after upgrading

When you first upgrade from a version before v5.0.3 to v5.0.3 or later, Carminat archives existing driving logs and models once in `clio843/archive/v502/`. You can skip v5.0.3. Cards with no history skip the archive, and later updates leave new and restored journeys in place. With **Learn driving history** enabled, new drives start a fresh model. Your favourites, saved trips, pairing and settings stay in place. The transfer itself leaves history in place. Bluetooth waits for the trial boot to succeed. Keep `clio843/hist503.ok` on the card even after deleting the archive. If this marker is missing but `histimp.dat` remains, learning pauses to protect restored drives. Restore the marker from a backup of the same card.

To bring older journeys back, shut down fully, back up the card and run `python3 migrate_legacy_driving_history.py` from the extracted release folder on a computer. Select the SD card, choose **History** or **Full**, then **Preview** and **Apply**. Choose **Car → Sync from Car** in Link to refresh Driving Insights. On Windows use `py migrate_legacy_driving_history.py`. Keep the entire extracted folder together. The utility works offline.

- **Keep** leaves the archive available. You can also skip the utility.
- **History** merges saved journeys, removes exact duplicates and rebuilds destination patterns, journey chains and stops. Current journeys have priority in the 512-entry list.
- **Full** adds estimated road pace from complete GPS sessions and the routing maps installed on the card. Run it after History if you want to add pace later. It skips incomplete sessions and does not import old confidence counters or weather learning.
- **Resume** finishes an interrupted write. Keep the SD card connected until it completes. Eject safely before restarting Carminat.
- **Delete** permanently removes archived records after confirmation. Current journeys stay in place. On Carminat, **Clear driving history** clears current learning first and offers a separate archive deletion prompt.

Without a graphical desktop, preview with `python3 migrate_legacy_driving_history.py --card /path/to/card --mode history --dry-run`. Replace `--dry-run` with `--yes` to apply. Deletion also requires `--confirm-delete`. The archive contains private GPS data. Keep backups private.

### Preparing the desktop update

For a new card, missing firmware, damaged installations or a new map format,
use the [fresh installation instructions](../README.md) instead.

## 1. Prepare

1. Fully switch off Carminat with the key, wait for it to finish shutting down,
   then remove the SD card.
2. Copy the **entire card** to a safe folder on your computer. Keep this private:
   it may contain saved places, pairings, GPS history and other personal data.
   The updater also keeps a small software backup on the card, but it is not a
   substitute for a full backup on a different disk.
3. Download the latest official [ClioPlay release](https://github.com/pxwel-dev/ClioPlay/releases)
   and extract the complete package to a folder on your computer, not onto the
   SD card. The updater uses the packaged ARM programs and their build reports.
4. Insert the existing SD card into your computer. Identify its root folder
   (the directory containing `ttn`, `ttsystem`, `vehicledaemon` and `clio843/`).

Open the shared installer with Python 3.11+ (or Miniforge) and select **Software-only update**, then select your mounted FAT32 card. If card discovery needs `psutil`, the launcher offers to install just that dependency in a private environment. Osmium, a C++ compiler and map-building dependencies are not required. The direct `python3 install.py --update PATH` CLI below remains standard-library-only.

If you previously installed software through Link, keep a copy of the entire
card, including the `ota.*` files. The desktop updater replaces the base
software. An active Bluetooth installation can still take precedence at boot.
See [Return to the SD installation](#return-to-the-sd-installation) before
switching back to the base software.

## 2. Update

Open a terminal in the extracted package's root, alongside `install.py`.

**macOS** (replace `CLIOPLAY` with the card's actual volume name):

```sh
python3 install.py --update "/Volumes/CLIOPLAY"
```

**Linux** (replace the example path with your card's actual mount point):

```sh
python3 install.py --update "/media/your-user/CLIOPLAY"
```

**Windows** using Python in PowerShell (replace `E:` with the actual
card drive letter; install Python 3.11+ if it is not already available):

```powershell
py -3 install.py --update E:/
```

Alternatively, from WSL use `python3 install.py --update /mnt/e` after mounting
the correct drive as described in the [Windows setup guide](../../WINDOWS.md).
The native launcher has a dedicated Software-only update option; choose it instead of Fresh installation.

Add `--dry-run` to any of these commands to check the package, card and
available space without changing any card files. The normal command shows the
target and old/new versions, and requires explicit confirmation. Check the
path carefully before answering `yes`.

Wait for `Update complete` and note the backup directory reported by the
installer. Safely eject the card, insert it in the powered-off head unit and
start ClioPlay. Check the new version, existing saved places, map and Bluetooth.

## 3. What gets replaced?

The updater has a fixed list of eight software files:

| File | Purpose |
| --- | --- |
| `ttn` | Carminat boot script |
| `clio843/btstart.sh` | Bluetooth startup |
| `clio843/focusd` | Console integration |
| `clio843/hidd` | Bluetooth helper |
| `clio843/clio040` | Main application |
| `clio843/cliospl` | Splash program |
| `clio843/clioa2dp` | Bluetooth audio program |
| `clio843/font.bin` | Runtime font |

The original software files are copied into a dated
`clioplay-update-backup-.../` folder on the card before replacement.

**Everything else stays in place**, including:

- `clio843/maps/` and map build manifests.
- `clio843/prefs.ini` and any custom console configuration.
- `bond.dat`, `faves.dat`, `recent.dat`, `trip.dat`, `lasttrip.dat`, `audlast.dat` and `gpslast.dat`.
- `history.dat`, `histprev.dat`, `mobml.dat`, `a6.dat`, `a6.bak`, `history.prev.dat`, `mobility.dat`, `mobfav.dat`, `mobility-ml.dat`, `mobni.dat` and other learned data.
- Navcore firmware, other files and folders on the SD card.

**Intelligent Navigation** on first boot from legacy preferences
migrates learning, suggestions and automatic guidance to enabled defaults.
Unrelated settings remain intact. Earlier history moves to the archive. ClioPlay waits
for a stationary GPS-confirmed opportunity to show a one-time notice; history
recording and history-dependent assistance wait for acknowledgement. Press
**Continue** to dismiss the notice permanently, and visit **Settings →
Intelligent Navigation** any time to customise or opt out. Later updates respect
those choices. Older releases may
not preserve the new migration marker when saving preferences, so keep a card
backup if rolling back. [Intelligent Navigation guide](intelligent-navigation.md)

The existing `clio843/card-runtime.json`, if present, remains the record of the
original full installation; it is not a live software-version manifest.
The update backup contains its own checksums and version information.

## 4. Compatibility

ClioPlay 6 reuses Global navigation packs with CPM5 display
maps, CPR2 v5 routing and version-2 bundle or atlas manifests. QAD7 remains the
optional route acceleration sidecar. Exact motorway, toll and ferry avoidance
uses matching shortcut metadata on rebuilt maps. To add highway signboards and
lane guidance, build an optional `guidance.cpg` for the matching routing graph.

The updater preserves the card's data files. The runtime reads CTR4
itineraries and saves them as CTR5 when it next writes the trip. Saved places
remain CLP2. Keep the original card backup if you may roll back to a version
that reads CTR4 only. A trip summary receipt is stored separately in
`lasttrip.dat`. Opt-in **Fast wake** remains off by default after updating until
enabled in **Settings → System** (with a configurable 15-minute to 7-day **Sleep
timeout**). If you remove or update the SD card while a unit is suspended in Fast
wake, waking detects the card change and performs a clean cold reboot. Custom
appearance profiles and saved theme slots are stored with the other settings
in `prefs.ini`. The previous last Custom palette migrates into the new
collection on upgrade. Keep a card backup before updating or rolling back.
Link backups include its independent named theme collection.
On upgrade from earlier single-brightness builds, the previous brightness
preference initially supplies both Day and Night; adjust Day brightness, Night
brightness and contrast explicitly in **Settings → Display** or **ClioPlay Link
→ Settings → Car → Display**. Contrast starts at 0% unless a previous
calibration exists. Existing theme slots are retained.
[Personalisation and phone sync](personalisation.md)

When replacing navigation packs, use the [fresh install guide](../README.md#set-up-a-card).
You can use `python3 tools/replay_history.py` to rebuild the local learned model
against new routing geometry. See the [changelog](changelog.md) for compatibility
by release.

This updater expects an existing versioned ClioPlay Global installation with
all eight software files and the supported Navcore 8.843 components already
present. It refuses missing or modified Navcore files, redirected paths and
stale or corrupt release binaries. It never formats the card or repairs vendor
firmware. Use the fresh installer if the existing installation is incomplete.

## 5. Roll back

If an ordinary write fails, the updater attempts to restore every replaced
file from its backup and reports whether restoration succeeded. A sudden power
loss or card removal can interrupt any filesystem operation; never unplug the
card while updating.

If the new version does not work on your head unit:

1. Fully switch off Carminat and remove the SD card.
2. Locate the backup directory reported for that update. Its
   `update-backup.json` identifies the old/new versions and SHA-256 checksums.
3. Copy the eight backed-up software files back to their original locations on
   the SD-card root, preserving the directory structure (copy `ttn` and merge the
   backup `clio843/` into the existing `clio843/`, **not** replacing that folder).
4. Safely eject and test the restored installation.

If the update changed how personal state files are written, restoring the old
software alone might not restore their compatibility. Restore the full external
card backup if necessary. Do not delete your only working backup until you have
confirmed the update succeeds.

## For developers

A local source rebuild can also be installed with this updater after
`python3 tools/rebuild_arm.py` has produced the current three programs and build
reports. Run the updater from the repository root. It checks current source
inputs as well as binary and bootstrap hashes; a stale build report is not
accepted just because an old binary matches it.

See the [release workflow](release-workflow.md) for development and publication
steps. Software-only installation does not require GIF regeneration or a
publication refresh when the local rebuilt artifacts are current.

## Bluetooth runtime updates from Link

On standard v5.0.2 or later, use **Sync from Car** to check whether Link offers a signed update for your installation. Start with the desktop updater on earlier cards. The v5.0.0 and v5.0.1 launchers use long update marker filenames that fail on the Carminat’s 8.3 SD filesystem. Use a desktop update for a no-antialiasing installation too.

With a compatible SD installation, you can update ClioPlay from the **Car**
tab in Link while the card stays in the Carminat. Maps, favourites, settings,
pairings and driving history stay in place during transfer. The first confirmed boot of v5.0.3 or later archives pre-v5.0.3 driving data once. Allow at least 7 MiB free on
the card and keep a full backup. The first installation of the Bluetooth
updater requires a desktop SD-card update.

![Link starts the update and the Carminat receives, verifies and saves it](demo/bluetooth-update.gif)

The walkthrough simulates a v5.3.4 to v6.4.0 changes-only transfer with a signed release package, simulated Bluetooth replies and accelerated timing. Check Link for available releases.
Availability and timing depend on the release, phone and car.

Use **Sync from Car** in Link to check Bluetooth update compatibility. Link offers a smaller changes-only transfer for matching installations and a full download for supported builds. Existing matching guidance files work without a map rebuild. Use the desktop updater for other versions or the no-antialiasing build.

### Start from Link

1. Park, keep the ignition on and wait for a GPS fix. Pair your phone and
   route Bluetooth audio to the Carminat. Disconnect headphones. If you
   hear data tones, cancel immediately.
2. In **Car → Sync from Car**, scan the full QR sequence. The Connect QR
   opens Link but does not identify the installed software variant.
3. Choose **Update over Bluetooth**. Link needs internet access to download
   the update. It prefers **Changes only** when a smaller matching patch is
   available. Choose **Use full update** to send the whole runtime. If the
   installed files differ from the expected base, Link downloads the full
   update automatically. Check the new size and tap **Start transfer** again.
4. Tap **Start transfer**. The paired Carminat checks that it is stationary and
   opens the update screen automatically. Leave the phone screen on and
   Link in the foreground. The car mutes playback before Link tests the
   connection. Both screens show progress during the transfer.
5. Wait for the Carminat to verify the signature and display the version.
   **Sent** on the phone means the transfer finished. Check the version
   on the car and press **OK** to install, or **Back** to cancel.
6. Keep the ignition on until **Saved. Restart the car** appears. The next
   cold start tries the new software. After startup, repeat **Sync from Car**
   to check the installed version.

Until a cold start, the previous software is still running. Fast wake can resume that session. Link shows the version sent until you scan again. A scan reports the running version, even if you cancelled the installation.

The first trial can still show the previous splash. On promotion, the verified runtime refreshes the SD splash and launcher. Check the new dial at the following cold start.

### If the update stops

- **No update button** — Refresh **Sync from Car**. Link offers only a newer
  release with a matching signed package. The phone browser must support Web
  Audio and Bluetooth media controls. For older cards, missing packages or
  unsupported browsers, use the desktop updater.
- **No reply** — Check that this phone is paired and is playing to the car.
  Finish any other Link transfer. Retry from Link while parked.
- **Car not ready** — Wait for a fresh GPS fix, close Trip Summary and
  restart the car first if an earlier update is waiting to start.
- **Paused** — Return to the same dialog and tap **Resume**. The receiver
  times out after two minutes without new data. Closing the dialog, pressing
  Back on the car or losing power can require a new transfer.
- **Update stopped** — Press Back. Check free space and the installed version
  before retrying. If verification keeps failing, use the desktop updater.

### What the car stores

The signed files are the main app, Bluetooth receiver and Bluetooth startup
script. The signed main app carries the fast-wake helper generated from
`card-template/ttn`. After slot selection it checks the RAM copy, writes
and verifies a temporary replacement if necessary and renames it into place.
A failed installation disables fast wake and prevents trial promotion.
Each cold boot recreates the RAM directory, including after a rollback.
The fonts, vendor software, navigation data and personal files
stay in place. After trial promotion, both the SD boot splash (`clio843/cliospl`)
and SD launcher (`ttn`) are atomically refreshed and SHA-256 verified so cold starts
match a desktop SD update. Use the SD updater to change the trust key.
A delta reduces Bluetooth traffic. The car saves a complete, independently
bootable copy in the inactive slot, so it never needs a chain of earlier
patches. A transfer can use up to 1.5 MiB of RAM-backed temporary storage
plus about 8 MiB of temporary address space for reconstruction.

The launcher reads a signed runtime into RAM on each boot. It consumes the
pending marker before starting a trial. The UI promotes the trial after
initialisation and a Bluetooth startup signal. If interrupted before promotion,
the next boot selects the previous active slot or the original SD installation.
The SD runtime remains the recovery copy. This cannot repair damage to FAT
itself or detect every fault after promotion.

### Return to the SD installation

To force the SD runtime with
the system off, back up the card and move the files named ota.a, ota.b,
ota.nxt, ota.try, ota.cur and ota.tmp out of clio843 if present.

### Maintainer procedure

Run from src after rebuilding the corresponding release. Use OpenSSL 3.
Keep the Ed25519 private key offline, outside both repositories. The public
key in clio843/src/update/public.inc is compiled into the SD runtime.

    python3 tools/update_bundle.py --key /path/to/release.pem --out /path/to/ClioPlay-Send

Keep the full signed file for every published build in a release archive.
To offer changes only, add one or more earlier full bundles of the same
variant to that command. For example, when packaging a later release use

    python3 tools/update_bundle.py --key /path/to/release.pem --out /path/to/ClioPlay-Send --base /archive/clioplay-5.3.4-0.cpupd

The packager compares 64-byte target blocks against the earlier runtime,
encodes shifts and byte differences and compresses them with DEFLATE.
It omits a delta when it would be larger than the full package. Distribute
the full file alongside the smaller version-specific files. Link selects a
delta by QR capability, version and variant. Before sending audio it checks
the SHA-256 of the running files via the car. A mismatch selects the full
download. The car independently verifies the signed delta, the base hash
and the reconstructed runtime before offering installation.

The command checks the build reports and key and writes a versioned cpupd
file. Put its printed JSON object under the bluetooth field in Link's
release.json for the same version. Merge both entries if distributing both
variants (0 for standard and 1 for no map antialiasing). Only mark a release
eligible when the SD launcher, fixed assets and map formats remain compatible.
Set `bluetoothFrom` to the verified starting versions and match the keys in `bluetooth["0"].deltas`. Exclude launchers that cannot stage the short SD markers.
Verify both the full download and each delta with the corresponding base.
Serve the bundle alongside Link over HTTPS. Reinstall by SD to change keys.
Never publish a test key or an artificially bumped test version.

Sync from Car advertises stereo capability in bit 7 of the update flags.
Link prefers a smaller compatible delta. Choose **Use full update** to
send the complete signed runtime. Both formats use the same calibration
and recovery protocol. Check that stereo calibration selects a working
mode on the phone and that a mono downmix falls back to mono. Compare
Link's measured throughput and total elapsed time for both formats.

Run python3 tests/test_bluetooth_update.py for isolated signing, feedback,
staging and trial recovery tests. Use python3 tools/test_update_modem.py
with Node and an SBC-enabled FFmpeg to loop compressed runtime bytes through
the actual Link encoder, SBC and receiver. Use --bundle with a signed file to test the exact
wire bytes. Try --stereo 3 --rate 320 for fast stereo, --stereo 2 --rate 256
for the lower stereo rate and --robust --rate 224 for robust mono. Add
--erase to a stereo run to remove one data packet per group and exercise
parity recovery. Use --delay 6, --clock 44104 or --volume 0.05 to test
sample alignment, clock drift or attenuation. Reported payload rates
include parity overhead but exclude calibration, feedback and installation.

These are host tests. Before enabling a public release,
test both phone platforms, quiet audio routing, actual transfer speed, remote
feedback, pauses, ignition shutdown, low storage and interrupted trial boots
on a spare card and the intended head unit.
