#!/usr/bin/env python3
"""Summarise and compare private verify_attract.py runs; reads samples only.

Each run directory holds samples.jsonl, result.json and GPoliceNative.ini as
written by scripts/verify_attract.py. For every shipped demo flight this
reports the demo number, simulation span, end condition, menu return, player
health, contact callbacks and whether the effective civilian masks were the
original ones in flight and the configured preference again in the menu.

With two or more runs, flights of the same demo are compared by simulation
time. Original playback copies every recorded frame time into the clock
(0x468516), so matched runs visit the same times. Samples are non-atomic,
so each position is compared with the other run's samples bracketing it,
allowing one recorded frame of movement either side.
"""
from pathlib import Path
import argparse
import bisect
import configparser
import json
import math
import sys

CIVILIAN_BITS = 0x18c630
PLAYER_FIELDS = (2, 5, 6, 9)  # collision_masks words at +8, +20, +24, +36
CUTOFF_MS = 75000             # OEM 0x468574
MENU_EXIT = 12                # OEM 0x468586


RANDOM_MULTIPLIER, RANDOM_MASK = 0x3039, 0xffffffff  # OEM 0x469084: seed = seed*0x3039 + 1
BABY = 4096
GIANT_A = pow(RANDOM_MULTIPLIER, BABY, 1 << 32)
GIANT_C = 0
for _ in range(BABY):
    GIANT_C = (GIANT_C * RANDOM_MULTIPLIER + 1) & RANDOM_MASK
GIANT_INVERSE = pow(GIANT_A, -1, 1 << 32)


def draws_between(start, end, limit=BABY * 4096):
    """Number of OEM generator steps from seed start to seed end, or None."""
    table, x = {}, start
    for j in range(BABY):
        table.setdefault(x, j)
        x = (x * RANDOM_MULTIPLIER + 1) & RANDOM_MASK
    y = end
    for i in range(limit // BABY):
        if y in table:
            return i * BABY + table[y]
        y = ((y - GIANT_C) * GIANT_INVERSE) & RANDOM_MASK
    return None


def random_draws(states):
    """Cumulative generator draws since the first sample, by simulation time."""
    seeds = [(s['simulation_time_509e90'], s['random_seed']) for s in states if 'random_seed' in s]
    if not seeds:
        return []
    total, previous, out = 0, seeds[0][1], []
    for t, seed in seeds:
        step = draws_between(previous, seed)
        if step is None:
            return out
        total += step
        previous = seed
        out.append([t, total])
    return out


def preference(run):
    config = configparser.ConfigParser()
    config.optionxform = str
    config.read(run / 'GPoliceNative.ini')
    return config.getboolean('Gameplay', 'CivilianShipCollisions', fallback=True)


def civilian_state(sample):
    masks = sample['collision_masks']
    present = [masks[i] & CIVILIAN_BITS == CIVILIAN_BITS for i in PLAYER_FIELDS]
    absent = [masks[i] & CIVILIAN_BITS == 0 for i in PLAYER_FIELDS]
    return 'on' if all(present) else 'off' if all(absent) else 'mixed'


def flights(rows):
    """Split samples into contiguous shipped-demo flights."""
    result, current = [], None
    for row in rows:
        s = row['state']
        flying = s['replay_flag'] and 47 <= s['mission_selector_509e88'] <= 51
        if flying:
            if current is None or s['mission_selector_509e88'] != current['selector']:
                current = {'selector': s['mission_selector_509e88'], 'rows': [], 'after': []}
                result.append(current)
            current['rows'].append(row)
        elif current is not None:
            current['after'].append(row)
            if len(current['after']) >= 25:
                current = None
    # The clock and player pointer keep the previous demo's values for the
    # first samples of a rotation; start each flight at its clock reset.
    for flight in result:
        rows = flight['rows']
        reset = next((i for i, r in enumerate(rows) if r['state']['simulation_time_509e90'] < 3000), 0)
        flight['rows'] = rows[reset:] or rows
    return result


def summarise(run):
    rows = [json.loads(line) for line in (run / 'samples.jsonl').read_text().splitlines() if line]
    result = json.loads((run / 'result.json').read_text())
    wanted = preference(run)
    out = {'run': str(run), 'binary_sha256': result.get('binary_sha256'),
           'collision_preference': wanted, 'exit': result.get('exit'),
           'audio_cleanup': (result.get('audio_cleanup') or {}).get('passed'),
           'samples': len(rows), 'flights': []}
    menu_before = [civilian_state(r['state']) for r in rows
                   if not r['state']['replay_flag'] and r['state']['mission_selector_509e88'] < 47]
    out['menu_state_before_first_flight'] = menu_before[0] if menu_before else None
    for flight in flights(rows):
        states = [r['state'] for r in flight['rows']]
        player = [s for s in states if s.get('player_cached_position_i32') and s.get('player_pointer_stable')]
        health = [s['player_health_raw'] for s in player if s.get('player_health_raw') is not None]
        sims = [s['simulation_time_509e90'] for s in states]
        exits = sorted({s.get('mission_exit_code') for s in states + [r['state'] for r in flight['after']]} - {None, 0})
        after = [r['state'] for r in flight['after'] if not r['state']['replay_flag']]
        menu = [s for s in after if s['mission_selector_509e88'] < 47]
        failed = sorted({int(s['objectives_failed_5321ac'], 16) for s in states} - {0})
        record = {
            'demo': flight['selector'] - 46,
            'start_seconds': round(flight['rows'][0]['at'], 1),
            'end_seconds': round(flight['rows'][-1]['at'], 1),
            'player_samples': len(player),
            'first_simulation_ms': min(sims), 'last_simulation_ms': max(sims),
            'flight_civilian_states': sorted({civilian_state(s) for s in player}),
            'menu_civilian_state_after': civilian_state(menu[0]) if menu else None,
            'returned_to_menu': bool(menu),
            'mission_exit_codes': exits,
            'objectives_failed_masks': [hex(v) for v in failed],
            'mission_accomplished': any(s['mission_accomplished_5321a0'] for s in states),
            'minimum_health': min(health) if health else None,
            'contact_callback_times': sorted({s['last_contact_time'] for s in player if 'last_contact_time' in s}),
            'route': [[s['simulation_time_509e90'], s['player_cached_position_i32'],
                       s.get('player_velocity_i32')] for s in player],
            'random_draws': random_draws(states),
            'camera_switch_times': sorted({s['demo_camera_time'] for s in states if s.get('demo_camera_time')}),
        }
        record['original_flight_rules'] = record['flight_civilian_states'] == ['off']
        record['preference_restored'] = record['menu_civilian_state_after'] == ('on' if wanted else 'off')
        record['reached_end'] = (record['last_simulation_ms'] >= CUTOFF_MS - 1000 and
                                 exits in ([], [MENU_EXIT]) and not failed and record['returned_to_menu'])
        out['flights'].append(record)
    return out


FRAME_ALLOWANCE_MS = 40  # a non-atomic sample can lag its clock by one recorded frame


def deviation(a, b):
    """Largest distance from route a to route b beyond one recorded frame.

    The OEM transform setter integrates velocity * elapsed ms / 256. Each
    nearby sample of b is projected to a's time with its own velocity; the
    nearest projection is used, so scripted relocations (for example demo
    4's launch at about 14.5 s) are compared on the same side of the jump.
    """
    times = [p[0] for p in b]
    worst = None
    for t, position, velocity in a:
        if not velocity or not (times[0] <= t <= times[-1]):
            continue
        i = bisect.bisect_left(times, t)
        near = None
        for j in range(max(0, i - 2), min(len(b), i + 2)):
            tc, pc, vc = b[j]
            if abs(t - tc) > 400 or not vc:
                continue
            predicted = [pc[k] + vc[k] * (t - tc) / 256 for k in range(3)]
            distance = math.dist(position, predicted)
            near = distance if near is None else min(near, distance)
        if near is None:
            continue
        allowance = math.hypot(*velocity) * FRAME_ALLOWANCE_MS / 256
        excess = max(0.0, near - allowance)
        if worst is None or excess > worst['excess']:
            worst = {'simulation_ms': t, 'distance': round(near, 1), 'excess': round(excess, 1)}
    return worst


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('runs', nargs='+', type=Path)
    parser.add_argument('--json', type=Path, help='write the full summary, including routes')
    parser.add_argument('--tolerance', type=float, default=2048,
                        help='raw world units beyond one frame of movement (default 2048)')
    args = parser.parse_args()
    summaries = [summarise(run.resolve()) for run in args.runs]
    ok = True
    for summary in summaries:
        print(f"{summary['run']}: collisions {'on' if summary['collision_preference'] else 'off'}, "
              f"exit {summary['exit']}, audio cleanup {summary['audio_cleanup']}, "
              f"menu before {summary['menu_state_before_first_flight']}")
        for f in summary['flights']:
            good = f['reached_end'] and f['original_flight_rules'] and f['preference_restored']
            ok &= good
            print(f"  demo {f['demo']} {f['start_seconds']:6.1f}-{f['end_seconds']:6.1f}s "
                  f"sim {f['first_simulation_ms']}-{f['last_simulation_ms']} ms, "
                  f"flight rules {'/'.join(f['flight_civilian_states'])}, menu after {f['menu_civilian_state_after']}, "
                  f"exit codes {f['mission_exit_codes']}, failed {f['objectives_failed_masks']}, "
                  f"min health {f['minimum_health']} -> {'PASS' if good else 'CHECK'}")
        ok &= summary['exit'] == 0 and summary['audio_cleanup'] is True
    comparisons = []
    for i, left in enumerate(summaries):
        for right in summaries[i + 1:]:
            for a in left['flights']:
                for b in right['flights']:
                    if a['demo'] != b['demo'] or not a['route'] or not b['route']:
                        continue
                    worst = deviation(a['route'], b['route'])
                    reverse = deviation(b['route'], a['route'])
                    if reverse and (not worst or reverse['excess'] > worst['excess']):
                        worst = reverse
                    same = worst is None or worst['excess'] <= args.tolerance
                    ok &= same
                    comparisons.append({'demo': a['demo'], 'left': left['run'], 'right': right['run'], 'worst': worst, 'matched': same})
                    print(f"demo {a['demo']}: {Path(left['run']).name} vs {Path(right['run']).name}: "
                          f"largest excess {worst['excess'] if worst else 0} units "
                          f"at {worst['simulation_ms'] if worst else '-'} ms -> {'MATCH' if same else 'DIVERGED'}")
    if args.json:
        args.json.write_text(json.dumps({'runs': summaries, 'comparisons': comparisons}, indent=1) + '\n')
    return 0 if ok else 1


if __name__ == '__main__':
    sys.exit(main())
