"""The public v6 demos are real native framebuffer runs of prototype/check.c."""
from hashlib import sha256
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]

# Native recording, public name and accessible caption.
SCENES = (
    ('boot', 'boot-night', 'Factory, Clio, Megane, Scenic and Laguna startup sweeps'),
    ('themes', 'personalisation', 'Laguna Silver and Clio Orange in Day and Night'),
    ('motion', 'Motion', 'Dashboard, Full Map and Trips'),
    ('mirrored', 'Map-right', 'Trips with the map on the right'),
    ('hub', 'trips-empty-layout', 'Open Trips without an active route'),
    ('preview-status', 'preview-status', 'Source, volume and an incoming call in Trips'),
    ('route-call', 'route-call', 'Take a call while reviewing a route'),
    ('trips-menu', 'trips-menu', 'Open Settings from Trips'),
    ('street', 'street', 'Street name entering and leaving Full Map'),
    ('widgets', 'Widgets', 'Switch and scroll widgets'),
    ('journey', 'route-intel', 'Journey, Route Intel, trip computer and Nearby stops'),
    ('tabs', 'tabs', 'Nearby categories and the two Phone tabs'),
    ('marquee', 'now-playing', 'Now Playing with scrolling title and artist'),
    ('audio-stack', 'status-notifications', 'Source and volume in one notification'),
    ('media-status', 'media-status', 'Now Playing in Status mode'),
    ('shutdown', 'trip-summary', 'End-of-drive summary and phone sync'),
    ('notice', 'Notice', 'Message in the notification corner'),
    ('guidance', 'Guidance', 'Directions and camera warnings'),
    ('motorway', 'motorway', 'Lane guidance, signs and camera priority'),
    ('sources', 'Sources', 'FM, MW, LW, AUX and Bluetooth'),
    ('reconnect', 'reconnect', 'Reconnect a paused session without changing sources'),
    ('transport', 'transport', 'Music controls in Full Map'),
    ('menu', 'Menu', 'Open and close Settings'),
    ('sides', 'sides', 'Map position and journey information'),
    ('confirm', 'confirm', 'Confirm a dashboard reset'),
    ('prompt', 'prompt', 'Explore a map point and review the route action'),
    ('pairing', 'Pairing', 'Phone pairing'),
    ('sync', 'Sync', 'Optical transfer to Link'),
    ('calls', 'calls', 'Calling from Favourites and Recents'),
    ('call-map', 'call-map', 'Keep a call active in Full Map'),
)


def sha(path):
    return sha256(path.read_bytes()).hexdigest()
