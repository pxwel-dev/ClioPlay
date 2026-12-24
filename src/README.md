# ClioPlay user guide

ClioPlay uses offline OpenStreetMap data on the non-live Carminat TomTom.
**MAP** opens route and trip controls, and **MENU** opens Settings.
The optional ClioPlay Link app sends trips, syncs saved places and settings,
supplies weather and sends signed software updates over Bluetooth.

Existing Global maps can be reused. Rebuild the maps if you want route
avoidance metadata or the optional `guidance.cpg` file for highway signs and
lane guidance. Check the changelog for version-specific compatibility.
[Project README](../README.md) · [Changelog](docs/changelog.md) · [Build guide](BUILDING.md)

## Set up a card

Use **Sync from Car** in Link to check Bluetooth update compatibility. Link offers a smaller changes-only transfer for matching installations and a full download for supported builds. Other builds can use the desktop updater. While parked with a GPS fix, choose
**Car → Sync from Car** in Link. For an eligible release, select **Update over
Bluetooth → Start transfer**. The Carminat opens the update screen automatically.
Check the verified version and press **OK** on the car. [Bluetooth walkthrough](docs/updating.md#bluetooth-runtime-updates-from-link)

For an older card or desktop installation, use the [software-only update guide](docs/updating.md) to update without rebuilding maps or downloading firmware. The steps below are for a fresh installation.

Current prebuilt programs are included in this source/publication folder.
To change and rebuild the runtime, follow [BUILDING.md](BUILDING.md).

Download the current shared ClioPlay release ZIP, verify its checksum, and extract it.
Open `Install.cmd` on Windows, `Install.command` on macOS, or `./Install.sh` on
Linux. Install the one-time prerequisites listed in the [desktop setup guide](docs/desktop-distribution.md#one-time-prerequisites).
The common menu appears before dependency setup. Choose Fresh installation,
Software-only update, Build maps only, or Resume. Approve downloads only when the
selected action needs them; dependencies are installed directly from providers
in a reusable private directory on your computer. No bundled desktop runtime.
For an already configured developer environment, see `--system` in the desktop guide.

Before building maps, select a detected card, use **P** to enter its drive
letter or mounted path, or use **S** to export to an empty local folder.
**D** shows detection diagnostics; **R** rescans. You can defer selection until
after building. See [target selection](docs/desktop-distribution.md#selecting-an-sd-card-or-local-installation-folder).

1. Search Geofabrik for a region or enter your first `.osm.pbf` path. Add more paths when prompted, then
   press Enter on an empty prompt to continue. For multiple files, choose extracts
   from the same provider and snapshot. The installer merges them locally, rejects
   conflicting versions of shared objects and asks you to verify the coverage.
   Bounds alone do not prove that a country is complete. You can also supply
   `--pbf PATH` once per file when starting `python3 install.py`.
2. The builder creates and checks every navigation file. Fonts, country profiles,
   timezone boundaries and offline DST rules are bundled; coastline data is
   downloaded and cached automatically on first use.
3. A large combined extract automatically becomes an atlas of overlapping regional packs.
   Small extracts remain a single pack. The selected target is rechecked after building.
4. The installer automatically downloads and caches TomTom Navcore 8.843,
   verifies its checksum, and combines `ttsystem` and `vehicledaemon` with the full AUX/remote/Bluetooth bootstrap,
   current programs, fonts and navigation. No previous ClioPlay installation is
   required. Stock firmware stays local and is never included in this publication.
5. Confirm the concrete target. Files are staged and checked before installation;
   replaced files and saved places/trip are backed up. Preferences and pairings
   stay in place. Failed commits attempt rollback, including atlas selectors.

If target selection or installation is interrupted, **Resume previous build**
can reuse a complete bundle after verification, including compatible maps from
a previous version. Export to an empty folder is available without an SD card;
copy the exported contents to a compatible FAT32 card root later. Current programs live in `clio843/`; `card-template/`
contains default startup scripts, preferences and legacy helpers. The custom
`ttn` embeds AUX initialization; the installer omits `PNDNavigator`.

On a fresh installation or first upgrade from the previous preference schema,
ClioPlay presents a one-time **Intelligent Navigation** notice when safely
stationary. See [Intelligent navigation](#intelligent-navigation-20) for the
onboarding choices and privacy controls. For source builds and release
preparation, use [BUILDING.md](BUILDING.md).

## Behaviour

- **Boot:** the day/night splash appears while audio, vehicle services and map
  data load. ClioPlay opens the map at the last saved position and uses the first
  available frame immediately. The map finishes fading in over about a quarter
  of a second. Pressing a control reveals the UI immediately.
- **Fast wake (opt-in Suspend-to-RAM):** disabled by default (`fastwake=0`).
  Enable it under **Settings → System → Fast wake** to suspend rather than fully
  shut down at ignition-off. On wake, ClioPlay verifies the original SD card and
  restores the map and vehicle services. **Sleep timeout** defaults to one day
  (`sleeptimeout=1440` minutes, range 15 minutes to 7 days); if the ignition
  remains off when the RTC alarm fires, the unit shuts down. Failed RAM staging,
  SD unmount or RTC alarm checks fall back to full shutdown; a changed SD card
  triggers a cold reboot. Waking within 30 minutes continues an active route;
  otherwise **Resume saved trip?** appears. Debug logs include cold-start,
  wake and measured sleep timings. Hardware standby draw and resume behaviour
  still require physical validation.

- **Driving display:** the full-screen map shows speed, upcoming turns, time,
  available outside temperature (or forecast `~°C` fallback), weather icon and
  rim tint, and temporary audio/navigation notices. During active guidance, a
  slim persistent **ETA+** (or **ETA**) pill stays visible in the
  status slot (left by default) and yields automatically whenever BT CTRL, volume, weather alerts,
  invitations or notices appear. The road name appears briefly on entering a
  named road, sharing its pill with camera warnings. A **Then …** pill shows a
  follow-up manoeuvre within 250 m of the next one. Active and upcoming stops
  have route-coloured endpoint rings; the final destination has a bullseye or a
  mapped Fuel, Parking or Hospital badge. Exceeding a confirmed limit pulses the
  speed pill red. Nearby POIs use non-overlapping badges selected from the
  installed map tiles; missing source POIs cannot be added by the renderer.

- **Settings and MAP:** Settings opens as a glass sheet over the map. Trip
  controls open from the MAP dock, where the active route or Explore map stays
  visible. In Bluetooth control mode, Left and Right skip tracks, and OK toggles
  playback.
- **Bluetooth and weather:** units without Bluetooth hardware (`hw_bluetooth=0`)
  hide Bluetooth and Phone settings, the Phone widget, phone audio, phone destinations, the Weather panel and
  all weather features. Equipped units retain phone connectivity and destination
  reception when another audio source suspends decoding. Track, playback and Link
  updates use AVRCP notifications when supported, with polling fallback. Playback
  recovers when packets return after a stall. See [Radio and Bluetooth source selection](#radio-and-bluetooth-source-selection).

- **Units:** Auto / Metric / Imperial. Country profiles cover 260 territories;
  explicit mph road evidence is a fallback when country resolution is unavailable. Speed, limits and distances agree.
  Numeric metric limits retain their exact value, including 130 km/h.
- **Limits:** directional OSM numbers and 657 explicit country context tags,
  with reviewed overrides. Estimates show `?`, conditional/variable limits `VAR`,
  unrestricted roads `INF`. Untagged urban streets can use local mapped consensus
  or an unambiguous country profile, always marked `?`. Sparse/conflicting context
  and unsupported restrictions remain `--`; unmapped local zones can still make
  an estimate wrong. Speed limits use mapped evidence. Weather updates from
  ClioPlay Link appear separately in the HUD and can affect ETA. See
  [speed evidence and optional corrections](navigation-builder/README.md).
  Routing travel-speed estimates are separate.
- **Routing:** motorcar-specific access overrides broader vehicle/access tags;
  directional access, oneway exceptions and blocking nodes are respected.
  Unresolved conditional access and purpose-only roads remain excluded from the
  all-times public graph. Roundabouts count legal exits where data permits, and
  their icons follow the country's driving side.
- **Regional maps:** CPA1 connects exact shared routing states between overlapping
  packs, preserving arrival restrictions. Regional planning uses QAD7 endpoint
  sweeps; deviations can repair the current leg without discarding its remaining
  atlas plan. Gateways never become user stops, tiles have one owner, and each
  file stays below the signed 2 GiB seek limit. Build a combined atlas covering
  the intended journey; independently built country atlases are not automatically
  merged. See [navigation builder](navigation-builder/README.md).

- **Cameras:** mapped fixed, red-light and directional average-speed sections
  (including optional CSV imports) show an icon, distance and applicable speed
  limit. Approach and average-speed zone progress use a dedicated bottom HUD bar;
  overspeed adds a red rim. Road identity and direction help exclude parallel
  roads or bridges. Average speed starts only after observed entry and clears
  on sustained divergence or stale GPS. Red-light alerts have no speed value.

- **Camera policy:** information-only alerts enabled in **19 reviewed countries**;
  **FR/DE/CH/CY** excluded, with a conservative export border buffer. Other
  territories stay disabled pending review. Imports cannot bypass policy. See the
  [country list and review sources](docs/camera-support.md).
- **Camera sound:** Off / Visual / **Phone audio** / **Overspeed audio**. A soft
  two-tone approach cue and a brisk three-tone overspeed cue duck and mix into
  the Bluetooth PCM stream, including paused playback. **Overspeed
  audio** stays silent on compliant speed/average-speed approaches, chimes on
  overspeed, and uses only the soft approach cue for red-light cameras.
  Radio/AUX retain visual alerts; FM interruption is not implemented. Physical
  playback timing still needs vehicle verification.
- **Clock:** ClioPlay can show a valid system or hardware clock while GPS starts.
  Automatic timezone and daylight saving work offline from the GPS position.
  You can also set the offset manually.
  Settings → System → Clock: Enter toggles Auto/manual; Left/Right selects a manual offset
  in 15-minute steps. Rules span 2020–2060 and retain the last offset at boot.
- **Auto theme:** in **Settings → Display**, choose **Solar** to use local civil
  dawn and dusk, or **Custom** to set **Day starts** and **Night starts**.
  **Headlight night** can select Night when supported vehicle data reports
  headlights on. When they turn off, Auto immediately follows the solar or
  custom schedule. The boot splash uses the saved theme and clock information
  while live GPS and vehicle data become available.
- **Language:** 18 options in Settings → System, including Arabic, Simplified Chinese,
  Japanese, Korean, Hindi, Hebrew, Greek and Cyrillic languages. See
  [the complete language list](locales/README.md). Native destination and
  street names remain unchanged. Received UTF-8 names, Arabic/Indic shaping and
  bidirectional text run on the device. Fonts cover major scripts, not all Unicode
  or emoji. English uses “Bluetooth” for the page title; other languages retain their
  translated phone labels. The audio notice uses “BT” in every language.
  The naming keyboard provides independent uppercase/accented and native-script
  layouts, with left-soft backspace, right-soft space and a wide language chooser.
  See [keyboard controls and input methods](locales/README.md#favourite-keyboard).

## Physical console and temperature sources

The Bluetooth remote and Scénic III / Mégane armrest console feed the same UI
handlers and can be used together. No extra input or temperature daemon is
needed. Both input paths and both temperature readers are available automatically;
the installer requires no hardware-specific setup.
ClioPlay uses valid incoming events/readings from whichever hardware is present.
An absent source adds no UI notice or placeholder. The factory vehicle daemon
uses its normal vehicle configuration to supply physical console events.

A console-controlled non-live Scénic III was verified to have Bluetooth
hardware (`hw_remote=0`, `hw_bluetooth=1`). Most, and possibly all, console-controlled
non-live units are expected to support Bluetooth music, playback controls and
ClioPlay Link sync. ClioPlay enables Bluetooth features based on
`hw_bluetooth`. [Hardware evidence](docs/scenic-iii-hardware.md#hardware-evidence-and-validation)

| Console control | Action |
| --- | --- |
| Top-left / top-right soft buttons | Follow the top HUD pills on the driving map. The status side opens **BT CTRL** and the clock side opens **Weather / GPS**. In Explore they control zoom. On the keyboard they delete or insert a space. |
| BACK | Go back, cancel or undo an intelligent action, or exit Explore and menus. |
| MENU | Open or close Settings. |
| MAP | Open the MAP hub or route preview, or return to driving. |
| Joystick | Press **Up** to switch **Weather ↔ GPS** and **Down** to resize the active panel when open (each panel remembers its own size); skip tracks with **Left / Right** when BT CTRL is open; pan in Explore; navigate lists and menus. |
| Knob rotation | Previous/next track in BT CTRL; zoom in Explore; scroll menus; select dialog choices; traverse keyboard and coordinate keypad keys. |
| Knob press | OK/confirm; review timed navigation invitations; play or pause in BT CTRL. |

If the armrest knob scrolls backwards, as reported on the Renault Laguna III, turn on **Settings → System → Reverse knob** with Left, Right or OK. This swaps the two rotation directions immediately and remembers the setting after restart. Leave it off if the knob already works or you have corrected it in `cswmap.ini`. Both SD and Bluetooth updates preserve custom mappings.

Duplicate evdev knob events are ignored only after valid console FIFO input;
an open but idle FIFO does not claim the controls. The optional `cswmap.ini`
configuration is retained across installations.

Default mappings work without a configuration file. For overrides, copy
[the contributed example](card-template/cswmap.example.ini) to the card as
`clio843/cswmap.ini` (or `cswmap.ini` in the card root, which takes precedence).
Actions accept upper/lower case; `ROTNEXT`/`ROTPREV` or `knob+`/`knob-` select contextual knob movement, and `NONE` disables a control. Add `verbose=1` for interpreted console-field logging
while Debug is enabled. File edits, including same-size edits, reload within
five seconds; invalid/oversize files keep the last valid bindings. Deleting the
file restores defaults. Long-press mapping is optional and remains unverified;
neutral records are ignored, and holds do not repeat confirmations.

**Temperature:** valid Focus `cfstate` data takes priority, with VehicleStatus
item 4 from interface 37 as a fallback. If neither sensor is available, a fresh supported forecast temperature is shown with a `~` prefix when Bluetooth and weather are active; otherwise the compact clock remains. Forecast temperature is kept separate from measured vehicle sensor inputs. A connected
source does not expire just because the temperature is unchanged; disconnecting
VehicleStatus invalidates its cached reading. Temperature works independently of
console input.

The protocol was vehicle-tested by a contributor on a 2010 Scénic III. The
integrated implementation has host tests for FIFO reconnects, both inputs,
UI contexts and temperature handling. Device-specific input, temperature and
Bluetooth behaviour still need physical validation. See
[contributed hardware findings](docs/scenic-iii-hardware.md) for transport,
protocol and diagnostic details.

## Remote and console controls

Every remote action below is available with the default console mapping. Use
these equivalents throughout the driving, Trip, Bluetooth, Settings, keyboard,
coordinate-entry and dialog instructions:

| Remote input | Physical console input |
| --- | --- |
| MAP / MENU / BACK | MAP / MENU / BACK buttons |
| Centre / OK | Press the knob |
| Up / Down / Left / Right | Move the joystick in that direction |
| Left / right soft keys | Upper-left / upper-right console buttons |

Turning the knob is an additional convenience: it selects tracks in BT CTRL,
zooms the map in Explore, scrolls lists and traverses keyboard/keypad buttons
and dialog choices.
In Settings, turn it to select a row; joystick Left/Right changes the value and
knob press performs OK. In MAP, use Left/Right to move between route
options and dock buttons. The knob or Up/Down moves through rows in open lists. No long-press binding is required.

### Driving, map browsing and BT CTRL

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

**Settings → Phone** sits below Bluetooth. While parked, turn on **Auto-sync contacts** for your paired phone. Open **Contacts** or **Recent calls** and choose **Add to favourites**. Use **Favourites** to reorder or remove shortcuts. Favourites and their order survive a restart. The approved phone’s contacts refresh when it reconnects. Recent calls refresh when opened. See [Phone sync troubleshooting](docs/personalisation.md#troubleshooting-phone-sync) if music works but syncing fails.

[Phone setup and privacy](docs/personalisation.md#phone-settings) covers phone audio, the tested BOYA BY-M1 setup, contact sharing and message previews. Message alerts can be used independently of calls. A speech bubble marks the sender and preview in the status pill.

Calls are off by default. Enable **Calls** to add Phone to the clock-side panel. **Up** at the first row cycles Weather, GPS, Favourites and Recent calls (with contact sharing). Within either list use **Up / Down** to scroll and **OK** to dial. The clock-side soft key returns to the top, then closes the widget. For hands-free calls on compatible units, connect a self-powered microphone or a powered microphone preamp with line output to the car’s AUX input. RCA was tested. A 3.5 mm jack may work if routed to Carminat. Select **Car call audio → RCA / AUX mic**. Listen through the car speakers on the Bluetooth music source. With **Phone only**, the phone handles audio and microphone input. Try setting speakerphone as the default call route. See the guide below for the BOYA BY-M1 example and preamp options. **Message alerts** shows the sender and a short preview when shared by the phone over MAP. Passengers can see previews. [Phone setup and limitations](docs/personalisation.md#phone-settings)

The table below shows the default layout with Calls off.

| Button | Driving map | Map browsing (Explore) | BT CTRL on the driving map |
| --- | --- | --- | --- |
| **MAP** | Open the MAP hub (or route preview while navigating). | Return to driving from Explore or a preview. | Open the MAP hub. |
| **MENU** | Open Settings. | Fold open drawers and open Settings over the current map. | Open Settings. |
| **BACK** | Cancel or undo an intelligent action when its hint is visible. | Exit Explore or point confirmation. | Cancel or undo an intelligent action when its hint is visible. |
| **Centre / OK** | Review a timed invitation when **OK to review** is visible. | Open the route or add-stop prompt for the point under the crosshair. | Review a timed invitation when **OK to review** is visible; otherwise play or pause. |
| **Up** | Switch **Weather ↔ GPS** while the Weather / GPS panel is open (Bluetooth-equipped units). | Pan up. | Switch **Weather ↔ GPS** while the Weather / GPS panel is open. |
| **Down** | Cycle the open panel's size (**Full → Medium → Compact**), saved independently for Weather and GPS. | Pan down. | Cycle the open panel's size (**Full → Medium → Compact**). |
| **Left / Right** | — | Pan left or right. | Previous or next track. |
| **Left soft key** | Toggle **BT CTRL** on or off. | Zoom out. | Close **BT CTRL**. |
| **Right soft key** | Toggle the **Weather / GPS** panel (**GPS** only when `hw_bluetooth=0`). | Zoom in. | Toggle the **Weather / GPS** panel. |

Open **Explore** from **MAP → Explore**. Speed-based automatic zoom runs on the driving map; inside Explore, use the soft keys or console knob to zoom.

BT CTRL persists as `btctrl` in `prefs.ini` and toggles with the soft key on the status side. It steps aside during Settings, MAP, Explore, modals, QR sync and FM/AUX audio, then resumes when Bluetooth playback is active on the driving map. Press **OK** to review timed invitations and **BACK** to cancel or undo automatic actions when their hint is shown; passive route alternatives need no button input.

Explore shows one entry notice and returns smoothly to speed-based driving zoom when you exit.

In Explore, press **OK** to open the bottom point confirmation. Choose **Route
here**, or choose between **Add as stop** and **Route as new** during an active
trip. The route frames on the map while it calculates. Press **OK** on a route
choice to apply it while keeping the preview open, then press **MAP** to return
to driving with guidance. With only one route, use **MAP** to accept and leave
the preview. **BACK** closes the point confirmation while keeping the Explore
view.

#### Automatic driving zoom and close-up street names

Speed-based automatic zoom is always active on the driving map across **Z9–Z4**, giving closer views at low speeds while keeping roughly 33–51 seconds of forward sightline across driving speeds. Separate speed thresholds for speeding up (zooming out) and slowing down (zooming in) create a hysteresis band around each boundary so small speed fluctuations do not keep changing the zoom; large speed jumps step straight to the matching level.

| Zoom | Default speed band | Zooms out (speeding up) | Zooms in (slowing down) | Forward view | Where it fits |
| --- | --- | --- | --- | --- | --- |
| **Z9** | `< 5 mph` (`< 8 km/h`) | `≥ 6 mph` (`≥ 10 km/h`) → Z8 | None | ~92 m | Parking and walking-pace manoeuvres |
| **Z8** | `5 to < 12 mph` (`8–19 km/h`) | `≥ 14 mph` (`≥ 23 km/h`) → Z7 | `≤ 4 mph` (`≤ 6 km/h`) → Z9 | ~184 m | Car parks, queues and tight streets |
| **Z7** | `12 to < 25 mph` (`19–40 km/h`) | `≥ 27 mph` (`≥ 43 km/h`) → Z6 | `≤ 10 mph` (`≤ 16 km/h`) → Z8 | ~367 m | Residential streets and town centres |
| **Z6** | `25 to < 45 mph` (`40–72 km/h`) | `≥ 48 mph` (`≥ 77 km/h`) → Z5 | `≤ 23 mph` (`≤ 37 km/h`) → Z7 | ~735 m | Urban through roads and suburban driving |
| **Z5** | `45 to < 65 mph` (`72–105 km/h`) | `≥ 68 mph` (`≥ 109 km/h`) → Z4 | `≤ 42 mph` (`≤ 68 km/h`) → Z6 | ~1.47 km | Faster A-roads and dual carriageways |
| **Z4** | `≥ 65 mph` (`≥ 105 km/h`) | None | `≤ 62 mph` (`≤ 100 km/h`) → Z5 | ~2.94 km | Motorway lookahead |

At **Z6–Z9**, display-only road matching aligns the camera, vehicle marker and
active route origin with cached road geometry, using heading, active-route
context and smooth easing. Raw GPS, routing, speed limits and learning are not
changed by this visual adjustment. **Z7–Z9** show nearby street names where
space permits. When matching is lost, the display briefly retains the previous
offset before easing back to GPS-based positioning. Current map packs support
these features.

### MAP, trips and Bluetooth

- **Without an active route**, press **MAP** to open **Recents**, **Favourites**,
  **Nearby**, **Explore** and **More**. Under **More**, you can enter coordinates,
  adjust avoid preferences or review **Last trip** when available. **Nearby**
  searches the installed map tiles for fuel, parking and hospitals.
- **With an active route**, press **MAP** to frame the route. Use **Left / Right**
  to compare available alternatives and select **Trip** or **Options**.
  **Trip** lists itinerary legs with their ETAs. Select a leg to frame it, then
  choose an alternative if one is available. The active leg and future legs
  retain their available alternatives (up to three), with the chosen route
  selected when the preview is reopened. The magenta underline marks the
  confirmed route; the button highlight moves independently as you compare
  alternatives. Press **OK** on a route choice to apply the whole itinerary
  and update its confirmed-route indicators without leaving the preview.
  Use **MAP** or **BACK** to return to driving. A new trip uses the
  preselected route if you make no changes, including when you leave while it
  is still calculating. For an existing trip, **BACK** keeps the last confirmed
  route and discards unconfirmed edits. Use **MAP** to accept a staged itinerary
  change in a single-route preview. The hands-free phone-start countdown also
  remains available.
  Trips finishes its opening animation before starting the search. The moving
  bar below the route message is the same one used in Navigation. Leaving
  during a new trip calculation pauses the search while the map moves back
  to driving view, then resumes it automatically.

  If ClioPlay cannot match a road or find a connected route, it keeps the
  active trip or pending start and shows **Retrying route**. It waits for a
  GPS fix and retries after 3, 8, 20, 45 and then every 90 seconds. A regained
  fix or movement of at least 80 metres can bring the next attempt forward
  after the first 3 seconds. Pausing or cancelling the trip stops retries.
  Missing map files and other system errors still need attention.

  The destination pill at the top of Trips displays destination weather when it differs meaningfully from your vehicle's current weather (different condition or ≥ 2 °C difference), while the **Trip** drawer lists arrival weather per stop.
  An itinerary can contain up to 24 targets, including
  the destination and silent via-points sent from ClioPlay Link. These manual
  route previews are separate from passive intelligent route choices, which
  have no dedicated review screen or Trip drawer entry.
- The **Trip** drawer keeps **Add stop**, **New** and **Cancel** at the bottom.
  **Add stop** opens the saved-place and Nearby choices. **More** provides
  **Coordinates**. During guidance, Nearby ranks forward along-route results
  when available. **Options** changes motorway, toll and ferry preferences and
  recalculates the route.
- **MENU** opens **Settings**. Open **Bluetooth** and select **Pair new phone**
  to pair. The Connect QR opens ClioPlay Link. Use the saved-phone list to
  connect, disconnect or forget a device.
- Start software transfers in **Link → Car**. The phone menu on the Carminat
  handles pairing, connection and removal. **Back** cancels a transfer before
  installation. Keep the ignition on until the car confirms it has saved the update.
- During **Sync from Car**, keep the camera pointed at the screen. Each scan requests the next missing QR frame. Link verifies the full sequence before saving.
- From ClioPlay Link, start **Sync from car** to show the optical QR in driving
  mode or MAP. Open sheets and drawers fold away before the code appears.
  A powered-off session with enough driving to record a trip opens **Trip
  Summary** with its own QR, showing **Shut down** normally or **Suspend** when
  **Fast wake** is enabled. Scanning pauses the countdown.

On desktop, `python3 tools/favourites_tool.py` inspects, exports and imports
`faves.dat` and `recent.dat` via CSV, JSON and GPX.

### GPS and Weather panel

Press the soft key on the same side as the clock to open or close the panel. This is the **Right soft key** by default and the **Left soft key** with **Clock left**. On Bluetooth-equipped units, press **Up** while open to switch
between **Weather** and **GPS**, and press **Down** to cycle the active panel's
size (**Full → Medium → Compact**). On units without Bluetooth hardware
(`hw_bluetooth=0`), weather features and the Weather panel are hidden. The clock-side soft key toggles the **GPS** panel directly and **Down** cycles its three
sizes. ClioPlay saves the panel state (`gpshud`), last view (`rightpane`), and
each panel's chosen size independently (`wxsize` and `gpssize`) in `prefs.ini`.
All three sizes fit cleanly above lane guidance and secondary manoeuvres.

| Layout | Height | Weather view (vehicle location) | GPS view |
| --- | --- | --- | --- |
| Full | 126 px | Clock, weather icon & temp, precipitation / wind / visibility telemetry strip, `+1h / +2h / +3h` forecast row, and `+4h / +5h / +6h` forecast row | Clock with seconds, temperature when available, compass, heading, estimated accuracy, satellite signal and count, altitude and coordinates |
| Medium | 88 px | Clock, weather icon & temp, precipitation / wind / visibility telemetry strip, and `+1h / +2h / +3h` forecast row | Clock, temperature when available, compass, heading, accuracy and satellites |
| Compact | 50 px | Clock, weather icon & temp, and precipitation / wind / visibility telemetry strip | Clock, temperature when available, mini compass, heading, accuracy and satellites |
| Collapsed | 27 px | Clock with seconds, temperature, weather icon and weather rim tint when active | Clock with seconds and temperature when available |

To initialise weather, sync a forecast once from Link with a GPS fix.
After a cold start or Fast wake, remaining forecasts appear immediately using
the hardware RTC and your last saved GPS location, then switch automatically to
live GPS once a fix locks (with GPS corroborating the clock). Time parked counts
towards the original 24-hour window; if more than 24 hours have passed, the
panel shows **Forecast expired** straight away. Later hours disappear as the
forecast runs out. Alerts and driving predictions still require live GPS and
fresher data.

If cached weather has expired, has not been synced yet, or Adaptive weather is
turned off, the Weather panel displays a clear reminder (`Forecast expired` /
`No forecast synced` → `Sync from Link to update`, or `Weather is off` →
`Enable in ClioPlay Link`).

The panel folds temporarily during full-screen overlays (Settings, MAP, Explore,
QR sync) or driving confirmations, then returns when you go back to the driving
map. GPS accuracy uses a recent GST estimate when available, with HDOP as a
fallback.

### Intelligent Navigation 2.0

When you first upgrade from a version before v5.0.3 to v5.0.3 or later, Carminat archives existing driving logs and models once in `clio843/archive/v502/`. You can skip v5.0.3. Cards with no history skip the archive, and later updates leave new and restored journeys in place. With **Learn driving history** enabled, new drives start a fresh model. Your favourites, saved trips, pairing and settings stay in place.

To bring older journeys back, shut down fully, back up the card and run `python3 migrate_legacy_driving_history.py` from the extracted release folder on a computer. Select the SD card, choose **History** or **Full**, then **Preview** and **Apply**. Choose **Car → Sync from Car** in Link to refresh Driving Insights.

ClioPlay combines offline learning, autonomy modes, personalised **ETA+**, live journey adaptation, weather-conditioned pace, reliable three-option route previews and **Adaptive Weather** under [Intelligent Navigation 2.0](docs/intelligent-navigation.md).

Manage forecasts in **Link → Settings → Car → Weather**. The Carminat keeps its forecast display and local Intelligent Navigation settings.

ClioPlay learns locally from completed journeys, including drives without active
navigation. **Settings → Intelligent Navigation** controls learning, autonomy
and individual features. Learning and Intelligent mode are enabled by default
in v5.0, but history recording and history-dependent assistance wait until
onboarding is acknowledged.

**First use:** the one-time notice appears on the idle driving map when fresh
GPS observations confirm that the vehicle is stationary. Press **OK** on
**Continue** to acknowledge and dismiss the notice (you can adjust or disable
learning at any time in **Settings → Intelligent Navigation**). BACK, movement
or loss of fresh GPS defers the notice until another stationary opportunity.

| Autonomy | Behaviour |
| --- | --- |
| Manual | Learn without proactive navigation offers. |
| Assisted | Timed invitations and passive route choices. |
| Intelligent (default) | Assisted behaviour plus automatic destinations, traffic diversions and usual routes when evidence and safety checks permit. |

**Destinations, stops and parking:** a familiar destination may be offered when
no itinerary is active. In Intelligent mode, sufficiently supported predictions
can start guidance after confirmed departure. Inferred journeys are not saved
to Recents or the trip-resume record unless explicitly promoted. Use the visible
**BACK to cancel** hint to cancel. Familiar stops, parking and frequent-place
Favourite invitations always require explicit approval. Invitations show a
numeric countdown of up to 30 seconds, starting when actually presented. Press
**OK** whenever **OK to review** is shown. Ignoring an invitation is not a
rejection; an expired invitation disappears quietly.

**Route choices:** while driving with guidance, a dashed teal alternative can
appear ahead of the vehicle. For historical traffic, the affected section is
highlighted in yellow and the pill shows the estimated saving and remaining
road distance to the fork. Usual-route offers show a signed time comparison or
**Similar journey time**, without treating a slower familiar route as a saving.
Estimates use the same rounded value in the HUD and on-road label. Follow either
branch; after fresh GPS observations confirm the choice, the unselected route
highlighting disappears and the chosen route becomes active. If neither branch
can be confirmed, normal route recovery resumes. Offers are revalidated before
the fork. No button confirmation or dedicated intelligent diversion preview is
required.

With sufficiently strong independent evidence, Intelligent mode can also apply
a legal route improvement automatically. Use the displayed **BACK to undo** hint
to restore the displaced section before divergence or request legal guidance
from the actual position afterwards. Explicit trip commands take priority.

**Privacy and limitations:** history stays on the SD card. Turning off learning
stops recording and history-dependent assistance, revokes A6/A7 and habitual weather, and preserves ordinary navigation. Legacy raw history is retained until cleared. **Clear driving history** deletes the recorded history and learned
models, not saved places or trips. Historical traffic is not live traffic;
estimates are approximate and automatic actions need sufficient independent
calibration evidence. See the [Intelligent Navigation guide](docs/intelligent-navigation.md)
for evidence requirements, data files, privacy controls and validation limits.

### Road guidance

Open **Settings → Navigation → Road guidance**. Use **Left**, **Right** or **OK** to change a value.

- **Motorway signs** shows the next signed junction and distance. A camera warning temporarily takes the sign’s place.
- **Lane guidance** highlights the lanes for the planned route when the approach has lane markings in the map data. A sign can appear without arrows.
- **Free-driving signs** shows identifiable numbered exits without an active trip. Keep motorway signs enabled. Arrows are neutral because the destination is unknown. Guidance may disappear at low speed, on ambiguous parallel roads or with poor GPS.
- **Sign duration** keeps major-road signs until the junction or limits them to four seconds. Local signs use four seconds.
- **Advance warning** sets the maximum lead distances for major roads.

| Warning | Sign | Lanes |
|---|---:|---:|
| Short | 1,200 m | 700 m |
| Automatic | 2,000 m | 1,200 m |
| Early | 2,500 m | 1,500 m |

The actual distance depends on the preceding manoeuvre, map coverage and visibility of the road ahead. Follow posted signs and road markings. Each region needs its matching `guidance.cpg` alongside `route.cpr`. If lane guidance was previously disabled, signs and free-driving guidance start disabled too.

## Settings

Text menus resize smoothly around the labels and values in the selected language.
Editors and QR panels keep room for their controls and codes.

Use **Up / Down** to highlight a category and **OK** to open it. Use the same controls within each page to highlight a setting; **Back** returns to its category. The available actions depend on the setting.

| Category | Setting | Left / Right | Centre / OK |
| --- | --- | --- | --- |
| Phone | Calls | | Toggle call controls. Off by default. |
| Phone | Auto-sync contacts | | Enable or disable contact sharing for the connected phone. |
| Phone | Refresh contacts | | Request a fresh phonebook. |
| Phone | Recent calls | | Fetch the call log. |
| Phone | Contacts | Jump five entries within the list. | Open a number to save or call it. |
| Phone | Favourites | Reorder within the list. | Open a favourite to remove or call it. |
| Display | Day brightness / Night brightness | Adjust the named mode's backlight (10–100%, 10-point steps). | |
| Display | Day contrast / Night contrast | While parked, adjust the named mode's shadow correction (0–100%, 10-point steps). | Reset the selected mode to 0%. |
| Display | Theme | Cycle Day, Night and Auto. | |
| Display | Auto schedule / Headlight night | Choose Solar or Custom and enable instant Night when the headlights are on. | |
| Display | Day starts / Night starts | Adjust the highlighted hour or minute. | Switch between editing hours and minutes. |
| Personalisation | Top pill order | Choose Status left or Clock left. The driving-map soft keys follow the top pills. | |
| Personalisation | Bottom pill order | Toggle Speed left / Direction left. | |
| Personalisation | Day / Night | Choose each period independently. | Cycle presets for that period. |
| Personalisation | HUD Colours | | Preview and adjust the Day or Night palette while parked. |
| Personalisation | Map colours | | Open Match theme (default), Original or Custom. |
| Personalisation | Frosted glass | Choose Off, Subtle, Standard (Factory) or Strong across all themes. | Cycle levels. |
| Personalisation | Saved themes | Choose one of eight numbered slots. | Open the collection; Save palette, Load theme or Delete while parked. |
| Navigation | Units | Cycle Auto, Metric and Imperial. | |
| Navigation | Avoid motorways / tolls / ferries | Toggle avoidance. The MAP Options drawer exposes the same preferences. | |
| Navigation | [Road guidance](#road-guidance) | Set signs, lane arrows, free driving, duration and advance warning. | |
| Navigation | Camera alerts | Cycle Off, Visual, Phone audio and Overspeed audio (Off/Visual only if Bluetooth hardware is absent). | |
| Navigation | Audio chimes | Cycle Off, Link only and All cues (Off when Bluetooth hardware is absent). | |
| Intelligent Navigation | Learn driving history | Toggle recording and history-dependent assistance (default On). | Toggle. |
| Intelligent Navigation | Navigation autonomy | Cycle Manual, Assisted and Intelligent (default). | Cycle. |
| Intelligent Navigation | Destination suggestions | Toggle learned destination suggestions (default On). | Toggle. |
| Intelligent Navigation | Intelligent diversions | Toggle historical traffic and learned route alternatives (default On). | Toggle. |
| Intelligent Navigation | Automatic destinations | Toggle automatic destination guidance in Intelligent mode (default On). | Toggle. |
| Intelligent Navigation | Automatic traffic diversions | Toggle automatic traffic route changes in Intelligent mode (default On). | Toggle. |
| Intelligent Navigation | Automatic usual routes | Toggle automatic familiar-route selection in Intelligent mode (default On). | Toggle. |
| Intelligent Navigation | Clear driving history | | Open deletion confirmation. |
| System | Language | Cycle backwards or forwards. | Open the language chooser. |
| System | Trip summary | Toggle the summary at power-off (shows **Suspend** when **Fast wake** is on). | Toggle. |
| System | Clock | Set a manual UTC offset in 15-minute steps. | Toggle automatic and manual time. |
| System | Fast wake | Toggle opt-in Suspend-to-RAM at ignition-off. | Toggle. |
| System | Sleep timeout | Step the automatic deep-sleep power-off limit (`15m`–`7d`). | Cycle quick presets (`15m`, `1h`, `6h`, `12h`, `1d`, `3d`, `7d`). |
| System | Debug log | Toggle on or off. | Toggle. |
| System | GPS date offset | Adjust individual days. | Apply or clear the +7,168-day rollover offset. |

To check the running version, use **Sync from Car** in Link after a cold start.

In **Personalisation**, choose Factory default, Clio Orange, Megane Ivory, Scenic Aqua or Laguna Silver separately for Day and Night or open **HUD Colours** while parked. Just below it, [Map colours](docs/personalisation.md#map-colours) lets you keep the original map, match your theme or customise ten colours for Day and Night.
The sample clock and **Trip** underline show the selected Day or Night palette
as you adjust it.
Choose **Keep colours** to apply your edits. The parked map redraws automatically when the appearance changes. Open **Saved themes** to store up
to eight independent palettes in numbered slots. Link supports up to eight
named themes, previews and backups. The active palette syncs between devices;
the saved collections remain local. [Personalisation and sync](docs/personalisation.md)

### Naming keyboard and dialogs

- In **Rename**, the **direction pad** moves between characters and actions.
  **OK** types the highlighted character or activates the highlighted action,
  including character pages, the language chooser and Save (or Next when naming
  a coordinate destination). Horizontal navigation wraps each row; vertical
  navigation wraps through the character grid and toolbar. Numbers and punctuation
  have their own mode. The **left soft key**
  deletes, the **right soft key** inserts a space, and **BACK** returns to the
  previous page without saving (or to longitude with the coordinate name retained). In the language chooser, **Up / Down** moves one language,
  **Left / Right** jumps six, both directions wrap, **OK** selects, and **BACK**
  closes the chooser. See [language-specific input](locales/README.md#favourite-keyboard).
- In option dialogs, **Up / Left** selects the previous option and **Down / Right**
  selects the next one. Choices wrap at the ends. In Yes/No dialogs, use
  **Left / Right**. **OK** confirms,
  and **BACK** dismisses ordinary dialogs. Menu action lists use **Up / Down**;
  their Yes/No confirmations still use **Left / Right**. At the saved-trip resume prompt, choose
  an option and confirm with **OK**. At arrival, **OK** continues from a stop or
  finishes the trip. The arrival countdown can also complete that step.

## UI previews

The main README includes four [Intelligent Navigation previews](../README.md#intelligent-navigation-20):
automatic destination guidance and onboarding, passive traffic diversion, passive
usual-route choice, and timed invitations with familiar stops and fuel. Other sections cover [navigation](../README.md#navigation), [Bluetooth music](../README.md#bluetooth-music-and-radio), [calls and messages](../README.md#phone-and-messages) and [personalisation](../README.md#personalisation).
See the [capture index](docs/demo/README.md) for sample inputs and regeneration
instructions. Intelligent Navigation demonstrations use controlled history and
simulated driving observations; they are not field measurements of accuracy.

## Contents and validation

| Folder | Purpose |
|---|---|
| `card-template/` | Default bootstrap scripts, preferences and legacy helpers used by the clean installer |
| `navigation-builder/` | One-PBF builder, atlas tools, profiles, fonts and timezone data |
| `clio843/src/` | Freestanding ARMv4T runtime and vendored text engines |
| `tools/`, `tests/`, `docs/` | Build tools, tests and essential documentation |

This is the single canonical Global edition. See
[BUILDING.md](BUILDING.md) and [third-party notices](THIRD_PARTY_NOTICES.md).

Host tests cover routing across regional packs, native UI and text, camera and
speed evidence, clock transitions, installation and rollback, audio, controller
input, Intelligent Navigation migration and acknowledgement, passive branch
adoption and undo. See [BUILDING.md](BUILDING.md) for the verification commands.
Navigation bundles must pass their checks before installation. Host fixtures do
not establish complete country-scale coverage. Geographic metadata is not a legal
boundary survey; Auto units retain a manual override. Dateline-spanning or
planet extracts and latitudes beyond ±85° remain unsupported.

**Vehicle validation remains open:** boot, Fast wake, controller input, AUX/radio,
Bluetooth, actual frame timing, memory and real-world intelligent navigation
performance require the head unit. The legacy `focusd`/embedded AUX helpers
remain binary-only; see [source status](docs/source-status.md).

For desktop-specific installation steps, see the root [README](../README.md)
and [Windows setup](../WINDOWS.md). Windows uses the same installer inside WSL.

### Shared status notifications

GPS and map states, route updates, audio metadata, volume and action feedback
share the animated status pill. Ordinary messages wait for space and display for
about four seconds; unchanged states are not repeated and resolved states cancel
stale messages. Menus share the same notification timers and appearance. Text
uses neutral theme ink for information, green for confirmations, amber for
warnings and red for errors.

Timed intelligent invitations use a numeric seconds countdown and passive route
choices use a distance-to-fork label. Neither uses a playback-style progress
bar. In BT CTRL, the thin bar above the transport symbols shows track position
only, freezes when paused and hides when duration is unknown. It is not a seek
control. Route calculation and camera approach/zone indicators retain their own
progress displays.

### Frame scheduling

The map targets 10 FPS normally; HUD and prepared transitions target 20 FPS.
Initial routing and rerouting cap the entire display at 5 FPS so routing can use
more CPU time. GPS, input and audio continue running. HUD/menu transitions take
priority over camera transitions; the camera resumes from the displayed pose.
Unchanged screens hold their last image, and supported framebuffer drivers can
receive only the changed overlay rows.

Frosted glass surfaces use a bounded backdrop blur and fixed screen-anchored
RGB565 dithering; text and symbols are drawn afterwards. Popups and scrollbars
share the HUD's animation clock. Explore rotation targets a 500 ms transition.
Routing uses cooperative deadline slices of at most 5 ms outside calculation.

These are scheduling targets, not measured frame rates on the 400 MHz head unit.
Slow SD reads or drawing may delay presentation. Enable Debug for five-second
`FRAME 5S` summaries in `state.log`, including map and overlay scheduling,
drawing/routing times, lateness and `RSS_KB`/`FREE_KB` telemetry.

### Radio and Bluetooth source selection

CD is presented as BT. AUX stays wired AUX with or without a connected phone;
FM/MW/LW retain their radio labels and disable Bluetooth PCM output. When no valid
live radio source can be read, BT is the independent default source: output,
metadata and playback progress are available, and BT CTRL requires a connected
phone. A later valid radio source takes priority. This fallback also applies at
startup before a live source arrives; it does not classify the radio as incompatible.

Cached radio/volume values are hidden. Neither an unknown volume nor a saved
volume determines whether Bluetooth may play. The vehicle's physical controls
handle volume; ClioPlay has no software volume adjustment. Renault's
[Carminat handbook, printed pages 5 and 16](https://www.user-manual.renault.com/sites/renault/files/Carminat-Tom-Tom-NX947_ENG.pdf)
describes radio displays and guidance-volume controls, not universal mixer
compatibility. Independent playback, mute response and coexistence with factory
Bluetooth require vehicle testing.

### Decimal-degree destinations

Open **MAP → More → Coordinates** to enter latitude and longitude.
While navigating, open **MAP → Trip → Add stop → More → Coordinates** to add
a coordinate as a stop. Arrow keys or console knob rotation select among 13 keys;
**OK** presses the highlighted key. The bottom-left column contains two half-width
keys: **±** toggles the sign and **.** inserts the decimal separator. **0** is in
the middle and **Next** is at bottom right.

The left soft key deletes the last character; the right soft key cycles between
latitude and longitude, wrapping in both directions. Select **Next** to validate
both fields and open optional naming. An invalid or empty field is selected and
its warning shown above the keypad; nothing is saved. **BACK** returns to the
previous screen (MAP, or Review while editing) without applying
the draft. Reopening a new coordinate entry starts with empty fields.

On the name keyboard, the right soft key inserts a space and **Next** opens
Review. BACK from naming returns to the coordinate sheet with the draft name
retained. Review offers the route/stop action, Edit coordinates, Edit name and
Cancel; backing out of Edit coordinates restores the prior review values. MAP/MENU
leave without saving. No saved places or itinerary targets change until confirmation.

Latitude accepts −90…90 and longitude −180…180; minus means south/west. Use `.`
for decimal points in every interface language. Up to seven fractional digits
can be entered; the router stores five-decimal coordinates after checking the
exact geographic bounds. An empty name becomes the coordinate pair; names have
a 40-character Unicode limit. Existing saved places are retained. Coordinate
entry does not expand map coverage, and normal routing errors still apply.

Phone destinations wait while this editor is open. Explicit coordinate
confirmation takes precedence over a phone destination received during entry;
cancelling leaves the received destination available to the existing phone flow.

### Data compatibility

Current saved places use CLP2. Trips use CTR5 with support for reading CTR4;
older unsupported formats are left on disk. Current maps use CPM5, CPR2 version
5 and matching QAD7, and the installer accepts version-2 navigation/atlas
manifests. Rebuild incompatible navigation packs before use. See
[update compatibility](docs/updating.md#4-compatibility) and the
[Intelligent Navigation guide](docs/intelligent-navigation.md) for learned-data
formats and migration behaviour.

## Settings controls

Use **Up / Down** to choose a row, **Left / Right** to adjust values, and **OK**
to toggle switches, open sub-pages or run shortcuts.
Day/Night brightness is adjusted with Left/Right; OK resets Day/Night contrast.
For a custom day/night schedule, OK switches between hours and minutes.
For Sleep timeout, OK advances to the next preset (15 min, 1 h, 6 h, 12 h,
1 day, 3 days, 7 days). Under System → GPS date offset, OK applies the
standard +1,024-week correction when off, or clears the current offset.
Left/right adjusts individual days. The GPS correction remains stored across
restarts and does not change raw learning timestamps.
