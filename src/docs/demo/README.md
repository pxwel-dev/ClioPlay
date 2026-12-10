# ClioPlay UI previews

**v4.5.3:** Retains previous preview captures. The new contextual
settings controls and revised BT CTRL notification placement are not shown.

The captures show the current Trips Preview controls. Press **OK** on
a route choice to apply it, or press **MAP** or **BACK** to drive on the
preselected route after starting a trip. The phone demo combines a browser
capture of ClioPlay Link with native Carminat frames. The provenance manifest
records the inputs used for each GIF. The Personalisation clip
demonstrates the expanded preset collection, Night appearance, colour
editing and two saved themes. Other clips may reuse the earlier phone
browser panel. See the [Personalisation guide](../personalisation.md).

All native GIFs use a fixed Night theme. The adaptive HUD clip demonstrates
speed-based Auto-zoom and Night brightness adjustment. Raw captures
show the rendered colours, not the physical LCD or its contrast correction.

## New in v4.5.0 — Intelligent Navigation

| Preview | What it shows |
| --- | --- |
| [Automatic destination guidance](v450-automatic-destination.gif) | The first-use notice precedes automatic guidance after departure using controlled learned visits and calibration. Physical console **BACK** cancels the inferred trip. |
| [Passive traffic diversion](v450-traffic-passive.gif) | Follow the same London approach twice, watching the remaining distance decrease. Continue on the original route, then take the alternative; the unselected overlay disappears. |
| [Passive usual-route choice](v450-usual-passive.gif) | Compare familiar and current routes, watch the signed time difference and remaining distance, and see both branch outcomes without confirmation. |
| [Timed invitations, familiar stops and fuel](v450-timed-stops-and-fuel.gif) | Review parking, leave the invitation to expire (30 seconds of simulated time compressed for playback), use physical console **BACK** in BT CTRL to review a familiar stop, accept it and open Nearby Fuel. |

The new clips use real map-backed native captures and controlled history, GPS and directed-road matcher inputs. They illustrate the state transitions, not measured prediction accuracy or physical GPS reliability.

## Interface and driving previews

Start with the GIFs on the [main README](../../../README.md#interface-and-driving-previews), or
open a clip below to see it at full size.

| Preview | What it shows |
| --- | --- |
| [Personalise the dashboard](personalisation.gif) | Explore Graphite, Apex, Viridian, Petrol, Voltage and Rally. Edit a Night accent, save two independent palettes, and reload one for Trips Preview. |
| [Motorway signs and lane guidance](v400-navigation-lanes.gif) | Follow the M602 around Manchester in Night mode. Signs and lane arrows guide you through exits. Camera warnings take over the road-name area when needed. |
| [Send a trip from your phone](v300-clioplay-link.gif) | Pair with the Connect QR, send a multi-stop trip, then use **Car → Sync from Car** to bring saved places and driving history back to the phone. |
| [Compare routes and manage stops](v400-route-preview.gif) | Open **MAP** on a three-stop trip in Manchester, compare routes, open the itinerary and try **Avoid motorways**. |
| [Bluetooth music and steering-wheel controls](bluetooth.gif) | The status bar shows the song and artist, playback position and controls. |
| [Pick a destination on the offline map](map-point-route.gif) | Press an arrow to explore Manchester. Pan to a street, press **OK** and start the route. |
| [Speed limits and camera alerts](v227-camera-alerts.gif) | See speeding, camera, red-light and average-speed warnings in central London. |
| [Save a trip summary to your phone](v400-trip-summary.gif) | Turn off the car and scan the trip summary. The shutdown countdown pauses while the phone receives the trip. |
| [Slowdown and ice warnings](v224-ml-slowdowns.gif) | See repeat braking warnings, ice alerts and cold-weather ETA adjustments on a route in Liverpool. |
| [Status and weather](status-notifications.gif) | The status bar shows GPS, volume, Bluetooth, ice risk, saved favourites and route calculation. |

## Additional previews

<details>
<summary>Show more previews</summary>

| Preview | What it shows |
| --- | --- |
| [Learned routes and ETA ranges](v224-ml-eta-and-habits.gif) | Follow a passive familiar-route alternative and check the estimated arrival range between Westminster and Paddington. |
| [Suggested destinations](v220-destination-prediction.gif) | A matched favourite appears as a timed suggestion in BT CTRL. Use BACK to review and choose whether to start the trip. |
| [Enter coordinates](coordinate-route.gif) | Open **MAP → More → Coordinates**, name the point and start the route. |
| [Settings and MAP](menus.gif) | Open Settings, save a phone, change the display and return to the map. |
| [HUD layout and colour editor](v216-hud-settings.gif) | Follow the settings steps for swapping the top and bottom pills and keeping a custom colour. |
| [Adaptive Auto-zoom and brightness](v224-ml-adaptive-hud.gif) | See speed-based zoom and Night brightness adjustment on Princes Street in Edinburgh. |
| [QR sync in Explore and driving](v300-qr-sync-and-connect.gif) | Request a sync while browsing or driving. The open prompt or expanded GPS panel folds away so the QR fits. |
| [Next manoeuvre](v223-secondary-manoeuvre.gif) | The **Then** panel expands for a roundabout and shrinks for an ordinary turn. |
| [Adaptive GPS panel with lane guidance](v225-gps-panel.gif) | Press **OK** twice for GPS details. The panel makes room for lane guidance and other notices, then opens again when space returns. |
| [Speeding warning](speed-warning.gif) | The speed indicator pulses above a confirmed 30 mph limit. |
| [Map browsing](map-browsing.gif) | Pan and zoom around Manchester. |
| [Song and radio updates](metadata-updates.gif) | See track title changes and FM tuning. |
| [Save a frequent place](v220-frequent-place.gif) | After repeated visits, name a suggested place and save it as a favourite. |
| [Night boot](boot-night.gif) | The startup logo fades into the Night map. |
| [Driving](driving.gif) | The current road name appears before a camera warning takes over. |
| [Roundabout and ETA](roundabout-eta.gif) | Follow the third exit and press **OK** for the ETA and distance. |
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
