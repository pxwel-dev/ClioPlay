<!-- Generated from src/docs/repository-readme.md by src/tools/refresh_latest.py. -->

<h1 align="center">ClioPlay @@VERSION@@</h1>
<p align="center">Offline navigation and Bluetooth audio for the original Carminat TomTom screen.</p>
<p align="center">
  Created and maintained by <a href="https://github.com/pxwel-dev">Pawel (pxwel-dev)</a>.
</p>


<p align="center"><a href="https://github.com/pxwel-dev/ClioPlay/releases">Download latest release</a> · <a href="#install">Fresh install</a> · <a href="src/docs/updating.md">Update existing installation</a> · <a href="https://pxwel-dev.github.io/ClioPlay-Link/">ClioPlay Link companion app</a></p>

## Version @@VERSION@@

Version **4.0.2** upgrades **Usual Parking** and **Usual Stop** suggestions into the sleek v4.0 on-map preview layout — alongside v4.0.1's pre-processed moving animations, live car-following Trips Preview, shutdown summary fix, and streamlined **ClioPlay Link** — while keeping **100% compatibility with existing `2.1.8–4.0.1` maps (`CPM5`, `CPR2 v5`, `QAD7`, `CPC1`)** and saved user data:

- **v4.0.2 On-Map Usual Parking & Usual Stop Preview:** Pressing **OK** on a **Usual parking available** or **Usual stop available** driving banner now opens the same sleek full-map preview layout used by **En-Route Diversions**, with a centered two-button bottom capsule (`Current` vs `Parking` / `Add stop`), top-left expanding pill, live car-following camera framing, and instant **Left / Right** switching where the selected route renders on top in the active route colour and the deselected route renders underneath in purple.
- **ClioPlay Link:** **Navigate** plans and sends trips, **Places** holds saved locations and scenic drives, **Car** handles sync and driving insights, and **Settings** holds phone and head-unit preferences.
- **v4.0.1 Polish & Reliability Fixes:** Pre-processes moving-car Trips Preview and v4.0 frosted-glass animations before playback so transitions stay smooth while driving; keeps the Trips Preview camera continuously following the car once entered (centring the car when idle and tracking the remaining `car → stop/destination` route while leaving future `stop → stop` legs untouched); fixes the Shutdown Trip Summary looping when turning the car off immediately after arrival; and streamlines **ClioPlay Link** with weather in existing Bluetooth transfers and **GPX / KML Scenic Drives** in **Places → Presets**.
- **Unified Live-Map Hub, Route Preview & Avoid Preferences:** Two clean worlds replace nested full-screen trip menus: pressing **MAP** (or console **DEST**) opens the unified live-map hub directly over the map, while **MENU** opens **Settings** directly (with **Bluetooth** at row 0, folding cleanly over the live map without tearing down your session). Pressing any arrow key from driving enters **Direct Explore** with zero menus, and pressing **OK** opens a sleek bottom confirmation capsule (**Route here / Cancel**, or **Add as stop / Route as new** when navigating). With no route active, **MAP** opens the **Idle Hub** (`No active route` top-left pill + closed dock `[ Recents ] [ Favourites ] [ Nearby ] [ Explore ] | [ More ]`) with rising drawers, horizontal tab gliding, live map pin framing, contextual place sub-popovers, and seamless zero-tilt handoff into Explore. With an active route, **MAP** frames the entire leg across `440 × 162` while keeping non-selected legs visible in purple, pairs a combined expanding `27 px` top-left pill (`1/3 | Destination | Distance | Tag`) with a single-row `43 px` dock (`[ Route ETAs ] | [ Trip ▾ ] [ Options ▾ ] [ Start / Update ]`), rises a scrollable **Trip** drawer with per-leg ETAs, stop actions, and an always-pinned `[ + Add stop ] [ New ] [ Cancel ]` footer reachable in one **Up** press, and recalculates **Avoid motorways / tolls / ferries** live from **Options**. Historical traffic detours and usual-route offers launch straight into a sleek full-bounding-box on-map **Diversion Preview** with interactive **Keep / Detour** or **Current / Usual** emphasis switching. Every nav-mode HUD pill (Speed, Road Name / Signboard / Speed Camera, Turn, Next-Turn, Lane Guidance, and expanding GPS panel) plus `HC_STATUS ↔` top-left pill crossfades bidirectionally with zero hard cuts. Works on existing maps (`CH Plateau` alternatives + motorway avoidance), and adds instant unlimited-distance **Flag-Preserving CH** avoidance for motorways, tolls and ferries on rebuilt maps.
- **Adaptive GPS panel:** The clock can expand to 148 px with full telemetry, fold to 104 px beside lane guidance and a secondary manoeuvre, shrink to 52 px for driving confirmations, or show the normal clock with seconds in Settings, MAP, Explore and phone QR sync. The collapsed clock retains temperature and weather when available.
- **True Solar Auto Day/Night & Headlight Tunnel Night Mode:** Uses civil dawn and dusk for your GPS latitude and date, or custom daily times, with an immediate headlight override in Auto. When the lights go off, ClioPlay returns to the solar or custom schedule, which keeps Night active after dark.
- **Smart Along-Route POI Search:** Search fuel, parking and hospitals from the classic single **Nearby** list — while driving a route, ClioPlay automatically ranks stops along your forward corridor with live detour readouts (falling back cleanly to radial nearby when none sit on the route), and uses classic radial ranking when no route is active.
- **Shutdown-Initiated Trip Summary & One-Scan QR Sync:** Turning off the car flushes all data atomically first, then presents a frosted-glass **Trip Summary** (distance, duration, average/max speed) with a **Frame-0 QR** and a clean `30 s` countdown (`Shut down (30s)`, instant on press). As soon as you start scanning with **ClioPlay Link**, the countdown pauses into a cyan sync bar until sync completes, then cleanly powers off `1 s` after `Synced`.
- **GPX / KML Scenic Drive Importer (up to 24 stops & silent via-points):** Import `.gpx` or `.kml` scenic loops in **ClioPlay Link** (**Places → Presets**, automatically simplified into up to 22 silent shaping points + start/finish, with Reverse, Export GPX and Saved Scenic Drives) and drive them smoothly with zero arrival popups on via-points.
- **Live weather over Bluetooth:** ClioPlay Link includes local Open-Meteo weather when you send a destination or trip or choose **Car → Sync to Car**. ClioPlay uses it for the clock, weather warnings and ETA estimates.
- **Optional Frosted-Glass OEM Highway Signboards & Lane Guidance (`guidance.cpg`):** Opt-in map sidecar (`--guidance` in `build_navigation.py` or standalone `build_guidance.py`) displaying country-tinted frosted-glass highway signboards in the bottom-centre road slot (same `4 s` hold as road names, suppressing road names, yielding immediately to active speed cameras, with frosted road shields, exit badges and facility icons in both Day and Night modes) plus multi-lane arrows — zero impact when absent.
- **Polished UI & Inset Turn Chevrons:** Redesigned centred on-road turn chevrons that stay neatly inside the magenta route ribbon on every manoeuvre (including roundabout exits), usual-route suggestions based on driving history, 25-field phone↔car settings sync, and full **18-language** support across both repos.

See [CHANGELOG.md](CHANGELOG.md) for all prior releases, [intelligent navigation](src/docs/intelligent-navigation.md) for local ML behaviour and privacy, and the [zoom & controls guide](src/README.md#auto-zoom-and-close-up-street-names).

## UI previews

All previews below are captured directly from ClioPlay's native `480 × 272` screen across real offline UK map regions (**Manchester**, **Central London**, **Liverpool**, **Leeds**, **Edinburgh** and **Newcastle**). See the [preview notes and full capture index](src/docs/demo/README.md) for details and archived clips.

| Turn-by-turn navigation & frosted highway signboards | Send trips & sync with your phone ([ClioPlay Link](https://pxwel-dev.github.io/ClioPlay-Link/)) |
| --- | --- |
| ![Turn-by-turn navigation over Manchester showing sleek centred inset turn chevrons, country-tinted frosted-glass OEM highway signboards in the bottom-centre road slot, speed camera priority takeover, multi-lane guidance arrows and Day/Night transitions](src/docs/demo/v400-navigation-lanes.gif) | <img src="src/docs/demo/v300-clioplay-link.gif" width="391"> |

| Unified Live-Map Hub, route preview & avoid options | End-of-trip summary & one-scan phone sync |
| --- | --- |
| ![Unified Live-Map Hub in Manchester transitioning smoothly from 3D driving via MAP, framing the active leg with combined top-left pill, switching route alternatives, rising Trip drawer with pinned Add stop / New / Cancel footer, and live Avoid motorways recalculation](src/docs/demo/v400-route-preview.gif) | ![Powering off from a route preview returns the map to driving mode and shows the Trip Summary. Its countdown pauses while the phone scans the sync QR code.](src/docs/demo/v400-trip-summary.gif) |

| En-route diversions & usual routes | Browse the map & route anywhere offline |
| --- | --- |
| ![Driving prompts open a map comparison for a historical traffic detour and a usual route before returning to guidance](src/docs/demo/v400-navigation-diversions.gif) | ![Direct Explore from driving over Manchester, panning to drop a pin with the sleek bottom confirmation capsule, live street-route framing and smooth return to 3D guidance](src/docs/demo/map-point-route.gif) |

| Status bar & weather | Speed cameras & speeding alerts |
| --- | --- |
| ![All shared status pill alerts in one loop: GPS acquisition and lock, volume, Bluetooth phone connection, live Open-Meteo Ice risk with weather icon, confirmations and route calculation](src/docs/demo/status-notifications.gif) | ![Speed camera map badges, flush frosted-glass warning card with progress bar, red overspeed alert, red-light alert and average-speed zone bar in Central London](src/docs/demo/v227-camera-alerts.gif) |

| Bluetooth music & steering-wheel controls | Automatic Day/Night (Sun & Headlights) & smart zoom |
| --- | --- |
| <img src="src/docs/demo/bluetooth.gif" width="391"> | ![Smart speed-based auto-zoom and automatic Day-to-Night switching driven by real sunrise/sunset and car headlights with learned brightness in Edinburgh](src/docs/demo/v224-ml-adaptive-hud.gif) |

| Find fuel, parking & hospitals along your route | Slowdown, ice & winter hazard warnings |
| --- | --- |
| ![On-map Usual parking and Usual stop previews in Leeds (active route on top, deselected route in purple) followed by the Unified Live-Map Hub Trip drawer adding a ranked along-route Fuel stop with preferred-station star and live map pin](src/docs/demo/v224-ml-parking-and-pois.gif) | ![Automatic warnings for frequent braking spots, freezing road hazards at 1 C and winter-adjusted arrival times in Liverpool](src/docs/demo/v224-ml-slowdowns.gif) |

## Compatibility

The primary supported configuration is:

- Non-Bluetooth radio with a CD player (other radios will work, but likely with no live radio audio source info and volume info available)
- Non-live Carminat TomTom head unit
- Bluetooth remote control (Clio 3), or a physical console (Scénic 3, Mégane 3)

Physical console input and alternate temperature source (Scénic 3, Mégane 3) are detected
from incoming runtime events alongside the Bluetooth remote and Focus readings (Clio 3).
Both sources are available automatically. Existing
Focus temperature readings take priority when valid. See the
[console setup and controls](src/README.md#physical-console-and-temperature-sources).
The hardware protocol was contributed from a tested Scénic 3.

ClioPlay automatically discovers Bluetooth hardware on the Carminat; for Bluetooth, the Carminat must have: (`hw_bluetooth=1`). If no Bluetooth hardware is discovered, ClioPlay hides all Bluetooth-related UI features (Bluetooth audio and bidirectional phone sync via <a href="https://pxwel-dev.github.io/ClioPlay-Link/">ClioPlay Link</a>).

ClioPlay handles the audio source as follows:

| Radio source read by ClioPlay | Source shown and used |
| --- | --- |
| CD / no-disc CD | **BT** |
| AUX | **AUX** |
| No valid live radio source | **BT**, independent of radio source/volume telemetry |
| FM / MW / LW | The reported radio source |

BT playback is available on CD and when no valid live radio source can be read;
BT CTRL also requires a connected phone. Unavailable radio/volume readings stay hidden.

## Features

- Offline OpenStreetMap navigation, routing, rerouting and chained secondary manoeuvre cues.
- Browse the map and route to a selected point, search offline **Nearby** Fuel/Parking/Hospital POIs, send destinations from a connected phone, or manually enter named decimal-degree lat/long coordinates.
- Manage stops, recents and favourites on the head unit or import/export them on desktop (`tools/favourites_tool.py` - CSV, JSON, GPX).
- Optional offline destination learning, historical traffic-aware ETAs and local diversions with on-map route comparison based on personal GPS history.
- Bluetooth phone audio with instant AVRCP track updates and remote playback controls.
- Vehicle audio controls remain responsible for physical volume and mute.
- Full-screen maps with animated, semi-transparent frosted glass notices for road names, camera alerts, route progress and audio changes.
- Day/Night themes with solar or custom daily times and optional headlight night mode, automatic units and time zones, and 18 interface languages.
- Mapped speed limits and camera alerts where the bundled country policy allows them.

For new stops/destinations, enter **Coordinates** on the head unit, choose **Next** on the keypad to validate both fields and proceed to naming, or use the [ClioPlay Link companion web app](https://pxwel-dev.github.io/ClioPlay-Link/) to send destinations, multi-stop trips, saved places and car settings over Bluetooth (and sync back from ClioPlay via optical QR). For ease of use, add the web app to your Home Screen.

## Install

**Already using ClioPlay?** Follow the [software update guide](src/docs/updating.md) to retain your maps, settings, saved places, pairings and driving history without rebuilding navigation or downloading firmware.

The instructions below are for fresh installations or new navigation data.

You need a FAT32-formatted SD card (SDHC, minimum 2GB, recommended 8GB, theoretical max 32GB) for the head unit and one or more `.osm.pbf` map extracts covering your journeys.

Choose your regions and download their `.osm.pbf` files from [Geofabrik Downloads](https://download.geofabrik.de/). When combining extracts, use the same provider and snapshot so shared border data agrees. Download and extract this repository, then follow your desktop setup:

| Computer | Start here |
| --- | --- |
| **Windows 10/11** | Follow [Windows setup](WINDOWS.md), then double-click **Install.cmd**. Uses Ubuntu 24.04 through WSL 2. |
| **macOS** | Install `python`, `osmium-tool`, `llvm` and `cabextract` with Homebrew, then open **Install.command**. |
| **Linux (Ubuntu 24.04)** | Install `python3 python3-venv python3-pip build-essential osmium-tool cabextract` with `apt`, then run `python3 install.py`. |

1. Enter or drag in each `.osm.pbf` path. Press Enter on an empty prompt when done. The installer merges multiple selections and asks you to confirm the resulting coverage.
2. Let the installer build and check navigation data.
3. Select the SD-card root and confirm installation.
4. Safely eject it before use and insert into your car.

The installer downloads and checks the required official TomTom firmware.
It does not format the card. Replaced files are backed up. Any existing ClioPlay preferences,
pairings and saved places are preserved. Personal driving history stays on the SD card; do not include it in a release. No previous ClioPlay install is needed.
Map building can take substantial time for large extracts.

## Use your remote or console

Both inputs are available automatically and can be used together. Console names
below refer to the Scénic III / Mégane armrest controls. The upper-left and
upper-right console buttons act as the remote's soft keys.

| Remote control | Console equivalent | Action |
| --- | --- | --- |
| **MAP** | **MAP** | Restore Auto zoom after a temporary adjustment, open the MAP hub from driving, or return from MAP, Explore or a diversion. |
| **MENU** | **MENU** | Open Settings directly, including Bluetooth on equipped units. Open MAP drawers fold away. |
| **BACK** | **BACK** | Go back or dismiss a dialog. On the driving map with Bluetooth audio selected and a phone connected, toggle **BT CTRL**. |
| **Centre / OK** | **Press the knob** | On the driving map, press once to briefly show the current road name and (during guidance) ETA/distance, or press twice within 4 seconds to toggle the live expandable **GPS** HUD. In map browsing, select the crosshair point. In **BT CTRL**, play/pause. In menus, select or confirm. |
| **Up / Down** | **Joystick up / down** | Enter map browsing and pan, or move through menu rows. |
| **Left / Right** | **Joystick left / right** | Enter map browsing and pan, change tabs/options/settings, or select dialog choices. In **BT CTRL**, previous/next track. |
| **Left soft key** | **Upper-left button** | Zoom out; delete a character in coordinate/name entry. |
| **Right soft key** | **Upper-right button** | Zoom in; cycle latitude/longitude; insert a space in a name. |

Turning the console knob also zooms the map, skips tracks in **BT CTRL**, scrolls
lists and moves through keyboard/keypad buttons or dialog choices. In Settings,
turn it to choose a category and press to open it. Within a category, turn to
choose a row, use the joystick left/right to change its value, and press for
the row's OK action. Back returns to the category list.

On the console, **DEST** opens or closes the MAP hub and **LIGHT** cycles Day,
Night and Auto. **INFO** shows the current road name and journey estimate,
and **REPEAT** toggles the GPS panel.
Resume and arrival prompts must still be confirmed. No long press is needed for any remote action.

If you adjust the zoom while Auto zoom is enabled, **MAP** restores Auto zoom
without entering Explore. Press **MAP** again to open the hub, or use an arrow to enter Explore and pan
directly. **OK** shows the road name and, during
guidance, the ETA; pressing **OK** a second time within 4 seconds toggles the
live GPS HUD on or off. This also works during temporary Manual zoom.

See the [full remote and console controls guide](src/README.md#remote-and-console-controls) for actions in
each screen, including settings, pairing and the favourite keyboard.

The MAP hub shows **Recents**, **Favourites**, **Nearby**, **Explore** and
**More** when no route is active. During guidance it shows route alternatives,
a **Trip** drawer with the itinerary and stop actions, and an **Options** drawer
for avoidance preferences. Select a route and use **Start** or **Update** when
offered. **Pair new phone** is at the top of **Settings → Bluetooth**.

## Status and development

Some legacy helper sources remain unavailable: see [source status](SOURCE_STATUS.md).
Original ClioPlay contributions use the [MIT licence](LICENSE); dependencies and
map data retain their [own licences and notices](THIRD_PARTY_NOTICES.md).
ClioPlay is independent of Renault and TomTom.

For development, see [contributing](CONTRIBUTING.md) and [building](src/BUILDING.md).

Firmware, map extracts, generated navigation, personal settings and build caches
are excluded from Git. The [UI previews](src/docs/demo/README.md) use the
production renderer with controlled host inputs; it does not establish vehicle performance.

## Authorship and credits

ClioPlay was created and is maintained by [Pawel (pxwel-dev)](https://github.com/pxwel-dev), originally developed to modernise the factory-fitted Carminat TomTom navigation system in his 2010 Renault Clio.

Original ClioPlay development includes:

- Native application and animated graphical interface.
- Offline OpenStreetMap rendering, routing and navigation engine.
- Custom map format and navigation data generation pipeline.
- Bluetooth A2DP audio receiver and media playback integration.
- AVRCP-based destination transfer and the companion [ClioPlay Link](https://github.com/pxwel-dev/ClioPlay-Link) web application.
- Factory radio and vehicle data integration.
- SD card installation, configuration and release tooling.

### Contributions and acknowledgements

- [bobczan](https://github.com/bobczan) ([Renatka](https://github.com/bobczan/Renatka)) - physical Renault console protocol, button mappings and alternative vehicle temperature interface ([PR #2](https://github.com/pxwel-dev/ClioPlay/pull/2)), FAT32/exFAT install and Windows WSL preflight fixes ([PR #12](https://github.com/pxwel-dev/ClioPlay/pull/12), [PR #13](https://github.com/pxwel-dev/ClioPlay/pull/13)), and the opt-in pipelined atlas builder ([PR #11](https://github.com/pxwel-dev/ClioPlay/pull/11)).
- [qspi](https://github.com/qspi) - landlocked extract support in the ocean map builder ([PR #4](https://github.com/pxwel-dev/ClioPlay/pull/4)), NMEA `$GPGST`/HDOP/altitude parsing, antialiased compass dial and initial GPS information panel ([PR #8](https://github.com/pxwel-dev/ClioPlay/pull/8), subsequently adapted into the expandable live GPS HUD), and the Scénic III console knob push fix ([PR #18](https://github.com/pxwel-dev/ClioPlay/pull/18)).
- [OpenStreetMap](https://www.openstreetmap.org/copyright) and its contributors - geographic and navigation data.
- [Geofabrik](https://www.geofabrik.de/) - distribution of regional OpenStreetMap extracts.

Third-party software and dependencies retain their respective licences and attribution notices, as documented in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

<sub>Release files refreshed @@UPDATED@@ (Europe/London).</sub>
