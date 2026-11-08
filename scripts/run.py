#!/usr/bin/env python3
"""Bounded headless startup diagnostic; does not certify rendering or audio."""
import argparse, hashlib, json, os, pathlib, subprocess, sys, time

root = pathlib.Path(__file__).resolve().parents[1]
ap = argparse.ArgumentParser(description=__doc__)
ap.add_argument('snapshot', type=pathlib.Path)
ap.add_argument('game_data', type=pathlib.Path)
ap.add_argument('saves', type=pathlib.Path)
ap.add_argument('--seconds', type=float, default=15)
ap.add_argument('--trace', action='store_true')
a = ap.parse_args()
if a.seconds <= 0: ap.error('seconds must be positive')
if hashlib.sha256(a.snapshot.read_bytes()).hexdigest() != '26102bf8b21a4cea8b9a8bbe197543568d135b45aa051d421e01116b2903eb64':
    ap.error('snapshot does not match the preserved OEM input')
if not a.game_data.is_dir(): ap.error('game-data directory does not exist')
a.saves.mkdir(parents=True, exist_ok=True)
env = dict(os.environ, GP_HEADLESS='1', GP_AUTOPLAY='1',
           SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy')
if a.trace: env['GP_TRACE'] = '1'
log = root / 'evidence' / ('startup-' + time.strftime('%Y%m%d-%H%M%S') + '.log')
command = [str(root/'build/gpolice-native'), str(a.snapshot.resolve()),
           str(a.game_data.resolve()), str(a.saves.resolve())]
timed_out = False
start = time.monotonic()
with log.open('x') as out:
    try:
        result = subprocess.run(command, env=env, stdout=out,
                                stderr=subprocess.STDOUT, timeout=a.seconds)
        code = result.returncode
    except subprocess.TimeoutExpired:
        code, timed_out = 124, True
report = dict(returncode=code, timed_out=timed_out,
              seconds=time.monotonic()-start, command=command,
              binary_sha256=hashlib.sha256((root/'build/gpolice-native').read_bytes()).hexdigest(),
              snapshot_sha256=hashlib.sha256(a.snapshot.read_bytes()).hexdigest(),
              windows_executable_in_game_directory=any(p.suffix.lower() == '.exe' for p in a.game_data.iterdir()),
              scope='Headless startup only; no visual, control, or audio acceptance')
log.with_suffix('.json').write_text(json.dumps(report, indent=2)+'\n')
print(log)
print(json.dumps(report, indent=2))
sys.exit(128-code if code < 0 else code)
