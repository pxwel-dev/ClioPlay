#!/usr/bin/env python3
"""Dependency-light host checks for a clean ClioPlay Git checkout.

No map extracts, firmware, website, network, device or third-party Python modules
are needed. Host success does not establish physical-unit behaviour.
"""
from pathlib import Path
import argparse
import shutil
import subprocess
import sys
import tempfile
import release_version
from preview_parallel import job_option, nonnegative
from ci_parallel import Task, run_tasks

ROOT = Path(__file__).resolve().parents[1]


def run(*args):
    subprocess.run(list(map(str, args)), check=True, cwd=ROOT.parent)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--host-only', action='store_true',
                        help='run the local regression suite without release packaging checks')
    job_option(parser)
    parser.add_argument('--verbose', action='store_true', help='show complete logs for successful checks too')
    parser.add_argument('--keep-going', action='store_true', help='finish other checks in a failing phase')
    parser.add_argument('--timeout', type=nonnegative, default=0, metavar='SECONDS',
                        help='limit each compiler/test command (0 = no timeout)')
    options = parser.parse_args()
    release_version.check()
    if sys.version_info < (3, 11):
        raise SystemExit('Python 3.11+ is required')
    for tool in ('git', 'cc'):
        if not shutil.which(tool):
            raise SystemExit('Required host tool missing: '+tool)
    if not options.host_only:
        run(sys.executable, ROOT/'tools/refresh_latest.py', '--check')
        run(sys.executable, ROOT/'tools/verify_publication.py')
    python_tests = (   'test_vendor_download.py',
    'test_clean_install.py',
    'test_merge_extracts.py',
    'test_update_card.py',
    'test_bluetooth_update.py',
    'test_bundle_layout.py',
    'test_atlas_pipeline.py',
    'test_desktop_installer.py',
    'test_desktop_cards.py',
    'test_desktop_setup.py',
    'test_publication.py',
    'test_history_migration.py',
    'test_bootstrap.py',
    'test_release_version.py',
    'test_rebuild_arm.py',
    'test_appearance_codec.py',
    'test_preview_parallel.py',
    'test_ui_translations.py',
    'test_favourites_tool.py',
    'test_replay_history.py',
    'test_evaluate_navigation.py',
    'test_traversal_recovery.py',
    'test_kinematic_recovery.py',
    'test_probabilistic_recovery.py',
    'test_selected_acquisition.py',
    'test_driving_estimator.py',
    'test_pace_delay.py',
    'test_hierarchical_estimator.py',
    'test_a6_fixed.py',
    'test_predictive_eta.py',
    'test_predictive_receipts.py',
    'test_predictive_residual.py',
    'test_predictive_weather_sample.py',
    'test_g8e_native.py',
    'test_latent_gap_estimator.py',
    'test_route_alternatives.py',
    'test_build_guidance.py',
    'test_ci_parallel.py')
    native_tests = (   'mobility',
    'nav-intelligence',
    'learning-diagnostics',
    'learning-storage-privacy',
    'traversal-recovery',
    'g2c-acquisition',
    'a6-shadow',
    'a6-route-pause',
    'history-recovery',
    'phone-widget',
    'predictive-shadow',
    'intelligence-validation',
    'route-intelligence',
    'native-intelligence-ui',
    'intelligence-sync',
    'predictive-residual',
    'g8e-cpr',
    'nav-onboarding',
    'current-formats',
    'map-antialias',
    'map-areas',
    'map-layers',
    'map-pois',
    'map-car-snap',
    'vehicle-marker',
    'vehicle-input',
    'roundabout',
    'ui-labels-alerts',
    'glass-outline',
    'hud-status',
    'hud-customization',
    'driving-dynamics',
    'driving-profile',
    'hud-metadata',
    'bluetooth-sources',
    'coordinates',
    'menu-sheet',
    'hud-playback',
    'hud-pages',
    'hud-zoom',
    'popups',
    'frame-renderer',
    'trip-recovery',
    'render-fast-paths',
    'audio-chime',
    'audio-decoder',
    'audio-runtime',
    'auto-theme',
    'splash',
    'boot-transition',
    'clp3-link',
    'trip-multileg',
    'qr-sync',
    'trip-summary',
    'live-weather',
    'forecast-clock',
    'forecast-transfer',
    'forecast-runtime',
    'forecast-query',
    'forecast-route',
    'forecast-banks',
    'forecast-h2',
    'lane-guidance',
    'power-sleep')
    console_tests = ('coordinates', 'menu-sheet', 'hud-zoom', 'bluetooth-sources', 'auto-theme')
    kwargs = dict(verbose=options.verbose, keep_going=options.keep_going, timeout=options.timeout)
    # A short path also accommodates the native UNIX-domain socket limit on macOS.
    # Every native executable receives its own simulated head-unit root, instead
    # of sharing prefs.ini, Bluetooth state, maps or framebuffer files.
    with tempfile.TemporaryDirectory(prefix='cpc-', dir='/tmp') as temp:
        work = Path(temp)
        python_tasks = [Task(name, work / f'p{i:02}', ROOT.parent,
                            ((sys.executable, '-m', 'unittest', 'discover', '-s', ROOT/'tests', '-p', name),))
                        for i, name in enumerate(python_tests)]
        run_tasks(python_tasks, options.jobs, 'Python regression tests', **kwargs)
        tasks = []
        for console, names in ((False, native_tests), (True, console_tests)):
            for i, name in enumerate(names):
                label = ('console-' if console else 'native-') + name
                directory = work / (('c' if console else 'n') + f'{i:02}')
                (directory/'clio843').mkdir(parents=True)
                exe = directory/'test'
                flags = ['cc', '-O1', '-g', '-fsanitize=undefined', '-fno-sanitize-recover=all']
                if console:
                    flags.append('-DCLIO_CONSOLE_TEST=1')
                flags += ['-DCLIO_HOST_ROOT="'+str(directory)+'/"', ROOT/'tests'/f'{name}.c', '-lm', '-o', exe]
                args = [exe]
                if not console:
                    if name == 'audio-chime':
                        args.append(directory/'cue.pcm')
                    if name == 'splash':
                        args.append(directory)
                    if name == 'trip-multileg' and (ROOT/'build/atlas-chain/reference.cpr').is_file():
                        args.append(ROOT/'build/atlas-chain/reference.cpr')
                tasks.append(Task(label, directory, ROOT.parent, (tuple(flags), tuple(args))))
        run_tasks(tasks, options.jobs, 'Native and console regression tests', **kwargs)
        print('Console parity: coordinate/naming/trip, Explore/zoom/dialog, Bluetooth transport and all Settings workflows passed.')
    if not options.host_only:
        run(sys.executable, ROOT/'tools/refresh_latest.py', '--check')
    print('ClioPlay host checks passed; no hardware validation claimed.')


if __name__ == '__main__':
    main()
