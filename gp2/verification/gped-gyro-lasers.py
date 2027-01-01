#!/usr/bin/env python3
"""Compile two unsaved Relay Shift loadouts, request native previews and replay the Play command.

Run from gp2 with GPED_PLAYER and WOJ_NATIVE_BINARY set to the selected matching pair.
Only the numeric report and hashes leave the private staging area.
"""

import argparse
from hashlib import sha256
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import time
from unittest.mock import patch


POSE = (4063232, 16384, 4063232, .57, -.18)
PAD = """run 20 0
snap initial
run 1 800
run 16 0
snap next
run 1 100
snap first
run 20 0
run 1 800
run 18 0
snap second
run 1 100
snap fired
run 20 0
run 1 800
run 20 0
snap third
run 1 100
snap after
"""
TAGS = ('initial', 'next', 'first', 'second', 'fired', 'third', 'after')
FIELDS = (20, 37, 38, 77, 78, 119, 120)
GRANTS = {
    'laser-only': ({'5': 35, '6': 30}, (35, 30, 25, 35, 30, 25, 20), (0, 0, 1, 1, 2, 2, 3)),
    'mixed': ({'2': 9, '5': 35, '6': 30, '7': 12}, (9, 35, 30, 30, 25, 12, 11), (0, 0, 1, 1, 2, 2, 4)),
}


def digest(data):
    return sha256(data).hexdigest()


def check_case(tmp, source, player, name, values):
    from build import launch_spec
    from custom_maps import loadout_names
    from native_view import Session, snapshot
    from project import load

    project = load(source)
    assert project['vehicle'] == 'Havoc' and not project['loadout'] and project['version'] == 2
    assert loadout_names('Havoc')[5:7] == ['LASER1', 'LASER2']
    grant, amounts, shots = GRANTS[name]
    project['loadout'] = grant.copy()
    result = dict(grant=grant, preview={}, play={})
    original = tempfile.TemporaryDirectory

    def private_stage(*args, **kwargs):
        if kwargs.get('prefix') == 'view-':
            kwargs['dir'] = tmp
        return original(*args, **kwargs)

    with patch.object(tempfile, 'TemporaryDirectory', private_stage):
        session = Session(project, snapshot(project))
    try:
        assert session.player.path.samefile(player) and session.folder.parent == tmp
        deadline = time.monotonic() + 180
        while not session.ready(project, values, (640, 480), False):
            if time.monotonic() > deadline:
                raise TimeoutError('Failed to open the native preview')
            time.sleep(.01)
        for tick in (0, 18, 46):
            while (frame := session.request(tick, POSE, 0, tick, .05, actors=False)) is None:
                if time.monotonic() > deadline:
                    raise TimeoutError('No native frame')
            assert frame.tick == tick
            result['preview'][tick] = [digest(frame.colour.tobytes()), digest(frame.depth.tobytes())]
        session.pause()
        pad = session.stage / 'audit.pad'
        pad.write_text(PAD)
        captures = session.stage / 'captures'
        captures.mkdir()
        cmd, env = launch_spec(project, session.stage, pad, captures, profile=values)
        assert Path(cmd[0]).samefile(player) and Path(cmd[2]).is_absolute()
        for key in ('WOJ_CONFIG', 'HOME', 'XDG_CONFIG_HOME'):
            assert Path(env[key]).is_relative_to(tmp)
        cmd[3:3] = ['--blur-mode', 'false', '--resolution', '640x480', '--windowed']
        run = subprocess.run(cmd, env=env, cwd=session.stage, capture_output=True, text=True, timeout=100)
        if run.returncode:
            raise RuntimeError(run.stderr[-1200:])
        result['report'] = digest(run.stdout.encode())
        for tag, field, amount, total in zip(TAGS, FIELDS, amounts, shots):
            data = (captures / (tag + '.ppm')).read_bytes()
            assert data.startswith(b'P6') and len(data) > 640 * 480 * 3
            row = next(line for line in run.stdout.splitlines() if line.startswith(tag + ' ')).split()
            assert row[row.index('model') + 1] == '3038' and row[row.index('screen') + 1] == '1'
            stats = [int(row[row.index(key) + n]) for key, n in
                     [('field', 1), ('shots', 1), ('shots', 2), ('seekers', 1)]]
            assert stats == [field, 0, total, amount], (name, tag, stats)
            result['play'][tag] = [digest(data), *stats]
        return result
    finally:
        session.close()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--tier', required=True, choices=('auto', '1.4'))
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    source = Path('examples/gped/relay-shift.gped').resolve(strict=True)
    player = Path(os.environ['GPED_PLAYER']).resolve(strict=True)
    mission = Path(os.environ['WOJ_NATIVE_BINARY']).resolve(strict=True)
    if args.output.exists():
        raise FileExistsError(args.output)
    report = dict(player=digest(player.read_bytes()), mission=digest(mission.read_bytes()),
                  source=digest(source.read_bytes()), input=PAD, pose=POSE, tier=args.tier,
                  rows='sha256 field primary_shots secondary_shots selected_amount')
    paths = [str(Path.cwd() / sub) for sub in ('editor', 'native/mission', '.')]
    sys.path[:0] = paths
    for key in ('DISPLAY', 'WAYLAND_DISPLAY', 'XAUTHORITY', 'DBUS_SESSION_BUS_ADDRESS'):
        os.environ.pop(key, None)
    with tempfile.TemporaryDirectory(prefix='gyro-') as work:
        tmp = Path(work).resolve()
        os.environ.update(HOME=str(tmp), XDG_CONFIG_HOME=str(tmp / 'config'),
                          XDG_CACHE_HOME=str(tmp / 'cache'), XDG_DATA_HOME=str(tmp / 'data'),
                          XDG_STATE_HOME=str(tmp / 'state'), XDG_RUNTIME_DIR=str(tmp),
                          TMPDIR=str(tmp), WOJ_CARD=str(tmp / 'card'), WOJ_SAVE_DIR=str(tmp / 'saves'),
                          WOJ_CONFIG=str(tmp / 'config/GPoliceWOJ.ini'), GPED_NO_SETTINGS='1',
                          GPED_PLAYER=str(player), WOJ_NATIVE_BINARY=str(mission),
                          SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT='0x0000/0x0000',
                          SDL_VIDEODRIVER='offscreen', SDL_AUDIODRIVER='dummy', EGL_PLATFORM='surfaceless',
                          PYTHONPATH=os.pathsep.join(paths), PYTHONDONTWRITEBYTECODE='1')
        sys.dont_write_bytecode = True
        import graphics
        values = dict(graphics.DEFAULTS)
        values.update({'Shadows.Setting': '5', 'Native.OpenGLVersion': args.tier})
        cases = report['cases'] = {}
        for name in GRANTS:
            cases[name] = check_case(tmp, source, player, name, values)
            assert digest(source.read_bytes()) == report['source']
            print(name, args.tier, cases[name]['report'], flush=True)
        assert cases['mixed']['preview'] == cases['laser-only']['preview']
    with args.output.open('x') as stream:
        json.dump(report, stream, indent=2)
        stream.write('\n')


if __name__ == '__main__':
    main()
