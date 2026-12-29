"""Run existing production tests with independent, disposable host roots."""
import os, shutil, subprocess, tempfile, sys
from pathlib import Path

src = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(src / 'navigation-builder/tools'))
names = sys.argv[1:] or ('menu-sheet hud-customization hud-metadata hud-pages hud-playback hud-status hud-zoom '
                          'frame-renderer popups coordinates map-car-snap render-fast-paths phone-widget vehicle-input glass-outline bluetooth-sources global-units auto-theme trip-summary nav-intelligence mobility route-alternatives ui-labels-alerts qr-sync lane-guidance live-weather forecast-runtime').split()
failures = []
for name in names:
    with tempfile.TemporaryDirectory(dir='/tmp', prefix='clio6-') as tmp:
        root = Path(tmp)
        car = root/'clio843'
        (car/'maps').mkdir(parents=True)
        shutil.copy(src/'clio843/font.bin', car)
        if name == 'global-units':
            from global_regions import Regions
            Regions().write(car/'maps/regions.cpg')
        exe = root/'test'
        print('Testing', name, flush=True)
        try:
            subprocess.run(['clang', '-O0', '-fno-strict-aliasing', '-fsanitize=undefined',
                            '-fno-sanitize-recover=all', f'-DCLIO_HOST_ROOT="{root}/"',
                            src/'tests'/f'{name}.c', '-o', exe], check=True)
            subprocess.run([exe], cwd=src, check=True, timeout=90)
        except subprocess.SubprocessError as exc:
            print(exc, flush=True)
            failures.append(name)
if failures:
    sys.exit('Failed: '+', '.join(failures))
print(len(names), 'regression suites passed.')
