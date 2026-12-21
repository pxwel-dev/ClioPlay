"""Replay real routes on an existing UK atlas without modifying the pack."""
import argparse
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--maps', type=Path, default=ROOT / 'navigation-output')
    maps = parser.parse_args().maps.resolve()
    if not (maps / 'atlas.cpa').is_file():
        parser.error('Supply a UK atlas with matching guidance.cpg files')
    with tempfile.TemporaryDirectory() as work:
        root = Path(work)
        (root / 'clio843').mkdir()
        (root / 'clio843/maps').symlink_to(maps, target_is_directory=True)
        exe = root / 'replay'
        subprocess.run(['cc', '-O1', '-fsanitize=undefined', '-fno-sanitize-recover=all',
                        f'-DCLIO_HOST_ROOT="{root}/"', ROOT / 'tests/a1-guidance.c',
                        '-lm', '-o', exe], check=True)
        for scenario in ('out', 'back', 'through', 'north', 'handoff'):
            subprocess.run([exe, scenario], cwd=root, check=True)


if __name__ == '__main__':
    main()
