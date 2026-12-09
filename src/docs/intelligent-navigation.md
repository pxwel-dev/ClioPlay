# Intelligent Navigation

ClioPlay learns typical destinations, road travel times and familiar routes on
the head unit, including journeys without guidance. It works offline with your
installed maps. It does not receive live traffic information; traffic warnings
and estimated savings describe patterns learned from earlier journeys, not
current incidents or closures.

## Getting started

Intelligent Navigation is enabled by default in v4.5.0. On a fresh installation
or the first upgrade from the earlier opt-in settings, ClioPlay presents a
one-time notice when the driving map is idle and fresh GPS observations confirm
that the car is stationary.
Choose **Continue** to keep the selected settings, or **Driving settings** to
open **Settings → Intelligent Navigation** and customise or disable learning.
Return to the driving map to acknowledge the notice. New history recording and
history-dependent assistance wait for acknowledgement. If the car moves or GPS
becomes unavailable, the notice is deferred until another stationary opportunity.

The upgrade enables learning, suggestions, diversions and Intelligent autonomy
once; it preserves existing history, saved places, trips and unrelated settings.
Earlier preferences did not distinguish an untouched default from a deliberate
opt-out, so check these settings if you previously disabled learning. Choices
made after the migration are retained on subsequent updates.

| Setting | Effect |
| --- | --- |
| Learn driving history | Master switch for local recording and history-dependent assistance. Off retains the stored history without using it for assistance. |
| Navigation autonomy | **Manual:** learn without proactive offers. **Assisted:** timed invitations and passive route choices. **Intelligent (default):** additionally allows automatic actions when confidence and safety checks pass. |
| Destination suggestions | Controls learned destination, favourite, stop and parking invitations. |
| Intelligent diversions | Controls historical traffic warnings and familiar or traffic route alternatives. |
| Automatic destinations / traffic diversions / usual routes | Independent switches in Intelligent mode. Turn one off to keep its Assisted behaviour. |
| Clear driving history | Confirm to erase recorded history and learned models, not saved places, trips or preferences. Turn learning off as well if you do not want new history. |

All controls are available using the remote or physical console. Ordinary
manual navigation works without history. There is no requirement to use a phone
or sign in. ClioPlay Link can explicitly sync driving summaries when learning
is enabled; its existing settings transport is unchanged.

## Destinations and optional stops

If there is no active itinerary, a sufficiently supported familiar destination
can appear as a timed invitation. In Intelligent mode, after confirmed departure,
strong and stable evidence can instead start inferred guidance automatically.
Inferred trips do not enter Recents or the saved-trip resume record unless
explicitly promoted. **BACK to cancel** is shown for 30 seconds once guidance is
ready. Manual trip commands always take precedence, and a contradictory
trajectory can withdraw inferred guidance.

Invitations show **OK to review**, or **BACK to review** in BT CTRL (including
physical console BACK); OK remains play/pause in BT CTRL. The numeric countdown
starts when the invitation is presented and expires after 30 seconds without
interaction. The same candidate cannot restart the timer in that session.
Ignoring an invitation is not a rejection. Explicitly rejecting a reviewed
suggestion suppresses that candidate for the session. A stale or changed
suggestion cannot be applied.

- **Familiar destinations:** review the suggested destination, then choose Yes
  to start a normal trip or No to decline. Named nearby Favourites, Recents,
  POIs, roads and settlements help identify the learned location; a name is not
  a verified address.
- **Frequent places:** a later stationary startup can offer to name and save a
  frequently visited place as a Favourite. Saving is always explicit. It
  requires five completed visits within 100 m on at least three arrival dates
  in the last 90 days, and a fresh stationary GPS fix.
- **Usual stops and parking:** review the proposed stop or parking location and
  compare the current route with the proposed route. Follow the on-screen
  controls to accept or decline. Neither is inserted automatically. **Nearby**
  remains available for manual fuel, parking and hospital searches.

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

## Other learned assistance

| Feature | Behaviour |
| --- | --- |
| ETA calibration | Personal road-class and cold-weather timing adjustments; uncertainty ranges when estimated spread is significant. |
| Recurring trip chains | Previous completed journey and dwell duration help distinguish errands from longer stays; repeated stops can support invitations. |
| Adaptive Auto-zoom | Sustained manual zoom overrides can adjust a speed band's zoom after consistent journeys; an opposite sustained override returns it toward neutral. |
| Nearby preferences | Frequently visited or chosen fuel, parking and hospital POIs receive a modest ranking boost. |
| Usual parking | Repeated parking near a destination or mapped parking POI can support a later review invitation. |
| Slowdown alerts | Repeat sharp-braking locations can produce direction-specific frequent or cold-weather slowdown warnings. Smooth passes and age reduce stale evidence. |

## How the model works

The recorder uses fresh RMC position, raw GPS time and monotonic elapsed time;
display clock/timezone changes do not alter learned time buckets. A last saved
position is provisional until a fresh fix confirms or replaces it. Completed
sessions require an observed power-off and sufficient movement, duration and
endpoint freshness. Incomplete sessions and crashes do not count as successful
journeys. Intermediate stops during the same powered session remain part of it.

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
| `history.dat`, `history.prev.dat` | Current and previous raw GPS history with session markers. |
| `mobility.dat`, `mobility.tmp` | Bounded aggregate destination and road model (MOB1). |
| `mobility-places.dat`, `mobility-places.tmp` | Frequent-place invitation record. |
| `mobility-ml.dat`, `mobility-ml.tmp` | Companion learning model (MML1). |
| `mobility-intel.dat`, `mobility-intel.tmp` | Confidence and contextual branch evidence (MNI1). |

Raw records are 28 bytes, approximately 101 kB per recorded hour. The log
rotates at the next session after about 32 MiB, with an absolute 64 MiB cap per
file (at most two files). Model and working buffers have fixed capacities.
Software-only updates retain the history. Geometry fingerprints preserve
compatible road profiles across map changes; raw traces can be replayed offline
against rebuilt maps. A failed or corrupt aggregate is not automatically replayed
on the head unit.

From `src/`, use the local tools to inspect or rebuild history. These commands
operate on private card data; keep the card backup and output private.

```sh
python3 tools/inspect_history.py /path/to/card/clio843/history.prev.dat /path/to/card/clio843/history.dat
python3 tools/replay_history.py --card /path/to/card --dry-run
python3 tools/replay_history.py --card /path/to/card --verify
```

Replay rebuilds MOB1/MML1 from complete sessions and matching map geometry; it
is not a chronological accuracy evaluation or a way to manufacture automatic
confidence evidence. See the [build guide](../BUILDING.md) and
[release workflow](release-workflow.md) for regression tests and publication.
