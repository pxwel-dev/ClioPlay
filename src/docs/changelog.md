# Changelog

## Version 6.6.0 - R.S. Sport numerals, live sprint times and theme-adapted gauges

- **R.S. Sport instrument numerals** add an optional motorsport numeral style under **Settings → Display → Numerals** (**Standard** or **R.S. Sport**). It applies to every built-in and custom Day or Night cabin theme across the speedometer, clock (with theme-adapted accent seconds, including Laguna Silver’s crimson needle accent), `ETA+` time, trip metrics, weather temperature, compass heading and Driving dynamics, while keeping `ETA+`, road names, speed-limit roundels, `--` placeholders and labels upright. Full-dash speed graduations step up to a bolder weight when enabled.
- **Driving dynamics Page 2 (Live Sprint Times & Max Cornering):** press **Up / Down** inside the Driving dynamics widget to switch between the thirty-second G-force graph (Page 1) and live in-memory session best sprint times (`0–30`, `0–60`, `30–50`, `50–70 mph` or `0–50`, `0–100`, `50–80`, `80–110 km/h`) plus `Max cornering` (`~0.xx g`), working independently of driving history.
- **Theme-adapted speed scale overlays:** added crisp contrasting casings and per-theme colours across all five built-in Day and Night cabins as well as custom palettes—keeping the two-second speed-trend arrow unmistakable on neutral silver/graphite rails (Laguna Silver), switching the upcoming lower-limit target band, marker and `▼` reduction pill to complementary sky-cyan/cerulean on warm orange and yellow themes (Clio Orange, Megane Ivory), and enlarging the average-speed camera pin into a high-contrast faceted diamond across all three rail sizes.
- **Vertically centred multi-page indicators:** vertical page dots on multi-page dashboard widgets now stay centred in the card across every widget height and layout.
- **Updated all 18 head-unit languages** for the new Display and Driving dynamics strings.

## Version 6.5.0 - Driving Intelligence

- **Driving dynamics** learns from completed journeys with driving history enabled. Review acceleration, braking, stops, stop-start travel, steady cruising and sustained cornering estimates in ClioPlay Link. On the dashboard, the live graph expands to a thirty-second full-width window with colour-tinted live readout, auto-scaled corner g labels, ten-second vertical time gridlines and a single live-sample dot, working independently of driving history.
- **Adaptive speedometer scale** upgrades all bar sizes with clean 5/10/20-unit graduations, dimmed unreached ticks, red overspeed scale labels, an amber upcoming lower-limit target marker and rail band, a live average-speed camera diamond pin, and a two-second predictive speed-trend arrow on full-width bars.
- **Smoothest** highlights a familiar route with fewer interruptions in Trips Preview. Turn it on in **MAP → More** or **Route options** to favour that route when starting a new journey. It is off by default.
- **ETA+** tests recurring delays against later drives before applying a correction. Existing live and forecast adjustments retain priority. Repeated queueing can corroborate historical traffic warnings.
- **Sync from Car** transfers driving profiles, force distributions, comparisons by road and speed, forecast conditions, weekly and monthly trends and estimated speed intervals. In **Places → Recent**, tap the pulse icon to see a scanned trip’s figures and compare previous drives between the same places.
- **GPS limitations** apply. Timings and sustained turns are estimates from roughly one observation per second. Review them while parked.

## Version 6.4.1 - Dashboard flicker fixes

- **Driving dynamics** keeps the oldest point connected as it scrolls off the left edge. The graph moves smoothly between GPS readings, including when the scale changes or Bluetooth music is playing.
- **Suggested trip** stays in front of the current widget while you review a destination. The widget returns when you dismiss the suggestion or its timer runs out.

## Version 6.4.0 - Driving dynamics

- **Driving dynamics** follows Trip computer by default, including on existing installations with a custom widget order. Hide or move it under **Settings → Dashboard → Widgets → Dynamics**.
- The gauge shows the change in GPS speed over about one second, in g. A smooth ten-second curve joins the GPS readings without adding peaks. The lower row keeps the strongest acceleration and braking intervals for the trip. Missing fixes clear live readings. The widget keeps its own readings in memory only.
- Split and Dashboard Only adapt to the space left by guidance and music. Full Map keeps its existing layout. Return to the dashboard to see the latest readings.
- **Precision Explore** adjusts the crosshair by one coordinate step (0.00001°) per joystick tap at maximum zoom. Zoom out one level to resume normal panning. Press **OK** to use the exact point you picked.
- **Trips Preview** uses the highlighted route’s duration for the destination arrival clock and weather forecast. If the personalised estimate expires, the route tile and arrival clock fall back together. Route ranking, guidance and the confirmed itinerary are unchanged.

## Version 6.3.0 - Smarter arrivals, instant responsiveness and cleaner wake

- **Live arrival detection & journey boundary trimming:** detects when a drive finishes while ignition stays on, trims stationary parked tails cleanly back to the arrival anchor (and trims ≥ 45 s parked tails at shutdown), prevents parked time from polluting traffic learning or ETA+, and starts a fresh logical journey automatically if you drive off again under continuous power. Offline `tools/replay_history.py` mirrors the same boundary and road-class thresholds.
- **Road-class & context arrival policy with `Trip check` (`Still on this trip?`):** confirms arrival silently after 3 minutes at a final guided destination, saved Favourite, familiar destination (≥ 2 visits), learned parking spot, mapped Parking POI or service/car-park road (`cls == 7`). On unfamiliar roads (`cls 3–6`) and intermediate waypoints (after 5 minutes motionless) or motorways/trunk roads (`cls 1–2`, after 8 minutes motionless), ClioPlay automatically opens half-dash with a 60-second **Still on this trip?** card offering **Finished driving** (pre-selected default, auto-finishing at 0 s or ignition off), **Temporary stop** (keeps the journey unbroken for +10 minutes and disarms open road traversals so personal stops never skew ETA+/traffic), and **Stuck in traffic** (keeps the journey unbroken for +10 minutes with open road traversals armed). Resuming movement cancels the prompt silently.
- **Active phone call temporary handoff:** when **Still on this trip?** appears during an ongoing call (`CALL_ACTIVE`), the call card yields the Dashboard bay and moves cleanly into the centred top **In call** status pill without changing manual minimisation, returning automatically once you choose an option or drive off. Incoming rings (`CALL_RING`) always take priority.
- **Multi-trip powered-session Trip Summary:** still shows a single end-of-session **Trip summary** at shutdown or standby, totalling distance, driving duration, overall average speed and peak top speed across all completed trips in that powered session (`N trips · Destination`) while preserving individual drives and `TLV 0x05` deduplication in ClioPlay Link QR sync.
- **Bounded `A6` global shrinkage:** caps cross-class global prior weight (`w0 ≤ 4`, class prior `4`) so unseen road classes such as motorways remain close to legal base speeds instead of inheriting urban slow-road bias, with zero storage format changes and seamless upgrades.
- **Cleaner Fast wake & GPS lock continuity:** clears stale Bluetooth playback state and temporary metadata before suspend/resume so phantom Now Playing cards never flash on wake, holds the last parked GPS lock across startup/wake for up to 30 seconds until a fresh fix locks, and reopens the GPS FIFO every 1 second during startup.
- **Global instant UI selection highlights:** selection highlights across Trips Preview, Menus/Settings, Dashboard widgets, Suggestion cards and Popups now paint immediately on Frame 1 alongside immediate input presentation and map-redraw deferral for crisp remote and console responsiveness while keeping smooth transition animations intact.
- **Re-styled centred Split notifications:** balanced horizontal centring across single-line, two-line, wrapped, media, icon, tagged and progress-bar status notifications and guidance banners in Split mode.
- **Updated all 18 head-unit languages** for the new Trip check and multi-trip summary strings.

## Version 6.2.1 - Transitions, boot glow and faster Link sync

- Morphed the free-driving speed pill smoothly between Full Map and Split as one unified glass surface, fading the divider and street/Distance/Altitude half cleanly inside the opening glass while coordinating the Full Map road-name pill fade without overlap or flicker.
- Centred notifications and guidance notices at the top-middle of the map card in Split, gliding smoothly to the outer corner opposite the clock when expanding to Full Map.
- Fixed Wide → Balanced map width resizing so the clock, Settings/widget column, map card seam and speed pill animate smoothly in both directions.
- Animated the Dashboard Only speed card expansion and scale transition cleanly as a secondary manoeuvre or camera alert clears, avoiding instant jumps or ghosted overlays.
- Refined the boot splash glow across all five built-in Day and Night themes (cold boot and Fast Wake) with a subtler radial quadratic falloff that stays cleanly inside the 272 px screen bounds on RGB565 LCDs.
- Improved Bluetooth CLP3 sync responsiveness by polling non-modal control packets (`V`, `H`, `Q`) on the 33 ms input tick in `clio040` and tightening `clioa2dp` weather-burst metadata polling (100 ms, including `I3`/`K3` probes) and ACK wake latency (10 ms).

## Version 6.2.0 - Driving layouts and speedometer

- Split keeps the live map in one full-height rounded card. Notices appear opposite the clock. Speed, turns, camera warnings, signs and lanes share the lower edge.
- Double BACK opens Dashboard Only. Live instruments replace the map while the clock, widgets, calls and media stay available. Press BACK once to return to Split.
- Both views open Trips and Settings. The map expands to Full Map or Trips from its current side.
- Upcoming Turns starts after the manoeuvres already shown in the driving instructions. Long street names can wrap onto two lines in Split.
- The speedometer adds an adaptive scale, a confirmed limit marker and a numerical overspeed difference. Speed and limit share a centreline in all three views. Dashboard Only places the unit between the readings. Split and Full Map show it below the speed, alongside the compact scale.
- Aligned the Full Map road name pill flush with the bottom edge of the speed and turn pills.
- Dashboard Only keeps the current road above the destination during guidance. Notifications appear centred in the destination row, with volume alongside the active notice.
- Docked menus and incoming calls leave the driving instruments in place on either side of the screen.
- An amber down arrow previews a lower limit on a clear continuation. During navigation the route must also follow that road.
- Paired camera sections use GPS sample times and retain fractional metres between fixes. The average appears after the first two seconds of continuous readings.
- Refined all dashboard widgets (GPS, Weather, Quick Go / Upcoming turns, Drive Intel / Route Intel, Trip computer, Nearby and Phone) and suggestion cards across Balanced and Wide map widths with or without an active journey or music player: proportional Weather reading columns prevent truncation in Wide mode, GPS page 2 removes stray top dividers and respects page-indicator margins, Drive Intel and Driving profile fit narrow headers and labels cleanly, Trip computer uses compact moving/stopped durations in Wide mode, Last trip balances its rows across all heights, and Phone gives Favourites / Recents tabs and contact numbers extra horizontal room.
- On the Mac simulator, press D to start guidance, then F to keep driving without a route. Press V with guidance off to try the B5158 limit change.

## Version 6.1.0 - Guidance, widgets and map colours

- Motorway signs use the cabin glass and accent colours, keeping the regional road shield. A camera warning takes the same space, then returns it to a still-relevant sign. Lane guidance stays visible.
- The dashboard leaves immediate turns in the driving row. New suggestions wait through close turns and camera alerts. The map moves one level closer for junctions, with earlier framing for forks, roundabouts and closely spaced turns.
- Move widgets with the soft keys under **Settings → Dashboard → Widgets**. Hidden and disconnected widgets keep their places.
- Along Route shows estimated extra driving minutes for fuel, parking and hospitals when both legs can be calculated locally. Adding a stop uses the same itinerary leg as its estimate.
- Weather shows the age of the local forecast. Route Intel separates learned pace and time spread from diversion savings, with a qualitative risk indicator.
- Lists and tabs follow rapid inputs. The call timer and transfer counts update in place. Hourly forecasts keep the weather icons without coloured underlines.
- Trips keeps the current route visible while alternatives load. Incoming calls open with both controls visible. Trip summary glass sweeps across the map before the figures appear.
- Alternate routes and roads with expected heavy traffic have distinct Day and Night colours. Edit both on the car or in Link. Previously saved palettes get matching defaults.

## Version 6.0.4 - Route Trail Precision & Cleaner Diversion Map

- Fixed route-trail snapping at junctions and fork divergence: route adherence and progress now prefer the closest heading-aligned segment, keep corner vertices until turns are actually reached, and lock the original route origin to its fork vertex while turning onto a passive diversion or usual-route branch instead of rubber-banding across the map.
- Removed the redundant floating on-map `Save ~X min` / `Similar journey time` badge from traffic diversion and usual-route forks; the dashed alternate line and fork/rejoin ring dots stay on the map while the saving and live distance countdown remain cleanly in the top status pill (and **Route Intel**).
- Updated the README with descriptions beneath every gallery recording and refreshed the traffic diversion, usual route and familiar stops/parking demonstrations.

## Version 6.0.3 - Intelligent Navigation for Dashboard & Full Map

- Unified all timed Intelligent Navigation suggestion reviews (suggested destinations, usual parking, usual stops and frequent places) inside the main **Dashboard** widget slot while keeping **Now Playing** intact below whenever music is playing.
- Added animated **Start**, **Preview** and **Dismiss** controls for route suggestions (and **Yes / No** for frequent places) with smooth card enter/exit transitions, gliding focus highlights, and a continuous countdown progress bar; **Left / Right** remain dedicated to Bluetooth track skipping, and **BACK** or soft keys dismiss the card early without rejecting the candidate.
- Updated **Full Map** to show a compact, full-width **BACK to review** top-corner pill that hands off smoothly into the Dashboard suggestion card (with a review timer grace window) so **OK** is never hijacked from Bluetooth play/pause.
- Aligned **Route Intel** footer priority with its **OK** action so active traffic, parking and stop offers always take priority over passive notices, and restored Intelligent Navigation showcase recordings and documentation for the v6.0 layout.

## Version 6.0.2 - Link settings sync

- Fixed Bluetooth settings sync (`Settings v6`, 24-byte `CLP3:P` packets) in `clioa2dp` so changes made in ClioPlay Link apply to the car without timing out.

## Version 6.0.1 - Phone pairing

- Fixed a jump when opening **Pair new phone**. The QR code stays in the Bluetooth menu column and remains in place when the phone connects.

## Version 6.0.0 - Dashboard, Full Map and ClioPlay Link

- Added Drive Intel and Route Intel with traffic probability, ETA+ confidence and a journey breakdown. Nearby places can become an extra stop or a new route.
- Updated Link with dashboard and guidance settings, three theme previews and the option to make any stop the destination.
- Redesigned all five startup instruments around a solid ClioPlay mark that keeps a uniform colour throughout the sweep. Scenic Aqua now lights a fixed scale along the curved digital cluster.
- Unified map point selection in the compact Explore action bar, including adding a stop and replacing the destination.
- Added signed full and differential updates from standard v5.0.2 through v5.3.4.
- Replaced the two driving interfaces with a single themed dashboard. The exposed map follows the car as the widget column opens, closes or changes sides.
- Added a compact Full Map clock, journey details, animated road names and shared space for lane guidance, signs, camera alerts and turns.
- Integrated Trips, Settings, call controls, pairing, optical sync and notifications. MENU closes Trips and opens Settings over the original driving view. Closing Settings keeps that view.
- Moved **Waiting for GPS** to the notification corner. The GPS widget shows reception and available trip readings while waiting for a fix.
- Kept recent calls in memory for the approved connection. After a call the phone supplies small pages until ClioPlay finds the existing history. Opening the same list again reuses it.
- Hid the Bluetooth player during a ClioPlay Link transfer until music metadata returns.
- Active trips now resume after any length of time on both cold start and Fast Wake. A stop you already reached advances to the next leg.
- Added **Settings → Dashboard → Now Playing** with Widget and Status options. The 52-pixel player scrolls long titles and artists. Bluetooth controls remain available in either mode and Full Map uses Status.
- Combined volume, source and short updates in one animated glass pill. Idle Trips shares the pill. Incoming calls during route review open the dashboard caller controls.
- Animated playback indicators, skip feedback, playback bars and phone highlights across all motion settings. Between model updates, playback can repaint only its changing controls.
- Filtered brief power changes before showing a trip summary. Fast Wake replays the cold-start sweep on built-in themes.
- Added GPS, Weather, Quick Go, Drive Intel, Trip computer, Nearby and Phone widgets with a compact, fixed-height player. Each widget has one round position marker. Reconnecting a known phone restores the paused session. FM, MW and LW share the same radio display.
- Changed the controls. Soft keys step through Nearby categories and Phone lists before moving to the next widget. Left and Right change tracks, and OK follows the current action. From Full Map either soft key returns to the same widget.
- Prepared Trips and overlay frames ahead of playback. Moving route maps update separately and menu steps can interrupt transitions. Existing maps and driving history can be kept through a software-only update.

## Version 5.3.4 - Dial-face startup lockup, refined cabin themes and balanced pace learning

- Place the ClioPlay icon and wordmark behind the sweeping needle on Factory default, Clio Orange and Laguna Silver startup dials, adding a central pivot cap and subtle needle shadow so the branding sits as part of the instrument face.
- Resize and centre the icon (`52 px`) and wordmark (`24 px`) as one unified lockup across all five built-in themes (including Megane Ivory and Scenic Aqua) and custom palettes.
- Refine all four Renault cabin UI and map palettes for clearer visual separation and OEM fidelity (upgrading saved v5.3.3 selections automatically): **Clio Orange** (warm copper-espresso glass and fiery tangerine-orange), **Megane Ivory** (neutral matte carbon, champagne-ivory and bright Renault Sport yellow), **Scenic Aqua** (crisp glacier-white TFT text with luminous cyan and cohesive oceanic map colours) and **Laguna Silver** (brushed satin silver, obsidian-graphite glass, pure white LEDs and crimson needle highlights).
- Weight within-journey road-pace observations by nominal segment duration (`sum(actual) / sum(base)`) with a `4×` single-arc outlier cap so one short stopped junction or car-park segment no longer skews an entire road class, while keeping existing learning history and the `2×` ETA ceiling intact.
- Companion ClioPlay Link update shows the applied ETA pace on each road type, scales pace bars cleanly across slower speeds, and reveals the uncapped recorded pace alongside any `2×` limit status when expanded.

## Version 5.3.3 - Cabin themes

- Select Day and Night themes independently in Personalisation, keeping Factory default alongside four Renault cabin themes: Clio Orange, Megane Ivory, Scenic Aqua and Laguna Silver.
- Give all five built-in themes Renault-inspired central instrument startup artwork with a 600 ms SD startup sweep before the map fade: Factory default and Clio Orange use a central Clio analogue dial with a full-length tapered red needle, Laguna Silver uses a central double-bezel dial with a full-length red needle, Megane Ivory lights a segmented ring and Scenic Aqua lights a wide half-dial.
- Use a pure white Day map background (keeping roads and features distinct) and a matching white Day startup screen with a white vehicle icon across all built-in themes.
- Match the map and boot artwork to each period. Retired presets from earlier releases reset automatically to Factory default, while custom palettes and map overrides remain readable.
- Atomically update the SD card's `ttn` launcher alongside `clio843/cliospl` after a promoted Bluetooth update so older cards run the startup dial sweep from the next cold start.

## Version 5.3.2 - Calls, message previews and startup themes

- Remove the beta label from opt-in calling after in-car validation of the battery-powered BOYA BY-M1 through RCA.
- Distinguish incoming messages with a speech bubble, accented sender and separate preview text, including while navigating or playing music.
- Match the startup screen to the active Day or Night theme and custom HUD colours.
- Organise the README by task and give phone features their own chapter in the Link guide.

## Version 5.3.1 - Frosted glass

- Use Factory’s day and night glass settings for all presets and custom themes.
- Adjust **Settings → Personalisation → Frosted glass** with Left, Right or OK. The choice applies across themes and survives a restart.

## Version 5.3.0 - Road guidance

- Fit menus to translated labels and values, with centred transitions between widths.
- Let Trips finish opening before calculating. Pause the search during the return to Navigation and use the same loading animation in both views.
- Keep the trip and retry automatically when no road or connected route can be found. Wait for GPS when the fix is lost.
- Read lane and sign records by directed road segment ID. Existing matching CPG1 map files work without a rebuild.
- Recognise shallow signed forks on major roads, including exits and continuing lanes. Keep the existing turn threshold for ordinary bends.
- Show a distance countdown and keep major-road signs visible until the junction by default. Camera alerts take priority.
- Add **Settings → Navigation → Road guidance** with separate controls for signs, lanes, free driving, sign duration and advance warning.
- Show numbered exits and neutral lane arrows during free driving when the current carriageway and exit can be identified.
- Replace the motorway preview with a calculated Fenham to Metrocentre route approaching A1 junction 71.

## Version 5.2.2 - Reverse camera and settings controls

- [#36](https://github.com/pxwel-dev/ClioPlay/issues/36) Correct the factory camera signal polarity and switch the video source back to navigation on release. Pause normal framebuffer updates while the camera owns the screen. Debug logging now records timed transitions, source selection and redraw results.

- Request higher Bluetooth audio priority (nice -4) to reduce music stuttering.
- Keep the selected clock-side widget visible as it closes with the soft key.
- Clear skies show a crescent moon during solar night. Hourly and arrival icons use the forecast time and location.
- [Discussion #31](https://github.com/pxwel-dev/ClioPlay/discussions/31) Add **Settings → System → Reverse knob** for armrest consoles that scroll backwards, including the reported Laguna III.
- Use Left or Right on values marked with chevrons, including Bluetooth, Phone and the Map colours mode. OK still opens the map editor. Reset this palette now requires OK.
- Standard v5.2.1, v5.2.0 and v5.1.4 support full and changes-only Bluetooth updates.

## Version 5.2.1 - Reverse camera and Windows map builder

- [#36](https://github.com/pxwel-dev/ClioPlay/issues/36) Restore the display when the factory reversing camera returns control. ClioPlay checks the visible framebuffer page, restores brightness and repaints the whole screen, with two delayed retries.
- [#37](https://github.com/pxwel-dev/ClioPlay/issues/37) Handle uppercase `.EXE` paths for osmium in both map and route builds. Windows now uses a native file lock for the shared coastline cache. Download the new desktop ZIP for the builder.
- Standard v5.2.0 and v5.1.4 installations can receive the display fix through Link.

## Version 5.2.0 - Phone, fast wake and route colours

- First release with two-way hands-free calling on compatible Carminat units. Connect a powered line-level microphone to the car’s AUX input and choose **Settings → Phone → Car call audio → RCA / AUX mic**. Calls remain opt-in and default to **Phone only**.
- Added automatic hardware gain, adjustable digital gain, echo cancellation and noise suppression. Microphone buffering and timed retries help keep speech continuous during Bluetooth delays.
- Restart Focus on fast wake and check the vehicle service after stock resume. The signed runtime now installs the matching fast-wake helper in RAM. Standard v5.1.4 supports both full and changes-only Bluetooth updates.
- Dial from the Recent calls widget after Favourites. Message alerts show a sender and preview when available.
- Match future legs to each built-in theme or edit Future route colours on Carminat or Link.

## Version 5.1.4 - Compact under-clock call widget and Bluetooth splash refresh

- Remove the duplicate **In call** status row whenever the Phone widget is already showing the active call.
- Pressing **Down** on the main active-call Phone widget (outside **OK: Actions**) or closing the widget compacts it into a single-line **In call | 0:00** strip underneath the clock. Press **Down** or the clock-side soft key again to expand back to full size.
- While Weather or GPS occupies the clock widget or a menu is open, **In call | 0:00** remains visible in the status corner without blinking.
- After a Bluetooth trial boot promotes to active, ClioPlay now atomically updates the SD card's `cliospl` boot splash binary (verified by SHA-256) so older SD cards stop showing a stale version on subsequent cold starts.

## Version 5.1.3 - Stable widget headers, call status and update confirmation

- Keep weather, temperature and the clock divider steady when a menu collapses an open widget.
- Show **In call** and the live timer on one line alongside ETA, BT CTRL and other notices. The digits update without fading.
- Remove the version footer from Settings and reduce the height of the panel.
- Show the saved version on the update screen and confirm the running version after a successful Bluetooth trial boot. Link distinguishes a sent package from a confirmed installation. Use **Sync from Car** after a cold start.

## Version 5.1.2 - Phone audio, local forecasts and theme colours

- **Phone only** requests a one-way audio handoff while keeping call controls available during and after the call. Some phones may still require manual audio selection.
- Updated Link sends local hourly forecasts with **Sync to Car**, including when no destination is selected. Keep Link open and allow location access for local coverage.
- POI icons on the map and in menus, GPS and weather widgets, and the speed limit inset now follow Day and Night HUD colours. Warning colours remain distinct.

## Version 5.1.1 - Phone sync and parked map colour fixes

- Fixed a Bluetooth connection failure that could leave contacts and recent calls showing **Sync failed** and call controls unavailable even when music worked. The receiver now waits for pending connections and uses the 12-byte RFCOMM address required by Carminat. An iPhone owner confirmed the fix in the car. Calls remain an opt-in beta with audio on the phone.
- Fixed the parked map keeping its previous colours until Trips Preview opened. Applying an appearance now redraws the map even if Day or Night stays the same.
- Standard v5.0.2, v5.0.3 and v5.1.0 installations can use Link's signed Bluetooth update. Sync from Car first. Use the desktop ZIP for earlier versions and other variants.

## Version 5.1.0 - Map colours and Phone controls

- Choose Match theme, Original or Custom in Map colours, directly below HUD Colours. Preview nine colours for Day and Night on Carminat or in Link. Saved themes and appearance sync include the map settings.
- **Phone controls are an opt-in beta.** Open Settings → Phone → Calls (beta) on Bluetooth-equipped units to dial favourites, answer, decline and end calls. Enable contact sharing separately for contacts and recent calls. Voice audio uses the phone. You may need to select the handset or speaker manually.
- Existing appearances now match the map automatically. Choose Personalisation → Map colours → Original to keep the previous map.
- Standard v5.0.2 and v5.0.3 installations can use Link's signed Bluetooth update. Sync from Car first. Use the desktop ZIP for earlier versions and other variants. Upgrading from v5.0.2 archives legacy journeys once. The ZIP includes the optional migration tool.
- Centre menu selections and reduce the size of the version label in Settings.

## Version 5.0.3 - Fresh learning and optional history migration

- Archive legacy driving data once after either update path. Start fresh or use `migrate_legacy_driving_history.py` from the release ZIP to merge journeys and optionally estimate road pace from GPS and the installed maps.
- Use short SD filenames for the companion model and rotated log. Recover complete pending model writes after a restart.
- Sync unique drive counts, coverage and skipped records to Link. No raw GPS samples are added to sync.

## Version 5.0.2 - Instant forecast recovery and Bluetooth updater fixes

- Saved forecasts now appear immediately on cold boot and Fast wake using the hardware RTC and the last saved GPS location, then transition seamlessly to live GPS as soon as a fix locks. Forecasts older than 24 hours show **Forecast expired** from the first frame instead of waiting for GPS or showing stale weather.
- Fixed the forecast clock checkpoint temporary filename (`wxc.tmp`) so the clock reference saves cleanly on the Carminat's strict 8.3 SD filesystem.
- Fixed Bluetooth OTA marker filenames (`ota.nxt`, `ota.try`, `ota.cur`, `ota.tmp`) for strict 8.3 SD compatibility, hardened chunked SD read/write staging with watchdog feeding, and kept remote HID discovery active during the update screen so a sleeping TomTom remote wakes cleanly to confirm or cancel.
- Requires a one-time desktop SD-card update (to update both `ttn` and `clio040`) before future Bluetooth runtime updates can complete on the head unit.

## Version 5.0.1 - Forecast recovery, HUD controls and faster QR sync

- After a cold start or Fast wake, fresh GPS readings restore the remaining local forecast. Sync once after upgrading. Restarting never extends the original 24-hour window.
- The remote and console soft keys now follow **Top pill order** on the driving map. With **Clock left**, left opens Weather / GPS and right opens BT CTRL. Explore zoom and keyboard controls stay fixed.
- **Sync from Car** requests each missing QR frame immediately in the updated Link app. The Carminat checks for requests more frequently during scans.
- Compatible with existing maps and settings. Use Link on an eligible v5.0.0 installation or the desktop SD updater.

## Version 5.0.0 - Intelligent Navigation 2.0 and Adaptive Weather

### Bluetooth software updates

- Added signed runtime updates from **ClioPlay Link → Car**. A paired phone can
  open the full-screen receiver while the car is stationary with a fresh GPS fix.
- Link selects a matching patch or the full runtime, tests the audio connection
  and retries missing packets. The Carminat verifies the update before asking
  for **OK** and keeps the previous runtime for recovery on a failed trial boot.
- Install the Bluetooth updater by SD first. [Walkthrough and recovery](updating.md#bluetooth-runtime-updates-from-link)

### Intelligent Navigation 2.0 and ETA+

- Added unified hierarchical road-class and nominal-duration learning (`A6`) with
  checksummed alternating storage slots, shared across compatible maps.
- Added GPS dropout traversal and probabilistic trajectory recovery (`G2C` / `G8e`)
  so brief signal gaps recover qualifying evidence without inventing missing road times.
- Added live current-journey adaptation (`J2`) and weather-conditioned pace learning (`A7`)
  feeding active personalised **ETA+** on the driving HUD and **Maps → Trip** drawer.
- Added personalised candidate route scoring and fresh single-leg Intelligent-mode starts
  when qualifying time savings and existing safety/confidence gates are met.

### Adaptive and Habitual Weather

- Added compact 24-hour `H2` / `WFC3` forecast cache (up to 16 dynamic and optional
  habitual forecast points) synced from **ClioPlay Link → Settings → Car → Weather**
  in a single **Sync to Car** gesture.
- Added an expandable top-right **Weather Panel** (`50 / 88 / 126 px`, proportioned so
  Full never collapses under lane guidance or secondary manoeuvres) toggled with
  **Right Soft**, switched with **GPS** via **Up**, and resized independently via **Down**
  (saved per widget as `wxsize` / `gpssize`): Compact (`50 px`) shows centered
  precipitation, wind and visibility telemetry with micro-icons; Medium (`88 px`) adds
  `+1h / +2h / +3h` lookahead; Full (`126 px`) adds `+4h / +5h / +6h` (or a clear
  re-sync reminder when expired, unsynced, or disabled).
- Added subtle weather-conditioned rim tinting and symmetrically inset weather icon on the
  clock pill, proactive `H2` on-road weather hazard alerts in the status pill, forecast
  temperature fallback (`~°C` when no vehicle ambient sensor is available), and Trips
  destination arrival weather (shown in the top destination pill when meaningfully different
  from current weather, and per stop in the **Trip** drawer).
- Disabling Adaptive weather in Link revokes weather-conditioned learning and clears cached
  forecasts on the next sync while preserving general driving history.

### Unified Controls, Persistent ETA+, Route Preview & ClioPlay Link

- Unified driving-map controls across the Bluetooth remote and physical Renault console:
  **Left Soft** toggles **BT CTRL**, **Right Soft** toggles the expandable **Weather / GPS**
  panel (**Up** switches views, **Down** cycles and saves each widget's size), **OK** always
  reviews timed invitations without affecting Bluetooth playback or closing BT CTRL, and
  **BACK** is dedicated to cancel/undo. Retired console-only shortcut buttons (`DEST`,
  `LIGHT`, `INFO`, `REPEAT`), D-pad Explore entry (Explore lives in **MAP → Explore**),
  manual driving zoom, Trips soft-key zoom, and learned auto-zoom.
- Added a persistent slim `27 px` top-left **ETA+** (or **ETA**) pill during active
  guidance that yields cleanly to BT CTRL, volume, weather alerts, invitations and notices.
- Improved route-alternative extraction, long-trip vector overview framing (extending Trips
  preview zoom out to national scale across multi-region atlases), **Add stop → Explore**
  navigation, and caching so **Maps → Trips** reliably offers three distinct legal route
  options and displays the complete route across both single-region and cross-region trips,
  including when entering Trips preview after phone handoff or route recalculation.
- Simplified **Settings** and onboarding: MENU root footer shows only `ClioPlay 5.0.0`,
  subpages omit control hints completely, the one-time Intelligent Navigation boot notice
  uses a single centered **Continue** button, **Learn driving history** stays strictly
  `On` / `Off`, and the **Maps → Trip** drawer header is uncluttered with high-contrast
  selected stop weather icons.
- Extended Bluetooth (`Settings v5`, 19 bytes) and QR (`TLV 0x0e` 8 bytes, optional
  `TLV 0x0f`) sync so Day/Night brightness & contrast, all four camera alert modes, Clock
  offset, Fast wake, Sleep timeout, all seven **Intelligent Navigation** settings, and
  per-road-class cold (`≤3°C`) pace impact stay in sync between Carminat and ClioPlay Link,
  while keeping v4.x backward compatibility.
- Updated all 18 interface languages and regenerated demo GIFs.

Software-only update. Existing maps, settings, saved places, themes, Bluetooth
pairings and learned driving history are retained.

## Version 4.5.3 - Settings and HUD usability

- Added contextual control hints throughout Settings, including
  personalisation and saved themes.
- Standardised OK-button behaviour across toggles and option selectors.
- Made GPS rollover correction, sleep timeout presets, contrast resets,
  clock modes and custom schedule shortcuts discoverable.
- Displayed the standard GPS correction as +1024 weeks.
- Moved queued notifications below Bluetooth playback controls,
  keeping the artist information and transport controls together.
- Preserved notification priorities, colours and smooth animations.
- Updated all 18 interface languages and expanded regression coverage.

Software-only update. Existing maps, settings, themes, Bluetooth
pairings and learned driving history are retained.

## Version 4.5.2 - installer target recovery

### GPS date and time

- Added configurable GPS date correction under Settings → System.
- Added support for the 1,024-week GPS rollover affecting older Carminat TomTom receivers.
- Corrected calendar dates used by automatic timezone, daylight saving and solar day/night calculations.
- Date correction operates offline and persists across restarts, without requiring phone synchronisation.
- Existing driving history and learned navigation patterns are preserved.

### Driving Insights

- Improved consistency between Trip Summary and learned journey distance and duration measurements.
- Fixed discrepancies between headline driving statistics and recent journeys.
- Improved journey identification and duplicate detection, preventing repeated journeys to familiar destinations from being incorrectly discarded.
- Improved chronological ordering of recent drives.
- Preserved separately saved trip receipts without inflating learned driving statistics.

### ClioPlay Link

- Added support for GPS date correction received directly from the Carminat.
- Corrected historical journey date presentation following synchronisation.
- Improved driving history and trip receipt reconciliation.
- Extended the QR synchronisation protocol while maintaining backward compatibility.

### Reliability and maintenance

- Added regression coverage for GPS rollover, calendar arithmetic, journey deduplication and QR protocol compatibility.
- Added translations for the new settings across all 18 supported languages.
- Existing maps, preferences, favourites and learned driving data remain compatible with software-only updates.


## Version 4.5.1 - installer target recovery

- Improved SD-card discovery on Windows with native drive and volume queries,
  plus mounted-volume fallback on macOS and Linux.
- Manual mounted-card paths, rejection diagnostics, and local-folder export
  or update of a verified local card copy.
- Early target selection and reuse of compatible completed map builds after
  cancellation or card detection failure. FAT32, capacity, identity checks,
  confirmation, verified staging and rollback protections remain in place.
- No changes to on-device navigation, map formats or driving-history data.

## Version 4.5.0 - Intelligent Navigation 2.0

Software-only update; compatible Global navigation packs, saved trips, places,
appearance settings, Bluetooth pairings and driving history are retained.

- Intelligent Navigation is enabled by default on fresh installs and migrated
  once from legacy opt-in preferences. A stationary first-use notice explains
  local history and opens the renamed **Settings → Intelligent Navigation** tab;
  recording and history-based assistance wait for acknowledgement. Later opt-outs
  are retained. Manual, Assisted and Intelligent autonomy and independent automatic
  action switches remain available.
- Confidence-gated automatic destinations and legal traffic or familiar-route
  changes, with BACK cancellation/undo. Inferred trips do not enter Recents or
  resume storage until explicitly promoted. Calibration and voluntary route
  evidence remain local in the checksummed MNI1 model.
- Passive route choices resolve from fresh directed-road GPS observations, with
  dynamic distance to the fork, consistent rounded estimates and removal of the
  unselected overlay. No dedicated diversion confirmation screen.
- Familiar destinations, favourites, parking and stops use timed invitations
  with numeric countdowns. BT CTRL retains playback controls; physical console
  and remote BACK can review invitations. Optional stops and parking are never
  inserted automatically.
- Refreshed the preview catalogue with four Intelligent Navigation showcases
  and the updated interface, plus 18-language onboarding and native regressions.

Historical traffic is not live traffic; automatic actions require sufficient
independent evidence and calibration. See the [Intelligent Navigation guide](intelligent-navigation.md).

## Version 4.4.0 - desktop installer

- One shared desktop publication for Windows x64, macOS x64/arm64 and Linux
  x64/arm64. First-run setup uses user-installed Miniforge or compatible existing
  tools, provisions dependencies locally after approval, and reuses the environment
  across releases. C++17 helpers compile locally; no desktop third-party runtime
  is redistributed. Software-only updates need only Python and card discovery.
- One guided menu for fresh installs, software-only updates, maps-only builds,
  resuming builds and desktop diagnostics. Geofabrik search and verified map
  downloads complement local PBF selection.
- Parallel regional builds are enabled by default; resource detection includes
  Windows. `--sequential` and the existing worker overrides remain available.
- QAD7's desktop file I/O supports native Windows memory mapping and wide paths,
  while preserving the map formats, algorithms and existing device ABI.
- Mounted FAT32 card discovery, explicit target confirmation, verified staging,
  backups, and rollback protections. No disk formatting or automatic drive writes.
- Existing compatible Global maps, settings, pairings, saved places, trips and
  driving history are retained by software-only updates.
- Single source archive generation, local dependency setup and Unicode relocation
  smoke tests on all five platforms, and byte-identical native fixture parity are
  release gates. See the desktop distribution guide
  for supported targets and required validation. No new on-device navigation
  format or Link transport protocol is introduced.

## Version 4.3.2

Software-only update; existing Global navigation packs from 2.1.8 through
4.2.0 remain compatible. Saved trips, places, themes, settings, pairings and
learned driving data are retained.

### Display and personalisation

- **Settings → Display** now starts with four independent calibration rows:
  **Day brightness**, **Night brightness**, **Day contrast** and **Night contrast**.
  Adjust brightness from 10–100% and contrast from 0–100% in ten-point steps.
  Contrast adjustments require parking; OK resets only the selected contrast
  setting. Both modes can be edited without switching themes. The active mode
  updates immediately; the other mode is recalled on the next theme transition.
- Contrast uses a lightweight RGB565 shadow correction at LCD output. It improves
  dark-colour separation without changing saved theme palettes or their sync
  format. At 0% the original output is retained. This is software correction,
  not a physical LCD contrast control; displayed map colours are corrected too.
- Explicit brightness preferences replace automatic brightness learning. The
  old single brightness value initialises both modes on upgrade; cold boot uses
  the saved brightness for its resolved theme. The remaining driving-history
  model, history replay and binary formats stay compatible.
- Removed the vertical selection accent from menus, HUD controls, popups and
  appearance previews on the car and Link. Selected fill and text colours remain;
  the horizontal confirmed-route underline and saved themes are unchanged.
- The **Edit colours** preview keeps the selected Day or Night palette as
  the page fades in, including the underline beneath **Trip**.

### Fast wake

- Fast wake checks the ignition again when the head unit wakes. If the car is
  still off, ClioPlay completes shutdown before restoring the display or
  vehicle services, preventing repeated sleep cycles after the timeout.

### Installation and development

- **Install.cmd** enables the existing parallel atlas pipeline inside WSL by
  default. Automatic worker selection, explicit worker overrides and the
  sequential opt-out remain available.
- GIF regeneration uses bounded parallel native capture, image conversion and
  encoding, with isolated work directories, serial fallback and an optional
  raw-frame parity check. Only required scene/theme pairs are rendered.
- Host CI runs independent Python, native and console tests concurrently using
  private test roots. Added worker limits, grouped logs, keep-going and timeout
  options, and hardened cancellation when macOS denies process-group signals.
  Publication integrity checks remain enabled and sequential.
- Updated calibration, menu, console parity, history replay and framebuffer
  regression coverage, translations and release documentation.

### ClioPlay Link

- Removed the retired brightness-learning insight; existing history summaries
  remain readable. The appearance preview no longer displays the side marker.
- The existing settings packet retains a single brightness value. Scan the
  current car settings before applying unrelated changes in Link; use the
  Carminat Display menu for independent Day/Night calibration. Contrast remains
  local to the Carminat. Updated the offline cache and release notice.

## Version 4.3.1

This software-only update keeps compatibility with existing Global maps from
2.1.8 through 4.2.0. Saved trips, places, driving history, settings and
Bluetooth pairings are retained.

### Personalisation

- Six new Day and Night appearance presets: **Graphite**, **Apex**,
  **Viridian**, **Petrol**, **Voltage** and **Rally**. Together with Glacier,
  Amber, Amethyst and Factory default, there are ten built-in appearances.
  Existing preset colours, map colours and warning colours are unchanged.
- **Settings → Personalisation → Saved themes** stores up to eight independent
  palettes on the Carminat. Save to an empty numbered slot, load a saved
  palette or delete it after confirmation. Switching or editing the active
  appearance does not overwrite a saved slot.
- ClioPlay Link can store up to eight named themes, preview, rename and delete
  them, and include them in its JSON backup. The previous last Custom palette
  is migrated into the collection on each device; the Custom shortcut remains.
- The active appearance continues to sync between the car and Link with the
  existing revision-checked protocol. Saved collections are local to each
  device; load and apply a theme, then save it on the receiving device to
  transfer it.

## Version 4.3.0

This software update works with existing Global maps from 2.1.8 through 4.2.0
and keeps saved trips, places, driving history, settings and Bluetooth pairings.

### Personalisation

- **Settings → Personalisation** brings together the appearance preset and
  HUD pill order. **Glacier**, **Amber** and **Amethyst** each have Day and Night
  glass and accent colours. **Edit colours** shows a sample of the clock and
  route controls before you choose **Keep colours**. Your last **Custom**
  palette stays available when you switch presets.
- At release, a side marker kept focus visible when the selection colour was close to
  the glass (removed in 4.3.2). Motorway sign text keeps its own colours.
- In **ClioPlay Link**, preview the driving HUD and route choices in either
  theme. The colour editor identifies low-contrast pairs. Save on the phone
  and apply to the car separately. A rejected transfer gives you a way to
  rescan and try again.

### Trip and startup fixes

- Press **BACK** or **MAP** to leave a newly started trip on its preselected
  route. If the route is still calculating or waiting for GPS, it continues
  in the background.
- Fast wake keeps the RTC alarm interrupt available throughout suspend and
  checks the programmed alarm before sleeping. If the alarm cannot be
  verified, the unit performs a full shutdown.
- The GPS reader reconnects if the receiver replaces its data pipe or stops
  sending. While GPS starts, the clock can use a valid system or RTC time with
  the saved local offset.

## Version 4.2.0

This software update works with existing Global maps from 2.1.8 through 4.1.1
and preserves saved trips, places, settings and Bluetooth pairings.

- Fixed Fast wake on compatible Carminat units. A short sleep resumes the active
  trip, and the themed splash appears while the original SD card remounts.
  Cold boot and Fast wake both show the parked map earlier by opening the right
  region first and restoring audio and vehicle services alongside the map.
- Wake timing, error logs and checkpoint files now appear only in Debug mode.
- Slimmed the GPS compass needle in both the full dial and compact badge.
- Explore transitions use the framebuffer's second page when supported. Each
  camera frame is complete before the display switches to it.
- Trips Preview retains available alternatives for the active leg as well as
  upcoming legs, with the chosen route selected when reopening the preview.
  Press **OK** on a route choice to apply the itinerary without leaving the
  preview; use **MAP** or **BACK** to return to driving. Removed the redundant
  **Start / Update** button from normal previews. The hands-free phone-start
  countdown remains available.

## Version 4.1.1

This software update keeps existing Global maps from 2.1.8 through 4.1.0
(`CPM5`, `CPR2 v5`, `QAD7`, `CPC1`, optional `CPG1`) and preserves your saved
data.

### ClioPlay

- Prioritised HUD and menu animations ahead of map camera transitions and background redraws: entering or leaving Trips Preview, opening/gliding/closing drawers (Recents, Favourites, Nearby, Trip, Options), reviewing diversions/suggestions, opening Settings or popups while driving, and focus updates now prepare and play their fast overlay animations first before heavy multi-frame map rotation or route/pin framing starts.
- Interrupting an in-progress map animation with a menu, drawer or alert pauses the map cleanly at its displayed pose (avoiding any snap backward), plays the interrupting HUD animation first, and then resumes only the remaining camera frames.
- Cancelling a Trips Preview entry or drawer before the map animation begins now completes with zero extra map frames, and keypresses prepare HUD updates immediately on the 33 ms input tick instead of waiting for the 100 ms model tick.

## Version 4.1.0

This software update keeps existing Global maps from 2.1.8 through 4.0.2
(`CPM5`, `CPR2 v5`, `QAD7`, `CPC1`, optional `CPG1`) and preserves your saved
data.

### ClioPlay

- Added opt-in **Fast wake** in **Settings → System** (off by default). When enabled on compatible non-live Carminat units, ignition-off puts the head unit into hardware Suspend-to-RAM instead of a full cold shutdown, waking straight back into the live map in seconds.
- Added **Sleep timeout** in **Settings → System** (default **1d**, adjustable from **15m** up to a hard **7d** cap; **Left / Right** steps finely and **OK** cycles presets). Before suspending, ClioPlay arms the hardware RTC wake alarm so a parked car automatically completes a full power-off once the limit is reached to protect the vehicle battery. Out-of-range `sleeptimeout` values in `prefs.ini` are clamped back to `15–10080` minutes and written back on load.
- When **Fast wake** is enabled, the power-off **Trip Summary** action button displays **Suspend** (with countdown) instead of **Shut down** across all 18 languages.
- Waking within 30 minutes resumes an active route automatically; waking after 30 minutes or more shows the **Resume saved trip?** prompt as on a normal boot.
- Startup stages the runtime binaries into RAM (`/tmp/clioplay-bin/`) so the SD card unmounts cleanly before sleep, detects SD card changes on wake (rebooting cleanly to reload the new card), restores audio/AUX and Bluetooth services on resume, and automatically falls back to a full shutdown if SD unmount or RTC alarm arming fails.
- Removed a redundant 3-second Bluetooth controller wait during cold boot on Model 29 hardware.
- Made **BT CTRL** persistent (`btctrl` in `prefs.ini`, like `gpshud`): it steps aside automatically during Settings, MAP hub, Explore, modals, QR sync and FM/AUX playback, resumes automatically when you return to the driving map with Bluetooth audio active, and lets temporary driving banners (diversions, usual parking/stops, destination predictions and phone undo) appear and take **OK** priority while visible.
- Streamlined the physical Renault armrest console bindings to remove redundancies while leaving the Bluetooth remote unchanged: **DEST** opens Explore directly (even while BT CTRL is on), **INFO** toggles persistent **BT CTRL** (freeing **BACK** so extra presses exiting menus never disable BT CTRL), **REPEAT** toggles the live **GPS** HUD and pulses road name/ETA when turned on, and double knob press no longer toggles GPS on the console (single knob press still shows road name and ETA). Added `BT`/`BTCTRL` and `EXPLORE` actions for `cswmap.ini`.

## Version 4.0.2

This software update keeps existing Global maps from 2.1.8 through 4.0.1
(`CPM5`, `CPR2 v5`, `QAD7`, `CPC1`) and preserves your saved data.

### ClioPlay

- In Auto with **Headlight night** enabled, lights on switches straight to Night. Lights off restores the solar or custom schedule immediately, so the display stays in Night after dark.
- Press **OK** on **Usual parking available** or **Usual stop available** to compare the suggestion on the map. **Left / Right** switches between **Current** and **Parking** or **Add stop**. Both choices show an ETA. The selected route is drawn on top and the other route stays purple. The map follows the car once the preview opens.
- The suggestion is preselected. Press **OK** again to accept it, **Left → OK** to decline it for the current session, or **BACK / MAP** to close the preview and leave the offer available. The preview handles single-region and cross-region routes.
- Removed manual road closures. Historical traffic detours and usual-route suggestions remain available, and ClioPlay Link can still send weather over Bluetooth.

### ClioPlay Link

- **Navigate**, **Places**, **Car** and **Settings** have their own tabs. Places lists **Saved**, **Recent** and **Presets** in that order. Settings opens on **Car**, with **App** alongside it.
- **Car** brings two-way sync, Driving Insights and trip receipts together. **Sync from Car** opens the QR scanner. The separate **Test Link**, **Scan QR** and **Sync Clock** buttons were removed. Bluetooth still updates the clock automatically.
- Open-Meteo weather appears in one row when available. Updated the app tour and the demos for diversions, status alerts and Day/Night switching.

### Map builders

- The route builder splits very long OpenStreetMap segments, such as open-water ferries, before packing them into `route.cpr`. This prevents the QAD7 metre field from overflowing and keeps the original geometry and routing cost.
- The optional guidance builder reads the correct `CPR2 v5` record width and uses the stored road direction for lane arrows and sign destinations. That also avoids extra geometry reads and lowers memory use.
- The atlas builder now splits regions that hit query-buffer or road-graph limits. It remembers those splits when resuming and estimates progress from region size and parallel work.

## Version 4.0.1 - Moving Animation Pre-Processing, Live-Follow Trips Preview & Shutdown Summary Fixes

Bug-fix release for **ClioPlay 4.0** and **ClioPlay Link**. It works with existing `2.1.8–4.0.0` maps (`CPM5`, `CPR2 v5`, `QAD7`, `CPC1`) and preserves saved user data.

- **Pre-Processed Moving-Car Trips Preview & v4.0 Animations (`explore_frames.h`, `overlay_frames.h`, `frame_renderer.h`):**
  - Jointly pre-processes camera and frosted-glass overlay frames before playback so entering Trips Preview, opening/gliding drawers, lane guidance, shutdown trip summary, QR sync pill, sheets, and popups play out smoothly once ready even while driving.
  - Stopped 10 Hz moving telemetry (`visual_snap`, `route_head`, street HUD) from aborting pre-processed camera and overlay batches mid-flight and throttled idle overview map redraws cleanly.
- **Trips Preview Camera Continuously Follows Car (`route_preview.h`, `clio040.c`, `frame_renderer.h`):**
  - After the Trips Preview entry animation finishes (and pausing cleanly during any subsequent drawer/menu/pill animation), the camera continuously follows the live car without re-triggering 500 ms framing transitions.
  - With no route selected (`Idle Hub`), the car stays dead-centre (with `Q4` sub-pixel stability at close zooms, calm hold on parked GPS jitter, manual-zoom preservation, nearby `car + pin` framing within 60 km, and smooth return to the car when closing place drawers, leaving Explore, or cancelling a route).
  - With an active route shown (`car → stop/destination`), tracks progress along the active leg, trims the driven route tail behind the car, and silently updates camera centre and zoom (with 12.5% zoom-in hysteresis, manual-zoom respect, off-route framing, and open `Trip` drawer clearance) to keep the remaining `car → stop/destination` route centred; future `stop → stop` legs and manual **Explore** panning remain unchanged.
- **Fixed Shutdown Trip Summary Rapid Appear/Disappear Loop (`trip_summary.h`, `clio040.c`):**
  - Fixed a rapid loop when arriving at a destination and immediately turning the car off with the key while `vehicle_can.user_state == 1` (radio still awake), preserved `completed = 1` on post-arrival shutdown receipts, cleared arrived trips cleanly, and carried `power_edge` into same-tick `ts_service()`.
- **Atlas & Guided Installer `--guidance` Support (`src/install.py`, `build_navigation.py`, `build_atlas.py`, `bundle_layout.py`):**
  - Wired `--guidance` end-to-end through `install.py` and `build_atlas.py` (in both sequential and `CLIOPLAY_PIPELINE=1` parallel atlas builds), stamping and installing per-region `rXXXX/guidance.cpg` sidecars automatically into atlas bundles.
- **Regression Tests (`src/tests/frame-renderer.c`, `src/tests/route-alternatives.c`, `src/tests/trip-summary.c`, `src/tests/test_atlas_pipeline.py`, `src/tests/test_clean_install.py`):**
  - Added moving-car animation pre-processing, live car-follow camera (idle, active leg, future `stop → stop` leg, off-route, Explore, manual zoom), post-arrival key-off shutdown loop, and atlas/installer `--guidance` regression tests.

## Version 4.0.0 - Unified Live-Map Hub, Sleek Diversions, Live Weather/Closures, GPX Scenic Drives, OEM Highway Signboards & Shutdown Summary

Major release across **ClioPlay** and **ClioPlay Link**. It works with existing `2.1.8–3.0.2` maps (`CPM5`, `CPR2 v5`, `QAD7`, `CPC1`) and preserves saved user data. Existing `CTR4` trip files migrate to `CTR5`.

- **Unified Live-Map Hub, Sleek En-Route Diversions, Merged Explore & Direct Settings (`route_preview.h`, `menu_sheet.h`, `hud.h`, `gps_panel.h`, `lane_guidance.h`, `clio040.c`, `build_route.py`, `ch_preprocess.cpp`, `build_qadj.cpp`):**
  - **Two-World Hardware Architecture:** Pressing **MAP** (or console **DEST**) enters the unified four-mode Live-Map Hub (`Idle Hub`, `Active Route Hub`, `En-Route Diversion Preview`, `Merged Explore`), while **MENU** opens **Settings** directly (`sheet_depth = 0`) with **Bluetooth** at row 0 (6 rows fitting cleanly with zero scroll; pressing **MENU** again toggles Settings closed). Opening **MENU** over Hub/Explore/Diversion folds only rising drawers while preserving the underlying live-map session; existing Navigation-Mode **MENU** pill/GPS/turn-next collapse rules remain intact, and the almost-full-screen naming keyboard (`P_NAME`) smoothly fades the bottom dock while keeping top pills visible.
  - **Mode 1, Idle Trip Hub (`MAP` with no route):** Combined top-left `27 px` pill (`No active route` → dynamic place name / distance / tag) + single-row `43 px` dock starting closed (`[ Recents ] [ Favourites ] [ Nearby ] [ Explore ] | [ More ]`), rising drawers with smooth horizontal tab gliding, live map pin & Nearby POI framing (`map_dot_q8_r`), contextual action sub-popovers, `More ▾` (`Coordinates`, `Last trip`, avoid toggles), and zero-tilt seamless handoff into Explore.
  - **Mode 2, Active Route Hub (`MAP` with an active route):** Full-width `440 × 162` route framing with non-selected legs persistently visible in purple, combined expanding `27 px` top-left pill (`1/3 | Destination | Distance | Tag`) morphing bidirectionally with `HC_STATUS`, single-row `43 px` dock (`[ Route ETAs ] | [ Trip ▾ ] [ Options ▾ ] [ Start / Update ]`), scrollable rising **Trip** drawer (summary header, optional diversion row, per-stop ETAs, stop-edit sub-popover, and always-pinned `[ + Add stop ] [ New ] [ Cancel ]` footer reachable in one **Up** press with inline cancel confirmation), and live **Avoid motorways / tolls / ferries** recalculation from **Options**.
  - **Mode 3, Sleek En-Route Diversion Preview:** Pressing **OK** on a road-closure, historical traffic, or usual-route driving banner glides directly into full bounding-box map comparison with warning and no-entry markers, interactive **Left / Right** route emphasis switching (`Keep / Detour`, `Dismiss / Bypass`, `Current / Usual`), and immediate **OK** acceptance back to 3D driving.
  - **Mode 4, Merged Direct Explore:** Any arrow key from driving enters Explore directly (zero menus) with a smooth `240 ms` fading crosshair, aligned Hub ↔ Explore camera (zero tilt reset), and sleek centred bottom point confirmation capsule (`Route here / Cancel`, or `Add as stop / Route as new` while navigating).
  - Day and Night use filled button highlights. The selected route alternative keeps its underline so it stays identifiable while focus moves to Trip, Options or Start / Update.
  - **Sync to phone** works in driving mode and inside **MAP**. It closes Settings, folds open drawers and the expanded GPS clock, and dismisses point confirmations before showing the QR code on the current map.
  - **Adaptive GPS panel:** 148 px for full telemetry, 104 px to keep compass, accuracy and satellites beside lane guidance and the secondary manoeuvre, 52 px for driving confirmations, and a 27 px clock with seconds, temperature and weather when available in Settings, MAP, Explore and QR sync. The panel stays anchored to the selected corner and reopens when space returns. Driving pills transition in and out with the MAP hub.
  - Rebuilt maps (`CPR2 v5` + `QAD7`) embed flag-preserving CH shortcut avoidance (`ARC_HAS_MWAY`, `ARC_HAS_TOLL`, `ARC_HAS_FERRY`, `HDR_FLAG_AVOID`) for exact unlimited-distance avoidance with automatic island-ferry soft-avoid fallback; existing maps retain zero-rebuild motorway avoidance via `cls == 1`.
- **True Astronomical Solar Day/Night & CAN Headlight Tunnel Night Mode (`solar_theme.h`, `boot_theme.h`, `cliospl.c`, `clio040.c`):**
  - Computes real civil twilight dawn/dusk from GPS latitude and UTC date in pure 32-bit integer arithmetic (`<= 2 min` accuracy vs NOAA, polar midnight-sun/polar-night safe) and persists resolved state cleanly for `cliospl` boot continuity.
  - Consumes `/var/run/PAC03700` VehicleStatus ID 2 (`HeadLights`), ID 1 (`UserPerceivedState` standby edge), ID 3 (`Screen`), and ID 4 (`Temperature`) on Carminat Model 29 with asymmetric `1 s` enter / `4.5 s` exit tunnel debounce and safe startup fallback (`Settings → Display → Auto schedule / Headlight night`).
- **Unified Along-Route & Nearby POI Search (`nearby_pois.h`, `menu_sheet.h`):**
  - Preserves the clean single-list **Trip → Nearby** UI (no extra scope tabs) while automatically switching ranking logic under the hood: during active navigation it scans the forward route corridor (`450 m` / `1000 m`) with live detour readouts and chronological `trip_add_stop_at()` insertion (falling back seamlessly to radial nearby if zero POIs sit along the route), and uses radial distance ranking when not on a route.
- **Shutdown-Initiated Trip Summary & Scan-Pausing Frame-0 QR Sync (`trip_summary.h`, `qr_sync.h`, `ClioPlay-Send`):**
  - Power-off returns the camera to driving mode and closes the current panel or preview before showing the trip summary. A power-off request during standby preserves an in-progress QR scan.
  - Atomically flushes all SD state + `s_sync()` before animating the driving pills out and the frosted-glass **Trip Summary** card in with a single full-width `Shut down (30s)` button (instant shutdown on press; feeding `/dev/watchdog` every `1 s`; cancelling cleanly on ignition restore). As soon as optical scanning begins, the 30 s countdown pauses into a cyan sync progress bar until transfer finishes, then powers down exactly `1 s` after `Synced`. Encodes `CS1` **`TLV 0x05`** Trip Receipts into **ClioPlay Link**'s persistent **Trip Receipts Log** (`Settings → System → Trip summary` + **Trip → Last trip**).
- **GPX / KML Scenic Drive Importer & 24-Target Via-Point Engine (`clio040.c`, `clioa2dp.c`, `ClioPlay-Send/gpx-import.js`):**
  - Raised `TRIP_MAX_TARGETS` from `10` to `24` with `TRIP_TGT_VIA` silent shaping points (silent `120 m` auto-advance at any speed, subtle `3 px` map markers, `CTR5` persistence + `CTR4` auto-migration, extended `CLP3:T` via flag).
  - **ClioPlay Link** adds client-side `.gpx`/`.kml` import with curvature-weighted Douglas-Peucker simplification (`<= 22` via-points + endpoints), Reverse Drive, Export GPX, and Saved Scenic Drives library.
- **Live weather and Tap-to-Block over Bluetooth**
  - Zero-key global **Open-Meteo** weather (`CLP3:W`) renders crisp two-layer `15×15` 8×8-supersampled theme-aware icons (`build_weather_icons.py`, including a mathematically 6-fold symmetric hexagonal ice crystal) in the clock pill (plus outside temperature fallback when CAN is absent), delivers non-spammy 20-min cooldown hazard alerts directly inside the shared **`HC_STATUS`** status pill with inline weather glyphs (no floating banner), and applies mild weather-aware ETA blending.
  - Manual closures from **Tap-to-Block** use up to eight expiring `CLP3:I` slots. They snap to road stretches in the `CPR2` routing graph. A closed stretch appears red during free driving. On an active route it leaves a gap, with a red no-entry sign centred on the blocked portion. Route planning excludes closed roads and guidance can offer a bypass. The head unit clears weather and manual closures on shutdown or standby.
- **Opt-In Frosted-Glass OEM Highway Signboards & Lane Guidance (`build_guidance.py`, `lane_guidance.h`, `hud.h`):**
  - Opt-in `--guidance` sidecar (`guidance.cpg` / `CPG1`, zero impact when absent) keyed directly to `route.cpr` physical base arcs, rendering country-tinted frosted-glass (`hud_glass_surface`) signboards for 24 countries (`signpost_li.txt`) in the bottom-centre **`HC_ROAD`** slot with the exact same `4 s` road-name hold lifecycle, seamless transitions, road-name suppression, immediate speed camera takeover, and optical-centred shields/exit badges/destinations in both Light and Dark modes. It also adds antialiased lane arrows above `HC_TURN` (mirrored with `Bottom Swap`, toggleable in `Settings → Navigation → Lane guidance`).
- **UI Polish, 25-Field Prefs Sync & Layman-Friendly README Showcase:**
  - Redesigned **Inset Turn Chevron v5** (`draw_route_turn_chevron` + `map_arrow_head_q8`) always centred cleanly inside the magenta route line across every manoeuvre including roundabout exits; deduplicated usual-route popup to single-line `"Based on driving history"`; extended 12-byte `CLP3:P` / `CS1` prefs with all 7 v4.0 booleans (100% v3.0.2 compatible); refreshed README with dedicated Route Preview, combined Navigation & Preview Diversions, combined All-Status Notifications, and full 18-language parity across both repositories.

## Version 3.0.2 - Optical QR Sync Bug-Fix Release

Bug-fix release for **ClioPlay 3.0** and **ClioPlay Link**. It works with existing `2.1.8–3.0.1` maps (`CPM5`, `CPR2 v5`, `QAD7`, `CPC1`) and preserves saved user data.

- **Fixed Sync from Car QR pill closing right after Frame 0 (`qr_sync.h`, `clio040.c`, `overlay_frames.h`, `clioa2dp.c`):**
  - Fixed an unsigned 32-bit timestamp underflow where `qr_pill_service(now)` used the main-loop timestamp captured before `poll_*()` and `phone_destination_apply()`, causing `(u32)(now - qr_pill_activity_ms)` to wrap to `0xFFFFFFFF` (`>= 35000`) and immediately dismiss the QR pill when `CLP3:Q:A:1` arrived.
  - Switched all elapsed checks in `qr_pill_service()`, `qr_pill_animating()`, `qr_pill_draw()`, `trip_stage`, and `clioa2dp` to wrap-safe signed `(s32)` comparisons, passed fresh `s_now_ms()` to `qr_pill_service()`, captured `hud_now_ms()` after `qr_sync_build()` / `qr_pill_encode_frame()`, and tracked `qr_pill_serial` in `overlay_batch_current()` so parked HUD overlay batches yield immediately to new QR frames.
  - Added stale-timestamp regression tests in `src/tests/qr-sync.c`.

## Version 3.0.1 - Optical QR Sync & ClioPlay Link Fixes

Bug-fix release for **ClioPlay 3.0** and **ClioPlay Link**. It works with existing `2.1.8–3.0.0` maps (`CPM5`, `CPR2 v5`, `QAD7`, `CPC1`) and preserves saved user data.

- **Non-overlapping Sync from Car QR pill (`qr_sync.h`):**
  - Repositioned the floating frosted-glass QR pill to the opposite side from the active Turn & Next-Turn cards (`x = 8..174, y = 43..215`, mirrored automatically when `Bottom Swap` is enabled), staying clear above `HUD_BOTTOM_Y` (`220`) so active trip turn directions, `Then` secondary turns, speed, and camera cards remain 100% visible during sync.
- **Wait for first scan before stepping (`qr_sync.h`):**
  - Frame 0 now stays completely still until ClioPlay Link confirms the first scan via `CLP3:Q:A:<idx>` (with a 35 s idle timeout), eliminating premature self-cycling when no phone is scanning yet; once confirmed, a gentle 2.2 s BT-drop fallback keeps transfers resilient if a later ACK is missed.
- **Crisper V5 QR frames & reliable multi-frame BT-ACK sync (`qr_sync.h`, `clioa2dp.c`):**
  - Lowered `QR_SYNC_CHUNK_BYTES` from `96` to `69` (`QR_SYNC_MAX_FRAMES = 24`) so every sync frame encodes cleanly as **Version 5 (`37×37` modules, 3 px/module, 26 RS EC codewords)** instead of dense Version 7 (`45×45`).
  - Added fast `200 ms` AVRCP metadata polling while optical QR sync is active (`nav_qr_active`) and deferred Smart Music Resume (`0x44 PLAY`) until `CLP3:Q:D` finishes, preventing background music apps from stealing phone `MediaSession` focus mid-scan.
- **Unified ClioPlay Link branding (`clioa2dp.c`, `changelog.md`, `audio-runtime.c`):**
  - Standardised all remaining legacy companion app names, URLs and metadata references to **ClioPlay Link** across source, tests, and documentation.

## Version 3.0.0 - ClioPlay Link Ecosystem, All-Legs Multi-Stop CH & Zero-Menu Optical QR Sync

Major ecosystem release unifying **ClioPlay** on Carminat TomTom with the redesigned **ClioPlay Link** companion web app. It works with existing `2.1.8–2.2.8` maps (`CPM5`, `CPR2 v5`, `QAD7`, `CPC1`) and preserves saved user data (`faves.dat`, `recent.dat`, `trip.dat`, `prefs.ini`, `mobility.dat`, `mobility-ml.dat`). Existing maps can be reused.

- **Bidirectional `CLP3` Bluetooth Link (`clioa2dp.c`, `clio040.c`, `hud.h`, `audio_chime.h`):**
  - **Instant AVRCP `ACK`/`NACK` confirmation (~0.3 s per packet):** `clioa2dp` parses `CLP3` frames (`N`, `S`, `T`, `F`, `P`, `C`, `Q`, `H`) alongside legacy `CLP2` packets, polls `/tmp/clnav_ack` at 20 ms, replies over AVRCP (`0x4b NEXT` = `ACK`, `0x4c PREV` = `NACK`, with cached retry), and validates map coverage so out-of-map sends report immediately on the phone.
  - **Atomic multi-stop trip staging (`CLP3:T`), 2-way favourites sync (`CLP3:F`), 12-byte `prefs.ini` sync (`CLP3:P`), remote Cancel/Skip/Clock (`CLP3:C`) and silent Link Ping (`CLP3:H`):** with a proportional capsule progress bar in the top HUD during multi-stop receipt, pre-GPS phone clock fallback, cold-GPS `"Queued - waiting for GPS"` handling, and non-disruptive incoming-route handoff (`OK: Add stop / BACK: Undo` for 6.5 s).
  - **Smart Music Resume & warm navigation chimes (`audio_chime.h`):** resumes Bluetooth music automatically if real media was playing prior to a `CLP3` burst; adds `Navigation chimes` (`Off` / `Link only` / `All cues`) in **Settings → Navigation** with distinct ascending link (`kind=3`), subtle turn (`kind=4`), and resolving 3-note arrival (`kind=5`) chimes.
- **All-Legs Multi-Stop CH Planner & `Z7–Z9` Turn Chevrons (`trip_plan.h`, `map_raster.h`, `road_layout.h`, `clio040.c`, `menu_sheet.h`):**
  - **All-legs cooperative CH calculation (`trip_plan.h`):** after Leg 0 reaches `R_READY`, cooperatively solves all future legs (`k = active_idx+1 .. count-1`) reusing the idle CH search arena (zero extra CH RAM, ~64.5 KB polyline pool) with Atlas cross-region fallback, smart partial invalidation on off-route recalculation, and in-place pool compaction on stop advance.
  - **Dual-tone route overlay & `Z7–Z9` on-carriageway turn chevrons:** draws active Leg 0 in signature magenta (`C_ROUTE`) and future legs in soft lavender (`C_ROUTE_FUTURE`), plus a perspective-scaled white directional chevron directly on the wide carriageway within 380 m of upcoming turns at `Z7–Z9`.
  - **Next + Total multi-stop ETAs:** keeps the driving HUD pill focused on the **Next stop**, while **Menu → Trip** shows both **Next** and **Total** journey ETA/distance plus individual per-stop arrival times.
  - **ARMv4T hot-path optimisation (`road_layout.h`):** replaced 64-bit divisions in `road_smoothstep_q8`, `road_solve_transitions`, `road_draw_taper_span` and `road_draw_poly_pass` with 32-bit `Q12` integer ratios and added `render_checkpoint()` yields.
- **Zero-Menu Optical QR Sync & `mobility.h` Exporter (`qr_encode.h`, `qr_sync.h`, `menu_sheet.h`, `overlay_frames.h`):**
  - **Freestanding ISO/IEC 18004 QR encoder (`qr_encode.h`, Versions 1–8, ECC L):** pure integer C, zero heap, verified against Apple CoreImage (`CIDetectorTypeQRCode`) and offline pure-JS decoding.
  - **Floating frosted-glass map QR pill (`CLP3:Q:S/A/D`):** tapping **Sync from Car** in ClioPlay Link pops up a sleek compact QR pill on the map screen streaming a CRC-protected binary bundle (car identity, map coverage bbox, 12-byte `prefs.ini`, favourites, active trip with real multi-leg ETAs, recents, and opt-in `mobility.h`/`mobility_ml.h` Driving Insights) via closed-loop BT-ACK stepped frames (with auto-cycle fallback), flashing `Synced ✓` and auto-closing back to the map.
  - **Built-in Connect QR (`P_PAIR` & connected `P_PHONE_ACTIONS`):** `Pair new phone` stays open after Bluetooth connects with `Connected ✓`, a focused `Done` button, and a crisp Connect QR card, auto-closing once ClioPlay Link sends its initial Ping.
- **All 18 Languages & Verification:**
  - Updated all 18 interface locales (`ui.json` + 15 language JSON files) and `ui_translations.h`; added UBSan host test suites `src/tests/clp3-link.c`, `src/tests/trip-multileg.c`, and `src/tests/qr-sync.c` into `src/tools/verify_ci.py`.

## Version 2.2.8 - Cartographic road overhaul & reliability fixes

Software-only map rendering overhaul plus close-zoom tracking and early-shutdown fixes. It works with existing `2.1.8–2.2.7` maps (`CPM5`, `CPR2 v5`, `QAD7`, `CPC1`) and preserves saved user data. Existing maps can be reused.

- **Cartographic road rendering overhaul across all zooms (`Z0–Z9`) (`road_layout.h`, `map_raster.h`, `clio040.c`):**
  - **Continuous `Q4` (`1/16`-pixel) wide antialiased carriageways (`map_line_q8_w4`, `road_style_q4`):** replaced the legacy `1 / 3 / 5 px` odd-width cap with smooth fractional widths scaling proportionally from `Z0` through `Z9` (`1.0 → 36.0 px` for motorways, `1.0 → 16.5 px` for residential streets) so close-up junctions and stop lines look physically true-to-scale rather than 30 cm hairlines, while revisiting `Z0–Z6` non-cropped zooms for a refined automotive hierarchy from country overview down to street level.
  - **3D perspective road tapering & cased route overlays:** long visible segments in driving view (`map_tilt_q8 > 0`) subdivide smoothly and taper gently toward the horizon (`road_persp_q8`), with the active magenta route overlay (`draw_route_overlay`) scaling proportionally (`3.0 → 9.5 px`) and gaining a crisp darker casing nested neatly inside the road carriageway.
  - **Zero-blob Day & Night road casings & elevated motorways:** added refined kerb borders (`road_casing_palette`) composited through the existing six-plane coverage buffer (`MAP_MASK_CASING`) so surface intersections (`cls 2–7`) join seamlessly with crisp outer corners and zero seam lines across junction mouths, while motorways (`cls 1`) render cleanly with their own deep-blue casing above crossing side streets.
  - **Priority-ordered non-overlapping road expansion & outward displacement (`road_pass_solve`):** solves close parallel corridors in strict road-class priority order (`motorway → service`) using a `32 × 32 px` screen-space spatial grid and smooth angle/merge ramps. Main roads expand first without encroaching on parallel neighbours, dual carriageways split symmetrically with a crisp central reservation, and adjacent minor/service roads expand **outwards** on their open side to keep generous width and a guaranteed canvas separator gap without overlapping main carriageways. Perpendicular cross streets and T-junction stems retain their geometry.
  - **Smooth tapered carriageways & end-to-end wide-to-minor road transitions (`map_line_q8_taper`, `road_solve_transitions`):** renders variable-width segments as exact continuous tapered capsules (eliminating flat-width steps on 3D perspective and parallel narrowing), detects where wider roads terminate end-to-end into narrower roads (including multi-segment short stubs and simplified cross-streets), and glides both carriageway width, kerb casing, displaced centreline, and road colour smoothly down via a tangent-continuous `C¹` S-curve funnel. Flush casings avoid dark end caps where motorways merge into surface roads. Flyovers, roundabouts and continuous T-junctions keep their existing treatment.
  - **Close-zoom label clearance (`crop_label_draw`):** widened perpendicular street-label offsets at `Z8–Z9` so labels sit cleanly beside wider carriageways.
- **Stable world-anchored road labels & competition hysteresis (`clio040.c`):**
  - **Fixed world-coordinate anchoring (`label_tracks`, `drive_label_inject_locked`, `crop_label_from_path`):** once a street name is placed while driving (`Z0–Z6` tile points and `Z7–Z9` close-zoom road geometry), it locks to a fixed `Q4` world coordinate on that road so the label glides smoothly with the tarmac instead of jumping between clipped segment midpoints, multi-point road anchors or street fragments until its anchor genuinely scrolls off-screen.
  - **Competition hysteresis, Schmitt-trigger margins & re-entry debounce:** added active/minimum-dwell score bonuses (`-640` / `-900`), locked-anchor priority (`-512`), `1.2 s` re-entry debounce, deterministic tie-breaking, Pass-0 retention for active names, a `22°` horizontal/vertical orientation deadband (`34° ↔ 56°`), preferred-side locking with generous side-flip clearance, and Schmitt-trigger entry/exit deadbands on screen borders, car/route clearance and label spacing. This steadies labels as GPS and heading jitter. Each zoom level still has a fixed label limit.
- **Fixed close-zoom (`Z7–Z9`) vehicle tracking & stop-settling (`clio040.c`, `frame_renderer.h`, `explore_frames.h`):**
  - Upgraded `update_smooth_track()` to `1/16`-world-unit (`Q4`, ~7 cm) precision with faster moving/settling easing (`dl4 / 2`), bounded inter-fix dead-reckoning for 1 Hz GPS (capped at `850 ms` / `10` world units, ramped over `2.5–6.0 mph`, backed off on `> 20°` / `> 45°` turns, and decayed cleanly if GPS stalls), and a `2.5 s` post-stop settling window (`track_settling`) so braking to a stop converges squarely onto the final junction GPS fix before halting idle redraws.
  - Wired `Q4` track coordinates straight into `update_visual_snap()`, `display_car_lat4/lon4()` and `explore_frames.h` so visual road alignment and Explore transitions preserve sub-unit precision.
- **Fixed head-unit freeze and refusal to power off on quick ignition-off right after boot (`ttn`, `btstart.sh`, `clio040.c`, `clioa2dp.c`):**
  - Added cooperative shutdown signalling (`/tmp/clshutdown`) plus critical-section hardware-init locks (`/tmp/clbtinit`, `/tmp/clvinit`) cleared at boot: `ttn` skips launching background services if shutdown is already asserted, redirects `start_vehicle` stdio (`</dev/null >/dev/null 2>&1`) with `cd /`, and aborts `vehicledaemon` restart cleanly on shutdown; `btstart.sh` checks `/tmp/clshutdown` and read-only `/proc/barcelona/onoff` before every boot stage and inside the helper loop while bracketing HCI/USB bring-up under `/tmp/clbtinit`; `clioa2dp` exits and closes `/dev/barc-snd` and sockets cleanly within 100 ms of `/tmp/clshutdown`; and `clio040` writes `/tmp/clshutdown`, waits up to `2.5 s` (while petting `/dev/watchdog`) for any active init lock to finish, skips the redundant shutdown frame redraw, closes `frame_fb_fd`, and caps main-loop sleep at `FRAME_MODEL_MS`.
- **Tests & refreshed previews:**
  - Expanded host UBSan and shell bootstrap regression tests in `src/tests/map-layers.c`, `src/tests/map-car-snap.c`, `src/tests/test_bootstrap.py` and `src/tests/audio-runtime.c`, and regenerated all published UK demo GIFs with the new `v2.2.8` cartographic renderer.

## Version 2.2.7 - Camera system overhaul

Software-only camera warning overhaul. It works with existing `2.1.8–2.2.6.4` maps (`CPM5`, `CPR2 v5`, `QAD7`, `CPC1`) and preserves saved user data (no map rebuild required), preserving the strict fail-closed 19-country legal policy across map markers, HUD and audio:

- **Matching supersampled icons for the upcoming camera only (`src/tools/build_camera_icons.py` → `camera_icons.h`):**
  - Added three bespoke `8×8`-supersampled vector silhouettes (**Fixed speed camera**, **Red-light traffic signal** with accented red top lamp, and **Twin-camera average-speed check**) in matched `18×18` on-map badge and `14×14` HUD mini-icon sizes.
  - `draw_camera_marker()` renders **only** the active upcoming camera from RAM (zero per-frame SD-card reads and zero map clutter), projected via `map_project_q8()` so it honours 3D perspective tilt, `Z6–Z9` visual road snap and Explore panning, showing the entry gantry on approach and switching to the exit gantry once inside an average-speed zone. Rim and icon shift cleanly from cyan to warning red when exceeding a speed limit.
- **Redesigned flush `43 px` frosted-glass camera HUD pill (`hud.h`, `frame_renderer.h`):**
  - Aligned top-and-bottom with the Speed and Turn pills (`43 px` tall, compact `124–200 px` width) and cleanly dedicated to the active camera (suppressing automatic temporary street-name flashes while a camera warning is visible so the limit and progress bar stay uninterrupted; normal `29 px` road-name pills resume once the camera clears).
  - Clean typography: matching `14×14` twin icon, concise camera label (or bold `Avg XX mph/km/h` in-zone), right-aligned distance (`km`/`mi` above 1 km / 0.5 mi, `5 m`/`10 yd` close-in), subtle `Limit XX mph/km/h` subtitle (omitted cleanly on red-light / no-limit cameras with vertical centring), and full RTL mirroring for Arabic and Hebrew.
  - Added a smooth BT-CTRL-style 3 px antialiased capsule progress bar (`hud_playback_strip()`) along the bottom edge that drains smoothly as you approach a camera and fills from `0% → 100%` across an active average-speed zone, turning amber when over the limit.
  - Added a synced eased frosted-glass red rim pulse (`hud_camera_red()`) on `HC_ROAD` matching the Speed pill whenever exceeding the camera limit.
- **Detection & reliability fixes (`global_cameras.h`):**
  - **Speed-scaled warning & chime horizons** with `+60 m` hysteresis (`250–1000 m` routed / `250–800 m` unguided visual, `180–600 m` audio for about 14–22 seconds of warning, avoiding the two-minute alerts that fixed distances could produce in town).
  - **Curved-road unguided corridor:** stays tight (`±18` units / ~20 m) close up to reject adjacent parallel streets while flaring gently at distance (`up to ±48` units) to catch sweeping motorway and A-road bends earlier.
  - **High-speed average-speed entry & abandoned-zone auto-clear:** segment-crossing check catches 70 mph 1 Hz GPS steps across an entry gantry without fabricating mid-zone averages; remaining zone distance now follows the active route when guided and auto-clears after 15 s of sustained divergence (`> +120 m`, e.g. taking a slip road mid-zone).
  - **Exact `mph10` overspeed parity** between the Speed pill and Camera pill, plus immediate wakeup on fresh GPS fixes.
- **Two-tier audio cues & new `Overspeed audio` mode (`audio_chime.h`, `clioa2dp.c`):**
  - Wired `/tmp/clalert` `kind=1` (existing calm 2-tone `880 → 1174 Hz` approach cue) and `kind=2` (distinct brisk 3-tone `988 → 1244 → 988 Hz` overspeed cue, with per-camera cooldowns and 30 s average-zone cooldown).
  - Added **`Overspeed audio`** (`pref.cameras=3`, alongside `Off`, `Visual`, `Phone audio`) in **Settings → Navigation → Camera alerts**: stays quiet on compliant speed/average-speed approaches, plays the urgent overspeed cue only when exceeding the limit, and plays only the soft approach cue for red-light cameras.
- **Translations, tests & preview:**
  - Added `"Limit "` and `"Overspeed audio"` across all 18 interface languages, expanded UBSan host tests (`global-cameras.c`, `audio-chime.c`, `ui-labels-alerts.c`, `hud-customization.c`), and added the real-map Central London preview (`src/docs/demo/v227-camera-alerts.gif`).

## Version 2.2.6.4 - Bug-fix release

Software-only physical console input bug-fix release, **100% compatible with existing `2.1.8–2.2.6.3` maps (`CPM5`, `CPR2 v5`, `QAD7`)** and saved user data. Existing maps can be reused.

- **Fixed Scénic III console knob pushes being ignored until rotation (#18, contributed and vehicle-tested by `@qspi`):**
  - On Scénic III hardware, the factory `vehicledaemon` sends a single `pressed=1` record per knob push and no release (`pressed=0`) record (confirmed from on-car `csw.log` captures). Previously waiting for a `0 -> 1` edge swallowed subsequent knob pushes (including Menu selection and the second press of double-OK for the GPS HUD) until a joystick or rotation record happened to clear `csw.pressed`.
  - `csw_record()` now treats each `pressed=1` record as a click guarded by a sliding 250 ms burst window (`CSW_PUSH_GUARD_MS`, matching the hard buttons) so duplicate or held push records still produce one OK, while an explicit `pressed=0` record continues to re-arm immediately.
  - Updated `src/docs/scenic-iii-hardware.md` and expanded host UBSan regression coverage in `src/tests/vehicle-input.c` (burst suppression, consecutive push sequences without release, immediate release re-arming, and `push -> MENU -> push`).

## Version 2.2.6.3 - Installer & map-builder update

Desktop installer, map-builder and release-integrity maintenance release (head-unit runtime behaviour is unchanged from `2.2.6.2`; 100% compatible with existing `2.1.8–2.2.6.2` maps and saved user data):

- **Fixed FAT32/exFAT SD-card install and update failures (#12, #14, contributed by `@bobczan`):**
  - Made POSIX executable `chmod` best-effort in both `install_nav.py` and `update_card.py` (ignoring `EPERM`, `EACCES`, `ENOTSUP`, `EOPNOTSUPP`, `EINVAL`, `NotImplementedError`) and switched persisted-data backups (`prefs.ini`, `recent.dat`, `faves.dat`, `trip.dat`) from `shutil.copy2` to `shutil.copyfile`, preventing aborts and rollbacks on FAT32/exFAT cards mounted through WSL 2 `drvfs` or Linux `vfat`.
- **Tightened Windows WSL launcher preflight (#13, #15, contributed by `@bobczan`):**
  - `src/tools/install_windows.ps1` now verifies `import venv, ensurepip` silently instead of `python3 -m venv --help`, catching missing `python3-venv` packages up front on fresh Ubuntu 24.04 WSL setups.
- **Opt-in parallel atlas builder & cached C++ helpers (#11, contributed by `@bobczan` and unified into `build_atlas.py`):**
  - Setting `CLIOPLAY_PIPELINE=1` enables bounded concurrent extraction and region-build worker pools directly inside `tools/build_atlas.py` (sized from host RAM and physical cores on Linux, WSL 2, ARM Linux and macOS, overridable via `CLIOPLAY_EXTRACT_JOBS` and `CLIOPLAY_BUILD_JOBS`).
  - Uses deterministic hierarchical split naming (`rNNNN_k`) and tree-order catalog assembly so sequential and pipelined runs stay byte-identical and cross-resumable even when dense regions split, with accurate progress/ETA, fail-fast subprocess cancellation on errors/`Ctrl-C`, deadlock-free RAM throttling, and atomic `atlas-region.json` stamps.
  - Added shared `tools/native_helper.py` so `ch_preprocess` and `build_qadj` compile once per source/platform/architecture/compiler into a private `0700` per-user cache (with automatic cleaned fallback for `noexec` `/tmp`), speeding up both sequential and pipelined builds.
- **Release integrity & CI (#16, reported by `@bobczan`):**
  - Added `.github/workflows/verify.yml` to check `SHA256SUMS` and `verify_ci.py` on pushes and tags (`--host-only` on PRs), plus new unit tests (`src/tests/test_atlas_pipeline.py` and FAT32 regression tests in `test_clean_install.py` and `test_update_card.py`).

## Version 2.2.6.2 - Bug-fix release

Software-only routing and close-up map bug-fix release, 100% compatible with existing `2.1.8–2.2.6.1` maps (`CPM5`, `CPR2 v5`, `QAD7`) and saved user data, no map rebuild required.

- **Eliminated unnecessary U-turn spurs at route starts, destinations and junctions:**
  - **Two-way start & destination direction selection:** Most endpoint U-turn spurs came from snapping onto one arbitrary direction of a two-way street. ClioPlay now considers both legal directions on two-way streets at the start and destination right inside the existing router (keeping one-way streets and dual carriageways strictly directional), fixing wrong-way departures and overshoot-and-U-turn arrivals at the source without rebuilding map files. While moving (`≥ 5 mph`), a gentle forward preference avoids reversing direction unless continuing ahead is substantially worse, and never inflates the displayed ETA.
  - **Bounded post-build U-turn & spur cleanup:** Remaining turn-restricted out-and-back spurs, sharp `160°–200°` reversals, and divided-carriageway V-pinch hairpins (separate one-way carriageways reversing across a junction) are replaced with a bounded local search that honours all turn restrictions, blocks self-intersecting loops, and can approach a two-way destination from the opposite end when a no-turn restriction sits right before arrival. Strict time and distance limits (`≤ +90 s / +1.5 km` for spurs, `≤ +60 s / +900 m` for junction U-turns, `≤ 1.2 s` total cleanup budget per leg) keep genuinely necessary U-turns intact.
  - **Moving-start stability:** Starting or recalculating a route while driving now lets the cleanup pass finish cleanly before trimming the moved prefix.
- **Prefer simpler routes with fewer turns:**
  - Pure shortest-time routing often cuts through multi-turn side streets just to save a few seconds. ClioPlay now scans clusters of closely spaced turns (`≥ 3`-turn zigzags prioritised ahead of `2`-turn pairs) and switches to a cleaner legal corridor whenever it removes turns within strict caps (`≤ +20%` travel time, `≤ 30 s` total per regional leg, `≤ +25%` / `300 m` distance per section). Roundabouts count as one manoeuvre, and the displayed ETA always reflects true driving time.
- **Fixed close-up road offset staying frozen after parking off-road (`Z6–Z9`):**
  - Pulling off-road into a car park or driveway and stopping could previously leave the `Z6–Z9` visual road snap locked onto the nearby street. The off-road grace period now expires even while stationary (`< 0.5 mph`), smoothly easing the map and vehicle arrow back to the GPS position with zero extra tile reads before halting idle redraws.
- **Tests & refreshed UK previews:**
  - Expanded host UBSan regression tests in `src/tests/map-car-snap.c`, `src/tests/mobility.c` and `src/tests/atlas-qad7.c` (covering two-way endpoint selection, moving-heading bias, detour caps, loop blocking, divided-carriageway V-pinches, multi-turn clusters and parked snap release).
  - Re-rendered all 34 published UI and routing previews across fresh UK routes and cities (Manchester, Central London, Milton Keynes, Bristol, Liverpool, Leeds, Edinburgh and Newcastle).

## Version 2.2.6.1 - Bug-fix release

- **Fixed close-up road alignment at cropped zooms (Z6–Z9):** normal consumer GPS scatter (3–10 m) magnified at `Z7–Z9` (`2×`–`8×` digital crop of Z6 tiles) could previously make the vehicle icon appear off the road beside thin road strokes and bend the start of the active magenta route sideways. ClioPlay now performs lightweight, display-only **Z6-reference visual road matching** across `Z6–Z9` (`Z4–Z5` remain untouched):
  - **Camera, marker and route origin move together in `1/16`-world-unit (Q4) space:** matches against exact sub-unit road vertices from the existing Z6 map data through the normal tile cache. A cache miss can read a tile from the SD card. The visual driving camera, vehicle marker and active route origin shift together so the car arrow stays at `(240, 211)`, clear of the bottom HUD cards, and the magenta route line starts beneath the arrow.
  - **Heading, active-route, road-class and hysteresis filtering:** penalises perpendicular cross streets using continuous `sin²θ` heading alignment (both while moving and while stopped at traffic lights via the latched driving heading), prefers Z6 roads aligned with the active route corridor (`≤ 45°`), applies a service-road (`cls 7`) penalty so nearby driveways/aisles do not pull highway or residential driving off-road, retains interior carriageway lock hysteresis on dual carriageways while releasing immediately at polyline endpoints for hitch-free Z6 tile-seam handoffs, and eases smoothly per frame with off-road debounce.
  - **Explore parity & untouched core navigation:** raw GPS, `car_lat()/car_lon()`, routing, off-route detection, road context, speed limits, speed cameras and ML history remain completely untouched; entering **Explore** starts on the visually snapped road position and preserves the snap offset across buffered orientation transitions.
  - Added host UBSan regression coverage in `src/tests/map-car-snap.c`, wired into both `src/tools/verify_ci.py` and `src/tools/verify.py`.

## Version 2.2.6 - Release

- **Unguided local ML learning & alerts** (full backwards compatibility with existing `mobility-ml.dat` `MML1` files - no active route required to learn everyday habits or receive repeat-slowdown warnings):
  - **Unguided Nearby-POI affinity:** finishing any unguided drive (or short chained stop) right at a mapped **Fuel** (`≤ 55 m`), **Parking** (`≤ 75 m`) or **Hospital** (`≤ 100 m`) POI now automatically learns preferred-POI affinity (deduplicated per session so explicit **Trip → Nearby** selections never double-count).
  - **Unguided Usual Parking learning & habitual car-park fallback:** arriving unguided at a mapped **Parking** POI (`≤ 75 m`) located `100–600 m` from a unique saved **Favourite** or **Recent** (skipping spots `< 100 m` from any saved place or ambiguous between multiple Favourites) automatically teaches that destination’s Usual Parking spot; in addition, any mapped **Parking** POI visited `≥ 3` times unguided - even with zero Favourites or Recents nearby - now acts as a Priority-2 Usual Parking fallback whenever you later route to a new destination `100–600 m` away from it (skipped if the target is itself a car park, a place with `≥ 2` direct arrivals `< 100 m`, or your current departure car park).
  - **Unguided Frequent & Cold-weather Slowdown alerts with dynamic decay:** `traffic_service()` now runs a lightweight forward lookahead across learned hard-braking hotspots (`40–350 m` ahead, filtered by directed road-arc heading and forward bearing cone to ignore opposite carriageways and cross streets) so **Frequent slowdown ahead** and **Cold-weather slowdown ahead** warn you during unguided commutes as well as active guidance. Hazard counts are now capped (`6` warm / `5` cold), decay smoothly by `-1` on non-braking passes once `≥ 4` journeys have elapsed (with cold counts decaying only at `≤ 3 °C` so summer drives never wipe winter ice spots), reclaim empty slots, and expire automatically when unvisited for `> 256` journeys (warm) or `> 512` journeys (cold) - mirrored in `tools/replay_history.py`.
  - **Weekday vs. weekend destination weighting:** `mob_journey_weight()` now pools same-regime days (`Mon–Fri` vs `Sat–Sun`) at `75%` when exact-day history is sparse (`35%` when exact-day routines have `≥ 3` sessions) while damping cross weekday↔weekend trips to `20–25%`, helping weekday commutes predict earlier in the week without leaking onto weekends.
  - **Unguided historical traffic warnings (`Likely traffic ahead`):** when **Route diversions** and **Learn driving history** are enabled on unguided drives (`≥ 5` recorded journeys), `traffic_service()` checks the current snapped corridor and a `~220 m` forward probe along `gps.course` against the current 2-hour time bucket, surfacing a one-shot amber **Likely traffic ahead** notice (`≥ 60 s` confirmed historical delay, once per congested road per trip) without proposing a diversion.
  - **Unguided-learned Usual Route proposals:** in addition to avoided arcs (`score ≤ -30`), **Usual route available** now also detects rejoin junctions where an alternate incoming road has strong unguided familiarity (`score ≥ +40`, driven 4+ times unguided) while the routed arrival road is unfamiliar (`score ≤ 0`), favouring familiar roads in the usual-route search and verifying `alt_pref ≥ old_pref + 40`.
  - **Auto-named unguided stops, predictions & frequent places:** short `≤ 45 min` unguided chained stops resolve labels from matching saved **Favourites**, mapped Fuel/Parking/Hospital POIs, or **Recents**; unguided **Destination Predictions** (`suggested_place()`) and **Add to favourites?** keyboard drafts (`frequent_named_place()`) now also prefer named mapped Fuel/Parking/Hospital POIs before falling back to street or town names.
- **Aligned Adaptive Auto-zoom & sustained-override guard:**
  - Aligned Adaptive Auto-zoom’s three learned speed regimes with `Z9–Z4`’s hysteresis tiers (`< 25 mph` / `Z9–Z7`, `25–45 mph` / `Z6`, `≥ 45 mph` / `Z5–Z4`) and keyed the applied `±1` offset from the hysteresis-smoothed base `auto_zoom_level`, eliminating boundary oscillation at `20` and `40 mph`.
  - Required manual zoom overrides in Auto zoom to remain active for at least **20 seconds** before recording a session vote (resetting the timer on follow-up zoom taps and cancelling if restored via **MAP**, **Explore**, or undone back to the starting Auto-zoom level), preventing accidental misclicks or brief look-ahead peeks from biasing learned Auto-zoom preferences.

## Version 2.2.5 - Release

- Added an **expandable live GPS HUD inside the top clock/temperature pill** (building on `qspi`'s NMEA `$GPGST`/HDOP/altitude and compass dial contribution in PR #8), designed to stay genuinely usable while driving without blocking the map, car arrow, status notices or controls:
  - **Adaptive three-tier layout with persistent seconds:** toggling the GPS HUD on immediately adds live seconds (`HH:MM:SS`) to the clock pill (persisted in `prefs.ini` as `gpshud=1`) and expands smoothly downward (`164 × 148 px`) on the driving map to display a recessed antialiased compass dial with pivot-aligned `N/E/S/W` markers, centre pivot cap and theme-tuned Day/Night heading needle, bold heading (`074° NE`), colour-coded horizontal accuracy (`$GPGST` error estimate with HDOP × 5 m fallback, green/amber/red at `≤ 5 m` / `≤ 15 m` / `> 15 m`), 3-bar signal indicator with satellite count, and a recessed key–value tray for **Altitude**, **Lat** and **Lon** (marine degrees & decimal minutes, right-to-left mirrored in Arabic and Hebrew, Metric/Imperial units).
  - **Popup-aware & non-blocking:** stays fully expanded while driving and alongside active status notices (`ETA`, `VOL`, `BT CTRL`, slowdown alerts and `OK to review` invitations), automatically switches to a **Compact** live strip (`164 × 52 px`: header + mini live compass, heading, accuracy and signal-bar count) above popups so confirmation and modal dialogs remain vertically centred, and folds cleanly to **Minimised** (`27 px`, keeping seconds visible) while browsing **Menus** or **Explore** - then smoothly glides back open on returning to the driving map. Mirrors cleanly with **Clock left** (`hudtopswap`).
  - **Direct toggle controls:** kept **Menu** compact (`Trip`, `Bluetooth`, `Settings`); toggle the live GPS HUD on/off from the driving map by pressing **Centre / OK** (or pushing the console knob) **twice within 4 seconds** (the first press still shows road name/ETA, and existing `OK to review`, Explore and `BT CTRL` priorities stay intact) or with one press of the physical console **REPEAT** button (`btn7`, default `GPS`, remappable via `cswmap.ini`).
  - Added full translations across all 18 languages, native regression tests, and a real-map demo preview (`src/docs/demo/v225-gps-panel.gif`).
- Expanded **Auto zoom** from Z6–Z4 to **Z9–Z4** (and allowed manual driving zoom and persisted `manualzoom` up to Z9 on standard Z6 map packs), widening the Adaptive Auto-zoom clamp to Z4–Z9. Default speed bands and hysteresis thresholds (`mph` / approx. `km/h`):
  - **Z9:** `< 5 mph` (`< 8 km/h`), zooms out to Z8 at `≥ 6 mph` (`10 km/h`).
  - **Z8:** `5 to < 12 mph` (`8–19 km/h`), zooms out to Z7 at `≥ 14 mph` (`23 km/h`), zooms in to Z9 at `≤ 4 mph` (`6 km/h`).
  - **Z7:** `12 to < 25 mph` (`19–40 km/h`), zooms out to Z6 at `≥ 27 mph` (`43 km/h`), zooms in to Z8 at `≤ 10 mph` (`16 km/h`).
  - **Z6:** `25 to < 45 mph` (`40–72 km/h`), zooms out to Z5 at `≥ 48 mph` (`77 km/h`), zooms in to Z7 at `≤ 23 mph` (`37 km/h`).
  - **Z5:** `45 to < 65 mph` (`72–105 km/h`), zooms out to Z4 at `≥ 68 mph` (`109 km/h`), zooms in to Z6 at `≤ 42 mph` (`68 km/h`).
  - **Z4:** `≥ 65 mph` (`≥ 105 km/h`), zooms in to Z5 at `≤ 62 mph` (`100 km/h`).
- Preserved full sub-unit vertex precision at cropped zooms **Z7–Z9** (retaining all four fractional bits of Z6’s 12-bit road vertices) and placed street names beside visible screen-clipped road segments where there is room, avoiding the car marker, HUD cards, clipped route geometry and temporary bottom street-name pill (refreshing once on handoff) and deduplicating full-length road names. Works with existing map packs.
- Tightened **View diversion** / **View route** Explore framing to use the full `480 × 272` viewport (`448 × 240` fit box up to Z9, visually centred vertically) instead of dropping out prematurely.
- Added `--only` / `--gif` and `--list` support to `tools/regenerate_gifs.py`, `tools/render_previews.py` and `tools/render_mapless_gifs.py` so individual demo GIFs can be re-rendered in seconds (merging cleanly into `docs/demo/manifest.json`), and regenerated all demo GIFs with Auto zoom enabled at road-matched driving speeds (or `0 mph` / Z9 for stationary workflows).

## Version 2.2.4 - Release

- Added **expanded local on-device machine learning** in a fixed-capacity, integer-only companion model (`clio843/mobility-ml.dat`, `MML1`, ~26 KiB, FNV-1a checksummed atomic saves, strictly opt-in under **Learn driving history** and wiped by **Clear driving history**, with zero cloud or telemetry):
  - **Personal road-class & cold-weather ETA calibration:** learns per-road-class and roundabout travel-time multipliers with Bayesian shrinkage to calibrate unfamiliar roads, plus separate cold-weather profiles whenever vehicle exterior temperature is `<= 3 °C`.
  - **Dwell-time, multi-leg trip chains & recurring intermediate stops:** tracks `(previous origin, current origin, dwell duration) -> destination` chains across reboots to improve contextual destination predictions, and detects recurring intermediate stops (from short `<= 45 min` chained stops or explicitly added stops) to offer **Usual stop available · OK to review** → **Add usual stop?** confirmation.
  - **Preferred-route ("Usual route") recommendations:** learns regularly driven arcs and voluntarily avoided arcs on forward off-route forks (ignoring U-turns, active traffic warnings and already-known congested arcs so temporary traffic detours never pollute permanent route preferences). Solidifies both visual and textual distinctions from historical traffic diversions: traffic offers highlight the congested bypassed section in yellow and display **Traffic diversion available** → **Take traffic diversion?** (**Likely traffic ahead**, **View diversion**, **Diversion selected** / **Diversion unavailable**, Itinerary **Diversion**), while usual-route proposals keep the active route in its normal route colour (no yellow) alongside the dashed teal usual road and display **Usual route available** → **Use usual route?** (**Based on your usual route**, **View route**, **Usual route selected** / **Route unavailable**, Itinerary **Usual route**).
  - **ETA reliability / uncertainty bands:** maintains online integer Mean Absolute Deviation (MAD) per directed road and 2-hour time bucket, displaying realistic **`~X-Y min`** ETA ranges in the HUD and Itinerary when route spread is at least 3 minutes and preferring more consistent diversion candidates.
  - **Adaptive Auto-zoom personalisation:** gently learns per-speed-band Auto-zoom preferences (`±1` zoom level after consistent overrides, clamped to Z4–Z6).
  - **Learned Nearby-POI affinity & Usual Parking spot:** boosts regularly chosen Fuel, Parking and Hospital POIs in **Trip → Nearby** with a cyan star indicator, and offers **Usual parking available · OK to review** → **Route to usual parking?** confirmation when routing to a destination where you repeatedly park 100–600 m away.
  - **Repeat hard-braking / unmapped slowdown alerts:** detects recurring `>= 9.0 mph/s` deceleration hotspots across sessions (and separately in cold `<= 3 °C` weather), surfacing a subtle amber **Frequent slowdown ahead** or **Cold-weather slowdown ahead** cue once per road per trip and penalising bumpy cut-throughs in diversion ranking.
- Added **route-coloured stop/destination endpoint markers and POI highlighting** on the map (`draw_trip_markers()`, `poi_trip_prepare()`, `poi_icon_tinted()`): every active and upcoming stop renders a route-coloured ring matching the diversion junction dot aesthetic, and the final destination renders a route-coloured bullseye ring. When a stop or destination targets a visible map POI (Fuel, Parking or Hospital), the POI badge itself is highlighted in the route colour (`C_ROUTE`) instead of drawing an overlapping dot over the icon.
- Made the **secondary ("Then …") manoeuvre pill expandable for roundabouts**: `HC_TURN_NEXT` stays compact (`24 px`, 17 × 17 icon) for normal turns and smoothly expands upward (`43 px`, locked bottom edge via symmetric `hud_lerp()` rounding) when the follow-up manoeuvre is a roundabout so the full 35 × 35 roundabout diagram with centred exit number and **Take exit N** detail is clearly legible.
- Added the desktop offline **`tools/replay_history.py`** CLI (Python stdlib only) to replay `history.prev.dat` / `history.dat` against a single `route.cpr` or multi-region `atlas.cpa` map rebuild, run pure-Python DBSCAN endpoint denoising, preserve UI preferences (`zoom`, `POI affinity`, `parking`), and emit verified `mobility.dat` (`MOB1`) and `mobility-ml.dat` (`MML1`) files without printing raw coordinates.
- Added translations for all new local ML, traffic-diversion and usual-route prompts across all 18 interface languages, widened `notice_text` to prevent multi-byte UTF-8 truncation, added comprehensive UBSan host tests and Python↔C binary parity tests (`tests/test_replay_history.py`), and added/updated real-map demo GIFs (`v224-ml-eta-and-habits.gif` on a clear-road Durham route, `v224-ml-slowdowns.gif` on a York route, `v224-ml-parking-and-pois.gif`, `v224-ml-adaptive-hud.gif`, `v223-secondary-manoeuvre.gif`).

## Version 2.2.3 - Release

- Added **Offline Nearby POIs** as a fourth Trip tab (**Itinerary → Recents → Favourites → Nearby**) and as a source inside **Add stop** and **Change destination**. Scans installed map tiles completely offline (two-pass Z5 3 × 3 inner tiles plus expanding Z3 rings) for **Fuel**, **Parking** and **Hospital** POIs, sorted by distance with 16 × 16 antialiased category badges and route, add-stop and save-to-favourites actions.
- Added a **secondary ("Then …") manoeuvre cue** (`HC_TURN_NEXT`): when a follow-up turn or roundabout occurs within 250 m of the next manoeuvre, a compact frosted-glass pill with a precomputed 17 × 17 antialiased icon docks above the Turn card and smoothly promotes as you complete the current manoeuvre.
- Added a **View diversion** third button to the **Take diversion?** confirmation popup. Selecting it closes the popup and opens north-up Explore framed around the proposed diversion split, bypass and rejoin points for inspection; pressing **MAP** returns to the driving view and re-opens the same confirmation popup (or reports **Diversion unavailable** if the offer expired).
- Added **AVRCP 1.3 `RegisterNotification`** support (`EVENT_PLAYBACK_STATUS_CHANGED` and `EVENT_TRACK_CHANGED`) in `clioa2dp` for immediate track, playback-status and ClioPlay Link destination updates, with automatic fallback to periodic polling for phones that reject notifications.
- Deferred regional `atlas.cpa` graph validation until routing actually opens an atlas (`atlas_validate_graph()`), avoiding eager cold-boot scans of large multi-region atlases while preserving full structural validation before routing.
- Fixed scrollable Itinerary layout and connector lines: itineraries that exceed one page now display whole, vertically centred stops and draw vertical connector lines strictly between consecutive visible circles on the same page, preventing a stray vertical line from appearing above the top stop while scrolling.
- Added Debug-only `RSS_KB` and `FREE_KB` memory telemetry to five-second `FRAME 5S` summaries in `clio843/state.log`.
- Added the desktop `tools/favourites_tool.py` CLI to list, export and import `faves.dat` and `recent.dat` (`CLP2`) in CSV, JSON and GPX formats with atomic writes and deduplication.
- Added translations for all new interface labels across all 18 languages, unified the freestanding ARM runtime header (`arm_runtime.h`), cleaned up stale AVRCP comments, and expanded host regression tests and real-map Newcastle demo GIFs.

## Version 2.2.2 - Release (Major Performance Optimisation)

- Increased the Bluetooth PCM prefill from 150 to 200 ms for more playback headroom under UI load.
- Reused the finished map while parked and updated only changed framebuffer rows when the driver supports partial writes.
- Prepared Explore rotation backgrounds and parked menu, popup and pill transitions before playback. Prepared frames play in order when a refresh runs late. Routine Bluetooth and clock updates wait for a prepared transition to finish.
- Raised live and buffered animations and steady HUD updates to a 20 FPS target. Moving maps still target 10 FPS and route calculation caps the entire display at 5 FPS.
- Kept the current menu page visible as taller status notices resize it. Scrollable rows move and fade at the edges as the available height changes.
- Made Itinerary's footer a single row. Use Left/Right to wrap between its available buttons, including Cancel route and Diversion.
- Added wraparound on menu lists, dialogs, and keyboard controls. Trip tabs use Left/Right; the soft keys retain their zoom and text-entry actions.
- Removed the right-soft-key Bluetooth pairing shortcut; start pairing from Pair new phone at the top of the Bluetooth list.
- Replaced the heading notice with on-demand road names. Press Centre / OK to show the current road for about four seconds. During guidance, the ETA and remaining distance appear too. Console INFO and REPEAT offer the same information.
- Centred the Latitude and Longitude labels and values in the manual coordinate entry fields.

## Version 2.2.1 - Release

- The guided installer and navigation builder accept multiple matching OSM extracts for one cross-border build. The installer merges them locally and rejects conflicting versions of shared objects.
- Bluetooth SBC decoding uses less computation while preserving the same PCM output and playback configuration.

## Version 2.2.0 - Release

### Changes in this version

- Introduced optional, offline driving-history learning. Fresh GPS observations are recorded independently of active navigation and only successful Barcelona power-off sessions train the model.
- Added contextual suggested trips in the map status pill, with provisional startup GPS reconciliation, adaptive day/time and recency scoring, ordered early-trajectory evidence, confidence hysteresis and offline destination naming. OK opens an explicit Yes/No confirmation; BT CTRL retains playback priority and displays BACK to review. No suppresses that destination for the current recording session. The empty Itinerary retains the original destination-entry layout.
- Added an optional stationary-startup frequent-place favourite prompt after five completed visits across three dates within 90 days. It never repeats for the same place unless history is cleared; Yes opens the existing Favourite keyboard with a suggested name when available; only Save adds the favourite, without starting navigation or changing prediction confidence.
- Added directional historical road-time profiles, traffic-adjusted ETAs and an explicit local Diversion choice with gold/yellow bypassed geometry and an aqua/teal alternative. Existing map formats and static CH/QAD7 shortcut weights remain unchanged.
- Shared route geometry remains magenta; dashed teal alternatives, yellow bypasses and junction markers distinguish proposed changes. A small centred frosted-glass map badge shows the approximate saving near the decision point; the glass HUD announces the offer with context-sensitive Back/OK instructions; direct map confirmation preserves Bluetooth controls and driving zoom.
- Diversion invitations use a persistent single line with the established success green announcement and blue context-sensitive review instruction, until acceptance, rejection or expiry.
- Declining a diversion suppresses only its bypassed section; later independent offers remain available, and diversion confirmation initially selects Yes.
- Organised Settings into Display, HUD layout, Navigation, Driving history and System subpages; preferences and their stored values are unchanged.
- Added history, destination suggestion and diversion controls in Settings, including a confirmed clear-history action. Private data is excluded from the publication.
- Fixed Bluetooth phone names and connected-state identity when switching between saved devices; both remain keyed by hardware address.
- Completed the new navigation and HUD translations across all 18 interface languages, and added missing-key regression checks.
- Added native regression cases and two controlled preview storyboards. Historical traffic estimates use recorded driving history.
- Added a software-only update mode with verified staged copies, a dated software backup and rollback; existing maps, settings and personal history remain untouched.

## Version 2.1.8 - Release

### Changes in this version

- Fixed itinerary connector lines extending towards the Add stop action when additional targets are off-screen. Connections now join visible markers only.
- Increased trip capacity from five to ten targets in total (nine intermediate stops plus the final destination). Saved trips use CTR4 only; unfinished trips from older formats cannot be resumed.
- Removed obsolete saved-place, map, routing and bundle-format readers. Current CLP2 places and current navigation packs remain supported; unsupported formats require fresh data.
- Reduced the size of confirmation dialogs and their action menus while retaining readable labels, existing choices, focus targets and animation behaviour.

## Version 2.1.7 - Release

### Changes in this version

- Restored **BACK** to return to the previous page without advancing or applying a coordinate draft.
- Added a full-width **Next** key at the bottom right of the coordinate keypad. The **±** and **.** keys share the bottom-left column; **0** remains in the middle.
- **Next** validates both fields and opens optional naming; invalid entries stay editable. Soft-right still cycles latitude/longitude and soft-left deletes.
- Updated directional/rotary navigation, regression checks and demo capture scripts.

## Version 2.1.6 - Release

### Changes in this version

1) Simplify coordinate page. Only keypad. Soft right will cycle between lat/long and wrap back around to the other side, while soft left is delete.
2) Vertically recentre the trip symbols (circle & squares) within the selection window
3) Add further customisability in settings:
   - Status pill on left / Time & temp pill on right (DEFAULT VALUE), Status pill on right / Time & temp pill on left
   - Speed pill in left / Direction pill on right (DEFAULT VALUE), Speed pill on right / Direction pill on left
4) If hw_bluetooth = 0, hide all bluetooth-related functionality in the UI.

## Version 2.1.5 - Release

### Changes in this version

- Resized the trips pages to fit in-between the top and bottom pills. Only the keyboard expands to allow more room for entering destination names.

## 2.1.0 - Release

###  Changes in this version

- Replaced full-screen menus with animated frosted-glass panels on the map.
  Menu, Bluetooth and Settings retain the lower driving pills when space allows;
  Trip and entry pages expand for more room. The clock and live status notices
  retain their position and lifetime across pages.
- Rebuilt Trip around Itinerary, Recents and Favourites tabs, opening Itinerary
  first. Each tab remembers its selection; saved-place lists can show seven rows.
  Add stop and Change destination share Recents/Favourites/Coordinates sources
  and a review step before applying changes. Stop actions preserve the route's
  destination and use the existing persisted trip model.
- Reworked Settings into centred label/value groups with adjustment chevrons,
  a language chooser and no brightness slider. The version footer is retained.
- Pinned Pair new phone above saved devices, with a right-soft-key shortcut.
  Device actions follow the Bluetooth address if the list changes asynchronously.
- Rebuilt naming keyboards for all 18 languages with native-script keys,
  QWERTY/AZERTY/QWERTZ ordering where appropriate, separate symbol modes, denser
  character pages and wrapping directional navigation. Japanese separates kana
  scripts; Chinese offers common Hanzi plus a syllable/character browser; Korean
  retains Hangul composition. Accented keys align on the base character.
- Kept the map at its normal 10 FPS target under menus, with 15 FPS panel/focus
  transitions and the existing whole-UI 5 FPS route-calculation cap. Text bounds
  are cached from glyph masks rather than scanning a temporary framebuffer.

- Made the exceeded-speed-limit outline continuous and equally thick along its
  straight edges and rounded corners, preserving its smooth red fade and pulse.
- Thickened the inset speed-limit badge outline while retaining clearance from
  the surrounding speed pill in both themes and for every limit type.
- Removed the explanatory tip line from latitude/longitude entry. Input
  validation and error messages remain available.

### Added

- A current-version summary in the README and this maintained version history.
- Updated native GIF previews and remote/physical-console workflow checks for
  the new menu, keyboard and itinerary presentation. Host checks and previews do
  not establish physical head-unit performance or compatibility.

## 2.0.0 - Baseline

The baseline for this history includes the major UI redesign: full-screen maps,
animated frosted-glass pills and popups, updated roads/POIs/vehicle marker,
remote and physical-console controls, coordinate destinations, and day/night
boot artwork with a cross-fade into the UI. Detailed behavior and validation
limits are documented in the current user and build guides.
