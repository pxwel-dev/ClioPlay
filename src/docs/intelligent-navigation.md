# Intelligent Navigation 2.0

ClioPlay learns your typical destinations, road travel times, weather pace patterns and familiar routes directly on the head unit, including journeys without guidance. Routing and learning work offline with your installed maps; ClioPlay does not use a live traffic provider, so traffic warnings and estimated savings reflect patterns learned from your completed journeys rather than current incidents or closures.

## Driving Intelligence

The dashboard always uses real GPS speed samples. Its animation does not generate data for learning. When history is enabled, ClioPlay adds a profile after a completed drive of at least 150 m and 60 seconds with at least ten usable moving intervals. The first eligible drive starts the profile. Earlier journeys keep their original history.

### Reading the numbers

- **Acceleration and braking** come from speed differences over 0.9–1.4 seconds. Readings over ±1.25 g break continuity as probable GPS spikes. An interval with less than 0.03 g in either direction belongs to the centre bin. Typical values average the remaining positive and negative readings separately.
- **Steady cruising** counts near-constant speed at 5 mph or above outside queues. **Stop-start travel** starts after two stops and restarts within a minute. Ten seconds of steady travel at 20 mph or above indicates recovery. Stops need about two seconds below 1 mph after moving at 5 mph or more. Shares use intervals with movement, so stationary time is separate. These two shares need not total 100%.
- **Sharp braking** counts a deceleration of at least 0.41 g starting at 20 mph or above once per event. Stronger-than-usual events exceed the typical peak on the same directed road by at least 0.15 g after five previous journeys. Link shows events per 100 mi or 100 km. The hotspot map uses the existing repeated slowdown history. A single event cannot create a recurring warning.
- **Sustained cornering** estimates lateral acceleration from speed and GPS heading changes over two consistent intervals above approximately 15 mph. **GPS timing estimates** show the shortest observed intervals in the selected units. Rolling thresholds use interpolation and standing starts use the last near-stationary fix. Gaps interrupt a run. These estimates cannot resolve instantaneous peaks, exact launch times, pedal inputs or road grip.
- **Driving Insights** uses the car’s cumulative profile. The breakdown groups by road class, initial speed and fresh local rain forecast when available. Each direction needs five observations. Four seven-day and four 30-day periods end on the latest dated journey, using up to 512 recent profile slots. Periods show the end date, journey count, steady share and sharp braking rate. A blank period means insufficient data.
- **Places → Recent** compares a scanned receipt with the median of earlier dated receipts whose start and end each fall within 150 m of the same points. Time differences use seconds and steady cruising uses percentage points. Link keeps at most 30 receipts. Sync dates never stand in for driving dates.

### How routing uses the evidence

**Smoothest** compares directed roads with at least three passes. Stops, restarts, sharp deceleration, speed changes and repeated queuing contribute to a time-weighted comparison. Every alternative must have broad coverage, the best must lead by at least eight points, and its estimated time must be within two minutes of the quickest option. The label is advisory. The optional preference can preselect that route on a new preview. It respects saved choices, avoidance constraints and the existing automatic-start checks. No extra map download is required.

**ETA+** compares observed traversal times with the existing personal estimate before the drive is learned. On roads with recurring interruptions, four training journeys can start a trial. At least six later observations must show over 10% lower mean absolute error before any correction applies. Three consecutive misses reset the trial. Added time is limited to one eighth of the estimate and 15 seconds per full directed road. Supported live or forecast adjustments take precedence. The unmodified prediction remains available when evidence is weak. Repeated queues on at least 60% of five or more passes can confirm a historical delay of 45 seconds for an unguided congestion warning. Otherwise the minimum remains 60 seconds.

The new profile uses a bounded, checksummed **drive65.dat** file on the SD card. It contains summaries and directed road identifiers, with no additional GPS trace. Clear driving history or disable learning to remove this profile. Turning off weather removes rain comparisons. The graph remains usable. The optional QR section uses the existing 24-frame limit and matching journey serial, distance, duration and date. If a large active itinerary fills the packet, sync again when parked with the itinerary closed. A phone that already holds a copy needs a fresh sync to reflect changes on the car.

## Getting started

Intelligent Navigation is enabled by default. On first use, ClioPlay
presents a one-time notice when the driving map is idle and fresh GPS
observations confirm that the car is stationary. Press **OK** on **Continue** to
acknowledge and dismiss the notice (you can customise or disable learning at any
time in **Settings → Intelligent Navigation**). New history recording and
history-dependent assistance wait for acknowledgement. If the car moves or GPS
becomes unavailable, the notice is deferred until another stationary opportunity.

| Setting | Effect |
| --- | --- |
| Learn driving history | Master switch for local recording and history-dependent assistance. Off retains legacy raw history but revokes the new A6/A7 models and habitual weather; no history-dependent assistance. |
| Navigation autonomy | **Manual:** learn without proactive offers. **Assisted:** timed invitations and passive route choices. **Intelligent (default):** additionally allows automatic actions when confidence and safety checks pass. |
| Destination suggestions | Controls learned destination, favourite, stop and parking invitations. |
| Intelligent diversions | Controls historical traffic warnings and familiar or traffic route alternatives. |
| Automatic destinations / traffic diversions / usual routes | Independent switches in Intelligent mode. Turn one off to keep its Assisted behaviour. |
| Clear driving history | Confirm to erase recorded history and learned models, not saved places, trips or preferences. Turn learning off as well if you do not want new history. |

All controls are available using the remote or physical console. Ordinary
manual navigation works without history. There is no requirement to use a phone
or sign in. ClioPlay Link can explicitly sync driving summaries and all seven
Intelligent Navigation preferences between the phone and head unit.

## Destinations and optional stops

If there is no active itinerary, a sufficiently supported familiar destination
can appear as a timed invitation. In Intelligent mode, after confirmed departure,
strong and stable evidence can instead start inferred guidance automatically.
Inferred trips do not enter Recents or the saved-trip resume record unless
explicitly promoted. **BACK to cancel** is shown for 30 seconds once guidance is
ready. Manual trip commands always take precedence, and a contradictory
trajectory can withdraw inferred guidance.

All timed suggestion reviews take place inside the **Dashboard** main widget card — keeping **Now Playing** visible below when music is playing — with a 30-second numeric countdown and draining progress bar. In **Full Map**, a compact top-corner pill shows **BACK to review** so **OK** remains free for Bluetooth playback; pressing **BACK** opens Dashboard straight to the active suggestion card with a grace window so it never expires mid-read. Pressing **BACK** or a soft key on the Dashboard card dismisses the popup early without rejecting the suggestion (it remains quietly available in **Drive Intel** / **Route Intel** and **Quick Go**). Explicitly choosing **Dismiss** (or **No**) suppresses that candidate for the session. A stale or changed suggestion cannot be applied.

- **Familiar destinations:** appear in the Dashboard suggestion card with **Start** (begin routing immediately), **Preview** (open Trips Preview to compare routes) and **Dismiss**. Named nearby Favourites, Recents, POIs, roads and settlements help identify the learned location; a name is not a verified address.
- **Frequent places:** a later stationary startup can offer to name and save a frequently visited place as a Favourite with **Yes** and **No** directly inside the Dashboard suggestion card. Saving is always explicit. It requires five completed visits within 100 m on at least three arrival dates in the last 90 days, and a fresh stationary GPS fix.
- **Usual stops and parking:** appear in the Dashboard suggestion card with **Start**, **Preview** (compare the current route with the proposed detour or parking leg on the map) and **Dismiss**. Neither is inserted automatically. **Nearby** remains available for manual fuel, parking and hospital searches.

## Passive and automatic route choices

During guidance, ClioPlay can offer a legal alternative ahead of the vehicle.
No confirmation button or dedicated diversion preview is needed. Follow either
road; after the fork the chosen route becomes the active guidance and the
unselected highlighting disappears.

| | Traffic diversion | Usual route |
| --- | --- | --- |
| Status pill | **Likely traffic ahead**, estimated saving and distance to fork | **Usual route available**, time comparison and distance to fork |
| Map | Congested original section yellow, alternative dashed teal | Original normal route colour, alternative dashed teal |
| Alternative selected | Brief **Alternative selected** notice with estimated saving | Brief **Usual route selected** notice |
| Original selected | Only justified historical warnings remain | Comparison disappears |

The distance is measured along the active route to the actual fork. Time
estimates are rounded to whole minutes (differences within 30 seconds are shown
as similar); five seconds of hysteresis reduce flicker at adjacent minute
boundaries. The status and on-road pills share the same displayed estimate.
Routing and confidence calculations retain their full decisecond precision.

Three consistent fresh directed-road observations with increasing progress
confirm a branch. Ambiguous positioning has a bounded six-second observation
window before normal off-route recovery resumes. Savings are revalidated before
the fork; the resolved offer is not extended or reconnected. A new independent
opportunity may appear later. Historical traffic warnings can also appear on
unguided journeys when sufficient road/time evidence exists.

In Intelligent mode, well-supported traffic or usual-route alternatives can be
applied automatically. They require stable evaluations, adequate preparation
lead, calibration evidence, a legal route and benefit/safety checks. A
120-second cooldown limits repeated changes. **BACK to undo** is available for
30 seconds while the action remains current: before the fork it restores the
displaced section, afterwards it requests legal guidance from the actual
position. No turn-back is forced. Ordinary **MAP → Trip** itinerary planning
and manual route alternatives remain available independently of this system.

## Personalised ETA+ and route previews

Completed drives supply learning evidence even without active guidance. The unified historical model (`A6`) shares road-class and nominal-duration knowledge across compatible maps, covering eight road classes and three duration contexts per class, with bounded global shrinkage (`w0 ≤ 4`, class prior `4`) so unseen road classes such as motorways remain close to legal base speeds instead of inheriting urban pace bias. Brief GPS interruptions can be recovered (`G2C` / `G8e`) when timing and trajectory evidence qualify, without inventing missing individual road timings.

The **ETA+** label on the Carminat HUD and **Maps → Trip** drawer indicates that the integrated personalised estimate is active. It requires a current matching route and at least 80% exact-context nominal-duration coverage; otherwise ordinary navigation supplies the ETA. During a drive, live journey adaptation (`J2`) responds to consistent recent pace observations, and weather-conditioned learning (`A7`) applies supported forecast pace adjustments. A qualifying live correction takes precedence over weather correction for each road group so they are never compounded. Arrival times remain estimates, not guarantees.

In **Trips Preview**, a `~` before the duration marks a personalised estimate. Highlighting a different route updates the destination’s arrival time and forecast using that route’s estimate. If the prediction expires or any candidate lacks enough data, the preview uses ordinary route durations for all choices. The **Trip** drawer continues to show the confirmed itinerary.

The **Maps → Trip** drawer shows remaining distance, arrival estimates and itinerary stops, and **MAP** consistently offers up to three distinct legal route alternatives across both single-region and cross-region journeys. Intelligent mode can choose a fresh single-leg alternative automatically if its estimated saving is at least 30 seconds, while manual and saved choices, resumed trips and road restrictions always take priority.

## Adaptive and Habitual Weather

Manage **Adaptive weather** and **Habitual weather** in **ClioPlay Link → Settings → Car → Weather**. Use **Sync to Car** to send forecasts and apply changes to Adaptive weather. Carminat uses the forecasts it receives for the HUD display and weather-conditioned ETA+; driving history, ETA+, destination suggestions and learned diversions continue to work in the car without a phone. Switching off Adaptive weather stops forecast requests in Link immediately, and the next sync switches off weather on the car and clears cached forecasts and weather-conditioned learning while keeping your general driving model intact.

Link requests forecasts in the foreground during sync. [Open-Meteo](https://open-meteo.com/en/terms) receives approximate public sampling regions of around 5 km for route weather and 20 km for habitual weather, along with the phone's IP address and request time. The compact `H2` cache on the car retains up to 16 forecast points over a 24-hour horizon, subject to freshness, coverage and a trusted clock. Regular route forecasts work with Habitual weather off.

The clock shows the supported local weather symbol and available temperature. A vehicle sensor takes priority. A forecast estimate carries a `~` prefix. Missing data never implies clear skies. Use the soft keys to select Weather and scroll with Up and Down. Now Playing adjusts the space available for the forecast. Units without Bluetooth omit the Weather widget.

### Refreshing and managing forecast data

After installation, sync a forecast once from Link with a GPS fix.
After a cold start or Fast wake, remaining forecasts appear immediately using
the hardware RTC and your last saved GPS location, then transition to live GPS
as soon as a fix locks (with GPS corroborating the clock). Time parked counts
towards the original 24-hour window; if more than 24 hours have elapsed, the
panel shows **Forecast expired** from startup. Later hours disappear as the
forecast runs out. Alerts and driving predictions still require live GPS and
fresher data.

With Adaptive weather and online services on, **Sync to Car** can send a local forecast for up to 24 hours even with no destination. Allow location access if prompted and keep Link open until sync finishes. Link includes a recent phone location alongside scanned route regions when available. Expand the Weather panel to check the next six hours. Current conditions alone do not confirm an hourly forecast.

Sending a new route includes its forecast automatically. To refresh forecasts for a route already calculated on the car, scan **Car → Sync from Car** while parked to bring in its coarse route regions, then choose **Sync to Car**. Under **Manage forecast data**, **Remember forecasts on this phone** (off by default) keeps coarse route forecasts between visits, and **Clear car forecast** queues a separate car cache clear for the next sync. During an explicit foreground **Sync to Car**, Link automatically replaces stale, full or unverifiable route forecasts on the car with forecasts for the current route.

### Habitual weather (optional)

Turn on **Habitual weather** in **Link → Settings → Car → Weather** and tap **Sync to Car**. The same sync sends the forecasts. Link selects up to eight approximate 20 km public areas using saved Home and Work plus destinations visited or sent on at least three separate days in the past 30 days. Turning Habitual weather off stops new requests and clears stored route days; existing habitual forecasts on the car expire naturally or give way to regular route forecasts.

## Reading Driving Insights in Link

When you first upgrade from a version before v5.0.3 to v5.0.3 or later, Carminat archives existing driving logs and models once in `clio843/archive/v502/`. You can skip v5.0.3. Cards with no history skip the archive, and later updates leave new and restored journeys in place. With **Learn driving history** enabled, new drives start a fresh model. Your favourites, saved trips, pairing and settings stay in place.

To bring older journeys back, shut down fully, back up the card and run `python3 migrate_legacy_driving_history.py` from the extracted release folder on a computer. Select the SD card, choose **History** or **Full**, then **Preview** and **Apply**. Choose **Car → Sync from Car** in Link to refresh Driving Insights.

The coverage line compares drives with usable road timings against complete sessions processed. The drive total can differ because the journey list and GPS log have separate retention limits. Incomplete drives and damaged records are reported separately. A drive counts once per road group even if you used several roads in that group. It can contribute to several groups, so their counts can add up to more than the drive total. The confidence bar fills at 32 contributing drives per group.

Use **Car → Sync from Car** to update **Driving Insights**. Everything on the **Car** tab reflects cumulative, long-term driving history: total distance, drive count, time driven, longest drive, weekly and time-of-day rhythm charts, learned driving pace per road type, summary badges, frequent places and repeat slowdown hotspots. Tap any road type under **Learned driving pace** to view its normalised confidence progress and the weather condition that impacts your pace most on that road type — comparing Rain / reduced visibility, Adverse conditions and per-road-class Cold (`≤3°C`) from the vehicle ambient sensor (or showing a quiet learning indicator while Adaptive weather is still gathering drives). The combined chronological drive list lives in **Places → Recent**.

## Other learned assistance

| Feature | Behaviour |
| --- | --- |
| ETA+ calibration | Supported **ETA+** combines unified road-class and duration learning (`A6`) with live journey adaptation (`J2`) or weather-conditioned pace (`A7`) per road group; ordinary ETA remains the fallback when coverage does not qualify. |
| Recurring trip chains | Previous completed journey and dwell duration help distinguish errands from longer stays; repeated stops can support invitations. |
| Nearby preferences | Frequently visited or chosen fuel, parking and hospital POIs receive a modest ranking boost. |
| Usual parking | Repeated parking near a destination or mapped parking POI can support a later review invitation. |
| Slowdown alerts | Repeat sharp-braking locations can produce direction-specific frequent or cold-weather slowdown warnings. Smooth passes and age reduce stale evidence. |

## How the model works

The recorder uses fresh RMC position, raw GPS time and monotonic elapsed time;
display clock/timezone changes do not alter learned time buckets. A last saved
position is provisional until a fresh fix confirms or replaces it. Journeys
can complete either at power-off (trimming any ≥ 45 s parked tail back to the
arrival anchor) or live while ignition stays on: arrival confirms silently
after 3 minutes at a final guided destination, saved Favourite, familiar spot
(≥ 2 visits), learned parking, mapped Parking POI or service/car-park road
(`cls == 7`). On unfamiliar roads (`cls 3–6`) and intermediate waypoints
(5 minutes motionless) or motorways/trunk roads (`cls 1–2`, 8 minutes
motionless), **Trip check** opens half-dash with a 60-second **Still on this
trip?** card offering **Finished driving** (pre-selected auto-finishing
default), **Temporary stop** (+10 min snooze, disarms open road traversals so
personal stops never skew traffic/ETA+) and **Stuck in traffic** (+10 min
snooze, keeps open road traversals armed). Ongoing phone calls yield
temporarily into the centred top **In call** status pill and return
automatically once resolved; incoming rings always keep priority. Driving off
after a confirmed arrival starts a fresh logical journey under continuous
power, while the single shutdown **Trip summary** totals all completed trips
from that powered session and QR sync exports every recent drive cleanly.
Incomplete sessions and crashes do not count as successful journeys.

The bounded destination model retains up to 512 completed sessions. It weighs
nearby origins (within 300 m), cyclic departure times (up to four hours),
weekday/weekend and exact-day context, recency and early route traces (up to
32 approximately 75 m-spaced points). Endpoints within 100 m are grouped. A
new suggestion normally requires at least three independently weighted visits
and 70% relative support; without reliable departure time, five visits and 80%
are required. These are support heuristics, not measured probabilities.

Road learning matches fresh observations to directed geometry and requires
substantial traversal coverage. A successful session contributes at most one
independent observation per road/time bucket; observations are pooled across
day indices if same-day evidence is sparse. Historical delays never reduce the
legal static travel-time cost. Learned preferences, uncertainty and hazards
help rank candidates. The bounded legal turn-state search retains the existing
route prefix/suffix and does not rewrite CH/QAD7 shortcuts or map formats.
Traffic candidates require at least two minutes and 10% of remaining regional
leg savings; automatic changes have stricter gates. Only one alternative is
presented at a time. This is local diversion search, not a globally optimal
live-traffic routing service.

The MNI1 model stores calibration outcomes, road timing prediction coverage
and contextual voluntary branch evidence. Automatic journey outcomes are
counted separately; guided compliance is not independent calibration evidence.
Travel times can still be learned during guidance. Missing or corrupt MNI1
starts with empty calibration, so automatic actions need to earn their evidence.
Thresholds are conservative engineering settings, not validated accuracy
claims. The [preview catalogue](demo/README.md) uses controlled history and
simulated GPS; real-world reliability and head-unit performance require actual
vehicle trials. Always follow road signs and current conditions.

## Privacy, storage and recovery

History is local to the user's SD card. Do not include these files in Git,
publication packages or shared bug reports. Temporary model replacements use
checksums and atomic saves.

| File in `clio843/` | Purpose |
| --- | --- |
| `history.dat`, `histprev.dat` | Current and previous raw GPS history with session markers. |
| `mobility.dat`, `mobility.tmp` | Bounded aggregate destination and road model (MOB1). |
| `mobfav.dat`, `mobfav.tmp` | Frequent-place invitation record. |
| `mobml.dat`, `mobml.tmp` | Companion learning model (MML1). |
| `mobni.dat`, `mobni.tmp` | Confidence and contextual branch evidence (MNI1). |
| `a6.dat`, `a6.bak`, `a6.tmp`, `a6.rev` | Unified historical learner and revocation marker. |
| `a7.dat`, `a7.bak`, `a7.rev` | Explicit weather-conditioned learner and revocation marker. |
| `wx2.dat`, `wx2.tmp`, `wx2.clk`, `wxc.tmp`, `wxh.rev` | Forecast cache, verified clock reference, temporary writes and habitual revocation marker. |

Raw records are 28 bytes, approximately 101 kB per recorded hour. The log
rotates at the next session after about 32 MiB, with an absolute 64 MiB cap per
file (at most two files). Model and working buffers have fixed capacities.
The first confirmed boot of v5.0.3 or later marks the card as upgraded, even if it has no history.
Treat the archive as private location data. The device checks file sizes and
boundary fingerprints during the move. A saved plan lets it resume after
interruption. If **History paused** appears, check free space and restart.
If a desktop import was interrupted, use **Resume** on the computer.
Keep `hist503.ok` and `histimp.dat` in place. They prevent repeated archiving
and imports. **Clear driving history** clears current learning and offers
a separate choice to delete the archive.

New road observations and their drive counts are saved together in alternating
checksummed snapshots. **Full** recovery estimates road pace from archived GPS
and current maps. Incomplete sessions, unmatched segments and invalid records
cannot provide reliable timings. Old weather learning, live traffic evidence
and trip receipts are not reconstructed. See the [migration steps](updating.md#driving-history-after-upgrading).

From `src/`, use the local tools to inspect or rebuild history. These commands
operate on private card data; keep the card backup and output private.

```sh
python3 tools/inspect_history.py /path/to/card/clio843/histprev.dat /path/to/card/clio843/history.dat
python3 tools/replay_history.py --card /path/to/card --dry-run
python3 tools/replay_history.py --card /path/to/card --verify
```

Replay rebuilds MOB1/MML1 from complete sessions and matching map geometry; it
is not a chronological accuracy evaluation or a way to manufacture automatic
confidence evidence. See the [build guide](../BUILDING.md) and
[release workflow](release-workflow.md) for regression tests and publication.
