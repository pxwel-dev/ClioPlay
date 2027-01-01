# ClioPlay 6.4.0

After building on macOS, open **ClioPlay 6.app** in **Release-6.4.0**. Keep the adjacent **Simulator** folder in place. The desktop app displays the native 480 × 272 framebuffer and uses the C dashboard, map, route engine and input handlers from the ARM build. GPS, phone contacts, calls, weather and audio are simulated. The simulator does not place real calls or play audio.

## Try it

- **D** starts the Manchester to Old Trafford drive. **Park / resume** pauses movement. **D** again cancels the route. Quit the simulator during a drive and reopen it to resume from the last simulated GPS fix. At the final destination, a corner notification replaces the arrival dialog. Intermediate stops keep their continuation workflow.
- During the drive, press **F** to cancel guidance and keep driving along the remaining simulated road. Press **F** again to stop. This trace stays in memory for up to 512 points.
- With guidance off, press **V** to follow a simulated B5158 drive through a 40 to 30 mph change on the UK atlas. **V** restarts the trace and **F** stops it. The simulator uses the active cabin colours and units.
- **Esc** switches Split and Full Map. Double Esc within 350 ms opens Dashboard Only. From there, Esc returns to Split and double Esc opens Full Map. **B** switches Dashboard Only and Split without timed presses. Use either **↑** or **↓** to return to the same dashboard widget. Speed stays on the map side and directions move to the opposite corner. **Camera** places a fixed marker up to 42 metres along the route. Drive towards it to see the distance count down. **Notice** exercises the corner opposite the clock. In Dashboard Only with guidance, watch the destination row give way to the notice. Open Settings or take a call to check that the driving column stays still.
- **N** opens Trips. Select a route or open Trip or Options. Press **M** to leave Trips and open Settings. Press **Esc** to return to the driving view you started from. Try this from all three views. Try the mirrored layout using **Layout** to put the map on the right.
- **M** opens Settings. Choose **Dashboard** directly below **Display** to change the driving layout. The dashboard uses the global cabin colours, including day and night variants, focus, glass, text and accent roles. Motorway signs follow the cabin theme and retain the regional road shield. A fresh simulator starts in Laguna Silver Night.
- **A** cycles FM, MW, LW, AUX, idle Bluetooth and playing Bluetooth. **← / →** change the track. **Return** pauses or resumes in Full Map and on GPS and Weather. Full Map shows track and playback changes in the opposite corner from the clock. Pausing keeps the player in Widget mode. Changing source or disconnecting the phone frees its space. Use **−** and **+** (or **=**) to simulate radio volume changes without changing Mac audio.
- **W** cycles weather samples. The six-hour outlook fits above the player during free driving. When navigation leaves less space, use **↓** to see all six hours.
- **C** simulates an incoming call. Select Answer with **Return**. Press **Esc** for Full Map with a live call timer. Press **Esc** again to return to the call. Use **Q / E** to browse other widgets during a call. **Return** opens actions. **C** ends the simulated call.
- For pairing, choose **Settings → Bluetooth → Pair new phone**. Toggle **BT on/off** to simulate disconnection and reconnection. The Link code stays in the menu column.
- **T** previews the shutdown or suspend summary with the current trip or a sample receipt. Press **S** to step through the transfer. **T** closes the preview. The simulator returns to the drive when the countdown ends.
- **S** starts a simulated Sync to phone request. Each further press acknowledges the current frame. The final press confirms completion. **Esc** dismisses it early. The same optical panel appears in Trip Summary. On a unit, ClioPlay Link supplies the requests and acknowledgements.

## Driving controls

| Carminat | Mac | Action |
| --- | --- | --- |
| Left and right soft keys | Q and E | Restore the current widget from Full Map, then move through widgets and their tabs |
| Left and right | ← and → | Previous and next Bluetooth track in any driving view |
| Up and down | ↑ and ↓ | Return from Full Map, or scroll the current widget in either dashboard |
| Console knob | [ and ] | Scroll Quick Go, Nearby, Phone and call actions. Change tracks elsewhere. |
| OK | Return or Space | Play or pause, dial a selected contact, or respond to a prompt |
| BACK | Esc | Switch views, follow an active prompt, or leave a menu |
| MAP | N | Open or close Trips |
| MENU | M | Settings |

In **MAP → Explore**, zoom with **Q / E** or **[ / ]**. At maximum zoom each arrow tap moves the crosshair by 0.00001°. Zoom out once to pan faster. Press **Return** to review the selected point.

**Q / E** step through GPS, Weather, Quick Go (Journey during navigation), Drive Intel (Route Intel during guidance), Trip computer, Driving dynamics, Nearby and Phone. Nearby has Fuel, Parking and Hospital tabs. Phone has Favourites and Recents tabs. Moving beyond either end of a tab group continues to the neighbouring widget. The round markers count enabled widgets. Use **Settings → Dashboard → Widgets** to show or hide widgets and **Q / E** to move the selected widget.

In Driving dynamics, the simulator feeds the widget one speed sample per second. The [night sprint recording](../docs/demo/driving-dynamics.gif) interpolates speed and position at 25 frames per second for the map predictor and speedometer. The dashboard shows the road’s normal speed limit. Switch between Split and Dashboard Only with **B**. Toggle the simulated GPS fix to check the waiting state.

In Nearby, use **← / →** for tracks and **Return** to play or pause. Use **↑ / ↓** or the knob to highlight a place, then **Return** opens it in Trips. During navigation this previews an additional stop. Scroll back to the tabs to restore playback on **Return**.

The Phone widget appears with a connected Bluetooth phone and calling enabled. On disconnect, a selected phone list gives way to GPS. Reconnecting restores the saved selection unless you have switched widgets. Recents uses the paired phone's existing directory permission. The simulator supplies fictional entries. A visible navigation prompt takes priority over music and contact actions. Reverse knob still applies to the console rotary input.

## Using the simulator

The dashboard uses the same control rules and appearance preferences as the car. See the [widget and playback guide](../README.md#driving-and-map-browsing) and [notification behaviour](../README.md#shared-status-notifications). In the simulator, a key press replaces a remote or console input. Switching views preserves the active widget.

The [gallery](../docs/demo/README.md) contains native dashboard, menu, navigation, media, startup and phone recordings. The simulator uses a UK atlas and synthetic inputs. Test physical controls, performance, Bluetooth audio and QR scanning separately on the car.

## Rebuild on macOS

Run these commands from the checkout's src directory with the project build prerequisites, Clang, LLVM, LLD and a Python environment with Shapely. The optional optical check uses OpenCV and NumPy. Set CLIO_MAPS to an absolute local UK atlas directory if needed. The Mac build uses an APFS clone for the first map copy. Output goes to `../../Release-6.4.0` relative to src.

    python3 prototype/bake_weather.py
    python3 prototype/bake_speed.py
    python3 tools/rebuild_arm.py
    prototype/build.command
    prototype/check.command 2>&1 | tee build/check.log
    prototype/study.command
    python3 prototype/regression.py
    python3 prototype/verify_qr.py

The driving checks use AddressSanitizer and UndefinedBehaviorSanitizer in an isolated directory with the UK atlas. The regression runner uses UndefinedBehaviorSanitizer.
