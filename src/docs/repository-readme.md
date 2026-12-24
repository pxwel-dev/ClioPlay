<!-- Generated from src/docs/repository-readme.md by src/tools/refresh_latest.py. -->

<h1 align="center">ClioPlay</h1>
<p align="center">Offline navigation and Bluetooth music on the original Carminat TomTom. Plan a drive on your phone or use the Renault controls to find a destination, compare routes and manage stops.</p>
<p align="center"><a href="https://github.com/pxwel-dev/ClioPlay/releases">Download</a> · <a href="#install">Install</a> · <a href="src/docs/updating.md">Update</a> · <a href="CHANGELOG.md">Changelog</a> · <a href="https://pxwel-dev.github.io/ClioPlay-Link/">ClioPlay Link</a></p>

## Navigation

ClioPlay calculates routes on the Carminat using maps on the SD card. You can navigate without a phone or mobile signal.

Find fuel, parking or hospitals nearby, enter coordinates or pick a point on the map. During guidance, press **MAP** to review the remaining route. **BACK** or **MAP** returns to driving. If you leave a new trip before choosing an alternative, ClioPlay uses the preselected route. [Trip and route controls](src/README.md#map-trips-and-bluetooth)

<table>
  <tr>
    <th width="50%">Pick a destination on the offline map</th>
    <th width="50%">Compare routes and manage stops</th>
  </tr>
  <tr>
    <td><img src="src/docs/demo/map-point-route.gif" width="100%" alt="Panning the map, selecting a street and starting a route in Manchester"></td>
    <td><img src="src/docs/demo/v400-route-preview.gif" width="100%" alt="Comparing routes, opening the itinerary and avoiding motorways in Manchester"></td>
  </tr>
  <tr>
    <td valign="top">Open <strong>MAP → Explore</strong>, pan to a street and press <strong>OK</strong> to choose it as your destination. The route is calculated from the maps on the SD card.</td>
    <td valign="top">Press <strong>MAP</strong> to compare route times. Open <strong>Trip</strong> to review each stop or <strong>Options</strong> to avoid motorways, then press <strong>OK</strong> on your preferred route.</td>
  </tr>
</table>

### Route calculation and GPS recovery

Trips and Navigation share a progress bar. Return to the map during calculation and the search resumes after the transition. If GPS drops out or no connected route is found, the trip stays active and ClioPlay retries when it has a fix.

### Signs, lanes and camera alerts

**Settings → Navigation → Road guidance** controls the advance warning distance, sign duration and lane arrows. With a route, highlighted lanes follow the next manoeuvre. In free driving, numbered exits can appear with neutral arrows. Coverage depends on the matching map and guidance files. Camera alerts take priority. [Road guidance settings](src/README.md#road-guidance)

<table>
  <tr>
    <th width="50%">Motorway signs and lane guidance</th>
    <th width="50%">Speed limits and camera alerts</th>
  </tr>
  <tr>
    <td><img src="src/docs/demo/v400-navigation-lanes.gif" width="100%" alt="A1 junction 71 on the route from Fenham to Metrocentre in Night mode"></td>
    <td><img src="src/docs/demo/v227-camera-alerts.gif" width="100%" alt="Speed limit, camera and average-speed warnings in London"></td>
  </tr>
  <tr>
    <td valign="top">On the A1 from Fenham to Metrocentre, the sign counts down to <strong>Junction 71</strong>. Highlighted arrows show which lanes follow the route.</td>
    <td valign="top">The speed limit stays beside your current speed. On this London route, camera warnings appear on approach and the display tracks average speed through a monitored section.</td>
  </tr>
</table>

## Intelligent Navigation 2.0

ClioPlay learns from journeys on your SD card. On a familiar drive, it can recognise where you’re heading, suggest your usual route and flag delays you’ve encountered before. **ETA+** shows when your own driving history is helping estimate the arrival time.

<table>
  <tr>
    <th width="50%">Guidance to familiar destinations</th>
    <th width="50%">Avoid predicted traffic by choosing an alternative road</th>
  </tr>
  <tr>
    <td><img src="src/docs/demo/v450-automatic-destination.gif" width="100%" alt="ClioPlay learns your regular destinations, automatically starts guidance and allows cancellation using BACK"></td>
    <td><img src="src/docs/demo/v450-traffic-passive.gif" width="100%" alt="ClioPlay predicts traffic from previous journeys and offers an alternative route with estimated time savings"></td>
  </tr>
  <tr>
    <td valign="top">ClioPlay learns where you regularly go. <strong>Assisted</strong> mode waits for your approval. <strong>Intelligent</strong> mode can start guidance automatically, with <strong>BACK</strong> to cancel.</td>
    <td valign="top">When past journeys suggest a delay ahead, ClioPlay shows an alternative and the estimated time saved. Press <strong>OK</strong> to review the diversion.</td>
  </tr>
</table>

<table>
  <tr>
    <th width="50%">Follow your usual route without pressing a button</th>
    <th width="50%">Review suggested destinations, parking and familiar stops</th>
  </tr>
  <tr>
    <td><img src="src/docs/demo/v450-usual-passive.gif" width="100%" alt="ClioPlay recognises your preferred routes and lets you choose between them simply by driving"></td>
    <td><img src="src/docs/demo/v450-timed-stops-and-fuel.gif" width="100%" alt="Review timed navigation invitations, familiar parking and stops, or manually find nearby fuel"></td>
  </tr>
  <tr>
    <td valign="top">When two familiar routes split, take the road you prefer. ClioPlay recognises the choice and updates guidance as you drive.</td>
    <td valign="top">Press <strong>OK</strong> while a suggestion is visible to review a familiar stop or parking spot. You can also search for nearby fuel along the route.</td>
  </tr>
</table>

The previews use simulated GPS and sample driving history on real UK maps. The countdown for suggested stops is sped up.

### Choose how much help you want

Open **Settings → Intelligent Navigation** to choose a mode.

| Mode | What happens on the road |
| --- | --- |
| **Manual** | ClioPlay keeps learning from your journeys and leaves route decisions to you. |
| **Assisted (Passive)** | Review suggestions yourself or follow a familiar road to select it. |
| **Intelligent (Automatic)** | When confidence is high enough, ClioPlay can start guidance, choose a familiar route or avoid a predicted delay. |

Intelligent mode is the default after the first stationary notice. Press **BACK** to cancel or undo an automatic action. Parking and familiar stops always need your approval.

[How Intelligent Navigation works](src/docs/intelligent-navigation.md) · [Upgrading with existing driving history](#driving-history-on-upgrade)

## Bluetooth music and radio

Pair your phone under **Settings → Bluetooth → Pair new phone**. Select **CD** on the radio for Bluetooth music. Carminat displays **BT**. **AUX** stays wired, and FM, MW and LW keep their radio labels. If the radio does not report its source, ClioPlay uses Bluetooth as the default on equipped units. [Radio and Bluetooth behaviour](src/README.md#radio-and-bluetooth-source-selection)

<table>
  <tr>
    <th width="50%">Bluetooth music and steering-wheel controls</th>
    <th width="50%">Track and radio information</th>
  </tr>
  <tr>
    <td><img src="src/docs/demo/bluetooth.gif" width="100%" alt="Bluetooth track information and playback controls"></td>
    <td><img src="src/docs/demo/metadata-updates.gif" width="100%" alt="Track titles change during playback, then the radio tunes to another FM station"></td>
  </tr>
  <tr>
    <td valign="top">Open <strong>BT CTRL</strong> with the status-side soft key. Press <strong>Left / Right</strong> to skip tracks or <strong>OK</strong> to pause and resume. The steering-wheel controls still handle volume.</td>
    <td valign="top">The status pill shows the song and artist when your phone shares track information. Switch to the radio to see the current station or frequency.</td>
  </tr>
</table>

## Phone and messages

<table>
  <tr>
    <th width="50%">Hands-free calling</th>
    <th width="50%">Status and Message alerts</th>
  </tr>
  <tr>
    <td><img src="src/docs/demo/hands-free.gif" width="100%" alt="Enable hands-free audio, dial from Recent calls, answer a call and see a message preview"></td>
    <td><img src="src/docs/demo/status-notifications.gif" width="100%" alt="The status pill shows GPS, volume, Bluetooth, ice risk and route updates, then an incoming message"></td>
  </tr>
  <tr>
    <td valign="top">Turn on <strong>Settings → Phone → Calls</strong> to dial favourites, answer or decline calls and stay on the map. <strong>Phone only</strong> uses the phone’s audio and microphone. For <strong>RCA / AUX mic</strong>, use a self-powered microphone or powered preamp. <strong>AUX supplies no microphone power.</strong> <a href="src/docs/personalisation.md#phone-settings">Phone setup</a></td>
    <td valign="top">The <strong>status pill</strong> shows GPS and Bluetooth connections, volume changes, ice warnings and route progress. The final alert shows a speech bubble, the sender’s name and a short message preview. <a href="src/docs/personalisation.md#message-alerts-and-contacts">Messages and privacy</a></td>
  </tr>
</table>

*The Phone demo uses simulated calls, contacts, microphone levels and messages.*

### Set up calls

Calls and contact sharing are separate options, both off by default.

1. While parked, pair the phone under **Settings → Bluetooth**. Open **Settings → Phone** and turn on **Calls**.
2. Choose **Phone only** to use the phone’s microphone and speaker. Some phones require you to select the speaker manually. On compatible units, **RCA / AUX mic** plays the call through the car speakers and uses a powered microphone connected to the analogue input.
3. Enable **Auto-sync contacts** separately for contacts and Recent calls. Open the clock-side widget, use **Up / Down** to choose a contact and press **OK** to call. During a call, **OK** opens the audio and hang-up actions.

**Tested microphone setup.** The BOYA BY-M1 worked in the car with its LR44 battery, the switch set to **Camera / ON** and a 3.5 mm female to dual RCA male adapter. AUX supplies no microphone power. A powered preamp is another option. A 3.5 mm AUX socket must feed Carminat’s recording circuit. [Audio setup and troubleshooting](src/docs/personalisation.md#hands-free-calling-with-an-external-microphone)

### Message alerts

Enable **Settings → Phone → Message alerts** and allow notification sharing on the phone. The preview can share the status pill with music or directions. Passengers can see the text. Availability depends on the phone and messaging app. [Messages and privacy](src/docs/personalisation.md#message-alerts-and-contacts)

## Weather and GPS

Send a destination from [ClioPlay Link](https://pxwel-dev.github.io/ClioPlay-Link/) or use **Sync to Car** to refresh the hourly forecast over Bluetooth. The forecast stays on the Carminat for up to 24 hours from the original sync, including time parked. The phone can go offline during the drive.

<table>
  <tr>
    <th width="50%">Weather and GPS on the driving map</th>
    <th width="50%">Slowdown and ice warnings</th>
  </tr>
  <tr>
    <td><img src="src/docs/demo/v225-gps-panel.gif" width="100%" alt="The Weather panel shows hourly forecasts, changes size and switches to GPS above lane guidance"></td>
    <td><img src="src/docs/demo/v224-ml-slowdowns.gif" width="100%" alt="Warnings for repeat braking spots and icy conditions in Liverpool"></td>
  </tr>
  <tr>
    <td valign="top">Press the soft key on the <strong>clock side</strong> to open the panel. <strong>Up</strong> cycles Weather, GPS and Phone when enabled. <strong>Down</strong> resizes Weather and GPS. <a href="src/README.md#gps-and-weather-panel">Panel controls</a></td>
    <td valign="top">ClioPlay flags places where you often brake and warns of possible ice. On this Liverpool drive, cold weather also changes the estimated arrival time.</td>
  </tr>
</table>

## Personalisation

<table>
  <tr>
    <th width="50%">HUD and map colours</th>
    <th width="50%">Themed startup screen</th>
  </tr>
  <tr>
    <td><img src="src/docs/demo/personalisation.gif" width="100%" alt="Cycle cabin themes, view Standard frosted glass, change the HUD accent, edit the Future route colour, save the theme and compare routes"></td>
    <td><img src="src/docs/demo/boot-night.gif" width="100%" alt="All five Night startup themes sweep their instrument dials and fade into their matching driving maps"></td>
  </tr>
  <tr>
    <td valign="top">The map follows your HUD theme by default. In <strong>Map colours</strong>, choose <strong>Original</strong> or customise ten colours for Day and Night, including <strong>Future route</strong> for later legs of a trip. <a href="src/docs/personalisation.md#map-colours">Customise your theme</a></td>
    <td valign="top">At startup, each built-in theme sweeps its Renault-inspired instrument artwork before fading into the matching driving map (with a white canvas by day). Custom HUD palettes also theme the splash. <a href="src/docs/personalisation.md#startup-screen">Startup settings</a></td>
  </tr>
</table>

Choose Factory default, Clio Orange, Megane Ivory, Scenic Aqua or Laguna Silver independently for Day and Night, or customise your colours. **Settings → Personalisation** brings glass, text, highlights and HUD pill order together. **HUD Colours** shows the palette you are editing on the clock and the underline beneath **Trip**. Save up to eight palettes on the Carminat or eight named themes in ClioPlay Link. Preview driving and route controls on the phone, then sync the active appearance to the car. [Personalisation guide](src/docs/personalisation.md)

**Settings → Personalisation → Frosted glass** adjusts the blurred map behind menus and HUD panels. Standard matches Factory, Subtle shows less of the map, Strong shows more and Off makes the panels opaque.

### Display calibration

**Settings → Display** saves Day and Night brightness and contrast separately. Adjust shadow correction to make dark colours easier to distinguish on the original LCD. [Display calibration](src/docs/personalisation.md#calibrate-the-display)

## Trips and driving history in Link

Plan a trip on your phone, including waypoints from a GPX or KML file. After the drive, use **Trip Summary** to save a receipt for that journey. To bring saved places and driving history back to Link, use **Sync from Car**.

<table>
  <tr>
    <th width="50%">Send a trip and sync back to Link</th>
    <th width="50%">Save a trip summary to your phone</th>
  </tr>
  <tr>
    <td><img src="src/docs/demo/v300-clioplay-link.gif" width="100%" alt="ClioPlay Link sends a multi-stop trip and syncs with the car"></td>
    <td><img src="src/docs/demo/v400-trip-summary.gif" width="100%" alt="The shutdown countdown pauses while the phone scans the trip summary"></td>
  </tr>
  <tr>
    <td valign="top">Plan a multi-stop trip in <strong>Link</strong> and send it to Carminat. To bring data back to your phone, choose <strong>Sync from Car</strong> and scan the codes on the display.</td>
    <td valign="top">After switching off the ignition, scan the <strong>Trip Summary</strong> QR code with Link to save distance, time and speed. The shutdown countdown pauses during the transfer.</td>
  </tr>
</table>

## Fast wake

Enable **Settings → System → Fast wake** to put Carminat to sleep when you switch off the ignition. It’s off by default. With Fast wake enabled, the trip summary shows **Suspend** instead of **Shut down**.

- **Restart within 30 minutes** and ClioPlay continues the active route automatically. After a longer sleep, it asks whether to resume the saved trip.
- **Sleep timeout** sets how long Carminat can stay asleep with the ignition off. The default is one day. Choose between 15 minutes and seven days. When the timeout expires, Carminat shuts down fully.

[Fast wake behaviour and fallback](src/README.md#behaviour) · [System settings](src/README.md#settings)

## Update from your phone

Park with the ignition on, wait for a GPS fix and connect Bluetooth audio. Leave the SD card in the Carminat.

<table>
  <tr>
    <th width="50%">Check your installation</th>
    <th width="50%">Update the Carminat from ClioPlay Link</th>
  </tr>
  <tr>
    <td><img src="src/docs/demo/v300-qr-sync-and-connect.gif" width="100%" alt="The GPS panel folds away to reveal the sync code"></td>
    <td><img src="src/docs/demo/v500-bluetooth-update.gif" width="100%" alt="Link sends a Bluetooth update for confirmation on Carminat"></td>
  </tr>
  <tr>
    <td valign="top">Choose <strong>Car → Sync from Car</strong> in Link. Point the phone camera at the codes on Carminat so Link can identify the installed version and available updates.</td>
    <td valign="top">While parked, tap <strong>Car → Update over Bluetooth</strong> in Link. Check the verified version and press <strong>OK</strong> on the car. <a href="#update-from-your-phone">Setup and recovery</a></td>
  </tr>
</table>

1. After syncing, choose **Update over Bluetooth** if Link offers it. Choose **Changes only** when the installed files match, or select the full update.
2. Tap **Start transfer** and keep Link open. Carminat opens the update screen automatically. Check the verified version and press **OK** on the car.
3. Wait for **Saved. Restart the car** before switching off. After a cold start, repeat **Sync from Car** to confirm the installed version.

For cards that predate the Bluetooth updater or use the no-antialiasing build, [update from a computer](src/docs/updating.md). [Bluetooth update instructions and recovery](src/docs/updating.md#bluetooth-runtime-updates-from-link)

*The update preview uses a simulated, accelerated transfer. [More previews and capture notes](src/docs/demo/README.md)*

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

When updating a legacy card, Carminat archives existing driving logs and models once in `clio843/archive/v502/`. Empty cards skip the archive. Later updates leave new and restored journeys in place.

Use [migrate_legacy_driving_history.py](migrate_legacy_driving_history.py) in the extracted ZIP to [restore journeys and optionally rebuild road pace](src/docs/updating.md#driving-history-after-upgrading).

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

- **MAP** opens the map hub (or route preview while navigating) and returns to driving. Open **MAP → Explore** to browse the map and pick a destination with **OK**.
- **MENU** opens Settings. **Settings → Bluetooth → Pair new phone** is available on Bluetooth-equipped units.
- The **status-side soft key** (left by default) toggles **BT CTRL** (use **Left / Right** or the console knob to skip tracks and **OK** to play or pause).
- The **clock-side soft key** opens Weather, GPS and enabled Phone widgets. **Up** cycles widgets from the first row. **Down** scrolls a phone list or changes the Weather or GPS panel size. Units without Bluetooth show GPS only.
- **OK** reviews a timed navigation invitation. **BACK** cancels or undoes active actions. [Remote and console controls](src/README.md#remote-and-console-controls)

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
