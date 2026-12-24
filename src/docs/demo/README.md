# ClioPlay UI previews

## Calling and personalisation

| [Hands-free calling](hands-free.gif) | [HUD and map colours](personalisation.gif) |
| --- | --- |
| ![Enable external microphone audio, dial from Recent calls and answer a call](hands-free.gif) | ![Edit the Future route colour and save a theme](personalisation.gif) |

The Phone walkthrough uses native key handlers with fictional contacts, simulated call states, microphone levels and a message preview. The capture checks dial, end, answer and Phone only requests. Calls are off by default. Two-way audio requires a compatible unit and a self-powered microphone or powered preamp. The AUX input supplies no microphone power. **Phone only** uses the phone’s microphone and audio. [Set up hands-free calling](../personalisation.md#phone-settings)

The Personalisation walkthrough cycles through the Renault cabin themes, shows Standard frosted glass, changes the HUD accent and the colour of later trip legs, saves the theme and opens three calculated routes.

The Link demo
combines a browser capture with native Carminat frames. The preview
manifest lists the source frames for each clip.

All native GIFs use a fixed Night theme and display live weather in the clock
pill and Trips preview wherever applicable (hidden automatically in the
`hw_bluetooth=0` clip). Raw captures show the rendered colours, not the physical
LCD or its contrast correction.

## Update from Link

![Start an update in Link and confirm installation on the Carminat](v500-bluetooth-update.gif)

The walkthrough combines the portrait Link interface, a parked frame from
`trips-empty-layout.gif` and the native update screen. Tap indicators show
the two phone actions. Link reads the v5.1.4 to v5.2.0 changes-only package. Transfer timing and Bluetooth replies are simulated. The recording never installs software.
[Update guide](../updating.md#bluetooth-runtime-updates-from-link) · [Capture details](update-demo.json)

## Intelligent Navigation 2.0

| Preview | What it shows |
| --- | --- |
| [Automatic destination guidance](v450-automatic-destination.gif) | The first-use notice precedes automatic guidance after departure using controlled learned visits and calibration. **BACK** cancels the inferred trip. |
| [Passive traffic diversion](v450-traffic-passive.gif) | Follow the same London approach twice, watching the remaining distance decrease. Continue on the original route, then take the alternative; the unselected overlay disappears. |
| [Passive usual-route choice](v450-usual-passive.gif) | Compare familiar and current routes, watch the signed time difference and remaining distance, and see both branch outcomes without confirmation. |
| [Timed invitations, familiar stops and fuel](v450-timed-stops-and-fuel.gif) | Review parking, leave the invitation to expire (30 seconds of simulated time compressed for playback), press **OK** in BT CTRL to review a familiar stop, accept it and open Nearby Fuel. |

The new clips use real map-backed native captures and controlled history, GPS and directed-road matcher inputs. They illustrate the state transitions, not measured prediction accuracy or physical GPS reliability.

## Interface and driving previews

Start with the GIFs on the [main README](../../../README.md#navigation), or
open a clip below to see it at full size.

| Preview | What it shows |
| --- | --- |
| [Motorway signs and lane guidance](v400-navigation-lanes.gif) | Follow the calculated Fenham to Metrocentre route towards A1 junction 71. The sign counts down and the left lane is highlighted. |
| [Send a trip from your phone](v300-clioplay-link.gif) | Pair with the Connect QR, send a multi-stop trip, then use **Car → Sync from Car** to bring saved places and driving history back to the phone. |
| [Compare routes and manage stops](v400-route-preview.gif) | Open **MAP** on a three-stop trip in Manchester, compare routes, open the itinerary and try **Avoid motorways**. |
| [Bluetooth music and steering-wheel controls](bluetooth.gif) | The status bar shows the song and artist, playback position and controls. |
| [Pick a destination on the offline map](map-point-route.gif) | Open **MAP → Explore** to browse Manchester. Pan to a street, press **OK** and start the route. |
| [Speed limits and camera alerts](v227-camera-alerts.gif) | See speeding, camera, red-light and average-speed warnings in central London. |
| [Save a trip summary to your phone](v400-trip-summary.gif) | Turn off the car and scan the trip summary. The shutdown countdown pauses while the phone receives the trip. |
| [Slowdown and ice warnings](v224-ml-slowdowns.gif) | See repeat braking warnings, ice alerts and cold-weather ETA adjustments on a route in Liverpool. |
| [Status and Message alerts](status-notifications.gif) | The status bar shows GPS, volume, Bluetooth, ice risk, saved favourites, route calculation and a message from Jamie. |

## Additional previews

<details>
<summary>Show more previews</summary>

| Preview | What it shows |
| --- | --- |
| [Learned routes and ETA ranges](v224-ml-eta-and-habits.gif) | Follow a passive familiar-route alternative and check the estimated arrival range between Westminster and Paddington. |
| [Suggested destinations](v220-destination-prediction.gif) | A matched favourite appears as a timed suggestion in BT CTRL. Use **OK** to review and choose whether to start the trip. |
| [Enter coordinates](coordinate-route.gif) | Open **MAP → More → Coordinates**, name the point and start the route. |
| [Settings and MAP](menus.gif) | Open Settings, save a phone, change the display and return to the map. |
| [HUD layout and colour editor](v216-hud-settings.gif) | Follow the settings steps for swapping the top and bottom pills and keeping a custom colour. |
| [QR sync in Explore and driving](v300-qr-sync-and-connect.gif) | Request a sync while browsing or driving. The open prompt or expanded GPS panel folds away so the QR fits. |
| [Next manoeuvre](v223-secondary-manoeuvre.gif) | The **Then** panel expands for a roundabout and shrinks for an ordinary turn. |
| [Expandable Weather and GPS panel](v225-gps-panel.gif) | Press the soft key beside the clock (right in this demo, left with **Clock left**) to open the panel, **Up** to switch between **Weather** and **GPS**, and **Down** to cycle **Full (126 px)**, **Medium (88 px)** and **Compact (50 px)** sizes independently per widget — fitting cleanly above lane guidance. |
| [Speeding warning](speed-warning.gif) | The speed indicator pulses above a confirmed 30 mph limit. |
| [Map browsing](map-browsing.gif) | Pan and zoom around Manchester. |
| [Song and radio updates](metadata-updates.gif) | See track title changes and FM tuning. |
| [Save a frequent place](v220-frequent-place.gif) | After repeated visits, name a suggested place and save it as a favourite. |
| [Themed Night startups](boot-night.gif) | All five built-in Night themes (Factory default, Clio Orange, Megane Ivory, Scenic Aqua and Laguna Silver) sweep their instrument dials and fade into their matching Night maps. |
| [Driving](driving.gif) | The current road name appears before a camera warning takes over. |
| [Roundabout and ETA](roundabout-eta.gif) | Follow the third exit with the persistent top-left ETA pill showing arrival time and distance. |
| [MAP without an active trip](trips-empty-layout.gif) | Browse Recents, Favourites, Nearby, Explore and More from the map. |
| [Bluetooth hidden](v216-bluetooth-hidden.gif) | See the interface on a unit with Bluetooth disabled. |

</details>

## How the previews were captured

The car footage comes from the native 480 × 272 renderer on real UK map data.
The Link demo pairs it with a browser capture. GPS, phone and car inputs are
simulated. The clips show the interface and its transitions. Hardware
performance, Bluetooth and audio are checked separately on the head unit.

Motion is sampled at 20 frames per second during short transitions and 5 frames
per second during route calculation. The coordinate-entry and Explore clips
hold the calculating screen for 1.3 seconds so it is visible. The startup hold
is illustrative. GIF encoding reduces the palette and preserves the pointer's
Night colours.


## Regenerate

Build and copy the current executables as described in [BUILDING.md](../../BUILDING.md).
With Pillow and a host C/C++ compiler, run from `src/`:

```sh
# Regenerate all published GIFs
python3 tools/regenerate_gifs.py --maps /path/to/clio843/maps

# Regenerate one or more individual GIFs (updates manifest.json in place)
python3 tools/regenerate_gifs.py --maps /path/to/clio843/maps --only v450-traffic-passive v450-usual-passive
python3 tools/regenerate_gifs.py --maps /path/to/clio843/maps --list

python3 tools/refresh_latest.py
```

Without maps, `python3 tools/regenerate_gifs.py` produces only the mapless
previews (also supporting `--only` and `--list`). Use the full map-backed
command above before publication; it refreshes all GIFs and the provenance
manifest.

The [manifest](manifest.json) records preview, source and executable hashes.
The map bundle is read in place. Captured PNGs, raw framebuffers and host
executables stay in a temporary directory.
