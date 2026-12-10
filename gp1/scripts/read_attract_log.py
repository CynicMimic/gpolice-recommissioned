#!/usr/bin/env python3
"""Summarise [Diagnostics] AttractLog files and find where two runs parted.

With one log, prints the demo, presentation, frame rate, draws made outside
the recorded steps, objective and exit-code events and how the log closed.
With two logs of the same demo, also compares their S lines step by step and
reports the first step at which the recorded input, either random generator,
the player's position or the demo camera differ, with the F and E lines
around it. Reads the logs only. See docs/ATTRACT-DEMOS.md#diagnostic-log.
"""
from pathlib import Path
import argparse
import math
import re
import sys

STEP = re.compile(r'^S (\d+) t=(\d+) r=(\d+) m=([0-9a-f]+) f=(\d+)\.(\d+) g=([0-9a-f]+)\+(-?\d+) '
                  r'v=([0-9a-f]+)\+(-?\d+) ph=(\d+)(.*)$')
FIELD = re.compile(r' (pos|vel|o|hp|thr|cam|vw|x)=(\S+)')


def parse(path):
    log = {'path': str(path), 'header': {}, 'steps': {}, 'frames': [], 'events': [], 'end': [],
           'menu': [], 'closed': None, 'presentation': None, 'performance': []}
    for line in Path(path).read_text(errors='replace').splitlines():
        # A log still being written can end in a partial line; S lines end with x=.
        if line.startswith('S ') and ' x=' in line and (m := STEP.match(line)):
            fields = dict(FIELD.findall(m.group(12)))
            log['steps'][int(m.group(1))] = {
                'line': line, 't': int(m.group(2)), 'record': int(m.group(3)), 'mask': m.group(4),
                'frame': int(m.group(5)), 'g': m.group(7), 'v': m.group(9),
                'pos': [int(v) for v in fields['pos'].split(',')] if 'pos' in fields else None,
                'hp': fields.get('hp'), 'cam': fields.get('cam'), 'vw': fields.get('vw')}
        elif re.match(r'F \d+ host=\d+ t=\d+ outside ', line):
            log['frames'].append(line)
        elif line.startswith('P host='):
            log['performance'].append(dict(re.findall(r'(\w+)=(\d+)', line)))
        elif re.match(r'E t=\d+ ', line):
            log['events'].append(line)
        elif line.startswith('END '):
            log['end'].append(line)
        elif line.startswith('M +'):
            log['menu'].append(line)
        elif line.startswith('CLOSED '):
            log['closed'] = line[7:]
        elif line.startswith('presentation ') and not log['presentation']:
            log['presentation'] = line[13:]
        elif line.startswith(('demo ', 'build_sha256 ', 'classification ', 'civilian_collisions ', 'created ')):
            key, _, value = line.partition(' ')
            log['header'][key] = value
    return log


def summary(log):
    h = log['header']
    print(f"{log['path']}")
    for key in ('created', 'build_sha256', 'demo', 'classification', 'civilian_collisions'):
        if key in h:
            print(f"  {key}: {h[key]}")
    print(f"  presentation: {log['presentation']}")
    perf = log['performance'][2:] or log['performance']  # skip the loading seconds
    if perf:
        frames = sorted(int(p['frames']) for p in perf)
        presented = sorted(int(p['presented']) for p in perf)
        print(f"  playback frames per second: median {frames[len(frames) // 2]}, range {frames[0]}-{frames[-1]}; "
              f"presented per second: median {presented[len(presented) // 2]}")
    print(f"  steps logged: {len(log['steps'])}; frames with draws outside the steps: {len(log['frames'])}")
    interesting = [e for e in log['events'] if re.search(r'objectives (failed|accomplished)|exit code|health|contact|pause', e)]
    for line in interesting[:40]:
        print(f"  {line}")
    if len(interesting) > 40:
        print(f"  … {len(interesting) - 40} more")
    for line in log['end']:
        print(f"  {line}")
    for line in log['menu'][:12]:
        print(f"  {line}")
    print(f"  closed: {log['closed']}")


def first(steps, a, b, test):
    for n in steps:
        if test(a['steps'][n], b['steps'][n]):
            return n
    return None


def compare(a, b, tolerance):
    steps = sorted(set(a['steps']) & set(b['steps']))
    print(f"\nComparing {len(steps)} common steps ({len(a['steps'])} and {len(b['steps'])} logged)")
    if a['header'].get('demo', '').split()[:2] != b['header'].get('demo', '').split()[:2]:
        print("  warning: the logs are of different demos")
    checks = [
        ('recorded input (time, record or mask)', lambda x, y: (x['t'], x['record'], x['mask']) != (y['t'], y['record'], y['mask'])),
        ('gameplay generator', lambda x, y: x['g'] != y['g']),
        ('visual generator', lambda x, y: x['v'] != y['v']),
        ('demo camera mode', lambda x, y: x['cam'] != y['cam']),
        ('camera and view words', lambda x, y: x['vw'] != y['vw']),
        (f'player position (more than {tolerance:g} units)',
         lambda x, y: x['pos'] and y['pos'] and math.dist(x['pos'], y['pos']) > tolerance),
        ('player health', lambda x, y: x['hp'] != y['hp']),
    ]
    earliest = None
    for name, test in checks:
        n = first(steps, a, b, test)
        if n is None:
            print(f"  {name}: identical")
            continue
        earliest = n if earliest is None else min(earliest, n)
        x, y = a['steps'][n], b['steps'][n]
        print(f"  {name}: first differs at step {n} (t={x['t']} ms)")
        print(f"    A {x['line'][:220]}")
        print(f"    B {y['line'][:220]}")
    if earliest is None:
        return
    t = a['steps'][earliest]['t']
    for log, label in ((a, 'A'), (b, 'B')):
        before = [f for f in log['frames'] if int(re.search(r' t=(\d+)', f).group(1)) <= t][-3:]
        after = [e for e in log['events'] if int(re.search(r'^E t=(\d+)', e).group(1)) >= t][:6]
        print(f"  {label} frames that drew outside the steps up to t={t}:")
        for line in before:
            print(f"    {line}")
        print(f"  {label} first events from t={t}:")
        for line in after:
            print(f"    {line}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('logs', nargs='+', type=Path, help='one log to summarise, or two to compare (A then B)')
    parser.add_argument('--tolerance', type=float, default=0, help='position difference to ignore, in world units')
    args = parser.parse_args()
    if len(args.logs) > 2:
        parser.error('give one or two logs')
    logs = [parse(p) for p in args.logs]
    for log in logs:
        summary(log)
    if len(logs) == 2:
        compare(*logs, args.tolerance)
    return 0


if __name__ == '__main__':
    sys.exit(main())
