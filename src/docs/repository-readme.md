<!-- Generated from src/docs/repository-readme.md by src/tools/refresh_latest.py. -->

<h1 align="center">ClioPlay</h1>
<p align="center">Offline navigation and Bluetooth music on the original Carminat TomTom. Plan a drive on your phone or use the Renault controls to find a destination, compare routes and manage stops.</p>
<p align="center"><a href="https://github.com/pxwel-dev/ClioPlay/releases">Download</a> · <a href="#install">Install</a> · <a href="src/docs/updating.md">Update</a> · <a href="CHANGELOG.md">Changelog</a> · <a href="https://pxwel-dev.github.io/ClioPlay-Link/">ClioPlay Link</a></p>

## New in v@@VERSION@@

Choose **Settings → Personalisation → Frosted glass** to adjust how much of the blurred map shows through the HUD and menus. Every theme now starts with the Factory glass effect. [Glass settings](src/docs/personalisation.md#frosted-glass)

### v5.3.0 highlights

**Road guidance** recognises shallow motorway exits and shows which lanes follow the route. Signs count down to the junction. Without a destination, supported exits can still appear with neutral lane arrows. [Road guidance settings](src/README.md#road-guidance)

### v5.2.2 highlights

Use **Left / Right** to adjust values marked with chevrons, including Phone, Bluetooth and Map colours. If the armrest dial scrolls backwards, enable **Settings → System → Reverse knob**. ClioPlay now switches the video source back to navigation when the factory reversing camera releases the display.

### v5.2.0 highlights

<table>
  <tr>
    <th width="50%">Hands-free calling (opt-in beta)</th>
    <th width="50%">HUD and map colours</th>
  </tr>
  <tr>
    <td><img src="src/docs/demo/phone-beta.gif" width="100%" alt="Enable hands-free audio, dial from Recent calls, answer a call and see a message preview"></td>
    <td><img src="src/docs/demo/personalisation.gif" width="100%" alt="View Standard frosted glass, change the HUD accent, edit the Future route colour, save the theme and compare routes"></td>
  </tr>
  <tr>
    <td valign="top">Turn on <strong>Settings → Phone → Calls (beta)</strong> to dial favourites, answer or decline calls and stay on the map. <strong>Phone only</strong> uses the phone’s audio and microphone. For <strong>RCA / AUX mic</strong>, use a self-powered microphone or powered preamp. <strong>AUX supplies no microphone power.</strong> <a href="src/docs/personalisation.md#phone-settings-beta">Phone setup</a></td>
    <td valign="top"><strong>Map colours</strong> follows your HUD theme by default. Choose <strong>Original</strong> for the previous map or edit ten colours for Day and Night in the car or Link. <a href="src/docs/personalisation.md#map-colours">Customise your theme</a></td>
  </tr>
</table>

*The Phone demo uses simulated calls, contacts, microphone levels and messages. Calls and contact sharing are separate options, both off by default. Some phones need you to select the handset or speaker manually.*

**New in v5.2.0** — Make hands-free calls through the car speakers and an external microphone. Dial from Recent calls and see sender and message previews on compatible phones. Later trip legs follow your theme or a custom Future route colour. Fast wake restarts vehicle services to recover the clock and GPS. Test phone compatibility while parked.

**Choosing a microphone.** The test car used red and white RCA sockets. A 3.5 mm AUX jack may also work if it feeds Carminat’s recording circuit. The battery-powered BOYA BY-M1 in Camera mode is one example to try. A quiet microphone may need a preamp with line output. No external mic? Keep **Phone only** and try setting speakerphone as the default on your phone. [Microphone power and speakerphone setup](src/docs/personalisation.md#hands-free-calling-with-an-external-microphone)

Standard v5.2.1, v5.2.0 and v5.1.4 installations can use [Link’s full or changes-only Bluetooth update](src/docs/updating.md#bluetooth-runtime-updates-from-link), including the fast-wake fix. Other installations can use the desktop updater.

**Updated in v5.1.4** — During a call, press **Down** on the main Phone widget (outside **OK: Actions**) or close it to compact into an **In call** strip directly underneath the clock, with no duplicate status pill.

**Updated in v5.1.3** — The call timer stays visible alongside ETA and Bluetooth controls. The weather header stays level when you open a menu. [Check the running version after a Bluetooth update](src/docs/updating.md#bluetooth-runtime-updates-from-link).

**Updated in v5.1.2** — Phone only keeps the widget available. Link can sync a local hourly forecast with no destination. POI icons, widgets and the speed limit inset follow your HUD colours.

**Fixed in v5.1.1** — Resolves the v5.1.0 Bluetooth receiver connection failure that could cause [contact sync to fail](src/docs/personalisation.md#troubleshooting-phone-sync) while music worked, and automatically redraws the parked map when applying a new [map colour palette](src/docs/personalisation.md#map-colours). See the [changelog](CHANGELOG.md#version-511---phone-sync-and-parked-map-colour-fixes).

## Other recent additions

### Driving history on upgrade

When you first upgrade from a version before v5.0.3 to v5.0.3 or later, Carminat archives existing driving logs and models once in `clio843/archive/v502/`. You can skip v5.0.3. Cards with no history skip the archive, and later updates leave new and restored journeys in place. With **Learn driving history** enabled, new drives start a fresh model. Your favourites, saved trips, pairing and settings stay in place.

Use [migrate_legacy_driving_history.py](migrate_legacy_driving_history.py) in the extracted ZIP to [restore journeys and optionally rebuild road pace](src/docs/updating.md#driving-history-after-upgrading). Link counts a drive once per road group.

<table>
  <tr>
    <th width="50%">Weather and GPS on the driving map</th>
    <th width="50%">Update the Carminat from ClioPlay Link</th>
  </tr>
  <tr>
    <td><img src="src/docs/demo/v225-gps-panel.gif" width="100%" alt="The Weather panel shows hourly forecasts, changes size and switches to GPS above lane guidance"></td>
    <td><img src="src/docs/demo/v500-bluetooth-update.gif" width="100%" alt="Link sends changes from v5.1.4 and Carminat asks to install v5.2.0"></td>
  </tr>
  <tr>
    <td valign="top">Press the soft key on the <strong>clock side</strong> to open the panel. <strong>Up</strong> cycles Weather, GPS and Phone when enabled. <strong>Down</strong> resizes Weather and GPS. <a href="src/README.md#gps-and-weather-panel">Panel controls</a></td>
    <td valign="top">While parked, tap <strong>Car → Update over Bluetooth</strong> in Link. Check the verified version and press <strong>OK</strong> on the car. <a href="#update-from-your-phone">Setup and recovery</a></td>
  </tr>
</table>

Use **Sync from Car** to check whether Link offers a compatible Bluetooth update for your installation. Link offers changes only when the installed files match, with a full download available. For older versions or the no-antialiasing build, use the desktop SD updater.

*Weather and phone updates require Bluetooth. The update demo uses a simulated, accelerated transfer and an example version.*

<details>
<summary>More features in v5.0</summary>

- **Personalised ETA+**: learns road-class and duration patterns across journeys (with GPS dropout recovery and live current-journey adaptation) and applies weather-conditioned pace adjustments when supported.
- **Adaptive & Habitual Weather**: displays current weather, forecast temperature fallback (`~°C`) when no vehicle sensor is present, an expandable **Weather Panel** on the clock side focused on your vehicle's location across three saved sizes — **Compact (`50 px`)** with precipitation, wind and visibility, **Medium (`88 px`)** adding `+1h / +2h / +3h`, and **Full (`126 px`)** adding `+4h / +5h / +6h` — all fitting cleanly above lane guidance, subtle clock-pill weather rim tints, proactive on-road weather alerts, and Trips destination arrival weather (shown in the top destination pill when it differs meaningfully from current weather, and per stop in the Trip drawer) — managed in **ClioPlay Link → Settings → Car → Weather**. On units without Bluetooth hardware (`hw_bluetooth=0`), Bluetooth and weather features are hidden so the head unit stays clean and self-contained.
- **Unified Remote & Console Controls**: identical driving-map controls across the Bluetooth remote and physical Renault console — the status-side key toggles **BT CTRL**, the clock-side key toggles the expandable **Weather / GPS** panel (**Up** switches Weather ↔ GPS, **Down** cycles Full / Medium / Compact and saves each widget's size independently), a slim persistent **ETA+** pill remains visible while navigating, and **OK** reviews timed navigation invitations.
- **Reliable three-option route preview**: **MAP** and **Trips** consistently offer three distinct legal route alternatives across both single-region and cross-region journeys, with a clean Trip drawer showing distance, **ETA+**, and itinerary stops.
- **Unified Link sync**: full Carminat preferences (including Day/Night brightness & contrast, all four camera alert modes, Clock offset, Fast wake, Sleep timeout, and all seven **Intelligent Navigation** settings) sync bidirectionally between Carminat and ClioPlay Link, Driving Insights presents clean per-road cards with confidence and weather impact on tap, **Places → Recent** merges recent routes and completed drives into one seamless list, and the Navigate **Sync to Car** button remains available after sending for easy resends.

</details>

### Intelligent Navigation 2.0

Choose how much help you want in **Settings → Intelligent Navigation**.

| Navigation mode | Behaviour |
| --- | --- |
| **Manual** | You remain in full control. ClioPlay learns from your journeys without proactively offering suggestions. |
| **Assisted (Passive)** | ClioPlay suggests familiar destinations, parking, stops and alternative routes. Accept suggestions manually or select an alternative route simply by driving towards it. |
| **Intelligent (Automatic)** | ClioPlay can automatically start destination guidance, avoid predicted traffic and select familiar routes when sufficient confidence and safety checks are met. |

Intelligent mode is enabled by default after a one-time stationary notice on fresh installations and upgrades. Automatic actions can be cancelled or undone, and individual automation features can be disabled while retaining their assisted behaviour. Parking and familiar stops always require your approval.

### Intelligent Navigation in action

| Passive suggestion and Automatic guidance to familiar destinations | Avoid predicted traffic by choosing an alternative road |
| --- | --- |
| ![ClioPlay learns your regular destinations, automatically starts guidance and allows cancellation using BACK](src/docs/demo/v450-automatic-destination.gif) | ![ClioPlay predicts traffic from previous journeys and offers an alternative route with estimated time savings](src/docs/demo/v450-traffic-passive.gif) |

| Follow your usual route without pressing a button | Review suggested destinations, parking and familiar stops |
| --- | --- |
| ![ClioPlay recognises your preferred routes and lets you choose between them simply by driving](src/docs/demo/v450-usual-passive.gif) | ![Review timed navigation invitations, familiar parking and stops, or manually find nearby fuel](src/docs/demo/v450-timed-stops-and-fuel.gif) |

The clips use simulated GPS and controlled history on real UK maps; the countdown in the timed-invitations clip is accelerated for demonstration. [How intelligent navigation works](src/docs/intelligent-navigation.md)

## Interface and driving previews

See motorway guidance, phone sync and route comparison on real UK maps. [More previews and capture notes](src/docs/demo/README.md)

| Slowdown and ice warnings | Motorway signs and lane guidance |
| --- | --- |
| ![Warnings for repeat braking spots and icy conditions in Liverpool](src/docs/demo/v224-ml-slowdowns.gif) | ![A1 junction 71 on the route from Fenham to Metrocentre in Night mode](src/docs/demo/v400-navigation-lanes.gif) |

| Send a trip from your phone and sync to phone | Compare routes and manage stops |
| --- | --- |
| ![ClioPlay Link sends a multi-stop trip and syncs with the car](src/docs/demo/v300-clioplay-link.gif) | ![Comparing routes, opening the itinerary and avoiding motorways in Manchester](src/docs/demo/v400-route-preview.gif) |

| Bluetooth music and steering-wheel controls | Pick a destination on the offline map |
| --- | --- |
| ![Bluetooth track information and playback controls](src/docs/demo/bluetooth.gif) | ![Panning the map, selecting a street and starting a route in Manchester](src/docs/demo/map-point-route.gif) |

| Speed limits and camera alerts | Save a trip summary to your phone |
| --- | --- |
| ![Speed limit, camera and average-speed warnings in London](src/docs/demo/v227-camera-alerts.gif) | ![The shutdown countdown pauses while the phone scans the trip summary](src/docs/demo/v400-trip-summary.gif) |

## What you can do with ClioPlay

### Plan a trip on the car or your phone

Search your installed OpenStreetMap maps for fuel, parking or hospitals. You can also pick a point in Explore, enter coordinates or send a destination from ClioPlay Link. Link can send a whole itinerary, including the waypoints from a GPX or KML scenic drive.

Open **MAP** during guidance to see the remaining route. Choose a leg in **Trip** to review its ETA and any alternatives. Set motorway, toll or ferry preferences in **Options**. Press **OK** on a route choice to apply your alternatives across the itinerary. **BACK** or **MAP** returns to driving, and a new trip follows the preselected route if you leave without choosing another. Routing and rerouting run on the head unit, so you can keep driving when you lose mobile signal. [Trip and route controls](src/README.md#map-trips-and-bluetooth)

### On the road

The map shows the next turn and, when it comes up quickly, the manoeuvre after it. Optional map data (`guidance.cpg`) adds motorway signs and lane arrows. Auto can follow local dawn and dusk or times you choose. With **Headlight night** enabled, Auto switches to Night when the lights come on and returns to the schedule when they go off. [Navigation and display settings](src/README.md#settings) · [Optional map data](src/docs/updating.md#4-compatibility)

Historical traffic, familiar places and ETA adjustments work offline from your own journeys. The history stays on the SD card unless you explicitly sync a summary to your phone. [Intelligent Navigation and privacy](src/docs/intelligent-navigation.md)

### Make it yours

Choose from **ten built-in appearances**, including Graphite, Apex, Viridian, Petrol, Voltage and Rally, or customise your own Day and Night colours. **Settings → Personalisation** brings glass, text, highlights and HUD pill order together. **HUD Colours** shows the palette you are editing on the clock and the underline beneath **Trip**. Save up to eight palettes on the Carminat or eight named themes in ClioPlay Link. Preview driving and route controls on the phone, then sync the active appearance to the car. [Personalisation guide](src/docs/personalisation.md)

**Settings → Display** saves Day and Night brightness and contrast separately.
Adjust either mode directly; software shadow correction helps distinguish dark
colours on the original LCD. Selection uses the chosen fill and text colours
without a vertical side marker. [Display calibration](src/docs/personalisation.md#calibrate-the-display)

### Music, trip summaries and Fast wake

Play music from a paired phone and use **BT CTRL** to pause or skip tracks. The car's controls still handle volume. At the end of a drive, **Trip Summary** can show distance, time and speed. Scan its QR code with Link to keep a trip receipt on your phone. Turn on **Fast wake** in **Settings → System** to suspend the head unit at ignition-off for faster restarts. At the **Sleep timeout** (up to 7 days), the unit powers down fully if the ignition is still off. [Audio and phone controls](src/README.md#remote-and-console-controls) · [System settings](src/README.md#settings)

## Update from your phone

If your card predates the Bluetooth updater, [update it from a computer](src/docs/updating.md) first. For subsequent compatible releases, leave the SD card in the Carminat.

1. Park with the ignition on, wait for a GPS fix and connect Bluetooth audio to the car.
2. In Link, use **Car → Sync from Car**. When an update is available, choose **Update over Bluetooth → Start transfer**.
3. The Carminat opens the update screen automatically. Keep Link open. After verification, check the version and press **OK** on the car.
4. Wait for **Saved. Restart the car** before switching off. After a cold start, repeat **Sync from Car** to check the installed version.

[Full update instructions and recovery](src/docs/updating.md#bluetooth-runtime-updates-from-link)

## Compatibility

ClioPlay is built for the **non-live Carminat TomTom**. The main setup uses a non-Bluetooth radio with a CD player and either the Clio III remote or a physical console such as those in the Scénic III and Mégane III. The remote and console can be used together. Outside temperature is shown when the car supplies a compatible reading. [Console and temperature setup](src/README.md#physical-console-and-temperature-sources)

Bluetooth hardware has been verified in non-live units controlled by a physical console without a Bluetooth remote. The tested Scénic III reported `hw_remote=0` and `hw_bluetooth=1`. Most console-controlled non-live units are expected to support ClioPlay's full Bluetooth features, including music, playback controls, weather and phone sync. ClioPlay enables these features when the head unit reports `hw_bluetooth=1`, and hides Bluetooth and weather UI cleanly when `hw_bluetooth=0`. [Scénic III hardware evidence](src/docs/scenic-iii-hardware.md#hardware-evidence-and-validation)

**CD** shows as **BT**, **AUX** stays wired, and FM, MW and LW keep their radio labels. If the radio does not report its source, ClioPlay uses Bluetooth as the default on equipped units. [Radio and Bluetooth behaviour](src/README.md#radio-and-bluetooth-source-selection)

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

## Use your remote or console

On the driving map, each soft key controls the top HUD pill on its side.
Choose **Settings → Personalisation → Top pill order** on the Carminat.
In Link, use **Settings → Car → Personalisation → Swap top pills** and
then **Sync to Car**.

| Top pill order | Left soft key | Right soft key |
| --- | --- | --- |
| Status left (default) | BT CTRL | Weather / GPS |
| Clock left (swapped) | Weather / GPS | BT CTRL |

This applies to the remote and the physical console. Swapping the bottom
pills has no effect on the keys. In Explore, left still zooms out and
right zooms in. Keyboard and menu controls stay the same.

ClioPlay uses identical driving-map controls on both the Bluetooth remote and physical Renault consoles:

- **MAP** opens the map hub (or route preview while navigating) and returns to driving. Open **MAP → Explore** to browse the map and pick a destination with **OK**.
- **MENU** opens Settings. **Settings → Bluetooth → Pair new phone** is available on Bluetooth-equipped units.
- The **status-side soft key** (left by default) toggles **BT CTRL** (use **Left / Right** or the console knob to skip tracks and **OK** to play or pause).
- The **clock-side soft key** (right by default) toggles the expandable **Weather / GPS** panel (**GPS** only when `hw_bluetooth=0`); while open, **Up** switches between **Weather** and **GPS** and **Down** cycles the active panel's size (**Full → Medium → Compact**), saving each widget's size independently.
- **OK** reviews a timed navigation invitation; **BACK** cancels or undoes active actions. [Remote and console controls](src/README.md#remote-and-console-controls)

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
