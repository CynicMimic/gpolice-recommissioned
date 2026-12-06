#!/usr/bin/env python3
"""Guarded TOC scope integration and actual lifted pause/reopen regression.

Builds only private test executables from existing lifted function bodies and
libhle.a. No main build, game process, original file or user save is changed.
The tests allocate synthetic PCM and force SDL's hardware-free dummy driver.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'scripts'))
import integrate_music as integration

SNAPSHOT_SHA = '26102bf8b21a4cea8b9a8bbe197543568d135b45aa051d421e01116b2903eb64'


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def guards(exe):
    checks = {}
    with tempfile.TemporaryDirectory(prefix='gp-music-integration-') as temp:
        directory = Path(temp)
        source = (ROOT / 'generated/recomp_0011.c').read_text()
        source = source.replace(integration.BEGIN, integration.ENTER).replace(integration.END, integration.LEAVE)
        source = source.replace(integration.INCLUDE, '')
        path = directory / 'recomp_fixture.c'
        path.write_text(source)
        initial = (path.read_bytes(), path.stat().st_mtime_ns)
        report = integration.integrate(exe, directory, True)
        checks['dry_run_nonmutating'] = report['files_to_update'] == 1 and initial == (path.read_bytes(), path.stat().st_mtime_ns)
        report = integration.integrate(exe, directory)
        first = (path.read_bytes(), path.stat().st_mtime_ns)
        checks['one_complete_reader_scoped'] = report['scope_pairs'] == 1 and report['files_updated'] == 1
        checks['alternate_returns_unchanged'] = path.read_text().count(integration.END) == 1 and path.read_text().count(integration.LEAVE) == source.count(integration.LEAVE)
        report = integration.integrate(exe, directory)
        checks['idempotent_no_write'] = report['files_updated'] == 0 and first == (path.read_bytes(), path.stat().st_mtime_ns)
        for name, mutation in [('entry', lambda s: s.replace(integration.ENTER, '    unknown();', 1)),
                               ('body', lambda s: s.replace('MEM32(ebp + (-0x18)) = 2;', 'MEM32(ebp + (-0x18)) = 10;', 1)),
                               ('return', lambda s: s.replace(integration.LEAVE, '    return;', 1))]:
            changed = mutation(source)
            assert changed != source
            path.write_text(changed)
            before = (path.read_bytes(), path.stat().st_mtime_ns)
            try:
                integration.integrate(exe, directory)
            except ValueError:
                checks[name + '_guard_nonmutating'] = before == (path.read_bytes(), path.stat().st_mtime_ns)
            else:
                checks[name + '_guard_nonmutating'] = False
        path.write_text(source)
        wrong = directory / 'wrong.exe'; wrong.write_bytes(b'unsupported executable')
        before = (path.read_bytes(), path.stat().st_mtime_ns)
        try:
            integration.integrate(wrong, directory)
        except ValueError:
            checks['wrong_executable_nonmutating'] = before == (path.read_bytes(), path.stat().st_mtime_ns)
        else:
            checks['wrong_executable_nonmutating'] = False
    assert all(checks.values()), checks
    return checks


def fixture(corrected):
    functions = {}
    pattern = re.compile(r'^void (sub_[0-9A-F]+)\(void\) \{.*?^\}', re.M | re.S)
    for path in sorted((ROOT / 'generated').glob('recomp_*.c')):
        for match in pattern.finditer(path.read_text()):
            if match[1] in functions:
                raise ValueError('Duplicate generated function: ' + match[1])
            functions[match[1]] = match[0]
    body = functions['sub_00412FF0'].replace(integration.BEGIN, integration.ENTER).replace(integration.END, integration.LEAVE)
    assert hashlib.sha256(body.encode()).hexdigest() == integration.FUNCTION_SHA
    if corrected:
        body = body.replace(integration.ENTER, integration.BEGIN).replace(integration.LEAVE, integration.END)
    functions['sub_00412FF0'] = body
    selected = set()
    pending = ['sub_00412FF0', 'sub_00412894', 'sub_004128B0']
    while pending:
        name = pending.pop()
        if name in selected:
            continue
        source = functions[name]
        assert 'UNIMPLEMENTED' not in source and '/* FAILED */' not in source
        selected.add(name)
        pending.extend(re.findall(r'RECOMP_CALL\((\w+)\)', source))
    declarations = '\n'.join('void ' + name + '(void);' for name in sorted(selected))
    bodies = '\n\n'.join(functions[name] for name in sorted(selected))
    source = ('#define RECOMP_GENERATED_CODE\n#include "recomp_types.h"\n#include "music.h"\n'
              + declarations + '\n' + bodies + '\n'
              'static void test_toc_entry(void){g_eax=1;sub_00412FF0();}\n'
              'const recomp_dispatch_entry_t recomp_dispatch_table[]={\n'
              ' {0x00412894u,sub_00412894},{0x004128B0u,sub_004128B0},{0x00412FF0u,test_toc_entry}};\n'
              'const uint32_t recomp_dispatch_count=3;\n')
    return source, {name: hashlib.sha256(functions[name].encode()).hexdigest() for name in sorted(selected)}


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--exe', type=Path, required=True)
    ap.add_argument('--snapshot', type=Path, default=ROOT / 'local/original-v2.gpn')
    ap.add_argument('--out', type=Path, required=True)
    args = ap.parse_args()
    assert digest(args.exe) == integration.EXE_SHA
    assert digest(args.snapshot) == SNAPSHOT_SHA
    if args.out.exists():
        raise ValueError('Refusing an existing output directory')
    args.out.mkdir(parents=True)
    checks = guards(args.exe)
    includes = ['third_party/pcrecomp/runtime/win32hle', 'third_party/pcrecomp/runtime/recomp32',
                'local/sdk/usr/include', 'local/sdk/usr/include/SDL2', 'local/sdk/usr/include/x86_64-linux-gnu', 'src']
    common = ['cc', '-std=gnu11', '-UNDEBUG', '-g', '-DRECOMP_STRICT_DISPATCH=1', '-DRECOMP_X87_EXTENDED=1']
    common += ['-I' + str(ROOT / path) for path in includes]
    link = [str(ROOT / 'build/libhle.a'), '-l:libSDL2-2.0.so.0', '-l:libSDL2_ttf-2.0.so.0', '-lpthread', '-lm']
    results = []
    for mode in ['component', 'original-control', 'original-corrected', 'original-sanitized']:
        command = common.copy()
        sanitized = mode == 'original-sanitized'
        command += ['-O0', '-fsanitize=address,undefined', '-fno-omit-frame-pointer'] if sanitized else ['-O2']
        functions = {}
        if mode != 'component':
            source, functions = fixture(mode != 'original-control')
            generated = args.out / (mode + '.c'); generated.write_text(source)
            command += ['-DGP_MUSIC_ORIGINAL_TEST', str(generated), str(ROOT / 'src/snapshot.c')]
            if mode == 'original-control':
                command += ['-DGP_MUSIC_EXPECT_FORMAT_LEAK']
        binary = args.out / mode
        command += [str(ROOT / 'tests/music.c'), *link, '-o', str(binary)]
        with (args.out / (mode + '-build.log')).open('w') as log:
            subprocess.run(command, stdout=log, stderr=subprocess.STDOUT, check=True, timeout=120)
        env = dict(os.environ, SDL_AUDIODRIVER='dummy', SDL_VIDEODRIVER='dummy')
        if sanitized:
            env['ASAN_OPTIONS'] = 'detect_leaks=0:abort_on_error=1'
            env['UBSAN_OPTIONS'] = 'halt_on_error=1:print_stacktrace=1'
        invocation = [str(binary)] + ([str(args.snapshot.resolve())] if mode != 'component' else [])
        with (args.out / (mode + '.log')).open('w') as log:
            subprocess.run(invocation, stdout=log, stderr=subprocess.STDOUT, env=env, check=True, timeout=15)
        results.append({'mode': mode, 'passed': True, 'command': command, 'function_hashes': functions,
                        'binary_sha256': digest(binary), 'log_sha256': digest(args.out / (mode + '.log'))})
        print(mode + ': passed', flush=True)
    report = {'passed': True, 'checks': checks, 'runs': results,
              'executable_sha256': digest(args.exe), 'snapshot_sha256': digest(args.snapshot),
              'hle_library_sha256': digest(ROOT / 'build/libhle.a'),
              'sanitizer_scope': 'Adapter, test harness, snapshot loader and selected original lifted functions; existing HLE library is not instrumented.',
              'limits': ['Synthetic PCM and controlled queue consumption; no game launch or speaker/fidelity certification.',
                         'Original image and original data are used only in the private test fixture.']}
    (args.out / 'results.json').write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps({'passed': True, 'checks': checks, 'modes': [r['mode'] for r in results]}, indent=2))


if __name__ == '__main__':
    main()
