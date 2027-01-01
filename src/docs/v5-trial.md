# ClioPlay vehicle verification checklist

## Version 6.5.0

- With ordinary driving and the vehicle parked at each review, scan a completed drive twice. Confirm the same dated receipt in Link, the right units and one contribution to the profile. Check after a power cycle and after another drive between the same points.
- Check **MAP → More → Smoothest** and **Route options**. Verify that the preference persists, sparse history leaves choices unchanged and explicitly saved routes survive.
- Check the distribution and time periods in **Car → Driving Insights**. Compare fresh GPS readings with a gap, a stop and a gradual turn. Use simulator replays for acceleration timing checks.
- On a test card, clear history, sync again and check that learned figures disappear. Repeat with weather disabled and check that the wet and dry groups disappear while ordinary driving history remains.

## Version 6.4.1

- With Bluetooth music playing, let the **Driving dynamics** graph fill. Watch the left edge through several updates, including a scale change. Check both map widths, Dashboard Only and reduced motion. A genuine GPS gap should still clear the trace.
- While parked, let a **Suggested trip** card appear over a widget. Move the selection, change tracks and check that the card stays visible. Dismiss the card and check that the previous widget returns. Repeat with the countdown running to expiry.

## Version 6.4.0

- Load a previous seven-widget order. Check that Driving dynamics follows Trip computer. Move it, hide it, restart the unit and sync settings with Link. Check that both the order and the on-car visibility survive.
- Check both dashboard widths and sides with guidance and playback active. Confirm Full Map stays clear, returning to Split restores the selected card and a call can interrupt and return to it.
- Have a passenger check the graph and signs against sustained speed changes. Check that the curve meets each point with no extra peaks, that Reduced motion disables the sliding transition and that GPS loss produces a gap with a fresh baseline on return. Confirm trip peaks clear on a new trip and after sleep.

- While parked, open **MAP → Explore** with the remote and the console. At maximum zoom, tap once in each direction and check that opposite taps return to the same point. Press **OK** and then **BACK**. Check that the point is still centred, zoom out once for normal panning and confirm **MENU** still opens Settings.
- Compare routes to a single destination with the arrival clock visible. Check that highlighting each route updates the clock by the displayed journey duration, including a route marked with **~**. Repeat without personalised estimates. Open **Trip** and verify that browsing choices has left the confirmed itinerary intact.

## Version 6.0.1

- On both map sides, open Bluetooth → Pair new phone in Balanced and Wide. Check that opening the code leaves the menu, clock and map in place. Pair, scan and dismiss with Done or Back. Repeat from Full Map.
- Update a backed-up v6.0.0 installation over Bluetooth and check the running version after a cold start.

## Version 6.0.0

- Start with an existing 5.3.4 card backup. Check settings, favourites, history and navigation data after a software-only update. Confirm Dashboard appears just below Display.
- While parked, switch map sides and widths, change the cabin palette, cycle motion settings and compare Full Map and Trips. Start in Dashboard, press MAP, open a drawer, then press MENU and BACK. Check that the preview closes and Dashboard returns. Repeat from Full Map, including while Trips is zooming.
- Start a multi-stop trip, choose a route and shut down. Verify the same leg resumes without a prompt after a short stop, an overnight stop, and a full cold start. Repeat without GPS and confirm guidance starts when a fix returns. Check that cancelled and completed trips stay closed.
- With the engine off, turn on the unit, then start the engine. Check for a continuous driving view and no trip summary. Check a real key-off after driving still gives the normal summary. Verify the sweep on Fast Wake with each built-in theme.
- With music paused, send data through Link. Check that the player disappears until the phone supplies music metadata. Remove GPS reception and verify that the corner shows the fix status whenever higher-priority messages clear.
- Open Trips during navigation. Follow the car through zoom and rotation in both directions. Change alternatives and legs. Reverse the transition halfway through and check for stale labels or map jumps.
- Try both soft keys from Full Map. The first press must restore the selected widget. Try the knob with and without a contact list and with Reverse knob enabled.
- Test Bluetooth playback and pause, disconnect and reconnect the same phone, then connect another phone. Check the source, station and frequency for FM, MW and LW. Test AUX separately.
- Scan the pairing and sync codes on both sides of the screen. Check incoming and outgoing calls, active-call actions and the Full Map call timer.
- Compare cold start and wake, memory use, compositor cadence and map performance against a known working card. Inspect DASH_READY, OVERLAY_READY and OVERLAY_ABORT in the debug profile. Check for missed inputs while recalculating.
- Have a passenger check road labels, manoeuvres, speed limits, cameras, motorway signs, lane arrows, suggestions, message timing and arrival notifications on a drive.

- Compare the five startup sweeps in Day and Night. Verify the Scenic Aqua ticks light without changing length, the logo is unobstructed and Fast wake matches the cold screen.
- In Explore, press OK at a map point. Check Route here, Cancel, Add as stop and Change destination. Confirm the action bar leaves the map visible.
- On a backed-up standard card, test both a changes-only transfer and **Use full update**. Check the signed version, promotion, restart and Link rescan. Repeat a cancelled trial and check recovery.

## Historical checks

The sections below describe older releases. Their control assignments and pill layouts are retained for historical reference.

## Checks for v5.3.4

- Cold start across Factory default, Clio Orange, Megane Ivory, Scenic Aqua and Laguna Silver in both Day and Night modes. Verify the resized centred lockup matches across all five instruments and that the red needle and pivot cap glide smoothly over the icon and wordmark on the three needle dials.
- Sync Driving Insights to ClioPlay Link after a few drives and check that each road type displays its applied ETA pace with proportional bars, and expands to show the uncapped recorded pace, applied ETA adjustment and `(at limit)` indicator where applicable.
- Confirm existing learned driving history loads cleanly after upgrading without resetting prior drives.

## Checks for v5.3.3

- Compare cold startup time and first map responsiveness with the prior build on the same card. Check the sweep runs once across all five built-in themes (including Factory default's central Clio dial), never redraws over navigation and exits on early power-off. Verify the final image matches Fast wake and the older launcher fallback.
- While parked, set Day to Factory and Night to Clio Orange. Cold start in each period and check the white Day splash and vehicle icon, white Day map background, central full-length needle, HUD, map and fade. Repeat with Scenic Aqua and Laguna Silver, then Megane Ivory and Factory.
- Verify a scheduled switch, a headlight switch and fast wake with different day and night choices. Check brightness and contrast at both settings.
- Save a mixed pair, set a custom future route colour, restart and verify the map override. Restore the saved pair and verify both rows.
- Check a retired v5.3.2 preset in `prefs.ini` resets cleanly to Factory default on both the boot splash and UI, while user-edited custom palettes remain intact and changing one period leaves the other unchanged.

## Checks for v5.3.2

- Confirmed in the car with the battery-powered BOYA BY-M1 and RCA adapter. Repeat a two-way call after updating, including Phone only handoff.
- Check the message icon, sender and text with music and an active route, then disable alerts and check that the next message stays private.
- Cold start with Factory, a preset and a custom palette in Day and Night modes. Check that the fade reaches the matching driving map.

## Checks for v5.3.1

- Compare Factory, a preset and a saved custom palette in Day and Night modes. Check the same area of the map through the HUD and menus.
- Cycle Frosted glass with Left, Right and OK. Check text on light and dark backgrounds. Restart and confirm that the chosen level survives a palette change.

## Checks for v5.3.0

- While parked, compare the menu width and alignment in two interface languages. Include the Bluetooth QR panel.
- Start a trip and return to Navigation during calculation. Check that the map transition finishes and the same search resumes.
- Check that a temporary loss of GPS during a failed route search leaves the destination in place and that calculation resumes after a fix.
- Compare a signed junction on an active route and in free driving. Check the countdown and lane highlighting against the installed map coverage.

## Checks for v5.2.2

- With the vehicle stationary and secured, check two reverse-to-neutral cycles, including rapid re-entry. Check the camera remains visible throughout reverse and navigation returns after each exit. Repeat after a fast wake.
- With Debug log enabled, check `csw.log` for CAN SCREEN src=1 on camera entry and src=0 on release. SCREEN NAV value=0 indicates the driver accepted the navigation plane request. SCREEN PRESENT src=1 indicates a successful frame write. Neither proves the physical display is visible. Times are in milliseconds.
- On a Laguna III with inverted dial movement, enable System → Reverse knob. Confirm clockwise moves down the list, restart, then verify again. Check knob press and joystick directions remain unchanged.
- Verify Left and Right on Phone and Map colours. Confirm Reset still requires OK.

## Checks for v5.2.1

- On a stationary vehicle with the parking brake applied and the foot brake held, confirm the OEM camera appears in reverse. Return to neutral and check the full map and brightness return within one second. Repeat quickly, then with a menu open. Check standby stays dark and normal wake still works.
- On Windows with osmium-tool on PATH, build a coastal region such as Pomorskie from the extracted desktop ZIP. Check map, routing and ocean layers with a fresh coastline cache and on reuse.
- Test full and changes-only updates from standard v5.2.0 and v5.1.4. Confirm v5.2.1 after restart.

## Checks for v5.2.0

Back up the card first. Perform these checks while parked.

- Start with standard v5.1.4 and use Sync from Car. Send Changes only from Link. Confirm on the car, wait for Saved, then cold boot. Check the version notice, scan again and confirm v5.2.0. Repeat on a separate v5.1.4 copy with Use full update. Confirm the SD launcher is unchanged and fast wake works after a second cold boot.
- Compare with a desktop software-only update. Both paths use the same fast-wake script.

- With phone features off, check music and remote controls. Enable Calls and verify Phone only. Connect a powered line-level microphone to the car’s AUX input, select the Bluetooth music source and choose Car call audio → RCA / AUX mic for the paired phone.
- While parked, try incoming and outgoing calls. Confirm both directions, mute the external source to check routing, test simultaneous speech and listen for echo or gaps. Try the gain and filter controls. Switch to Phone only, end the call and confirm music resumes. Check that a different paired phone does not inherit microphone permission.
- Enable **Message alerts**, grant phone permission and receive a text while listening to music. Check the sender and short preview, including under BT CTRL. Check the **New message** fallback with restricted sharing. Turn alerts off and repeat. Switch phones and check that permissions do not transfer.
- Compare clock and GPS recovery with a cold start over repeated short and long fast-wake cycles, including a second shutdown during recovery. Check the remote and vehicle state.
- Enable contact sharing. Use a soft key to switch from Favourites to Recents. Verify time, scrolling and dialling. Reopen Recents and check that the list is still present. End a call and check that only new entries are added. Disconnect and check that names disappear.
- Compare Match theme on Scenic Aqua and Clio Orange in both modes. Confirm later legs change colour. Set distinct **Navigation route** and **Future route** colours in both Day and Night. Save, restart, sync with Link and preview a three-stop trip. Check the next leg uses the current route colour when you advance.

## Checks for v5.1.4

- During an active call with the Phone widget open, verify no duplicate **In call** row appears in the status corner.
- On the main active-call Phone screen (not inside **OK: Actions**), press **Down** and confirm the widget compacts into the **In call | 0:00** strip underneath the clock; press **Down** or the clock-side soft key again to expand back to full size. Open **OK: Actions** and confirm **Down** scrolls actions instead of compacting.
- While compacted, verify **BT CTRL** playback controls work normally and switching to Weather/GPS or opening Settings moves **In call | 0:00** to the status corner cleanly.
- After updating over Bluetooth from an older SD card (such as v5.1.1), wait for the first promoted cold boot and `ClioPlay 5.1.4` notice, then cold-start again and confirm the boot splash no longer shows the old SD version.

## Checks for v5.1.3

- Open Settings from every Weather and GPS size and from Phone. Try both clock positions. Check that the divider, weather icon and temperature stay level and the last Settings row fits.
- During a call, check the minute rollover with the widget closed, with an active route and with BT CTRL open. Trigger a volume change and an action notice. Verify that hanging up removes the call line while ETA remains.
- Transfer an update while parked. Verify that Link shows the version sent, then confirm on the car. After a cold start, wait for the version notice and scan **Sync from Car**. Also test a cancelled install and confirm the scan still reports the original version.

## Checks for v5.1.2

- While parked, choose **Phone only** twice during a call. Verify audio on the handset, note any manual routing, check the timer and end the call from the phone. Dial a favourite, end from ClioPlay and receive another call without reconnecting.
- With no destination, sync using a phone GPS fix and verify +1h through +6h. Repeat after scanning a distant route. Test location denial and weather opt-out.
- Change Day and Night appearances. Compare POIs on the map and in Nearby, the compass, forecast icons and an unknown limit. Verify the red border on a confirmed limit.

## Phone sync and parked map checks in v5.1.1

One iPhone user confirmed contact sync and call controls on the D3 diagnostic receiver included in v5.1.1. The v5.1.0 receiver stopped on pending connections. D2 discovered both services but passed a 10-byte address to a kernel requiring at least 12 bytes. D3 corrected the address length. This test does not establish Android compatibility or in-car voice audio.

- Reconnect an approved phone after a cold boot. Verify automatic sync, a manual refresh and Recent calls. Repeat with Calls off. Confirm favourites survive both a reboot and loss of contact sharing.
- While parked, keep Day selected and change between two different appearances with Match theme active. Check the map behind Settings and after closing it, without opening Trips Preview. Repeat in Night, with a saved theme and with Sync to Car. Verify Original keeps the factory colours.

## Map and phone checks

- Upgrade a card with an existing appearance. Check Match theme in Day and Night, then Original. Edit a custom map in Link and verify the route, vehicle, road outlines and labels on the LCD. Save a theme, restart and sync it back to Link.
- Confirm Phone is hidden without Bluetooth. On a fresh installation check Calls and Auto-sync contacts are off. Confirm music and navigation still work with both disabled.
- While parked with a consenting caller, test iOS and Android. Grant and revoke contact sharing, refresh recent calls, save and reorder favourites, then disconnect and check the temporary contact list clears.
- Test dialling, Answer, Decline, closing and reopening the widget during a call, End call and Phone only. Confirm audio in both directions on the handset or speaker. Record any manual routing needed. Verify that music controls return after the call.

## Regression checks

- Sync a forecast with GPS, disconnect the phone and test a cold start and Fast wake. Confirm remaining forecasts appear immediately at the last saved location before GPS locks, transition cleanly once GPS locks, and show **Forecast expired** immediately after 24 hours.
- Test Status left and Clock left on the remote and console, with BT CTRL available and unavailable. Confirm Explore zoom and keyboard actions stay fixed.
- Scan a multi-frame sync, obscure the camera midway, then resume. Confirm all frames arrive, the checksum passes and music resumes only after completion.

Keep a full private SD-card backup and a known-good prior runtime before applying a software-only update. From `src`, run `python3 tools/verify_ci.py --host-only -j 10` and `python3 tools/rebuild_arm.py`. Complete normal updater checks before using the car. In Link run `node --test tests/*.test.mjs`, serve the updated files and verify that the service worker has loaded the new assets.

While parked, verify startup, GPS date, controls, display layout, Bluetooth pairing, Sync from Car and the QR frame cycle. Review learning and autonomy preferences; confirm habitual weather defaults off. Verify sensor temperature takes priority and `~` marks forecast fallback. Complete and shut down ordinary drives so learning is committed. Observe the Maps → Trip drawer and ETA+ once support qualifies. Record actual arrival and displayed ETA at safe stationary points, with weather support and unexpected fallback. Do not interact with test tools while driving.

Check manual/assisted/intelligent route starts, previews, saved and multi-leg choices, avoid settings, resumed trips, and ordinary recovery. Test diversion notices and undo only under safe conditions. Report unintended changes rather than forcing a diversion. Evaluate responsiveness during route recalculation and forecast transfer.

For habitual weather, save Home or Work in Link, turn on Habitual weather and tap **Sync to Car** once. Check forecast availability after a restart. Turn the Link switch off and send a regular forecast. Confirm that regular forecasts take priority and that habitual forecasts stop updating and expire. Test disabling Adaptive weather in Link and driving history on Carminat separately. Do destructive clear-history or interrupted-write tests only on a disposable backup card. Keep backups private.

For feedback record firmware/Link revision, reproducible steps, expected/observed behaviour, rough latency and whether ETA+ appeared. Collect at least 30 new completed journeys as an initial accuracy check; do not infer weather benefit from a handful of observations. Share only sanitised logs or aggregates. Full linking, hardware performance, translation fit and predictive usefulness remain release checks. Restore the known-good runtime if unreliable. No further estimator research is required unless a concrete failure justifies a targeted fix.

## Weather recovery trial

While parked, use the matching v5 Link and both rebuilt native executables. Enable Adaptive weather and online services in Link. With valid GPS, start a calculated route, scan **Sync from Car** for its regions, and tap **Sync to Car**. If Link asks to replace existing route forecasts, approve only if you intend to replace them. Check the map’s journey display after the route sampler has run. The emulator exposes clock trust, usable forecast counts, rain coverage and age for more detailed checks. For habitual forecasts use one ordinary **Sync to Car** with the Link switch enabled. If any stage fails, report the final status and a sanitised Bluetooth log. Ordinary navigation must work with weather unavailable.

## Bluetooth runtime update

Use a spare SD card with the matching launcher and signing key. Test the
standard v5.0.2, v5.0.3 and v5.1.0 starting versions separately. Check legacy history
archives once on v5.0.2 and existing v5.0.3/v5.1.0 history stays active.
Follow [the update procedure](updating.md#bluetooth-runtime-updates-from-link).
Start from the map with no Bluetooth menu open. Verify that missing GPS,
replayed metadata and a pending installation cannot open the update screen.
Check that Back cancels and the screen stays closed while Link still has
the old metadata. Retry from Link and verify that the screen opens again.
Verify that the connected phone menu offers Disconnect and Forget only.
Try a patch, manually select a full package, and try a mismatched base.
Confirm Link prompts for another start after downloading the fallback.
Check a complete transfer from iOS and Android separately. Record elapsed time,
packet gaps, audio routing and watchdog behaviour. Interrupt a transfer, resume
from Link, and confirm progress advances without replaying completed groups.
Cancel at the signed version prompt and confirm the original software boots.
After a successful install verify a cold boot, then another cold boot and
QR sync. Check the original SD runtime still starts with the overlay removed.
