#!/usr/bin/env python3
"""Shared launcher: provision locally only when a selected action needs dependencies."""
import argparse
import os
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]


def main(argv=None):
    if sys.version_info < (3,11):
        raise SystemExit('ClioPlay requires Python 3.11+. Install Miniforge or a current Python and reopen the installer.')
    from desktop_resources import user_data
    from desktop_setup import provision, instructions, clean_env
    from desktop_installer import exclusive, version, MENU
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('--data-dir',type=Path,default=user_data(),help='Map downloads, cache and build workspace')
    parser.add_argument('--env-dir',type=Path,default=Path(os.environ.get('CLIOPLAY_ENV_DIR',str(user_data()/'desktop'))),help='Local dependency and compiler cache (outside release folder)')
    modes=parser.add_mutually_exclusive_group()
    modes.add_argument('--system',action='store_true',help='Use the active Python and existing tools; do not install third-party packages')
    modes.add_argument('--managed',action='store_true',help='Prefer a private Conda environment')
    actions=parser.add_mutually_exclusive_group()
    actions.add_argument('--setup',action='store_true',help='Install map dependencies after approval, then verify')
    actions.add_argument('--repair',action='store_true',help='Repair the private map dependency environment after approval')
    actions.add_argument('--doctor',action='store_true',help='Check tools without installing anything')
    actions.add_argument('--self-test',action='store_true',help='Run Unicode, routing and QAD7 fixtures')
    actions.add_argument('--software-only',action='store_true',help='Open the guided software updater (no map dependencies)')
    parser.add_argument('--yes',action='store_true',help='Approve local dependency installation and helper compilation; never approves SD-card writes')
    parser.add_argument('--sequential',action='store_true')
    args,legacy=parser.parse_known_args(argv)
    legacy_flags={'--pbf','--update','--dry-run','--speed-import','--guidance'}
    if legacy and (legacy[0].split('=',1)[0] not in legacy_flags or any((args.setup,args.repair,args.doctor,args.self_test,args.software_only))):
        parser.error('Unknown or conflicting arguments: '+' '.join(legacy))
    data=args.data_dir.expanduser().resolve(); dep=args.env_dir.expanduser().resolve()
    if dep.is_relative_to(ROOT.parent) or data.is_relative_to(ROOT.parent):
        parser.error('Choose dependency and map work directories outside the extracted ClioPlay folder.')
    mode='system' if args.system else 'managed' if args.managed else 'auto'
    setup_consent=args.yes

    def execute(full, flags, *, allow=True, legacy_cli=False):
        # Keep the dependency lock for the child lifetime so a concurrent launcher
        # cannot repair/replace executables while they are in use on Windows.
        with exclusive(dep/'dependencies.lock'):
            python,env=provision(dep,full,mode=mode,allow=allow,yes=setup_consent,repair=args.repair)
            env['CLIOPLAY_PIPELINE']='0' if args.sequential else env.get('CLIOPLAY_PIPELINE','1')
            target=ROOT/'install.py' if legacy_cli else ROOT/'tools/desktop_installer.py'
            command=[str(python),str(target)]
            if not legacy_cli:command+=['--data-dir',str(data)]
            return subprocess.call([*command,*flags],env=env)

    try:
        # Legacy direct software updates need only standard-library Python and a
        # user-specified card root. Do not force a dependency setup in this path.
        if legacy:
            if any(x.split('=',1)[0]=='--update' for x in legacy):
                env=clean_env();return subprocess.call([sys.executable,str(ROOT/'install.py'),*legacy],env=env)
            return execute(True,legacy,legacy_cli=True)
        if args.setup or args.repair:return execute(True,['--doctor'])
        if args.doctor:return execute(True,['--doctor'],allow=False)
        if args.self_test:return execute(True,['--self-test'],allow=args.yes or sys.stdin.isatty())
        if args.software_only:return execute(False,['--action','2'])
        if not sys.stdin.isatty():parser.error('Open an interactive terminal, or use --doctor / --setup --yes / --self-test --yes.')
        while True:
            print(f'\nClioPlay {version()} · {sys.platform}\nWorkspace: {data}\n{MENU}')
            choice=input('Select: ').strip()
            if not choice:return 0
            if choice=='6':instructions();continue
            if choice not in ('1','2','3','4','5'):continue
            try:
                result=execute(choice!='2',['--action',choice])
                if result==130:return result
                if result:print(f'Action stopped (exit {result}). You can retry from this menu.')
            except (OSError,ValueError,RuntimeError,subprocess.CalledProcessError) as e:
                print(f'\nSetup stopped: {e}\nExisting maps and SD-card contents have not been changed by dependency setup.',file=sys.stderr)
    except (KeyboardInterrupt,EOFError):
        print('\nCancelled. Completed downloads and build stages are retained.');return 130
    except (OSError,ValueError,RuntimeError,subprocess.CalledProcessError) as e:
        print(f'ClioPlay stopped: {e}',file=sys.stderr);return 1

if __name__=='__main__':raise SystemExit(main())
