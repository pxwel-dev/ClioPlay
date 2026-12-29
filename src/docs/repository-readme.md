<!-- Generated from src/docs/repository-readme.md by src/tools/refresh_latest.py. -->

<h1 align="center">ClioPlay</h1>
<p align="center">Offline navigation and Bluetooth music on the original Carminat TomTom. Plan a drive on your phone or use the Renault controls to find a destination, compare routes and manage stops.</p>
<p align="center"><a href="https://github.com/pxwel-dev/ClioPlay/releases">Download</a> · <a href="#install">Install</a> · <a href="src/docs/updating.md">Update</a> · <a href="CHANGELOG.md">Changelog</a> · <a href="https://pxwel-dev.github.io/ClioPlay-Link/">ClioPlay Link</a></p>

## ClioPlay @@VERSION@@

Start with the map and the information you need beside it. Press **BACK** for Full Map, **MAP** for Trips and **MENU** for Settings. Routes run on the Carminat using OpenStreetMap data on the SD card. A phone is optional.

<table>
<tr><th width="50%">Dashboard, Full Map and Trips</th><th width="50%">Route Intel and nearby stops</th></tr>
<tr><td><img src="src/docs/demo/Motion.gif" width="100%" alt="Dashboard, Full Map and Trips"></td><td><img src="src/docs/demo/route-intel.gif" width="100%" alt="Route Intel and nearby stops"></td></tr>
</table>

## Dashboard

In **Settings → Dashboard**, choose which side the map occupies, its width, the journey readout, glass strength and motion. Switch off widgets you rarely use. Soft keys move through tabs before continuing to the next widget.

| Widget | What you can do |
| --- | --- |
| GPS and Weather | Check heading, reception and altitude, or scroll the forecast synced from Link. |
| Quick Go | Choose a destination. During guidance this becomes Journey. |
| Drive Intel | Check learned driving patterns. On a route, see ETA+ confidence, traffic estimates and the route outlook. |
| Trip computer | Review distance, time and speed for the drive. |
| Nearby | Find fuel, parking or a hospital. Add a stop or start a new route. |
| Phone | Call a favourite or browse recent calls with an approved phone. |

<table>
<tr><th width="50%">Nearby and Phone tabs</th><th width="50%">Now Playing</th></tr>
<tr><td><img src="src/docs/demo/tabs.gif" width="100%" alt="Nearby and Phone tabs"></td><td><img src="src/docs/demo/now-playing.gif" width="100%" alt="Now Playing"></td></tr>
</table>

**Left / Right** change tracks even when the player is hidden. **OK** follows the visible action or plays and pauses. Set **Now Playing → Status** to give the current widget more room. Radio changes, volume and short alerts share one corner.

## Navigation

Compare alternatives and review stops in Trips. In Explore, select a point to open the [compact route actions](src/docs/demo/prompt.gif). A camera warning temporarily takes the place of the motorway sign, keeping lane directions visible. Existing Global maps still work. Rebuild with lane data to add guidance where coverage is available.

<table>
<tr><th width="50%">Motorway signs and camera alerts</th><th width="50%">Answer a call during route review</th></tr>
<tr><td><img src="src/docs/demo/motorway.gif" width="100%" alt="Motorway signs and camera alerts"></td><td><img src="src/docs/demo/route-call.gif" width="100%" alt="Answer a call during route review"></td></tr>
</table>

[Driving controls](#use-your-remote-or-console) · [Intelligent Navigation and ETA+](src/docs/intelligent-navigation.md) · [Phone setup and microphone options](src/docs/personalisation.md#phone-settings) · [All recordings](src/docs/demo/README.md)

## Personalisation

Choose Day and Night presets independently in **Settings → Display**. The startup dial, dashboard, menus, Trips and summary use the selected cabin colours. The five built-in startup sweeps play on a cold start and on Fast wake. Custom palettes use a still image.

<table>
<tr><th width="50%">Five cabin instruments</th><th width="50%">Laguna Silver and Clio Orange</th></tr>
<tr><td><img src="src/docs/demo/boot-night.gif" width="100%" alt="Five cabin instruments"></td><td><img src="src/docs/demo/personalisation.gif" width="100%" alt="Laguna Silver and Clio Orange"></td></tr>
</table>

[Themes, saved colours and calibration](src/docs/personalisation.md) · [Settings reference](src/README.md#settings)

## ClioPlay Link

[Open Link on your phone](https://pxwel-dev.github.io/ClioPlay-Link/). Plan a multi-stop journey, import GPX or KML, change which stop is the destination and send it to the car. Preview the Dashboard, Full Map and Trips before syncing a theme. Scan the trip summary to save a receipt.

<table>
<tr><th width="50%">Pair and open Link</th><th width="50%">Trip summary and sync</th></tr>
<tr><td><img src="src/docs/demo/Pairing.gif" width="100%" alt="Pair and open Link"></td><td><img src="src/docs/demo/trip-summary.gif" width="100%" alt="Trip summary and sync"></td></tr>
</table>

## Fast wake

**Settings → System → Fast wake** keeps the unit suspended for the selected sleep timeout. It is off by default. The timeout controls standby power use. An unfinished trip resumes even after a longer stop or a cold start. [Power behaviour](src/README.md#behaviour)

## Update from your phone

Standard **v5.0.2 through v5.3.4** can upgrade directly. Park with the ignition on, wait for GPS and connect Bluetooth audio. Choose **Car → Sync from Car** in Link, then **Update over Bluetooth**. Confirm the verified version on Carminat. After **Saved. Restart the car**, cold start and sync again to check the running version.

Use the desktop software-only updater for earlier cards or the no-antialiasing build. [Update walkthrough, full download and recovery](src/docs/updating.md#bluetooth-runtime-updates-from-link)

## Compatibility

ClioPlay is built for the **non-live Carminat TomTom**. The main setup uses a non-Bluetooth radio with a CD player and either the Clio III remote or a physical console such as those in the Scénic III and Mégane III. The remote and console can be used together. Outside temperature is shown when the car supplies a compatible reading. [Console and temperature setup](src/README.md#physical-console-and-temperature-sources)

Bluetooth hardware has been verified in non-live units controlled by a physical console without a Bluetooth remote. The tested Scénic III reported `hw_remote=0` and `hw_bluetooth=1`. Most console-controlled non-live units are expected to support ClioPlay's full Bluetooth features, including music, playback controls, weather and phone sync. ClioPlay enables these features when the head unit reports `hw_bluetooth=1`, and hides Bluetooth and weather UI cleanly when `hw_bluetooth=0`. [Scénic III hardware evidence](src/docs/scenic-iii-hardware.md#hardware-evidence-and-validation)

## Install

Download the single **ClioPlay-@@VERSION@@.zip** from the official release, verify its
SHA-256 and extract it fully. All supported desktop platforms use the same
publication and guided menu. Desktop dependencies are installed on your computer,
not shipped inside the archive.

**Upgrading an older card or updating from a computer?** Choose Software-only update to keep compatible maps,
settings, saved places, Bluetooth pairings and driving history. Only Python 3.11+
and card discovery are needed; no map toolchain. [Update guide](src/docs/updating.md)

| Computer | One-time setup | Start ClioPlay |
| --- | --- | --- |
| Windows 10 (1903+)/11 x64 | [Miniforge and Visual Studio 2022 C++ Build Tools](WINDOWS.md) | **Install.cmd** |
| macOS (Apple Silicon / Intel) | [Miniforge and Xcode Command Line Tools](src/docs/desktop-distribution.md#one-time-prerequisites) | **Install.command** |
| Linux x64 / arm64 | [Miniforge and a C++17 compiler](src/docs/desktop-distribution.md#one-time-prerequisites) | `./Install.sh` |

Already have compatible Python, Osmium, a CAB extractor and a compiler on macOS
or Linux? The installer can create a small local Python environment using those
system tools instead. See the [desktop setup and troubleshooting guide](src/docs/desktop-distribution.md).

1. Open the launcher. Select Fresh installation or Build maps only. On first use,
   approve installation of missing dependencies into a private local environment.
2. Search Geofabrik for your region or enter an existing `.osm.pbf` path. For
   multiple files use the same provider and snapshot. Check the displayed coverage.
3. Let the installer build and verify the maps, then select the mounted FAT32 SDHC
   card (2–32 GB recommended). Confirm the target and safely eject after completion.

Map generation runs locally and parallel by default. Completed stages and verified
downloads can be resumed. The installer checks the required TomTom download,
backs up replaced files and leaves formatting to you. [Full installation guide](src/README.md#set-up-a-card)

### Driving history on upgrade

Cards older than v5.0.3 archive previous driving logs once. [Preserve and restore driving history](src/docs/updating.md)

## Use your remote or console

| Control | Dashboard | Full Map |
| --- | --- | --- |
| BACK | Expand the map | Restore the dashboard |
| Left or right soft key | Previous or next tab or widget | Restore the current widget |
| Up or down | Scroll the current widget | Restore the current widget |
| Left or right | Previous or next Bluetooth track | Previous or next Bluetooth track |
| Turn the knob | Scroll Quick Go, Nearby, Phone or call actions, otherwise change tracks | Change tracks |
| OK | Review a prompt, call a contact, select a destination or play and pause | Review a prompt or play and pause |
| MAP | Open Trips | Open Trips |
| MENU | Open Settings | Open Settings |

In Nearby, **OK** plays or pauses until you highlight a place using **Up / Down** or the knob. Press **OK** on a place to preview the trip or add a stop. Scroll back to the tabs to restore playback control.

A visible navigation action takes priority. Follow its **OK** or **BACK** hint. In Trips, **MENU** closes the preview and opens Settings. Press **BACK** to return to the driving view you started from, either Dashboard or Full Map. Press **MAP** to open Trips again. In Explore the soft keys zoom out and in, the joystick pans and **OK** selects a point.

[Detailed controls](src/README.md#remote-and-console-controls) · [All screen captures](src/docs/demo/README.md)

## Status and development

See the changelog for release details or the build guide if you want to work on the project. Firmware, map extracts and personal driving data stay out of Git. Some legacy helper sources are unavailable. [Changelog](CHANGELOG.md) · [Build guide](src/BUILDING.md) · [Contributing](CONTRIBUTING.md) · [Source status](SOURCE_STATUS.md)

## Authorship and credits

Pawel started ClioPlay to update the factory navigation in his 2010 Renault Clio. The project is independent of Renault and TomTom. Original ClioPlay code uses the MIT licence. [Pawel (pxwel-dev)](https://github.com/pxwel-dev) · [Licence](LICENSE)

### Contributions and acknowledgements

- [bobczan](https://github.com/bobczan) ([Renatka](https://github.com/bobczan/Renatka)) contributed the physical Renault console protocol, button mappings and alternative vehicle temperature interface ([PR #2](https://github.com/pxwel-dev/ClioPlay/pull/2)), FAT32/exFAT install and Windows WSL preflight fixes ([PR #12](https://github.com/pxwel-dev/ClioPlay/pull/12), [PR #13](https://github.com/pxwel-dev/ClioPlay/pull/13)), and the opt-in pipelined atlas builder ([PR #11](https://github.com/pxwel-dev/ClioPlay/pull/11)).
- [qspi](https://github.com/qspi) contributed landlocked extract support in the ocean map builder ([PR #4](https://github.com/pxwel-dev/ClioPlay/pull/4)), NMEA `$GPGST`/HDOP/altitude parsing, antialiased compass dial and initial GPS information panel ([PR #8](https://github.com/pxwel-dev/ClioPlay/pull/8), subsequently adapted into the expandable live GPS HUD), and the Scénic III console knob push fix ([PR #18](https://github.com/pxwel-dev/ClioPlay/pull/18)).
- [OpenStreetMap](https://www.openstreetmap.org/copyright) and its contributors provide the geographic and navigation data.
- [Geofabrik](https://www.geofabrik.de/) distributes regional OpenStreetMap extracts.

Third-party software and dependencies retain their respective licences and attribution notices, as documented in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
