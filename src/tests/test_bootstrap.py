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
            executable(work/'killall', 'exit 0\n')
            # Each sleep in ttn represents one second on the head unit.
            # Allow enough host time for subprocess scheduling.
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
for n in $(seq 1 200); do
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
            executable(work/'killall', 'exit 0\n')
            executable(work/'pidof', 'exit 1\n')
            executable(work/'hciconfig', 'exit 0\n')
            executable(work/'sync', 'exit 0\n')
            executable(work/'rc.suspend', 'echo RC_SUSPEND >> "$TEST_WORK/events"\n')
            executable(work/'rc.resume', 'echo RC_RESUME >> "$TEST_WORK/events"\n')
            executable(work/'auxinit', 'echo AUX_INIT >> "$TEST_WORK/events"\n')
            executable(rambin/'btstart.sh', 'echo BT_RESUME >> "$TEST_WORK/events"\n')
            patched = (
                helper
                .replace('export PATH=/bin:/sbin:/usr/bin:/usr/sbin', f'export PATH="{work}:/bin:/usr/bin"')
                .replace('/proc/barcelona/export_hw_var', str(work/'no-hw-var'))
                .replace('RAMBIN=/tmp/clioplay-bin', f'RAMBIN="{rambin}"')
                .replace('/tmp/clsdroot', str(work/'sdroot'))
                .replace('/tmp/clsdstamp', str(work/'sdstamp'))
                .replace('/tmp/clbthelper.pid', str(work/'btpid'))
                .replace('/tmp/clioaux-init', str(work/'auxinit'))
                .replace('/tmp/cldebug', str(work/'debug'))
                .replace('/etc/rc.suspend', str(work/'rc.suspend'))
                .replace('/etc/rc.resume', str(work/'rc.resume'))
                .replace('/bin/umount-suspend', str(work/'umount-suspend'))
                .replace('/bin/mount-resume', str(work/'mount-resume'))
            )
            script = rambin/'cliosleep.sh'
            script.write_text(patched); script.chmod(0o755)
            env = {**os.environ, 'TEST_WORK': str(work)}

            # 1) If unmount fails (SD still visible), suspend MUST fail (exit 1).
            executable(work/'umount-suspend', 'exit 0\n')
            rc_busy = subprocess.run(['/bin/sh', str(script), 'suspend'], env=env).returncode
            self.assertEqual(rc_busy, 1)

            # 2) Clean unmount + unchanged card remount -> resume succeeds (exit 0) and restores AUX/vehicle/BT.
            executable(work/'umount-suspend', f'mv "{sd}" "{backup}"\n')
            executable(work/'mount-resume', f'mv "{backup}" "{sd}"\n')
            (work/'events').write_text('')
            rc_sus = subprocess.run(['/bin/sh', str(script), 'suspend'], env=env).returncode
            self.assertEqual(rc_sus, 0)
            rc_res = subprocess.run(['/bin/sh', str(script), 'resume'], env=env).returncode
            self.assertEqual(rc_res, 0)
            # Give background btstart.sh a moment to log.
            import time
            for _ in range(50):
                if 'BT_RESUME' in (work/'events').read_text():
                    break
                time.sleep(0.01)
            events = (work/'events').read_text().splitlines()
            self.assertEqual(events[:3], ['RC_SUSPEND', 'AUX_INIT', 'RC_RESUME'])
            self.assertIn('BT_RESUME', events)

            # 3) If SD card was modified while asleep -> resume returns exit 2 (cold reboot).
            rc_sus2 = subprocess.run(['/bin/sh', str(script), 'suspend'], env=env).returncode
            self.assertEqual(rc_sus2, 0)
            (backup/'ttn').write_text('v2-updated-while-asleep\n')
            rc_res2 = subprocess.run(['/bin/sh', str(script), 'resume'], env=env).returncode
            self.assertEqual(rc_res2, 2)


if __name__ == '__main__':
    unittest.main()
