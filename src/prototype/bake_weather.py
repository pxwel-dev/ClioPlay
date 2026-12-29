"""Rasterise the original ClioPlay paths at dashboard and expanded sizes."""
import sys
from pathlib import Path

src = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(src / 'tools'))
import build_weather_icons as weather

original = weather.SIZE
out = src / 'clio843/src/dashboard_weather.h'
with out.open('w') as f:
    f.write('/* Generated from the ClioPlay icon paths by prototype/bake_weather.py. */\n')
    for name, size in [('dash_sky', 27), ('dash_large_sky', 51)]:
        scale = original / size
        weather.SIZE = size
        f.write(f'static const u8 {name}[][{size} * {size}]={{\n')
        for kind, primary, accent in weather.ICONS:
            def sample(fn):
                return weather.rasterize(None if fn is None else lambda x, y: fn(x * scale, y * scale))
            pixels = [p | (a << 4) for p, a in zip(sample(primary), sample(accent))]
            f.write(' /* ' + kind + ' */ {\n')
            for y in range(size):
                f.write('  ' + ','.join(map(str, pixels[y*size:(y+1)*size])) + ',\n')
            f.write(' },\n')
        f.write('};\n')
