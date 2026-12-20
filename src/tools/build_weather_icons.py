#!/usr/bin/env python3
"""Generate 15x15 two-layer 8x8 supersampled weather icons for ClioPlay HUD."""
import math
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SIZE = 15
CENTER = SIZE / 2.0  # 7.5 — exact center of pixel (7, 7) for perfect symmetry


def dist_seg(x, y, ax, ay, bx, by):
    dx, dy = bx - ax, by - ay
    d2 = dx * dx + dy * dy
    if d2 <= 1e-12:
        return math.hypot(x - ax, y - ay)
    t = max(0.0, min(1.0, ((x - ax) * dx + (y - ay) * dy) / d2))
    return math.hypot(x - (ax + t * dx), y - (ay + t * dy))


def seg(x, y, a, b, r):
    return dist_seg(x, y, a[0], a[1], b[0], b[1]) <= r


def circle(x, y, cx, cy, r):
    return (x - cx) ** 2 + (y - cy) ** 2 <= r * r


def capsule(x, y, x0, x1, cy, r):
    return seg(x, y, (x0, cy), (x1, cy), r)


def in_poly(x, y, pts):
    inside = False
    n = len(pts)
    for i in range(n):
        x1, y1 = pts[i]
        x2, y2 = pts[(i + 1) % n]
        if (y1 > y) != (y2 > y):
            xi = x1 + (y - y1) * (x2 - x1) / (y2 - y1)
            if x < xi:
                inside = not inside
    return inside


def cloud_shape(x, y, y_off=0.0, scale=1.0):
    """Smooth modern two-lobe automotive cloud silhouette with flat base."""
    sx = (x - CENTER) / scale + CENTER
    sy = (y - y_off - CENTER) / scale + CENTER
    # Crisp flat-bottom base from y=7.9 to y=11.4 with rounded ends
    base = capsule(sx, sy, 3.3, 11.7, 9.65, 1.85)
    left_lobe = circle(sx, sy, 4.7, 7.9, 2.25)
    main_dome = circle(sx, sy, 8.8, 6.2, 3.15)
    right_lobe = circle(sx, sy, 11.6, 8.9, 1.85)
    return base or left_lobe or main_dome or right_lobe


def sun_primary(x, y):
    """Mathematically 8-fold symmetric sun with rounded rays."""
    if circle(x, y, CENTER, CENTER, 3.05):
        return True
    for k in range(8):
        ang = k * math.pi / 4.0
        ca, sa = math.cos(ang), math.sin(ang)
        r0 = 4.45
        r1 = 6.35
        if seg(x, y, (CENTER + r0 * ca, CENTER + r0 * sa),
               (CENTER + r1 * ca, CENTER + r1 * sa), 0.68):
            return True
    return False


def sun_accent(x, y):
    return circle(x, y, CENTER, CENTER, 1.55)


def crescent(x, y):
    """Round outer limb with the illuminated tips facing upper right."""
    return circle(x, y, 7.6, 7.4, 6.65) and not circle(x, y, 10.35, 4.65, 5.95)


def fog_cloud(x, y):
    return cloud_shape(x, y, y_off=-2.4, scale=0.86)


def fog_bars(x, y):
    return capsule(x, y, 2.1, 11.1, 10.6, 0.65) or capsule(x, y, 3.9, 12.9, 13.1, 0.65)


def rain_cloud(x, y):
    return cloud_shape(x, y, y_off=-2.2, scale=0.88)


def rain_drops(x, y):
    drops = (
        ((4.7, 10.4), (3.8, 13.1)),
        ((7.9, 10.4), (7.0, 13.1)),
        ((11.1, 10.4), (10.2, 13.1)),
    )
    return any(seg(x, y, a, b, 0.62) for a, b in drops)


def heavy_rain_cloud(x, y):
    return cloud_shape(x, y, y_off=-2.4, scale=0.88)


def heavy_rain_drops(x, y):
    drops = (
        ((3.5, 10.0), (2.5, 12.7)),
        ((6.3, 10.8), (5.3, 13.8)),
        ((9.1, 10.0), (8.1, 12.7)),
        ((11.9, 10.8), (10.9, 13.8)),
    )
    return any(seg(x, y, a, b, 0.56) for a, b in drops)


def snow_cloud(x, y):
    return cloud_shape(x, y, y_off=-2.2, scale=0.88)


def snow_flurries(x, y):
    return (
        circle(x, y, 4.1, 11.3, 1.15)
        or circle(x, y, 7.5, 12.8, 1.15)
        or circle(x, y, 10.9, 11.3, 1.15)
    )


BOLT_POLY = (
    (8.6, 6.2),
    (5.2, 10.5),
    (7.6, 10.5),
    (6.2, 14.3),
    (10.5, 9.2),
    (8.0, 9.2),
)


def storm_bolt(x, y):
    return in_poly(x, y, BOLT_POLY)


def storm_cloud(x, y):
    if not cloud_shape(x, y, y_off=-2.4, scale=0.88):
        return False
    # Clean breathing gap around the bolt where it cuts out of the cloud base.
    for a, b in zip(BOLT_POLY, BOLT_POLY[1:] + BOLT_POLY[:1]):
        if dist_seg(x, y, a[0], a[1], b[0], b[1]) <= 0.85:
            return False
    return not storm_bolt(x, y)


def ice_primary(x, y):
    """Perfectly 6-fold symmetric hexagonal ice crystal centred at (7.5, 7.5).

    Aligned with a vertical axis (90 deg / 270 deg) so the crystal is strictly
    invariant under both horizontal and vertical mirror reflection.
    """
    # Crisp central hexagonal hub
    if circle(x, y, CENTER, CENTER, 1.45):
        return True
    for k in range(6):
        ang = math.pi / 2.0 + k * math.pi / 3.0
        ca, sa = math.cos(ang), math.sin(ang)
        # Main spoke from centre to outer crystal tip
        tip_r = 6.45
        if seg(x, y, (CENTER, CENTER), (CENTER + tip_r * ca, CENTER + tip_r * sa), 0.62):
            return True
        # Two symmetric true-hexagonal V-barbs (+/- 60 deg) near each arm tip
        bx = CENTER + 4.10 * ca
        by = CENTER + 4.10 * sa
        for side in (-1.0, 1.0):
            bang = ang + side * math.radians(60.0)
            ex = bx + 2.05 * math.cos(bang)
            ey = by + 2.05 * math.sin(bang)
            if seg(x, y, (bx, by), (ex, ey), 0.50):
                return True
    return False


def ice_accent(x, y):
    """Symmetric inner glint at the crystal centre for crisp Light/Dark pop."""
    return circle(x, y, CENTER, CENTER, 1.05)


ICONS = (
    ("CLEAR",      sun_primary,      sun_accent),
    ("CLOUD",      lambda x, y: cloud_shape(x, y, y_off=-0.2, scale=0.96), None),
    ("FOG",        fog_cloud,        fog_bars),
    ("RAIN",       rain_cloud,       rain_drops),
    ("HEAVY_RAIN", heavy_rain_cloud, heavy_rain_drops),
    ("SNOW",       snow_cloud,       snow_flurries),
    ("STORM",      storm_cloud,      storm_bolt),
    ("ICE",        ice_primary,      ice_accent),
    ("MOON",       crescent,         None),
)


def rasterize(fn):
    if fn is None:
        return [0] * (SIZE * SIZE)
    out = []
    for y in range(SIZE):
        for x in range(SIZE):
            hits = 0
            for sy in range(8):
                py = y + (sy + 0.5) / 8.0
                for sx in range(8):
                    px = x + (sx + 0.5) / 8.0
                    if fn(px, py):
                        hits += 1
            out.append((hits * 15 + 32) // 64)
    return out


def assert_symmetric(name, mask):
    for y in range(SIZE):
        for x in range(SIZE):
            v = mask[y * SIZE + x]
            vx = mask[y * SIZE + (SIZE - 1 - x)]
            vy = mask[(SIZE - 1 - y) * SIZE + x]
            if v != vx or v != vy:
                raise AssertionError(
                    f"{name} symmetry violation at ({x},{y}): {v} vs H={vx}, V={vy}"
                )


def main():
    primaries = []
    accents = []
    for name, p_fn, a_fn in ICONS:
        pm = rasterize(p_fn)
        am = rasterize(a_fn)
        if name in ("CLEAR", "ICE"):
            assert_symmetric(f"{name}.primary", pm)
            assert_symmetric(f"{name}.accent", am)
        primaries.append((name, pm))
        accents.append((name, am))

    rows = [
        "/* Generated by tools/build_weather_icons.py: 15x15, 8x8 supersampling. */",
        f"#define LW_ICON_SIZE {SIZE}",
        "static const u8 lw_icon_primary[][LW_ICON_SIZE*LW_ICON_SIZE]={",
    ]
    for name, mask in primaries:
        rows.append(f" /* {name} */ {{")
        for y in range(SIZE):
            rows.append("  " + ",".join(map(str, mask[y * SIZE:(y + 1) * SIZE])) + ",")
        rows.append(" },")
    rows.append("};")
    rows.append("static const u8 lw_icon_accent[][LW_ICON_SIZE*LW_ICON_SIZE]={")
    for name, mask in accents:
        rows.append(f" /* {name} */ {{")
        for y in range(SIZE):
            rows.append("  " + ",".join(map(str, mask[y * SIZE:(y + 1) * SIZE])) + ",")
        rows.append(" },")
    rows.append("};")
    (ROOT / "clio843/src/weather_icons.h").write_text("\n".join(rows) + "\n")


if __name__ == "__main__":
    main()
