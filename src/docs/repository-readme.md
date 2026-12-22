<!-- Generated from src/docs/repository-readme.md by src/tools/refresh_latest.py. -->

<h1 align="center">ClioPlay</h1>
<p align="center">Offline navigation and Bluetooth music on the original Carminat TomTom. Plan a drive on your phone or use the Renault controls to find a destination, compare routes and manage stops.</p>
<p align="center"><a href="https://github.com/pxwel-dev/ClioPlay/releases">Download</a> · <a href="#install">Install</a> · <a href="src/docs/updating.md">Update</a> · <a href="CHANGELOG.md">Changelog</a> · <a href="https://pxwel-dev.github.io/ClioPlay-Link/">ClioPlay Link</a></p>

[Check compatibility](#compatibility) · [Plan a trip](#navigation) · [Connect a phone](#phone-and-messages) · [Choose a theme](#personalisation) · [Controls](#use-your-remote-or-console)

## Navigation

Plan a drive on the Carminat or send a destination from [ClioPlay Link](https://pxwel-dev.github.io/ClioPlay-Link/). Navigation runs from the SD card. A phone is optional.

Find fuel, parking or hospitals on your offline maps. Pick a point in **MAP → Explore**, enter coordinates or use Link to send a complete itinerary, including waypoints from a GPX or KML drive.

Open **MAP** during guidance to see the remaining route. Choose a leg in **Trip** to review its ETA and any alternatives. Set motorway, toll or ferry preferences in **Options**. Press **OK** on a route choice to apply your alternatives across the itinerary. **BACK** or **MAP** returns to driving, and a new trip follows the preselected route if you leave without choosing another. Routing and rerouting run on the head unit, so you can keep driving when you lose mobile signal. [Trip and route controls](src/README.md#map-trips-and-bluetooth)

| Slowdown and ice warnings | Motorway signs and lane guidance |
| --- | --- |
| ![Warnings for repeat braking spots and icy conditions in Liverpool](src/docs/demo/v224-ml-slowdowns.gif) | ![A1 junction 71 on the route from Fenham to Metrocentre in Night mode](src/docs/demo/v400-navigation-lanes.gif) |

| Send a trip from your phone and sync to phone | Compare routes and manage stops |
| --- | --- |
| ![ClioPlay Link sends a multi-stop trip and syncs with the car](src/docs/demo/v300-clioplay-link.gif) | ![Comparing routes, opening the itinerary and avoiding motorways in Manchester](src/docs/demo/v400-route-preview.gif) |

### Signs, lanes and rerouting

**Settings → Navigation → Road guidance** controls the advance warning distance, sign duration and lane arrows. With a route, highlighted lanes follow the next manoeuvre. In free driving, numbered exits can appear with neutral arrows. Coverage depends on the matching map and guidance files. Camera alerts take priority. [Road guidance settings](src/README.md#road-guidance)

Trips and Navigation share a progress bar. Return to the map during calculation and the search resumes after the transition. If GPS drops out or no connected route is found, the trip stays active and ClioPlay retries when it has a fix.

## Phone and messages

<table>
  <tr>
    <th width="50%">Hands-free calling</th>
    <th width="50%">HUD and map colours</th>
  </tr>
  <tr>
    <td><img src="src/docs/demo/hands-free.gif" width="100%" alt="Enable hands-free audio, dial from Recent calls, answer a call and see a message preview"></td>
    <td><img src="src/docs/demo/personalisation.gif" width="100%" alt="View Standard frosted glass, change the HUD accent, edit the Future route colour, save the theme and compare routes"></td>
  </tr>
  <tr>
    <td valign="top">Turn on <strong>Settings → Phone → Calls</strong> to dial favourites, answer or decline calls and stay on the map. <strong>Phone only</strong> uses the phone’s audio and microphone. For <strong>RCA / AUX mic</strong>, use a self-powered microphone or powered preamp. <strong>AUX supplies no microphone power.</strong> <a href="src/docs/personalisation.md#phone-settings">Phone setup</a></td>
    <td valign="top"><strong>Map colours</strong> follows your HUD theme by default. Choose <strong>Original</strong> for the previous map or edit ten colours for Day and Night in the car or Link. <a href="src/docs/personalisation.md#map-colours">Customise your theme</a></td>
  </tr>
</table>

*The Phone demo uses simulated calls, contacts, microphone levels and messages. Calls and contact sharing are separate options, both off by default. Some phones need you to select the handset or speaker manually.*

### Set up calls

1. While parked, pair the phone under **Settings → Bluetooth**. Open **Settings → Phone** and turn on **Calls**.
2. Choose **Phone only** to keep both audio directions on the phone. On compatible units, **RCA / AUX mic** plays the call through the car speakers and uses a powered microphone connected to the analogue input.
3. Enable **Auto-sync contacts** separately for contacts and Recent calls. Open the clock-side widget, use **Up / Down** to choose a contact and press **OK** to call. During a call, **OK** opens the audio and hang-up actions.

**Tested microphone setup.** The BOYA BY-M1 worked in the car with its LR44 battery, the switch set to **Camera / ON** and a 3.5 mm female to dual RCA male adapter. AUX supplies no microphone power. A powered preamp is another option. A 3.5 mm AUX socket must feed Carminat’s recording circuit. [Audio setup and troubleshooting](src/docs/personalisation.md#hands-free-calling-with-an-external-microphone)

### Message alerts

Enable **Settings → Phone → Message alerts** and allow notification sharing on the phone. A speech bubble and accent-coloured sender distinguish messages from driving notices. The preview can share the status pill with music or directions. Passengers can see the text. Availability depends on the phone and messaging app. [Messages and privacy](src/docs/personalisation.md#message-alerts-and-contacts)

## Personalisation

Choose from **ten built-in appearances**, including Graphite, Apex, Viridian, Petrol, Voltage and Rally, or customise your own Day and Night colours. **Settings → Personalisation** brings glass, text, highlights and HUD pill order together. **HUD Colours** shows the palette you are editing on the clock and the underline beneath **Trip**. Save up to eight palettes on the Carminat or eight named themes in ClioPlay Link. Preview driving and route controls on the phone, then sync the active appearance to the car. [Personalisation guide](src/docs/personalisation.md)

**Settings → Display** saves Day and Night brightness and contrast separately.
Adjust either mode directly; software shadow correction helps distinguish dark
colours on the original LCD. [Display calibration](src/docs/personalisation.md#calibrate-the-display)

The startup screen follows the saved Day or Night palette, including custom colours. **Settings → Personalisation → Frosted glass** adjusts the blurred map behind menus and HUD panels. Standard matches Factory, Subtle shows less of the map, Strong shows more and Off makes the panels opaque.

[Startup preview](src/docs/demo/boot-night.gif) · [Themes and saved palettes](src/docs/personalisation.md) · [Phone and message preview](src/docs/demo/status-notifications.gif)

## Weather, GPS and Link

<table>
  <tr>
    <th width="50%">Weather and GPS on the driving map</th>
    <th width="50%">Update the Carminat from ClioPlay Link</th>
  </tr>
  <tr>
    <td><img src="src/docs/demo/v225-gps-panel.gif" width="100%" alt="The Weather panel shows hourly forecasts, changes size and switches to GPS above lane guidance"></td>
    <td><img src="src/docs/demo/v500-bluetooth-update.gif" width="100%" alt="Link sends a Bluetooth update for confirmation on Carminat"></td>
  </tr>
  <tr>
    <td valign="top">Press the soft key on the <strong>clock side</strong> to open the panel. <strong>Up</strong> cycles Weather, GPS and Phone when enabled. <strong>Down</strong> resizes Weather and GPS. <a href="src/README.md#gps-and-weather-panel">Panel controls</a></td>
    <td valign="top">While parked, tap <strong>Car → Update over Bluetooth</strong> in Link. Check the verified version and press <strong>OK</strong> on the car. <a href="#update-from-your-phone">Setup and recovery</a></td>
  </tr>
</table>

Use **Sync from Car** to check whether Link offers a compatible Bluetooth update for your installation. Link offers changes only when the installed files match, with a full download available. For older versions or the no-antialiasing build, use the desktop SD updater.

*Weather and phone updates require Bluetooth. The update demo uses a simulated, accelerated transfer and an example version.*

Send a destination or use **Sync to Car** to refresh the hourly forecast. The clock-side panel switches between weather and GPS. Weather uses the last synced forecast, so the phone does not need to stay online during the drive.

## Driving history and predictions

### Intelligent Navigation 2.0

Choose how much help you want in **Settings → Intelligent Navigation**.

| Navigation mode | Behaviour |
| --- | --- |
| **Manual** | You remain in full control. ClioPlay learns from your journeys without proactively offering suggestions. |
| **Assisted (Passive)** | ClioPlay suggests familiar destinations, parking, stops and alternative routes. Accept suggestions manually or select an alternative route simply by driving towards it. |
| **Intelligent (Automatic)** | ClioPlay can automatically start destination guidance, avoid predicted traffic and select familiar routes when sufficient confidence and safety checks are met. |

Intelligent mode is enabled by default after a one-time stationary notice on fresh installations and upgrades. Automatic actions can be cancelled or undone, and individual automation features can be disabled while retaining their assisted behaviour. Parking and familiar stops always require your approval.

<details>
<summary>Watch destination, traffic and familiar-route examples</summary>

| Passive suggestion and Automatic guidance to familiar destinations | Avoid predicted traffic by choosing an alternative road |
| --- | --- |
| ![ClioPlay learns your regular destinations, automatically starts guidance and allows cancellation using BACK](src/docs/demo/v450-automatic-destination.gif) | ![ClioPlay predicts traffic from previous journeys and offers an alternative route with estimated time savings](src/docs/demo/v450-traffic-passive.gif) |

| Follow your usual route without pressing a button | Review suggested destinations, parking and familiar stops |
| --- | --- |
| ![ClioPlay recognises your preferred routes and lets you choose between them simply by driving](src/docs/demo/v450-usual-passive.gif) | ![Review timed navigation invitations, familiar parking and stops, or manually find nearby fuel](src/docs/demo/v450-timed-stops-and-fuel.gif) |

The clips use simulated GPS and controlled history on real UK maps; the countdown in the timed-invitations clip is accelerated for demonstration. [How intelligent navigation works](src/docs/intelligent-navigation.md)

</details>

### Driving history on upgrade

When updating a legacy card, Carminat archives existing driving logs and models once in `clio843/archive/v502/`. Empty cards skip the archive. Later updates leave new and restored journeys in place.

Use [migrate_legacy_driving_history.py](migrate_legacy_driving_history.py) in the extracted ZIP to [restore journeys and optionally rebuild road pace](src/docs/updating.md#driving-history-after-upgrading). Link counts a drive once per road group.

## Music and driving previews

Play music from a paired phone and use **BT CTRL** to pause or skip tracks. The car's controls still handle volume. At the end of a drive, **Trip Summary** can show distance, time and speed. Scan its QR code with Link to keep a trip receipt on your phone. Turn on **Fast wake** in **Settings → System** to suspend the head unit at ignition-off for faster restarts. At the **Sleep timeout** (up to 7 days), the unit powers down fully if the ignition is still off. [Audio and phone controls](src/README.md#remote-and-console-controls) · [System settings](src/README.md#settings)

| Bluetooth music and steering-wheel controls | Pick a destination on the offline map |
| --- | --- |
| ![Bluetooth track information and playback controls](src/docs/demo/bluetooth.gif) | ![Panning the map, selecting a street and starting a route in Manchester](src/docs/demo/map-point-route.gif) |

| Speed limits and camera alerts | Save a trip summary to your phone |
| --- | --- |
| ![Speed limit, camera and average-speed warnings in London](src/docs/demo/v227-camera-alerts.gif) | ![The shutdown countdown pauses while the phone scans the trip summary](src/docs/demo/v400-trip-summary.gif) |

See motorway guidance, phone sync and route comparison on real UK maps. [More previews and capture notes](src/docs/demo/README.md)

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
| Status left (default) | BT CTRL | Weather / GPS / Phone |
| Clock left (swapped) | Weather / GPS / Phone | BT CTRL |

This applies to the remote and the physical console. Swapping the bottom
pills has no effect on the keys. In Explore, left still zooms out and
right zooms in. Keyboard and menu controls stay the same.

ClioPlay uses identical driving-map controls on both the Bluetooth remote and physical Renault consoles:

- **MAP** opens the map hub (or route preview while navigating) and returns to driving. Open **MAP → Explore** to browse the map and pick a destination with **OK**.
- **MENU** opens Settings. **Settings → Bluetooth → Pair new phone** is available on Bluetooth-equipped units.
- The **status-side soft key** (left by default) toggles **BT CTRL** (use **Left / Right** or the console knob to skip tracks and **OK** to play or pause).
- The **clock-side soft key** opens Weather, GPS and enabled Phone widgets. **Up** cycles widgets from the first row. **Down** scrolls a phone list or changes the Weather or GPS panel size. Units without Bluetooth show GPS only.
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
