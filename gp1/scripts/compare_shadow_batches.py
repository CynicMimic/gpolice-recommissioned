#!/usr/bin/env python3
"""Byte-for-byte shadow comparison between two builds (stage 2 and stage 3).

Runs tests/shadow_batch_compare.c from a baseline and a candidate build
directory for every MSAA sample count and feather radius, on the full GL 3.2
renderer and on a GL 3.1 context (CPU shadow projector). The candidate also
runs with GP_SHADOW_BATCH=0, which draws each caster on its own. Every scene's
final RGB frame, post-shadow depth/stencil buffer and post-shadow GL state must
match the baseline exactly. When both build directories contain
shadow-gpu-benchmark, its 36-caster frames are compared as well and its
timings are kept.

Each process gets a private HOME and XDG tree, SDL offscreen video, SDL dummy
audio and the chosen EGL vendor. Output must be inside gp1/.local. No game
configuration, save or card is read or written.

  compare_shadow_batches.py OUTPUT --baseline DIR --candidate DIR [--vendor nvidia|mesa]
      [--samples 0 2 4] [--radii 0 1 6 12 17 48 512] [--lib-path DIR] [--quick]
      [--candidate-env KEY=VALUE ...]

--candidate-env sets a variable for both candidate runs only, for example
GP_SHADOW_FEATHER=0 to compare a hard-edged candidate.

See docs/SHADOW-BATCHING-20261208.md for the method and recorded results.
"""
from pathlib import Path
import argparse, hashlib, json, os, struct, subprocess, sys, time

ROOT = Path(__file__).resolve().parents[1]
VENDORS = {'nvidia': '/usr/share/glvnd/egl_vendor.d/10_nvidia.json',
           'mesa': '/usr/share/glvnd/egl_vendor.d/50_mesa.json'}
DISPLAY = None  # private Xvfb display for --vendor mesa
FIXTURE = 'shadow-batch-compare'
BENCHMARK = 'shadow-gpu-benchmark'


def sha256(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def environment(out, vendor, lib_path, extra=None):
    home = out / 'home'
    for d in (home / 'config', home / 'data', home / 'cache'):
        d.mkdir(parents=True, exist_ok=True)
    env = {k: v for k, v in os.environ.items()
           if k not in ('DISPLAY', 'WAYLAND_DISPLAY') and not k.startswith(('LD_', 'GP_', 'SDL_', '__GL', '__EGL',
                                                                             'MESA_', 'LIBGL_', 'GALLIUM_'))}
    env.update(HOME=str(home), XDG_CONFIG_HOME=str(home / 'config'), XDG_DATA_HOME=str(home / 'data'),
               XDG_CACHE_HOME=str(home / 'cache'), SDL_VIDEODRIVER='offscreen', SDL_AUDIODRIVER='dummy',
               __EGL_VENDOR_LIBRARY_FILENAMES=VENDORS[vendor], __GL_SYNC_TO_VBLANK='0')
    if vendor == 'mesa':
        # Mesa's EGL device path selects the NVIDIA device; use GLX on a
        # private Xvfb display with llvmpipe instead.
        env.update(SDL_VIDEODRIVER='x11', DISPLAY=DISPLAY, __GLX_VENDOR_LIBRARY_NAME='mesa',
                   LIBGL_ALWAYS_SOFTWARE='1', GALLIUM_DRIVER='llvmpipe')
    if lib_path:
        env['LD_LIBRARY_PATH'] = ':'.join(str(Path(p).resolve()) for p in lib_path)
    env.update(extra or {})
    return env


def execute(command, env, log):
    start = time.monotonic()
    p = subprocess.run(command, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, timeout=900)
    log.write_text(p.stdout)
    if p.returncode:
        raise SystemExit(f'{command[0]} exited {p.returncode}; see {log}')
    return p.stdout, time.monotonic() - start


def compare_rgb(a, b):
    diff = [abs(x - y) for x, y in zip(a, b) if x != y]
    return {'bytes': len(diff), 'max': max(diff, default=0)}


def compare_ds(a, b):
    depth = stencil = 0
    for (x,), (y,) in zip(struct.iter_unpack('<I', a), struct.iter_unpack('<I', b)):
        if x != y:
            depth += (x >> 8) != (y >> 8)
            stencil += (x & 0xff) != (y & 0xff)
    return {'depth_pixels': depth, 'stencil_pixels': stencil}


def compare_dirs(base, other):
    names = sorted(p.name for p in base.iterdir())
    if names != sorted(p.name for p in other.iterdir()):
        return {'files': 'different scene sets'}
    mismatches = {}
    for name in names:
        a, b = (base / name).read_bytes(), (other / name).read_bytes()
        if a == b:
            continue
        if name.endswith('.rgb'):
            mismatches[name] = compare_rgb(a, b)
        elif name.endswith('.ds'):
            mismatches[name] = compare_ds(a, b)
        else:
            al, bl = a.decode().splitlines(), b.decode().splitlines()
            mismatches[name] = [f'{x} | {y}' for x, y in zip(al, bl) if x != y]
    return {'files': len(names), 'mismatches': mismatches}


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('output')
    ap.add_argument('--baseline', required=True, help='stage 2 build directory')
    ap.add_argument('--candidate', required=True, help='stage 3 build directory')
    ap.add_argument('--vendor', choices=VENDORS, default='nvidia')
    ap.add_argument('--samples', type=int, nargs='+', default=[0, 2, 4])
    ap.add_argument('--radii', type=int, nargs='+', default=[0, 1, 6, 12, 17, 48, 512])
    ap.add_argument('--gl31', type=int, nargs='+', default=[0, 6], help='radii checked on GL 3.1 (CPU shadows)')
    ap.add_argument('--lib-path', action='append', help='LD_LIBRARY_PATH entry (i686 sysroot)')
    ap.add_argument('--quick', action='store_true', help='samples 0 and 4, radii 0 and 6 only')
    ap.add_argument('--candidate-env', action='append', default=[], metavar='KEY=VALUE',
                    help='environment for the candidate runs (repeatable)')
    args = ap.parse_args()
    out = Path(args.output).resolve()
    if not out.is_relative_to(ROOT / '.local'):
        raise SystemExit('Comparison output must be inside gp1/.local')
    out.mkdir(parents=True, exist_ok=False)
    xvfb = None
    if args.vendor == 'mesa':
        global DISPLAY
        number = next(n for n in range(90, 200) if not Path(f'/tmp/.X11-unix/X{n}').exists()
                      and not Path(f'/tmp/.X{n}-lock').exists())
        DISPLAY = f':{number}'
        xvfb = subprocess.Popen(['Xvfb', DISPLAY, '-screen', '0', '1024x768x24', '-nolisten', 'tcp'],
                                stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        for _ in range(100):
            if Path(f'/tmp/.X11-unix/X{number}').exists():
                break
            time.sleep(.05)
    try:
        return compare(args, out)
    finally:
        if xvfb:
            xvfb.terminate()
            xvfb.wait()


def compare(args, out):
    builds = {'baseline': Path(args.baseline).resolve(), 'candidate': Path(args.candidate).resolve()}
    samples, radii = (args.samples, args.radii) if not args.quick else ([0, 4], [0, 6])
    configs = [(s, r, 'gl32') for s in samples for r in radii]
    configs += [(s, r, 'gl31') for s in samples for r in args.gl31 if not args.quick or r in radii]
    extra = dict(e.split('=', 1) for e in args.candidate_env)
    runs = [('baseline', {}), ('candidate', extra), ('single', {**extra, 'GP_SHADOW_BATCH': '0'})]
    result = {'date': time.strftime('%Y-%m-%d %H:%M:%S %Z'), 'vendor': args.vendor, 'candidate_env': extra,
              'builds': {k: {'dir': str(v), FIXTURE: sha256(v / FIXTURE)} for k, v in builds.items()},
              'configs': [], 'benchmark': []}
    failed = 0
    for s, r, tier in configs:
        name = f'{tier}-msaa{s}-radius{r}'
        entry = {'name': name, 'samples': s, 'radius': r, 'tier': tier, 'runs': {}}
        for label, extra in runs:
            binary = builds['baseline' if label == 'baseline' else 'candidate'] / FIXTURE
            target = out / label / name
            target.mkdir(parents=True)
            command = [str(binary), str(target), str(s), str(r)] + (['gl31'] if tier == 'gl31' else [])
            text, seconds = execute(command, environment(out, args.vendor, args.lib_path, extra),
                                    out / label / f'{name}.log')
            entry['runs'][label] = {'seconds': round(seconds, 3), 'header': text.splitlines()[0]}
        for label in ('candidate', 'single'):
            c = compare_dirs(out / 'baseline' / name, out / label / name)
            entry[f'baseline_vs_{label}'] = c
            if c.get('files') == 'different scene sets' or c['mismatches']:
                failed += 1
        status = 'match' if not entry['baseline_vs_candidate'].get('mismatches') and \
            not entry['baseline_vs_single'].get('mismatches') else 'DIFFERENT'
        print(f'{name:28} {entry["baseline_vs_candidate"]["files"]} files {status}', flush=True)
        result['configs'].append(entry)
    if all((v / BENCHMARK).exists() for v in builds.values()):
        for s in samples:
            for scenario in ('flat', 'large-floor', 'moving'):
                images = {}
                for label, extra in runs:
                    binary = builds['baseline' if label == 'baseline' else 'candidate'] / BENCHMARK
                    image = out / 'benchmark' / f'{label}-msaa{s}-{scenario}.ppm'
                    image.parent.mkdir(exist_ok=True)
                    command = [str(binary), 'gpu', str(s)] + ([] if scenario == 'flat' else [scenario])
                    text, _ = execute(command, environment(out, args.vendor, args.lib_path,
                                                           {**extra, 'GP_SHADOW_BENCH_IMAGE': str(image)}),
                                      image.with_suffix('.log'))
                    line = next(l for l in text.splitlines() if l.startswith('{'))
                    images[label] = image.read_bytes()
                    result['benchmark'].append({'label': label, 'samples': s, 'scenario': scenario,
                                                **json.loads(line)})
                same = images['baseline'] == images['candidate'] == images['single']
                failed += not same
                print(f'benchmark msaa{s} {scenario:12} {"match" if same else "DIFFERENT"}', flush=True)
    result['failed'] = failed
    (out / 'comparison.json').write_text(json.dumps(result, indent=1) + '\n')
    print(f'{len(configs)} fixture configurations; {failed} differing comparisons; {out / "comparison.json"}')
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
