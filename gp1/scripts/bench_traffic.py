#!/usr/bin/env python3
"""GP1 traffic-density frame-rate sweep (docs/TRAFFIC-PERFORMANCE-20261209.md).

  sweep    fly bench/traffic-mission1.txt for every architecture, screen size,
           shadow mode, traffic density and player, in an order that cancels drift
  summary  per-section frame rates and the cost of each density over Low,
           as JSON and Markdown; with two players, the candidate's change

Every flight is one bench_shadows.py run: a fresh private HOME, XDG tree, empty
saves and a private copy of the tracked INI template with only the listed
settings changed, SDL dummy audio and offscreen NVIDIA EGL. Use --step-ms (the
fixed game clock) and --cpus so that the flights of one player, density and
architecture draw the same frames. Nothing reads or writes build/GPoliceNative.ini.
"""
from pathlib import Path
import argparse, json, statistics, sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import bench_shadows as bench  # noqa: E402

ROUTE = bench.ROOT / 'bench/traffic-mission1.txt'
DENSITIES = ('low', 'medium', 'high')
SECTIONS = ('city-turn', 'city-ahead', 'sky', 'ground')
PARTS = ('begin', 'bridge', 'draw', 'shadows', 'overlay', 'engine')


def players(items):
    out = []
    for item in items:
        label, sep, path = item.partition('=')
        if not sep or not label.isalnum():
            raise SystemExit(f'expected LABEL=PATH, got {item!r}')
        out.append((label, path))
    return out


def sweep(a):
    base = bench.private_dir(a.output)
    base.mkdir(parents=True, exist_ok=True)
    who = players(a.player)
    failures = 0
    for bits in a.bits:
        for size in a.sizes:
            for mode in a.modes:
                for repeat in range(a.repeats):
                    # Low, Medium, High, then High, Medium, Low; players likewise.
                    order = [(d, p) for d in a.densities for p in who]
                    if repeat % 2:
                        order = order[::-1]
                    for density, (label, exe) in order:
                        exe = Path(exe.replace('{bits}', 'build' if bits == '64' else 'build32'))
                        name = f'{bits}-{size}-{mode}-{density}-{label}-r{repeat + 1}'
                        if (base / name / 'result.json').exists():
                            continue
                        env = dict(a.env)
                        env.update(a.player_env.get(label, {}))
                        extra = {'Graphics.TrafficDensity': density, **a.ini}
                        if not bench.run(base / name, exe, bits, mode, f'{label}:{density}', size, a.route, a.parts,
                                         extra, a.timeout, step_ms=a.step_ms, cpus=a.cpus, game_env=env):
                            failures += 1
    summary(base)
    return failures


def mean(rows, key):
    values = [r[key] for r in rows if key in r]
    return statistics.fmean(values) if values else None


def summary(base):
    base = Path(base)
    flights = {}
    builds = set()
    for p in sorted(base.glob('*/result.json')):
        r = json.loads(p.read_text())
        label, _, density = r['label'].partition(':')
        builds.add((label, r['bits'], r['binary_sha256']))
        for section, s in r['sections'].items():
            if section in SECTIONS:
                flights.setdefault((r['bits'], r['size'], r['mode'], section, label, density), []).append(s)
    rows = []
    for (bits, size, mode, section, label, density), ss in sorted(flights.items()):
        row = {'bits': bits, 'size': size, 'mode': mode, 'section': section, 'player': label, 'density': density,
               'flights': len(ss), 'fps_each': [round(s['fps'], 2) for s in ss]}
        for key in ('fps', 'mean_ms', 'p95_ms', 'work_ms', 'draws', 'casters', 'groups', 'frames') + tuple(
                f'part_{p}_ms' for p in PARTS):
            v = mean(ss, key)
            if v is not None:
                row[key] = v
        rows.append(row)
    (base / 'summary.json').write_text(json.dumps(
        {'builds': sorted(builds), 'rows': rows}, indent=2) + '\n')
    index = {(r['bits'], r['size'], r['mode'], r['section'], r['player'], r['density']): r for r in rows}
    labels = sorted({r['player'] for r in rows})
    arch = lambda b: 'x86-64' if b == '64' else 'i686'
    md = []
    for label in labels:
        md += [f'### Player `{label}`', '',
               '| Arch | Size | Shadows | Section | Low FPS | Medium FPS | High FPS | Medium − Low ms | High − Low ms | '
               'Draws L / M / H | Casters L / M / H |',
               '| --- | --- | --- | --- | ---: | ---: | ---: | ---: | ---: | --- | --- |']
        for bits, size, mode, section in sorted({k[:4] for k in index if k[4] == label},
                                                key=lambda k: (k[0], int(k[1].split('x')[0]), k[2], SECTIONS.index(k[3]))):
            d = {x: index.get((bits, size, mode, section, label, x)) for x in DENSITIES}
            if not all(d.values()):
                continue
            cost = lambda x: d[x]['mean_ms'] - d['low']['mean_ms']
            casters = ' / '.join(f"{d[x].get('casters', 0):.1f}" for x in DENSITIES)
            md.append(f"| {arch(bits)} | {size} | {mode} | {section} | " +
                      ' | '.join(f"{d[x]['fps']:.1f}" for x in DENSITIES) +
                      f" | {cost('medium'):+.2f} | {cost('high'):+.2f} | " +
                      ' / '.join(f"{d[x]['draws']:.0f}" for x in DENSITIES) + f' | {casters} |')
        md.append('')
        if any(f'part_engine_ms' in r for r in rows if r['player'] == label):
            md += [f'#### Frame parts, player `{label}` (ms per frame, Low → High)', '',
                   '| Arch | Size | Shadows | Section | ' + ' | '.join(PARTS) + ' |',
                   '| --- | --- | --- | --- |' + ' ---: |' * len(PARTS)]
            for bits, size, mode, section in sorted({k[:4] for k in index if k[4] == label}):
                lo, hi = index.get((bits, size, mode, section, label, 'low')), index.get(
                    (bits, size, mode, section, label, 'high'))
                if not lo or not hi or 'part_engine_ms' not in lo:
                    continue
                md.append(f"| {arch(bits)} | {size} | {mode} | {section} | " + ' | '.join(
                    f"{lo[f'part_{p}_ms']:.2f} → {hi[f'part_{p}_ms']:.2f}" for p in PARTS) + ' |')
            md.append('')
    if len(labels) == 2:
        b, c = labels if labels[0] == 'baseline' else labels[::-1]
        md += [f'### `{c}` against `{b}`', '',
               '| Arch | Size | Shadows | Section | Density | ' + f'{b} FPS | {c} FPS | Change | ms per frame | '
               f'{b} flights | {c} flights |',
               '| --- | --- | --- | --- | --- | ---: | ---: | ---: | ---: | --- | --- |']
        for key in sorted({k[:4] + (k[5],) for k in index}):
            bits, size, mode, section, density = key
            x, y = index.get((bits, size, mode, section, b, density)), index.get((bits, size, mode, section, c, density))
            if not x or not y:
                continue
            each = lambda r: ', '.join(f'{v:.1f}' for v in r['fps_each'])
            md.append(f"| {arch(bits)} | {size} | {mode} | {section} | {density} | {x['fps']:.1f} | {y['fps']:.1f} | "
                      f"{100 * (y['fps'] / x['fps'] - 1):+.1f}% | {y['mean_ms'] - x['mean_ms']:+.3f} | "
                      f"{each(x)} | {each(y)} |")
        md.append('')
    (base / 'summary.md').write_text('\n'.join(md) + '\n')
    print('\n'.join(md))


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = p.add_subparsers(dest='command', required=True)
    s = sub.add_parser('sweep')
    s.add_argument('output')
    s.add_argument('--player', action='append', required=True, metavar='LABEL=PATH',
                   help='player to fly (repeatable); {bits} in PATH expands to build or build32')
    s.add_argument('--bits', nargs='+', choices=('64', '32'), default=['64', '32'])
    s.add_argument('--sizes', nargs='+', default=['640x480', '1920x1080', '3840x2160'])
    s.add_argument('--modes', nargs='+', choices=sorted(bench.MODES), default=['off', 'medium', 'high', 'soft'])
    s.add_argument('--densities', nargs='+', choices=DENSITIES, default=list(DENSITIES))
    s.add_argument('--repeats', type=int, default=1, help='passes; even passes run in reverse order')
    s.add_argument('--route', type=Path, default=ROUTE)
    s.add_argument('--parts', action='store_true', help='set GP_FRAME_PARTS=cpu (adds clock reads)')
    s.add_argument('--timeout', type=float, default=400)
    s.add_argument('--step-ms', type=int, default=7, help='GP_BENCH_STEP_MS fixed game clock (default 7)')
    s.add_argument('--cpus', default='3-5,9-11', help='taskset CPU list (default 3-5,9-11, one L3 cluster)')
    s.add_argument('--env', action='append', default=[], metavar='GP_NAME=VALUE', help='switch for every flight')
    s.add_argument('--player-env', action='append', default=[], metavar='LABEL:GP_NAME=VALUE',
                   help='switch for one player\'s flights (repeatable)')
    s.add_argument('--ini', action='append', default=[], metavar='SECTION.KEY=VALUE',
                   help='private INI setting for every flight (repeatable)')
    m = sub.add_parser('summary')
    m.add_argument('output')
    a = p.parse_args()
    if a.command == 'sweep':
        a.env = bench.game_switches(a.env)
        a.ini = bench.ini_settings(a.ini)
        per = {}
        for item in a.player_env:
            label, sep, switch = item.partition(':')
            if not sep:
                raise SystemExit(f'expected LABEL:GP_NAME=VALUE, got {item!r}')
            per.setdefault(label, {}).update(bench.game_switches([switch]))
        a.player_env = per
        sys.exit(1 if sweep(a) else 0)
    summary(bench.private_dir(a.output))


if __name__ == '__main__':
    main()
