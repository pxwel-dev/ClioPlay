"""Exercise the real shell startup ordering with isolated fake device services."""
from pathlib import Path
import os
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


def executable(path, body):
    path.write_text('#!/bin/sh\n' + body)
    path.chmod(0o755)


class BootstrapTest(unittest.TestCase):
    def startup(self, focus_ready, focus_startup_delay=0):
        with tempfile.TemporaryDirectory(prefix='clioplay-boot-test-') as folder:
            work = Path(folder)
            card = work/'clio843'
            card.mkdir()
            # Execute the actual Focus/vehicle/UI section. Never execute the
            # embedded ARM AUX payload or signal any host service.
            source = (ROOT/'card-template/ttn').read_text()
            section = source.split('# 3) Replace the Focus endpoint,', 1)[1]
            section = '# 3) Replace the Focus endpoint,' + section
            section = section.replace('/tmp/cfready', str(work/'ready'))
            section = section.replace('/tmp/clshutdown', str(work/'shutdown'))
            section = section.replace('/tmp/clvinit', str(work/'vinit'))
            section = section.replace('/proc/barcelona/onoff', str(work/'onoff'))
            section = section.replace('/bin/vehicledaemon', str(work/'vehicle'))
            section = section.replace('/bin/busybox', str(work/'busybox'))
            executable(work/'killall', 'exit 0\n')
            # Compress the firmware poll interval without changing its unit or bound.
            executable(work/'busybox', '[ "$*" = "usleep 200000" ] || exit 1\nexec /bin/sleep 0.02\n')
            executable(work/'sleep', 'exec /bin/sleep 0.1\n')
            if focus_ready:
                executable(card/'focusd', f'''
/bin/sleep {focus_startup_delay}
while [ ! -e "$TEST_WORK/ui" ]; do /bin/sleep 0.005; done
echo FOCUS_READY >> "$TEST_WORK/events"
: > "$TEST_WORK/ready"
''')
            else:
                executable(card/'focusd', 'exit 1\n')
            executable(work/'vehicle', 'echo VEHICLE >> "$TEST_WORK/events"\n: > "$TEST_WORK/vehicle-up"\n')
            executable(card/'clio040', '''
echo UI >> "$TEST_WORK/events"
: > "$TEST_WORK/ui"
for n in $(seq 1 400); do
  [ -e "$TEST_WORK/vehicle-up" ] && exit 0
  /bin/sleep 0.005
done
exit 1
''')
            script = work/'ttn'
            script.write_text('SD="$TEST_WORK"\nlog(){ echo "$1" >> "$TEST_WORK/events"; }\n'+section)
            subprocess.run(['/bin/sh', str(script)], check=True, timeout=5,
                           env={**os.environ, 'TEST_WORK':str(work),
                                'PATH':str(work)+os.pathsep+os.environ['PATH']})
            return (work/'events').read_text().splitlines()

    def test_ui_overlaps_focus_but_vehicle_waits_for_ready(self):
        events = self.startup(True)
        self.assertLess(events.index('UI'), events.index('FOCUS_READY'))
        self.assertLess(events.index('FOCUS_READY'), events.index('VEHICLE'))
        self.assertNotIn('FOCUS READY TIMEOUT', events)


    def test_slightly_delayed_focus_readiness_does_not_timeout(self):
        # Model slower macOS process startup without changing ttn.
        events = self.startup(True, focus_startup_delay=0.2)
        self.assertLess(events.index('UI'), events.index('FOCUS_READY'))
        self.assertNotIn('FOCUS READY TIMEOUT', events)
        self.assertLess(events.index('FOCUS_READY'), events.index('VEHICLE'))

    def test_failed_focus_keeps_bounded_fallback_without_holding_ui(self):
        events = self.startup(False)
        self.assertLess(events.index('UI'), events.index('FOCUS READY TIMEOUT'))
        self.assertLess(events.index('FOCUS READY TIMEOUT'), events.index('VEHICLE'))

    def test_native_sweep_yields_framebuffer_to_ui(self):
        source = (ROOT/'card-template/ttn').read_text()
        script = source[source.index('SPL_PID='):source.index('# 1) Initialize physical')]
        with tempfile.TemporaryDirectory(prefix='clioplay-sweep-') as tmp:
            work = Path(tmp)
            card = work/'clio843'
            card.mkdir()
            script = script.replace('/tmp/clioplay-sweep', '"$SD/clioplay-sweep"')
            subprocess.run(['cc', '-O1', '-DHOST_TEST', f'-DCLIO_HOST_ROOT="{tmp}/"',
                            ROOT/'clio843/src/cliospl.c', '-o', card/'cliospl'], check=True)
            (card/'prefs.ini').write_text('theme=1\nappearance=010178563412BDFFDEFF8118E549AEFD6018C0A92081EBA3200861107BFF73C50149BCFF25FCA3FBA68A\n')
            device = work/'splash.fb'
            device.touch()
            subprocess.run([card/'cliospl'], check=True, cwd=work)
            expected = device.read_bytes()
            self.assertEqual(len(expected), 480*272*2)
            for delay in ('', 'sleep 0.1', 'sleep 0.8'):
                device.write_bytes(b'')
                (work/'boot-image').unlink()
                subprocess.run(['/bin/sh', '-c', 'log(){ :; }\n'+script+delay+'\nfinish_splash'],
                               cwd=work, env={**os.environ, 'SD':tmp}, check=True, timeout=5)
                self.assertFalse((work/'clioplay-sweep').exists())
                self.assertEqual(device.read_bytes(), expected)
                self.assertEqual((work/'boot-image').read_bytes()[16:], expected)

    def test_boot_audio_waits_for_aux_without_holding_ui(self):
        source = (ROOT/'card-template/ttn').read_text()
        aux = source.split('# Stage the runtime while AUX initialises.', 1)[1]
        aux = aux[aux.index('AUX_DONE='):].split('# Stage small runtime', 1)[0]
        bt = source.split('start_boot_bluetooth(){', 1)[1]
        bt = 'start_boot_bluetooth(){' + bt.split('if boot_shutting_down; then\n  log "EARLY SHUTDOWN DETECTED BEFORE FOCUS"', 1)[0]
        with tempfile.TemporaryDirectory(prefix='clioplay-boot-audio-') as folder:
            work = Path(folder)
            (work/'clio843').mkdir()
            executable(work/'clio843/btstart.sh', 'echo BT >> "$TEST_WORK/events"\n')
            prefix = r'''
SD="$TEST_WORK"
log(){ :; }
boot_shutting_down(){ [ -e "$SD/shutdown" ]; }
init_audio(){
  while [ ! -e "$SD/ui" ]; do /bin/sleep 0.01; done
  echo AUX_DONE >> "$SD/events"
}
'''
            suffix = r'''
echo UI >> "$SD/events"
: > "$SD/ui"
wait
[ ! -e "$SD/aux-lock" ] && [ ! -e "$SD/aux-done" ]
'''
            handoff = aux.replace('/tmp/clauxini', str(work/'aux-lock')).replace('/tmp/clauxdone', str(work/'aux-done'))
            subprocess.run(['/bin/sh', '-c', prefix + handoff + bt + suffix],
                           timeout=5, check=True, env={**os.environ, 'TEST_WORK': str(work)})
            self.assertEqual((work/'events').read_text().splitlines(), ['UI', 'AUX_DONE', 'BT'])

    def test_timestamps_are_debug_only_for_both_scripts(self):
        for relative, destination in [('ttn','STATE'), ('clio843/btstart.sh','LOG')]:
            source = (ROOT/'card-template'/relative).read_text()
            log = 'log(){'+source.split('log(){',1)[1].split('\n}',1)[0]+'\n}'
            with tempfile.TemporaryDirectory(prefix='clioplay-boot-log-') as folder:
                work = Path(folder)
                (work/'uptime').write_text('123.45 67.89\n')
                log = log.replace('/proc/uptime', str(work/'uptime'))
                script = f'{destination}="{work}/debug.log"\ndebug_now(){{ [ "$DEBUG" = 1 ]; }}\n'+log+'\nlog STAGE\n'
                for enabled in ('0','1'):
                    subprocess.run(['/bin/sh','-c',script], check=True,
                                   env={**os.environ,'DEBUG':enabled})
                    self.assertEqual((work/'debug.log').exists(), enabled=='1')
                self.assertEqual((work/'debug.log').read_text(), '[uptime 123.45s] STAGE\n')

    def test_phone_setup_proceeds_with_sleeping_or_existing_remote_listener(self):
        source = (ROOT/'card-template/clio843/btstart.sh').read_text()
        section = source.split('# This is the critical remote path',1)[1].split('\n',1)[1]
        section = section.split('# Stock rc.bluetooth normally',1)[0]
        for existing in ('0','1'):
            with self.subTest(existing_listener=existing), tempfile.TemporaryDirectory(prefix='clioplay-bt-start-') as folder:
                work = Path(folder)
                # Simulate a remote that stays asleep until phone setup starts.
                executable(work/'hidd', '''
while [ ! -e "$TEST_WORK/wake" ]; do /bin/sleep 0.005; done
echo REMOTE_CONNECTED >> "$TEST_WORK/events"
: > "$TEST_WORK/remote-up"
''')
                prefix = '''
set -e
SD="$TEST_WORK"
OUT=/dev/null
log(){ echo "$1" >> "$TEST_WORK/events"; }
pidof(){ [ "$EXISTING_LISTENER" = 1 ]; }
sleep(){ echo UNEXPECTED_WAIT >> "$TEST_WORK/events"; }
killall(){ echo UNEXPECTED_RESET >> "$TEST_WORK/events"; }
hciconfig(){ echo PHONE_SETUP >> "$TEST_WORK/events"; }
'''
                suffix = '''
if [ "$EXISTING_LISTENER" = 0 ]; then
  : > "$TEST_WORK/wake"
  for n in $(seq 1 200); do
    [ -e "$TEST_WORK/remote-up" ] && exit 0
    /bin/sleep 0.005
  done
  exit 1
fi
'''
                subprocess.run(['/bin/sh','-c',prefix+section+suffix], check=True, timeout=5,
                               env={**os.environ,'TEST_WORK':str(work),'EXISTING_LISTENER':existing})
                events = (work/'events').read_text().splitlines()
                self.assertNotIn('UNEXPECTED_WAIT', events)
                self.assertNotIn('UNEXPECTED_RESET', events)
                self.assertIn('PHONE_SETUP', events)
                self.assertIn('HIDD ALREADY' if existing=='1' else 'HIDD STARTED', events)
                if existing=='0':
                    self.assertLess(events.index('PHONE_SETUP'), events.index('REMOTE_CONNECTED'))


    def test_card_probe_and_console_creation_are_non_destructive(self):
        source=(ROOT/'card-template/ttn').read_text()
        helpers=source.split('# Resolve the actual card',1)[1].split('# End card helpers.',1)[0]
        helpers='# Resolve the actual card'+helpers
        with tempfile.TemporaryDirectory(prefix='clioplay-card-probe-') as folder:
            work=Path(folder);card=work/'card with spaces';(card/'clio843').mkdir(parents=True)
            (card/'clio843/clio040').write_bytes(b'fixture')
            fifo=work/'CswEvent0'
            script=helpers+'''
SD=`find_card "$TEST_CARD"`
[ "$SD" = "$TEST_CARD" ] || exit 11
setup_console_fifo "$TEST_FIFO"
[ -p "$TEST_FIFO" ] || exit 13
[ ! -e "$SD/csw" ] && [ ! -e "$SD/vstat" ] || exit 12
INODE=`ls -i "$TEST_FIFO"`
setup_console_fifo "$TEST_FIFO"
[ "$INODE" = "$(ls -i "$TEST_FIFO")" ] || exit 14
'''
            subprocess.run(['/bin/sh','-c',script],check=True,env={**os.environ,'TEST_CARD':str(card),'TEST_FIFO':str(fifo)})
            fifo.unlink();fifo.write_text('existing file')
            subprocess.run(['/bin/sh','-c',helpers+'\nsetup_console_fifo "$TEST_FIFO"'],check=True,env={**os.environ,'TEST_CARD':str(card),'TEST_FIFO':str(fifo)})
            self.assertEqual(fifo.read_text(),'existing file')
        self.assertLess(source.index('setup_console_fifo /dev/input/CswEvent0'),source.index('killall focusd'))
        self.assertIn('cd "$SD" || exit 1',source)
        self.assertIn('exec "$SD"/clio843/clio040',source)
        self.assertIn('start_vehicle </dev/null >/dev/null 2>&1 &',source)
        self.assertIn('cd / >/dev/null 2>&1',source)

    def test_vehicle_restart_aborts_cleanly_on_early_shutdown(self):
        source = (ROOT/'card-template/ttn').read_text()
        section = '# 3) Replace the Focus endpoint,' + source.split('# 3) Replace the Focus endpoint,', 1)[1]
        for trigger in ('sentinel', 'onoff'):
            with self.subTest(trigger=trigger), tempfile.TemporaryDirectory(prefix='clioplay-boot-shut-') as folder:
                work = Path(folder)
                card = work/'clio843'
                card.mkdir()
                patched = (
                    section
                    .replace('/tmp/cfready', str(work/'ready'))
                    .replace('/tmp/clshutdown', str(work/'shutdown'))
                    .replace('/tmp/clvinit', str(work/'vinit'))
                    .replace('/proc/barcelona/onoff', str(work/'onoff'))
                    .replace('/bin/vehicledaemon', str(work/'vehicle'))
                )
                if trigger == 'sentinel':
                    (work/'shutdown').write_text('1\n')
                    (work/'onoff').write_text('0\n')
                else:
                    (work/'onoff').write_text('1\n')
                executable(work/'killall', 'echo "KILLALL $*" >> "$TEST_WORK/events"\nexit 0\n')
                executable(work/'sleep', 'exec /bin/sleep 0.05\n')
                executable(card/'focusd', 'exit 0\n')
                executable(work/'vehicle', 'echo VEHICLE >> "$TEST_WORK/events"\n')
                executable(card/'clio040', '''
echo UI >> "$TEST_WORK/events"
for n in $(seq 1 100); do
  grep -q "VEHICLEDAEMON SKIPPED" "$TEST_WORK/events" && exit 0
  /bin/sleep 0.01
done
exit 1
''')
                script = work/'ttn'
                script.write_text('SD="$TEST_WORK"\nlog(){ echo "$1" >> "$TEST_WORK/events"; }\n' + patched)
                subprocess.run(['/bin/sh', str(script)], check=True, timeout=5,
                               env={**os.environ, 'TEST_WORK':str(work),
                                    'PATH':str(work)+os.pathsep+os.environ['PATH']})
                events = (work/'events').read_text().splitlines()
                self.assertIn('VEHICLEDAEMON SKIPPED (SHUTDOWN)', events)
                self.assertNotIn('VEHICLE', events)
                self.assertFalse(any('vehicledaemon' in e for e in events))
                self.assertFalse((work/'vinit').exists())
                # Shell scripts must only read onoff, leaving acknowledgement to clio040.
                self.assertEqual((work/'onoff').read_text(), '0\n' if trigger == 'sentinel' else '1\n')

    def test_btstart_aborts_cleanly_on_early_shutdown(self):
        source = (ROOT/'card-template/clio843/btstart.sh').read_text()
        self.assertIn('BT_INIT_LOCK=/tmp/clbtinit', source)
        self.assertIn('SHUTDOWN=/tmp/clshutdown', source)
        for trigger in ('sentinel', 'onoff'):
            with self.subTest(trigger=trigger), tempfile.TemporaryDirectory(prefix='clioplay-bt-shut-') as folder:
                work = Path(folder)
                card = work/'clio843'
                card.mkdir()
                patched = (
                    source
                    .replace('/tmp/clshutdown', str(work/'shutdown'))
                    .replace('/tmp/clbtinit', str(work/'btinit'))
                    .replace('/tmp/clbtrdy', str(work/'btrdy'))
                    .replace('/proc/barcelona/onoff', str(work/'onoff'))
                    .replace('/proc/barcelona/export_hw_var', str(work/'no-hw-var'))
                )
                if trigger == 'sentinel':
                    (work/'shutdown').write_text('1\n')
                    (work/'onoff').write_text('0\n')
                else:
                    (work/'onoff').write_text('3\n')
                for tool in ('hciconfig', 'killall', 'pidof', 'sdptool'):
                    executable(work/tool, f'echo UNEXPECTED_{tool.upper()} >> "$TEST_WORK/events"\nexit 0\n')
                script = card/'btstart.sh'
                script.write_text(patched)
                subprocess.run(['/bin/sh', str(script)], check=True, timeout=5,
                               env={**os.environ, 'TEST_WORK':str(work), 'CLIO_DEBUG':'0',
                                    'PATH':str(work)+os.pathsep+os.environ['PATH']})
                self.assertFalse((work/'events').exists())
                self.assertFalse((work/'btinit').exists())
                self.assertFalse((work/'btrdy').exists())
                self.assertEqual((work/'onoff').read_text(), '0\n' if trigger == 'sentinel' else '3\n')

    def test_runtime_card_paths_do_not_require_mount_aliases(self):
        for name in ('clio040.c','cliospl.c','clioa2dp.c','global_regions.h','atlas_catalog.h','global_clock.h','power_sleep.h'):
            source=(ROOT/'clio843/src'/name).read_text()
            self.assertNotIn('/mnt/sdcard/',source,name)
            self.assertNotIn('/media/sdcard/',source,name)

    def test_cold_boot_preserves_the_previous_wake_attempt(self):
        source = (ROOT/'card-template/ttn').read_text()
        body = source.split('archive_wake_attempt(){\n', 1)[1].split('\n}\nif [ "$DEBUG"', 1)[0]
        script = 'archive_wake_attempt(){\n' + body + '\n}\narchive_wake_attempt\n'
        with tempfile.TemporaryDirectory(prefix='clioplay-wake-archive-') as folder:
            card = Path(folder)
            files = {'wake.txt': 'first test', 'wkstep.txt': 'the last shell step',
                     'wake.log': 'mount output', 'state.log': 'first boot'}
            for name, content in files.items():
                (card/name).write_text(content)
            env = {**os.environ, 'CD': str(card), 'STATE': str(card/'state.log')}
            subprocess.run(['/bin/sh', '-c', script], env=env, check=True)
            subprocess.run(['/bin/sh', '-c', script], env=env, check=True)
            for current, archived in (('wake.txt', 'wake.bak'), ('wkstep.txt', 'wkstep.bak'),
                                      ('wake.log', 'wkerr.bak'), ('state.log', 'prevboot.txt')):
                self.assertEqual((card/archived).read_text(), files[current])
            self.assertFalse((card/'wake.txt').exists())
            (card/'wake.txt').write_text('shutdown to retrieve the card')
            self.assertEqual((card/'wake.bak').read_text(), 'first test')

    def test_signed_runtime_installs_exact_launcher_helper(self):
        source = (ROOT/'card-template/ttn').read_bytes()
        helper = source.split(b"CLIO_SLEEP_EOF' >", 1)[1].split(b'\n', 1)[1].split(b'CLIO_SLEEP_EOF\n', 1)[0]
        with tempfile.TemporaryDirectory() as tmp:
            work = Path(tmp)
            target = work/'cliosleep.sh'
            executable(target, 'exit 1\n')
            old = target.read_bytes()
            subprocess.run(['cc', ROOT/'tests/sleep_install.c', '-o', work/'install'], check=True)
            self.assertEqual(subprocess.run(['./install', 'fail'], cwd=work).returncode, 1)
            self.assertEqual(target.read_bytes(), old)
            self.assertFalse((work/'cliosleep.sh.new').exists())
            subprocess.run(['./install'], cwd=work, check=True)
            self.assertEqual(target.read_bytes(), helper)
            inode = target.stat().st_ino
            subprocess.run(['./install', 'fail'], cwd=work, check=True)
            self.assertEqual(target.stat().st_ino, inode)
            subprocess.run(['/bin/sh', '-n', target], check=True)

    def test_cliosleep_helper_guards_unmount_and_detects_card_changes(self):
        source = (ROOT/'card-template/ttn').read_text()
        helper = source.split("cat <<'CLIO_SLEEP_EOF' > \"$DIR/cliosleep.sh\" 2>/dev/null || return 1\n", 1)[1]
        helper = helper.split("\nCLIO_SLEEP_EOF\n", 1)[0] + "\n"
        with tempfile.TemporaryDirectory(prefix='clioplay-sleep-test-') as folder:
            work = Path(folder)
            rambin = work/'rambin'; rambin.mkdir()
            sd = work/'sd'; (sd/'clio843').mkdir(parents=True)
            backup = work/'sd-backup'
            executable(sd/'clio843/clio040', 'exit 0\n')
            (sd/'ttn').write_text('v1\n')
            (work/'sdroot').write_text(str(sd) + '\n')
            (work/'modelid').write_text('29\n')
            (work/'uptime').write_text('10.00 0.00\n')
            (work/'debug').write_text('1\n')
            executable(work/'killall', 'exit 0\n')
            executable(work/'pidof', 'exit 1\n')
            executable(work/'hciconfig', 'exit 0\n')
            executable(work/'sync', 'exit 0\n')
            executable(work/'sleep', 'exec /bin/sleep 0.03\n')
            executable(work/'rc.suspend', '[ "$modelid:$1" = "29:novehicle" ] || exit 1\necho RC_SUSPEND >> "$TEST_WORK/events"\n')
            executable(work/'rc.resume', 'echo RC_RESUME >> "$TEST_WORK/events"\n'
                       'test -e "$TEST_WORK/ready" || exit 8\n'
                       'echo "123 (vehicledaemon) S" > "$TEST_WORK/proc/123/stat"\n')
            executable(work/'vehicle', '/bin/sleep 0.05\necho VEHICLE_FALLBACK >> "$TEST_WORK/events"\n'
                       'echo "123 (vehicledaemon) S" > "$TEST_WORK/proc/123/stat"\n')
            executable(rambin/'focusd', 'echo FOCUS_READY >> "$TEST_WORK/events"\n: > "$TEST_WORK/ready"\n')
            executable(work/'auxinit', 'echo AUX_INIT >> "$TEST_WORK/events"\n')
            executable(rambin/'btstart.sh', 'echo BT_RESUME >> "$TEST_WORK/events"\n')
            patched = (
                helper
                .replace('export PATH=/bin:/sbin:/usr/bin:/usr/sbin', f'export PATH="{work}:/bin:/usr/bin"')
                .replace('/proc/barcelona/export_hw_var', str(work/'no-hw-var'))
                .replace('/proc/barcelona/modelid', str(work/'modelid'))
                .replace('/proc/uptime', str(work/'uptime'))
                .replace('/proc/$VP/stat', f'{work}/proc/$VP/stat')
                .replace('RAMBIN=/tmp/clioplay-bin', f'RAMBIN="{rambin}"')
                .replace('/tmp/clsdroot', str(work/'sdroot'))
                .replace('/tmp/clsdstamp', str(work/'sdstamp'))
                .replace('/tmp/clbthelper.pid', str(work/'btpid'))
                .replace('/tmp/clioaux-init', str(work/'auxinit'))
                .replace('/tmp/cldebug', str(work/'debug'))
                .replace('/tmp/clshutdown', str(work/'shutdown'))
                .replace('/tmp/cfready', str(work/'ready'))
                .replace('/tmp/cfstate', str(work/'focus-state'))
                .replace('/tmp/cfbus', str(work/'focus-bus'))
                .replace('/bin/vehicledaemon', str(work/'vehicle'))
                .replace('/etc/rc.suspend', str(work/'rc.suspend'))
                .replace('/etc/rc.resume', str(work/'rc.resume'))
                .replace('/bin/umount-suspend', str(work/'umount-suspend'))
                .replace('/bin/mount-resume', str(work/'mount-resume'))
            )
            script = rambin/'cliosleep.sh'
            script.write_text(patched); script.chmod(0o755)
            env = {**os.environ, 'TEST_WORK': str(work)}

            # A surviving vehicle process blocks suspend for at most the bounded wait.
            proc = work/'proc/123'; proc.mkdir(parents=True)
            (proc/'stat').write_text('123 (vehicledaemon) S\n')
            executable(work/'pidof', '[ "$1" = vehicledaemon ] || exit 1\necho 123\n')
            self.assertEqual(subprocess.run(['/bin/sh', str(script), 'suspend'], env=env).returncode, 4)
            self.assertIn('vehicle suspend tasks', (sd/'clio843/wkstep.txt').read_text())
            self.assertFalse((work/'events').exists())

            # 1) If unmount fails (SD still visible), suspend MUST fail (exit 1).
            (proc/'stat').write_text('123 (vehicledaemon) Z\n')
            executable(work/'umount-suspend', 'echo "unmount failed: Device or resource busy"\nexit 0\n')
            rc_busy = subprocess.run(['/bin/sh', str(script), 'suspend'], env=env).returncode
            self.assertEqual(rc_busy, 1)
            trace = sd/'clio843/wake.log'
            self.assertIn('Unmount command exit 0', trace.read_text())
            self.assertIn('Device or resource busy', trace.read_text())

            # 2) Card verification completes independently of the service worker.
            executable(work/'umount-suspend', f'mv "{sd}" "{backup}"\n')
            executable(work/'mount-resume', f'mv "{backup}" "{sd}"\n')
            (work/'events').write_text('')
            (work/'debug').write_text('0\n')
            (sd/'clio843/wkstep.txt').unlink(missing_ok=True)
            for name in ('mount.log','unmount.log'):
                (rambin/name).unlink(missing_ok=True)
            rc_sus = subprocess.run(['/bin/sh', str(script), 'suspend'], env=env).returncode
            self.assertEqual(rc_sus, 0)
            self.assertFalse((backup/'clio843/wkstep.txt').exists())
            rc_res = subprocess.run(['/bin/sh', str(script), 'resume-card'], env=env).returncode
            self.assertEqual(rc_res, 0)
            self.assertFalse(trace.exists())
            state = sd/'clio843/state.log'
            self.assertFalse(state.exists())
            self.assertFalse((sd/'clio843/wkstep.txt').exists())
            self.assertFalse((rambin/'mount.log').exists())
            self.assertFalse((rambin/'unmount.log').exists())
            self.assertEqual((work/'events').read_text().splitlines(), ['RC_SUSPEND'])
            # Background test executables compete with parallel native builds.
            # Keep the production retry count and allow time to schedule each stub.
            executable(work/'sleep', 'exec /bin/sleep 0.25\n')
            (work/'shutdown').touch()
            self.assertEqual(subprocess.run(['/bin/sh', str(script), 'resume-services'], env=env).returncode, 0)
            self.assertEqual((work/'events').read_text().splitlines(), ['RC_SUSPEND'])
            (work/'shutdown').unlink()
            self.assertEqual(subprocess.run(['/bin/sh', str(script), 'resume-services'], env=env).returncode, 0)
            # Give background btstart.sh a moment to log.
            import time
            for _ in range(50):
                if 'BT_RESUME' in (work/'events').read_text():
                    break
                time.sleep(0.01)
            events = (work/'events').read_text().splitlines()
            self.assertEqual(events[:4], ['RC_SUSPEND', 'AUX_INIT', 'FOCUS_READY', 'RC_RESUME'])
            self.assertIn('BT_RESUME', events)
            self.assertNotIn('VEHICLE_FALLBACK', events)
            (proc/'stat').write_text('123 (vehicledaemon) Z\n')
            # Stock resume can return successfully without launching the daemon.
            executable(work/'rc.resume', 'echo RC_RESUME >> "$TEST_WORK/events"\n')
            (work/'events').write_text('')
            self.assertEqual(subprocess.run(['/bin/sh', str(script), 'resume-services'], env=env).returncode, 0)
            for _ in range(50):
                if 'BT_RESUME' in (work/'events').read_text():
                    break
                time.sleep(0.01)
            events = (work/'events').read_text().splitlines()
            self.assertIn('VEHICLE_FALLBACK', events)
            self.assertIn('BT_RESUME', events)
            self.assertLess(events.index('FOCUS_READY'), events.index('VEHICLE_FALLBACK'))
            (proc/'stat').write_text('123 (vehicledaemon) Z\n')
            executable(work/'sleep', 'exec /bin/sleep 0.03\n')
            # Restore the fixture for subsequent suspend cases.
            executable(work/'rc.resume', 'echo RC_RESUME >> "$TEST_WORK/events"\n')

            # After a failed hardware suspend, remount for diagnostics without starting services.
            (work/'events').write_text('')
            self.assertEqual(subprocess.run(['/bin/sh', str(script), 'suspend'], env=env).returncode, 0)
            self.assertEqual(subprocess.run(['/bin/sh', str(script), 'remount'], env=env).returncode, 0)
            self.assertTrue((sd/'clio843/clio040').is_file())
            self.assertEqual((work/'events').read_text().splitlines(), ['RC_SUSPEND'])

            # The aggregate firmware result may fail after the original SD was mounted.
            self.assertEqual(subprocess.run(['/bin/sh', str(script), 'suspend'], env=env).returncode, 0)
            (work/'debug').write_text('1\n')
            executable(work/'mount-resume', f'mv "{backup}" "{sd}"\n'
                       'echo "13.20 0.00" > "$TEST_WORK/uptime"\n'
                       'echo "internal mount failed"\nexit 4\n')
            executable(work/'ls', 'echo "13.27 0.00" > "$TEST_WORK/uptime"\nexec /bin/ls "$@"\n')
            self.assertEqual(subprocess.run(['/bin/sh', str(script), 'resume-card'], env=env).returncode, 0)
            self.assertIn('internal mount failed', trace.read_text())
            self.assertIn('Original SD card remounted', (sd/'clio843/wkstep.txt').read_text())
            timing = ('STARTUP WAKE CARD_TIMING MOUNT_RAN=1 MOUNT_BEGIN_UPTIME_S=10.00 '
                      'MOUNT_END_UPTIME_S=13.20 VERIFY_END_UPTIME_S=13.27 MOUNT_RC=4\n')
            self.assertEqual(state.read_text(), timing)

            # 3) If SD card was modified while asleep -> resume returns exit 2 (cold reboot).
            executable(work/'mount-resume', f'mv "{backup}" "{sd}"\n')
            rc_sus2 = subprocess.run(['/bin/sh', str(script), 'suspend'], env=env).returncode
            self.assertEqual(rc_sus2, 0)
            (backup/'ttn').write_text('v2-updated-while-asleep\n')
            rc_res2 = subprocess.run(['/bin/sh', str(script), 'resume-card'], env=env).returncode
            self.assertEqual(rc_res2, 2)
            self.assertIn('Unmounting the SD card', (sd/'clio843/wkstep.txt').read_text())
            self.assertEqual(state.read_text(), timing)


if __name__ == '__main__':
    unittest.main()
