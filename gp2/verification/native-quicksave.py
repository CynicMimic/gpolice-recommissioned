"""Live Story 6 quicksave checks on a private X server and fresh data directory."""
import argparse
import csv
import hashlib
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import time

ROOT = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--binary', type=Path)
parser.add_argument('--32', dest='i686', action='store_true')
parser.add_argument('--coast', type=int, default=0, help='extra neutral fields before the keyboard run')
args = parser.parse_args()
os.chdir(ROOT)
exe = (args.binary or ROOT / ('build32' if args.i686 else 'build') / 'woj-native-mission').resolve()


def space():
    if shutil.disk_usage(ROOT).free < 25_000_000_000:
        raise RuntimeError('Need 25 GB free')


if not os.environ.get('WOJ_QUICK_TEST'):
    space()
    root = Path(tempfile.mkdtemp(prefix='quick-test-', dir=ROOT / '.local'))
    for name in ('home', 'config', 'data', 'cards', 'cache', 'runtime'):
        (root / name).mkdir(mode=0o700)
    env = dict(os.environ, HOME=str(root / 'home'), XDG_CONFIG_HOME=str(root / 'config'),
               XDG_DATA_HOME=str(root / 'data'), XDG_CACHE_HOME=str(root / 'cache'),
               XDG_RUNTIME_DIR=str(root / 'runtime'), WOJ_SAVE_DIR=str(root / 'cards'),
               WOJ_CONFIG=str(root / 'test.ini'), WOJ_NATIVE_BINARY=str(exe),
               SDL_AUDIODRIVER='dummy', SDL_VIDEODRIVER='x11', LIBGL_ALWAYS_SOFTWARE='1',
               SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT='0x0000/0x0000', LP_NUM_THREADS='2',
               WOJ_QUICK_TEST=str(root), TMPDIR='/tmp')
    for key in ('DISPLAY', 'WAYLAND_DISPLAY', 'DBUS_SESSION_BUS_ADDRESS', 'XAUTHORITY'):
        env.pop(key, None)
    print(root.relative_to(ROOT), 'player', hashlib.sha256(exe.read_bytes()).hexdigest(), flush=True)
    sys.exit(subprocess.call(['xvfb-run', '-a', '-s', '-screen 0 1024x768x24 -nolisten tcp',
                              sys.executable, '-B', str(Path(__file__).resolve()), *sys.argv[1:]], env=env))

root = Path(os.environ['WOJ_QUICK_TEST'])
ini = root / 'test.ini'
assert Path(os.environ['WOJ_CONFIG']) == ini and Path(os.environ['HOME']) == root / 'home'
config = (ROOT / 'config/GPoliceWOJ.ini').read_bytes()
ini.write_bytes(config)
data = root / 'data/gpolice-woj'
slot = data / 'quicksaves/story-6.wojquick'
common = ['./play', '--native', '--mission', '6', '--config', str(ini), '--windowed',
          '--resolution', '640x480', '--frame-rate', 'original', '--effects', 'original',
          '--view-depth', 'original', '--bloom', 'false', '--shadows', '0', '--blur-mode',
          'false', '--crt', 'false']
if args.i686:
    common = ['../tools/with-i686', './play', '--32', *common[2:]]


def xdo(*args):
    return subprocess.check_output(['xdotool', *args], text=True, timeout=5).strip()


def key(name):
    xdo('key', '--delay', '75', name)


def rows():
    with trace.open() as f:
        return [r for r in csv.DictReader(f) if r.get('entry')]


def wait(predicate, timeout=35):
    start = time.monotonic()
    while time.monotonic() - start < timeout:
        if game.poll() is not None:
            raise RuntimeError(log.read_text()[-1000:])
        if trace.exists():
            r = rows()
            if r and predicate(r):
                return r
        time.sleep(.04)
    raise RuntimeError((log.read_text()[-500:], rows()[-1:]))


def advance(count):
    end = len(rows()) + count
    return wait(lambda r: len(r) >= end)


# Story 6 stops at its training card. The two 500-clock opening stages
# ignore early presses. Allow 50 additional 50 Hz fields on both devices.
CARD_WAIT = 50


def launch(run, *extra):
    global game, trace, log
    space()
    log = root / (run + '.log')
    trace = root / (run + '.csv')
    with log.open('w') as out:
        game = subprocess.Popen([*common, '--controls-log', str(trace), *extra], stdout=out, stderr=out)
    wait(lambda r: len(r) >= 8 and r[-1]['vehicle'] == 'venom', timeout=150)
    win = xdo('search', '--onlyvisible', '--pid', str(game.pid)).splitlines()[-1]
    xdo('windowfocus', win)
    if run == 'keyboard':
        wait(lambda r: len(r) >= 8 + CARD_WAIT and r[-1]['screen'] == 'tutorial')
        key('Return')
        wait(lambda r: r[-1]['screen'] == 'flight')


def stop():
    if game.poll() is None:
        game.terminate()
        game.wait(timeout=10)


def trajectory(records, field):
    names = ('x', 'y', 'z', 'yaw_degrees', 'pitch_degrees', 'speed', 'cannon', 'secondary_slot',
             'secondary_amount', 'vehicle', 'mission_clock', 'elapsed_fields', 'objectives')
    return [tuple(r[k] for k in names) for r in records if r['debug'] == '-' and
            r['screen'] == 'flight' and field < int(r['journal']) <= field + 8]


def stale_file(saved):
    # Simulate a file written by a build with a different simulation endpoint.
    body = saved[:saved.rindex(b'checksum ')].replace(b'woj-quick 1\n', b'woj-quick 1\nstale ', 1)
    digest = 14695981039346656037
    for byte in body:
        digest = ((digest ^ byte) * 1099511628211) & ((1 << 64) - 1)
    return body + f'checksum {digest:016x}\n'.encode()


try:
    launch('keyboard')
    key('F9')
    wait(lambda r: 'No quicksave' in log.read_text())
    if args.coast:
        assert advance(args.coast)[-1]['screen'] == 'flight'
    xdo('keydown', 'w', 'keydown', 'd', 'keydown', 'f')
    advance(36)
    xdo('keyup', 'f', 'keyup', 'd', 'keyup', 'w')
    advance(5)
    key('F6')
    wait(lambda r: slot.exists())
    saved = slot.read_bytes()
    field = int(next(l for l in saved.splitlines() if l.startswith(b'clip ')).split()[2])
    before = trajectory(advance(15), field)
    assert len(before) == 8 and before[0][:3] != before[-1][:3]
    xdo('keydown', 'a')
    advance(30)
    xdo('keyup', 'a')
    key('F9')
    wait(lambda r: 'Quickloaded' in log.read_text())
    after = trajectory(advance(14), field)
    assert after == before * 2 and log.read_text().count('Quicksaved') == 1
    assert 'Quickload from memory' in log.read_text()
    print('Keyboard, missing slot, moving Venom and eight matching fields', field, flush=True)
    key('Escape')
    wait(lambda r: r[-1]['screen'] == 'pause')
    key('r')
    wait(lambda r: r[-1]['screen'] == 'tutorial')
    key('F9')
    wait(lambda r: log.read_text().count('Quickloaded') == 2)
    assert trajectory(advance(14), field)[-8:] == before
    stop()

    launch('relaunch', '--traffic-density', 'low')
    key('F9')
    wait(lambda r: 'Quickloaded' in log.read_text())
    assert trajectory(advance(14), field)[-8:] == before
    assert 'Quickload from journal' in log.read_text()
    key('Escape')
    wait(lambda r: r[-1]['screen'] == 'pause')
    paused = rows()[-1]
    slot.write_bytes(saved[:-1])
    key('F9')
    wait(lambda r: 'Cannot read quicksave' in log.read_text())
    assert all(rows()[-1][k] == paused[k] for k in ('x', 'y', 'z', 'journal', 'screen'))
    slot.write_bytes(stale_file(saved))
    key('F9')
    wait(lambda r: 'Quicksave mismatch' in log.read_text())
    assert all(advance(1)[-1][k] == paused[k] for k in ('x', 'y', 'z', 'journal', 'screen'))
    slot.write_bytes(saved)
    key('F9')
    wait(lambda r: log.read_text().count('Quickloaded') == 2)
    assert trajectory(advance(14), field)[-8:] == before
    print('Restart, relaunch with changed traffic, damaged file, stale endpoint and paused restore', flush=True)
    stop()

    pad = root / 'bumper.pad'
    pad.write_text('origin live\n' + ''.join(f'{tick + CARD_WAIT} button {name} 1\n{tick + CARD_WAIT + 4} button {name} 0\n'
                   for tick, name in [(6, 'a'), (15, 'leftshoulder'), (30, 'rightshoulder'), (50, 'start'),
                                      (65, 'leftshoulder'), (80, 'start'), (110, 'start'), (130, 'rightshoulder')]))
    launch('pad', '--virtual-controller', str(pad))
    r = wait(lambda r: int(r[-1]['tick']) >= 155 + CARD_WAIT)
    assert {4096, 8192} <= {int(x['pad']) for x in r}
    assert all(log.read_text().count(s) == 1 for s in ('Quicksaved', 'Quickloaded'))
    assert slot.read_bytes() != saved and r[-1]['screen'] == 'flight'
    assert not (data / 'saves').exists() and not (data / 'demos').exists()
    assert ini.read_bytes() == config
    print('SDL pad strafe, paused bumper save and load, campaign slots, demos and config untouched')
finally:
    stop()
