<!-- Generated from src/docs/repository-readme.md by src/tools/refresh_latest.py. -->

<h1 align="center">ClioPlay</h1>
<p align="center">Offline navigation and Bluetooth music on the original Carminat TomTom. Plan a drive on your phone or use the Renault controls to find a destination, compare routes and manage stops.</p>
<p align="center"><a href="https://github.com/pxwel-dev/ClioPlay/releases">Download</a> · <a href="src/docs/demo/README.md">Gallery</a> · <a href="#install">Install</a> · <a href="src/docs/updating.md">Update</a> · <a href="CHANGELOG.md">Changelog</a> · <a href="https://pxwel-dev.github.io/ClioPlay-Link/">ClioPlay Link</a></p>

## ClioPlay 6.6.0 · Split, Dashboard Only and Full Map

<p align="center">
  <img src="src/docs/demo/Motion.gif" width="480" alt="Following a route through Manchester across Split, Full Map, Dashboard Only and Trips">
</p>

From Split, press **BACK** once to expand the map or twice quickly for Dashboard Only. Press **MAP** to review your trip and **MENU** to change settings. ClioPlay calculates routes on the Carminat using OpenStreetMap data on your SD card. Leave the phone at home or connect it for music, calls and weather.

[What’s new in v6.6.0](CHANGELOG.md#version-660---rs-sport-numerals-live-sprint-times-and-theme-adapted-gauges) · [Driving controls](#use-your-remote-or-console) · [Supported hardware](#compatibility) · [All recordings](src/docs/demo/README.md)

Split and Full Map share a compact speedometer. Dashboard Only expands it with clean 5/10-unit graduations, dimmed unreached ticks, red overspeed labels and a cased two-second predictive speed-trend arrow tailored to each cabin theme. Across all views, a red triangle marks confirmed limits, a theme-adapted target marker and rail band preview a lower limit ahead (amber on cool/neutral themes, sky-cyan/cerulean on warm orange and yellow cabins), and a faceted high-contrast diamond pin tracks your live section average inside average speed camera zones. [Read the instruments](src/README.md#driving-and-map-browsing).

<table>
  <tr>
    <th width="50%">Dashboard Only instruments</th>
    <th width="50%">Adaptive speedometer and limit previews</th>
  </tr>
  <tr>
    <td><img src="src/docs/demo/dashboard-only.gif" width="100%" alt="Switching to Dashboard Only, opening docked Settings, browsing widgets and answering a call while the driving instruments stay in place"></td>
    <td><img src="src/docs/demo/speedometer.gif" width="100%" alt="40 to 30 mph speed limit transition on the B5158 with amber lower-limit preview, confirmed limit marker and adaptive scale across Split, Full Map and Dashboard Only"></td>
  </tr>
  <tr>
    <td valign="top">Double-press <strong>BACK</strong> to replace the map with full-height driving instruments, 5/10-unit adaptive speed scale with two-second predictive trend arrow and turn footer. Docked <strong>Settings</strong> and incoming calls open in the widget column while the instruments stay in place.</td>
    <td valign="top">Speed and limit share a centreline across all three driving views, with dimmed unreached ticks, red overspeed labels, a theme-adapted target marker and rail band for lower limits ahead, and a cased two-second speed-trend arrow tailored for visibility in every cabin.</td>
  </tr>
</table>

<table>
  <tr>
    <th width="50%">Average speed camera sections</th>
    <th width="50%">Road, destination and status header</th>
  </tr>
  <tr>
    <td><img src="src/docs/demo/average-speed.gif" width="100%" alt="Paired average speed camera section tracking live section progress, distance remaining and independent section average across Split and Dashboard Only"></td>
    <td><img src="src/docs/demo/road-status.gif" width="100%" alt="Dashboard Only header showing current road and destination sharing space with volume, a connection notice and track changes"></td>
  </tr>
  <tr>
    <td valign="top">Inside a paired camera section, the camera row tracks section progress, distance remaining and your independent section average across Split and Dashboard Only, while a live diamond pin marks your running average directly on the speed scale.</td>
    <td valign="top">During navigation, <strong>Dashboard Only</strong> shows the current road above your destination. Brief status updates, volume changes and track notices share the destination row cleanly before the destination returns.</td>
  </tr>
</table>

## Navigation

Choose a favourite in [Quick Go](src/docs/demo/quick-go.gif) or [pick a point on the map](src/docs/demo/prompt.gif). In **Explore**, zoom in fully to place the crosshair one small step at a time. Zoom out one level to pan faster. In **Trips**, the arrival time and destination forecast follow the route you highlight, including its personalised duration when available. With several stops, use **Up / Down** to move the camera between legs.

<table>
  <tr>
    <th width="50%">Compare routes</th>
    <th width="50%">Review each stop</th>
  </tr>
  <tr>
    <td><img src="src/docs/demo/alternatives.gif" width="100%" alt="Three routes to Old Trafford and the trip drawer"></td>
    <td><img src="src/docs/demo/trip-legs.gif" width="100%" alt="The map pans from a pickup to the final leg in Scenic Aqua"></td>
  </tr>
  <tr>
    <td valign="top">Compare up to three live routes from your current position with drive time and distance, then open the <strong>Trip</strong> drawer to reorder stops, save favourites or promote a stop to your final destination.</td>
    <td valign="top">On multi-stop journeys, use <strong>Up / Down</strong> in <strong>Trips</strong> to glide the camera smoothly from leg to leg and inspect each stop’s route and ETA before setting off.</td>
  </tr>
</table>

During guidance, **Quick Go** becomes **Journey**. The map moves closer as you approach a junction. **Nearby** shows the extra driving minutes for a detour when the offline router can price both legs. **Route Intel** explains how your own driving history affects ETA+. It estimates traffic from past drives without a live traffic feed. A camera warning temporarily replaces the motorway sign while the lane arrows stay visible.

<table>
  <tr>
    <th width="50%">Route Intel and ETA+</th>
    <th width="50%">Lane guidance and camera alerts</th>
  </tr>
  <tr>
    <td><img src="src/docs/demo/route-intel.gif" width="100%" alt="Journey, estimated delay, time spread and the breakdown of arrival time"></td>
    <td><img src="src/docs/demo/motorway.gif" width="100%" alt="A speed camera warning replaces the sign while lane arrows stay on screen"></td>
  </tr>
  <tr>
    <td valign="top">Scroll through upcoming turns in <strong>Journey</strong> or inspect <strong>Route Intel</strong> for traffic risk, confidence and how your own driving history shapes <strong>ETA+</strong> — all computed locally on the SD card.</td>
    <td valign="top">Highway gantry signs and lane arrows appear ahead of junctions. Approaching a speed camera temporarily swaps the sign for a live distance alert while keeping lane arrows visible.</td>
  </tr>
</table>

[How Intelligent Navigation works](src/docs/intelligent-navigation.md) · [Map coverage and lane data](src/docs/updating.md) · [Turn guidance](src/docs/demo/Guidance.gif) · [Road name pill in Full Map](src/docs/demo/street.gif)

## Intelligent Navigation 2.0

ClioPlay learns from journeys on your SD card. On a familiar drive, it can recognise where you’re heading, suggest your usual route and flag delays you’ve encountered before. **ETA+** shows when your own driving history is helping estimate the arrival time.

All timed suggestion reviews live inside the **Dashboard** widget card — keeping **Now Playing** visible below when music is playing — while **Full Map** shows a quiet top-corner notification (**BACK to review**) so **OK** stays free for Bluetooth playback.

<table>
  <tr>
    <th width="50%">Guidance to familiar destinations</th>
    <th width="50%">Avoid predicted traffic by choosing an alternative road</th>
  </tr>
  <tr>
    <td><img src="src/docs/demo/intel-destination.gif" width="100%" alt="Reviewing a suggested destination from Full Map into the Dashboard suggestion card with Start, Preview and Dismiss, plus automatic guidance with BACK to cancel"></td>
    <td><img src="src/docs/demo/intel-traffic.gif" width="100%" alt="ClioPlay predicts traffic from previous journeys in Dashboard mode and offers an alternative road with estimated time savings"></td>
  </tr>
  <tr>
    <td valign="top">ClioPlay learns where you regularly go. <strong>Assisted</strong> mode opens a Dashboard suggestion card with <strong>Start</strong>, <strong>Preview</strong> and <strong>Dismiss</strong> (or press <strong>BACK</strong> in Full Map to review). <strong>Intelligent</strong> mode can start guidance automatically, with <strong>BACK</strong> to cancel.</td>
    <td valign="top">When past journeys suggest a delay ahead, ClioPlay highlights an alternative road and the estimated time saved in the top glass pill and <strong>Route Intel</strong>. Take the alternative fork to switch hands-free.</td>
  </tr>
</table>

<table>
  <tr>
    <th width="50%">Follow your usual route without pressing a button</th>
    <th width="50%">Review familiar stops and usual parking</th>
  </tr>
  <tr>
    <td><img src="src/docs/demo/intel-usual-route.gif" width="100%" alt="ClioPlay recognises preferred routes in Dashboard mode and updates guidance automatically when you follow the familiar road"></td>
    <td><img src="src/docs/demo/intel-stops-parking.gif" width="100%" alt="Review familiar stop and usual parking cards in the Dashboard widget slot while Now Playing stays visible below, then preview on the map"></td>
  </tr>
  <tr>
    <td valign="top">When two familiar routes split, take the road you prefer. ClioPlay recognises the choice and updates guidance as you drive.</td>
    <td valign="top">Familiar stops and parking appear in the main Dashboard widget slot with <strong>Start</strong>, <strong>Preview</strong> and <strong>Dismiss</strong> while keeping music playback controls below. Choose <strong>Preview</strong> to inspect the detour on the map before confirming.</td>
  </tr>
</table>

### Smoothest route

ClioPlay learns where you repeatedly slow down, stop and pull away. On familiar journeys, **Smoothest** marks a route with fewer interruptions when the alternatives have enough history to compare. Turn it on in **MAP → More** or **Route options** to favour it for new trips. Your saved route choices still take priority.

### Smarter arrivals and Trip check

ClioPlay trims stationary parked time out of completed journeys automatically—silently after 3 minutes at a final destination, saved Favourite, familiar spot, car park or service road. If you stop for 5 minutes on an unfamiliar road (or 8 minutes on a motorway/trunk road), **Trip check** opens half-dash with a 60-second **Still on this trip?** card so you can confirm **Finished driving** (auto-finishing default), **Temporary stop** (keeps one journey without polluting traffic learning) or **Stuck in traffic** (keeps congestion learning active). During an active phone call, the call moves temporarily into the centred top **In call** status pill and returns automatically as soon as you choose.

<p align="center">
  <img src="src/docs/demo/trip-check.gif" width="480" alt="Still on this trip? opens half-dash from Full Map while moving an active call into the centred In call pill, lets you pick Stuck in traffic with instant selection highlights, and restores the call card">
</p>

### Choose how much help you want

Open **Settings → Intelligent Navigation** to choose a mode.

| Mode | What happens on the road |
| --- | --- |
| **Manual** | ClioPlay keeps learning from your journeys and leaves route decisions to you. |
| **Assisted (Passive)** | Review suggestions in the Dashboard card or follow a familiar road to select it. |
| **Intelligent (Automatic)** | When confidence is high enough, ClioPlay can start guidance, choose a familiar route or avoid a predicted delay. |

Intelligent mode is the default after the first stationary notice. Press **BACK** to cancel or undo an automatic action. Parking and familiar stops always need your approval.

[How Intelligent Navigation works](src/docs/intelligent-navigation.md) · [Upgrading with existing driving history](#driving-history-on-upgrade)

## Dashboard

In **Settings → Dashboard**, choose the map side and width, glass strength, motion, journey readout and widgets. Every widget adapts across both **Balanced** and **Wide** map widths whether a journey or music player is active or not. Use the **soft keys** to browse widgets and their tabs. Scroll with **Up / Down**. In **Dashboard → Widgets**, use **Soft Left / Soft Right** to move a widget up or down.

<table>
  <tr>
    <th width="50%">Move and resize the map</th>
    <th width="50%">GPS and six-hour forecast</th>
  </tr>
  <tr>
    <td><img src="src/docs/demo/dashboard-layout.gif" width="100%" alt="Switch the map to the right and select Wide in Dashboard settings"></td>
    <td><img src="src/docs/demo/gps-weather.gif" width="100%" alt="Scroll from compass and reception to coordinates and the synced hourly forecast"></td>
  </tr>
  <tr>
    <td valign="top">Open <strong>Settings → Dashboard</strong> to place the map on the left or right and switch between balanced and <strong>Wide</strong> proportions for left- or right-hand-drive cabins.</td>
    <td valign="top">View live compass heading, accuracy and satellite lock, scroll to exact coordinates, or switch to the six-hour weather forecast synced from ClioPlay Link.</td>
  </tr>
</table>

- **Nearby** finds fuel, parking and hospitals. [Add a stop](src/docs/demo/nearby-stop.gif) on your way or make it the new destination.
- **Drive Intel** shows familiar roads and learned patterns. The [trip computer](src/docs/demo/Widgets.gif) keeps track of time, speed and distance.
- **Phone** puts [favourites and recent calls](src/docs/demo/tabs.gif) together with battery and reception indicators.

### Driving dynamics

**Driving dynamics** uses changes in GPS speed to estimate acceleration and braking in **g**. Page 1 pairs a colour-tinted live readout and centre gauge with a full-width thirty-second graph with auto-scaled corner g labels (`±0.5` / `±1.0` / `±1.25`), ten-second vertical time gridlines and a glowing live-sample dot, with green above the centre line as you speed up and red below it as you slow down. **Max accel.** and **Max braking** show the strongest readings recorded on this trip.

Press **Down** inside the widget for **Page 2**, showing in-memory session best sprint intervals (`0–30`, `0–60`, `30–50`, `50–70 mph` or `0–50`, `0–100`, `50–80`, `80–110 km/h`) and **Max cornering** (`~0.xx g`) independently of driving history.

With driving history enabled, scan **Sync from Car** to review your driving profile in **Link → Car → Driving Insights**: inspect peak forces, drive flow, stops and sharp braking in **Overview**, explore interactive force distributions by road type, speed and weather in **Forces**, track weekly and 30-day progress in **Trends**, and check estimated sprint intervals in **Times**. Scan **Trip Summary** to compare that drive with earlier journeys between the same places in **Places → Recent**.

In **Split** or **Dashboard Only**, use the soft keys to browse to the widget. It follows **Trip computer** by default. Move or hide it under **Settings → Dashboard → Widgets → Dynamics**.

<p align="center">
  <img src="src/docs/demo/driving-dynamics.gif" width="480" alt="Driving dynamics in Split and Dashboard Only, showing the thirty-second acceleration and braking graph, trip peaks and Page 2 live sprint times">
</p>

## Music and calls

**Left / Right** change tracks from either driving view. **OK** plays or pauses when there is no selection or prompt to act on. Switch **Now Playing** to [Status](src/docs/demo/media-status.gif) to reclaim the widget space. [Radio and volume](src/docs/demo/status-notifications.gif) share one corner.

<table>
  <tr>
    <th width="50%">Bluetooth playback</th>
    <th width="50%">Take a call during guidance</th>
  </tr>
  <tr>
    <td><img src="src/docs/demo/now-playing.gif" width="100%" alt="Track changes and a long title and artist scrolling below the forecast"></td>
    <td><img src="src/docs/demo/route-call.gif" width="100%" alt="An incoming call closes Trips, then Full Map keeps the call timer visible beside the route"></td>
  </tr>
  <tr>
    <td valign="top"><strong>Now Playing</strong> sits neatly below the main widget with smooth scrolling for long track and artist titles. Use <strong>Left / Right</strong> to skip tracks and <strong>OK</strong> to play or pause.</td>
    <td valign="top">An incoming call brings up the unified call card from <strong>Dashboard</strong>, <strong>Trips</strong> or <strong>Settings</strong>, then stays cleanly out of the way in <strong>Full Map</strong> beside your route while active.</td>
  </tr>
</table>

[Playback in Full Map](src/docs/demo/transport.gif) · [Dial a contact](src/docs/demo/calls.gif) · [Hands-free setup and microphone options](src/docs/personalisation.md#phone-settings)

## Personalisation

Choose independent Day and Night presets under **Settings → Display**. Motorway signs follow the cabin colours. **Map colours → Custom** lets you choose separate colours for alternate routes and expected heavy traffic. Watch the startup dial give way to a matching dashboard. Factory, Clio Orange, Megane Ivory, Scenic Aqua and Laguna Silver each have a distinct sweep. Custom palettes use a still startup image.

<table>
  <tr>
    <th width="50%">Five cabins from startup to map</th>
    <th width="50%">Day and Night</th>
  </tr>
  <tr>
    <td><img src="src/docs/demo/startup-cabins.gif" width="100%" alt="Scenic, Clio, Megane, Laguna and Factory instrument sweeps fade into matching dashboards"></td>
    <td><img src="src/docs/demo/personalisation.gif" width="100%" alt="Laguna Silver and Clio Orange dashboards in daylight and at night"></td>
  </tr>
  <tr>
    <td valign="top">Scenic Aqua, Clio Orange, Megane Ivory, Laguna Silver and Factory each play a matched instrument sweep that hands straight off into the live dashboard.</td>
    <td valign="top">Pick independent <strong>Day</strong> and <strong>Night</strong> cabin themes or custom palettes under <strong>Settings → Display</strong>, with frosted glass cards and map colours tuned for daylight and night driving.</td>
  </tr>
</table>

### R.S. Sport instrument numerals

Open **Settings → Display → Numerals** to switch between **Standard** and **R.S. Sport** numerals on any built-in or custom Day/Night theme. Speed, clock seconds, `ETA+` times, trip metrics, weather temperature, compass headings and Driving dynamics adopt slanted motorsport numerals adapted to your active cabin colours (including Laguna Silver’s crimson clock seconds and bolder full-dash speed scale ticks), while labels, `ETA+`, road names and speed-limit roundels stay crisp and upright.

<p align="center">
  <img src="src/docs/demo/sport-numerals.gif" width="480" alt="Toggling Settings Display Numerals to R.S. Sport live in Laguna Silver Night, then showcasing Megane Ivory Night and Clio Orange Day with theme-adapted speed overlays and Driving dynamics Page 2">
</p>

[Themes, saved colours and calibration](src/docs/personalisation.md) · [Settings reference](src/README.md#settings)

## ClioPlay Link

[Open Link on your phone](https://pxwel-dev.github.io/ClioPlay-Link/) to plan a multi-stop drive, import GPX or KML, set the final destination and send the trip to the car. Preview your theme in Dashboard, Full Map and Trips before syncing. At the end of a drive, scan the trip summary to save a receipt.

<table>
  <tr>
    <th width="50%">Pair a phone</th>
    <th width="50%">Save a trip receipt</th>
  </tr>
  <tr>
    <td><img src="src/docs/demo/Pairing.gif" width="100%" alt="Bluetooth pairing and the QR code that opens Link"></td>
    <td><img src="src/docs/demo/trip-summary.gif" width="100%" alt="Trip distance, driving time and speed beside the QR transfer and sync confirmation"></td>
  </tr>
  <tr>
    <td valign="top">Pair over Bluetooth from <strong>Settings → Phone</strong> and scan the on-screen QR code to open <strong>ClioPlay Link</strong> in your phone’s browser with no app install required.</td>
    <td valign="top">At the end of a powered session, ClioPlay summarises total distance, duration and speed across one or more completed trips beside a QR code so you can scan and sync everything directly into Link.</td>
  </tr>
</table>

[Tour the phone app](https://github.com/pxwel-dev/ClioPlay-Link/blob/main/demo/clioplay-link-tour.gif) · [Sync from Car](src/docs/demo/Sync.gif) · [Bluetooth update walkthrough](src/docs/demo/bluetooth-update.gif)

*The recordings use the native 480 × 272 display renderer with a simulated drive, phone, weather and radio. Bluetooth features depend on [compatible hardware](#compatibility).*

## Fast wake

**Settings → System → Fast wake** keeps the unit suspended for the selected sleep timeout. It is off by default. The timeout controls standby power use. Stale Bluetooth playback state is cleared cleanly before sleep so phantom media cards never flash on wake, the last parked GPS lock holds smoothly until a fresh fix locks, and an unfinished trip resumes even after a longer stop or a cold start. [Power behaviour](src/README.md#behaviour)

## Update from your phone

On standard **v5.0.2 or later**, check Link for a compatible update. Park with the ignition on, wait for GPS and connect Bluetooth audio. Choose **Car → Sync from Car** in Link, then **Update over Bluetooth**. Confirm the verified version on Carminat. After **Saved. Restart the car**, cold start and sync again to check the running version.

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

**Split** keeps the vehicle centred across the map card. Speed, guidance and notices float over the road. The map stays the same size as warnings appear. The vehicle sits lower on open roads and leaves room for directions during navigation. Lane arrows can raise it further.

**Dashboard Only** replaces the map with larger instruments. The speed scale marks a confirmed limit. The space below the speed readout can show a second turn, motorway sign or camera warning. Without guidance the bottom row shows trip figures, or a compass when the trip computer already shows those figures. The widget column stays on the same side.

During navigation, Dashboard Only shows the current road above a chequered flag and the destination. A brief status update takes the destination row, then the destination returns. A volume change appears in the centre, on its own or alongside the active notice. When lane guidance needs room, a notice can briefly replace the single road line. Opening Settings or taking a call leaves the driving column in place.

**Full Map** expands the map to the screen edges. Closing Trips returns to the view you started from.

| Driving view | BACK | Double BACK within 350 ms |
| --- | --- | --- |
| Split | Full Map | Dashboard Only |
| Dashboard Only | Split | Full Map |
| Full Map | Split | Dashboard Only |

| Control | Split and Dashboard Only | Full Map |
| --- | --- | --- |
| Left or right soft key | Previous or next tab or widget | Restore the current widget |
| Up or down | Scroll the current widget or suggestion buttons | Restore the current widget |
| Left or right | Previous or next Bluetooth track | Previous or next Bluetooth track |
| Turn the knob | Scroll Quick Go, Nearby, Phone, suggestion or call actions, otherwise change tracks | Change tracks |
| OK | Confirm a suggestion, call a contact, select a destination or play and pause | Play and pause |
| MAP | Open Trips | Open Trips |
| MENU | Open Settings | Open Settings |

In Nearby, **OK** plays or pauses until you highlight a place using **Up / Down** or the knob. Press **OK** on a place to preview the trip or add a stop. Scroll back to the tabs to restore playback control.

A visible navigation action takes priority. Follow its **OK** or **BACK** hint. In Trips, **MENU** closes the preview and opens Settings. Press **BACK** to return to the driving view you started from, including Dashboard Only. Press **MAP** to open Trips again. In Explore, use the soft keys or knob to zoom. Pan with the joystick, zoom in fully for fine adjustments and press **OK** to select the point.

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
