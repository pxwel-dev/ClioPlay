"""Public gallery recorded by the native simulator in prototype/showcase.c."""
from hashlib import sha256
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]

# Native recording, public name and accessible caption. Group the catalogue
# by task so that it can be browsed without downloading every animation.
CHAPTERS = {
    "On the road": (
        ('motion', 'Motion', 'Split, Full Map, Dashboard Only and Trips on a live route'),
        ('dashboard-only', 'dashboard-only', 'Dashboard Only instruments with docked Settings and calls'),
        ('dynamics', 'driving-dynamics', 'Fictional night sprint with 30-second G-force graph and Page 2 live sprint times in Split and Dashboard Only'),
        ('speedometer', 'speedometer', 'Adaptive speedometer, confirmed limit marker and lower-limit preview'),
        ('average-speed', 'average-speed', 'Average speed camera section with live progress and independent average'),
        ('road-status', 'road-status', 'Road and destination header with volume and status updates in Dashboard Only'),
        ('guidance', 'Guidance', 'Turn distances and speed camera warnings'),
        ('motorway', 'motorway', 'Lane arrows stay visible during a camera alert'),
        ('journey', 'route-intel', 'Upcoming turns, Route Intel, ETA+ and trip computer'),
        ('mirrored', 'Map-right', 'Trips with a wide map and the clock on the left'),
        ('sides', 'sides', 'Daytime guidance and music with the map on the right'),
        ('street', 'street', 'Street name pill aligned along the lower edge in Full Map'),
    ),
    "Intelligent Navigation": (
        ('intel-destination', 'intel-destination', 'Review a suggested destination in Dashboard and cancel automatic guidance'),
        ('intel-traffic', 'intel-traffic', 'Avoid predicted traffic by following an alternative road'),
        ('intel-usual-route', 'intel-usual-route', 'Follow a familiar route without pressing a button'),
        ('intel-stops-parking', 'intel-stops-parking', 'Review familiar stops and usual parking from the Dashboard suggestion card'),
        ('trip-check', 'trip-check', 'Confirm whether you are finished driving, stopped temporarily or stuck in traffic while an active call moves to the status pill'),
    ),
    "Plan a journey": (
        ('quick-go', 'quick-go', 'Start guidance to a favourite with Quick Go'),
        ('alternatives', 'alternatives', 'Compare routes and inspect the itinerary'),
        ('itinerary', 'trip-legs', 'Switch between a pickup and Old Trafford in Trips'),
        ('nearby', 'nearby-stop', 'Add a fuel stop or replace your destination'),
        ('hub', 'trips-empty-layout', 'Open Trips without an active route'),
        ('prompt', 'prompt', 'Zoom in fully, fine-tune a point in Explore and review the route action'),
        ('trips-menu', 'trips-menu', 'Open Settings from Trips and return to the dashboard'),
    ),
    "Make the dashboard yours": (
        ('startup', 'startup-cabins', 'Scenic, Clio, Megane, Laguna and Factory sweeps into their Night dashboards'),
        ('themes', 'personalisation', 'Laguna Silver and Clio Orange in Day and Night'),
        ('sport-numerals', 'sport-numerals', 'R.S. Sport numerals toggled live across Laguna Silver, Megane Ivory and Clio Orange'),
        ('layout', 'dashboard-layout', 'Change the map side and width in Dashboard settings'),
        ('weather', 'gps-weather', 'GPS details and six hours of weather'),
        ('widgets', 'Widgets', 'Browse the dashboard widgets'),
        ('tabs', 'tabs', 'Nearby categories, Favourites and Recents'),
        ('menu', 'Menu', 'Open and close Settings'),
        ('confirm', 'confirm', 'Review and cancel a dashboard reset'),
    ),
    "Music and radio": (
        ('marquee', 'now-playing', 'Change tracks and read scrolling titles and artists'),
        ('media-status', 'media-status', 'Now Playing in Status mode'),
        ('transport', 'transport', 'Skip, pause and resume in Full Map'),
        ('audio-stack', 'status-notifications', 'Source and volume in one notification'),
        ('sources', 'Sources', 'FM, MW, LW, AUX and Bluetooth'),
        ('reconnect', 'reconnect', 'Reconnect a paused session without changing sources'),
    ),
    "Phone and ClioPlay Link": (
        ('route-call', 'route-call', 'Answer a call from Trips and keep navigating'),
        ('calls', 'calls', 'Call from Favourites and Recents'),
        ('call-map', 'call-map', 'Keep a call active in Full Map'),
        ('preview-status', 'preview-status', 'Audio feedback and an incoming call in Trips'),
        ('notice', 'Notice', 'Message in the notification corner'),
        ('pairing', 'Pairing', 'Pair a phone and scan the Link code'),
        ('sync', 'Sync', 'Transfer data from the car to Link'),
        ('shutdown', 'trip-summary', 'Save an end-of-drive receipt across one or more trips in the session'),
    ),
}
SCENES = tuple(scene for group in CHAPTERS.values() for scene in group)


def sha(path):
    return sha256(path.read_bytes()).hexdigest()
