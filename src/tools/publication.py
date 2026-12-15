"""Select the portable publication source tree, without local build artefacts."""
from pathlib import Path
import json

SOURCE_ROOTS = ('clio843/src', 'navigation-builder', 'tools', 'tests', 'repository',
                'fonts', 'locales', 'third_party')
EXCLUDED_PARTS = {'.git', '.venv', '.cache', '.build', '__pycache__', 'node_modules', 'histwork', 'v502'}
EXCLUDED_NAMES = {
    'lasttrip.dat', 'histimp.dat', 'histmove.lck', 'histwr.tmp', 'hist503.tmp', 'hist503.new', 'hist503.ok', 'oldprev.dat', 'oldml.dat', 'oldni.dat', 'oldfav.dat', 'oldml.tmp', 'oldni.tmp', 'oldfav.tmp',
    '.DS_Store', '**/.idea/', 'build_qadj', 'build_uk.command',
    'bond.dat', 'faves.dat', 'recent.dat', 'trip.dat',
    'audlast.dat', 'ui_translations 2.h', 'history.dat',
    'history.prev.dat', 'histprev.dat', 'mobni.dat', 'mobni.tmp', 'mobfav.dat', 'mobfav.tmp', 'mobml.dat', 'mobml.tmp', 'mobility.dat', 'mobility.tmp',
    'mobility-places.dat', 'mobility-places.tmp',
    'mobility-ml.dat', 'mobility-ml.tmp', 'mobility-intel.dat', 'mobility-intel.tmp',
    'a6.dat', 'a6.bak', 'a6.tmp', 'a6.rev', 'a7.dat', 'a7.bak', 'a7.rev', 'wxh.rev', 'wx2.dat', 'wx2.tmp', 'wx2.clk', 'wxc.tmp',
    'gpslast.dat', 'prepare_minimal_release.py'
}
PREVIEW_GIFS = ('personalisation.gif', 'phone-beta.gif', 'boot-night.gif', 'driving.gif', 'menus.gif', 'bluetooth.gif', 'v300-clioplay-link.gif',
                'speed-warning.gif', 'map-browsing.gif', 'roundabout-eta.gif', 'status-notifications.gif', 'metadata-updates.gif', 'coordinate-route.gif', 'map-point-route.gif',
                'v216-hud-settings.gif', 'v216-bluetooth-hidden.gif', 'trips-empty-layout.gif',
                'v220-destination-prediction.gif', 'v220-frequent-place.gif',
                'v223-secondary-manoeuvre.gif',
                'v224-ml-eta-and-habits.gif', 'v224-ml-slowdowns.gif',
                'v225-gps-panel.gif', 'v227-camera-alerts.gif',
                'v300-qr-sync-and-connect.gif',
                'v400-navigation-lanes.gif', 'v400-route-preview.gif',
                'v450-automatic-destination.gif', 'v450-traffic-passive.gif',
                'v450-usual-passive.gif', 'v450-timed-stops-and-fuel.gif',
                'v400-trip-summary.gif')

def source_files(root, reports):
    files = {}
    for directory in SOURCE_ROOTS:
        for path in sorted((root / directory).rglob('*')):
            relative = path.relative_to(root)
            if (set(relative.parts) & EXCLUDED_PARTS or path.name in EXCLUDED_NAMES or path.name.lower() in ("phone.txt", "phone.tmp")
                    or path.suffix in ('.pyc', '.pbf', '.cab', '.log', '.o', '.a', '.rgb565')):
                continue
            if path.is_symlink():
                raise ValueError('Source contains a redirected file: ' + str(relative))
            if path.is_file():
                files['src/' + relative.as_posix()] = path
    names = ('README.md', 'VERSION', 'BUILDING.md', 'LICENSE', 'THIRD_PARTY_NOTICES.md',
             '.gitignore', 'Install.command', 'install.py', 'bootstrap-SHA256.json',
             'docs/predictive-intelligence.md', 'docs/v5-trial.md', 'docs/source-status.md', 'docs/camera-support.md', 'docs/repository-readme.md',
             'docs/changelog.md', 'docs/personalisation.md', 'docs/updating.md', 'docs/intelligent-navigation.md', 'docs/release-workflow.md', 'docs/desktop-distribution.md', 'docs/scenic-iii-hardware.md', 'card-template/cswmap.example.ini', 'legacy-binaries/clioaux-init',
             'legacy-binaries/manifest.json', 'clio843/font.bin',
             'card-template/ttn', 'card-template/clio843/btstart.sh', 'card-template/clio843/prefs.ini',
             'card-template/clio843/focusd', 'card-template/clio843/hidd')
    for name in names:
        files['src/' + name] = root / name
    for name in ('clio040', 'cliospl', 'clioa2dp'):
        for directory in ('clio843',):
            files['src/' + directory + '/' + name] = root / directory / name
        report = reports[name]
        files['src/build-reports/' + report.name] = report
    demo = root/'docs/demo'
    for name in ('README.md', 'manifest.json', 'update-demo.json', 'v500-bluetooth-update.gif', *PREVIEW_GIFS):
        files['src/docs/demo/'+name] = demo/name
    return files

def gitignore():
    return b'''# Personal/local installation inputs and generated outputs
**/LOCAL-PROPRIETARY-FILES/
*.cab
*.osm.pbf
**/.DS_Store
**/.idea/
**/__pycache__/
*.pyc
**/.venv/
**/.cache
**/.build
**/node_modules/
**/navigation-output/
**/build/
**/build-work/
**/dist/
**/bond.dat
**/faves.dat
**/recent.dat
**/trip.dat
**/audlast.dat
**/gpslast.dat
**/archive/v502/
**/histwork/
**/lasttrip.dat
**/histimp.dat
**/histmove.lck
**/histwr.tmp
**/hist503.tmp
**/hist503.new
**/hist503.ok
**/oldprev.dat
**/oldml.dat
**/oldni.dat
**/oldfav.dat
**/oldml.tmp
**/oldni.tmp
**/oldfav.tmp
**/history.dat
**/history.prev.dat
**/histprev.dat
**/mobni.dat
**/mobni.tmp
**/mobfav.dat
**/mobfav.tmp
**/mobml.dat
**/mobml.tmp
**/mobility.dat
**/mobility.tmp
**/mobility-places.dat
**/mobility-places.tmp
**/mobility-ml.dat
**/mobility-ml.tmp
**/mobility-intel.dat
**/mobility-intel.tmp
**/a6.dat
**/a6.bak
**/a6.tmp
**/a6.rev
**/a7.dat
**/a7.bak
**/a7.rev
**/wxh.rev
**/wx2.dat
**/wx2.tmp
**/wx2.clk
**/wxc.tmp
**/cswmap.ini
/csw
/vstat
**/*.log
**/*.rgb565
**/*.dSYM/
**/.env
**/.env.*
# Local hardware-test reports/captures; retain the trial instructions.
/src/docs/next-release/*
!/src/docs/next-release/hardware-trial.md
/src/clio843/prefs.ini
**/[Pp][Hh][Oo][Nn][Ee].[Tt][Xx][Tt]
**/[Pp][Hh][Oo][Nn][Ee].[Tt][Mm][Pp]
/src/clio843/routing-status.txt
# Proprietary outputs, even if imported into a runtime tree locally
**/ttsystem
**/PNDNavigator
**/vehicledaemon
src/tools/prepare_minimal_release.py
'''

def source_gitignore(root):
    return (root / '.gitignore').read_bytes()
