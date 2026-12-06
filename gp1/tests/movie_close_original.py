#!/usr/bin/env python3
"""Execute pinned original movie lifecycle and corrected close against one fixture."""
import argparse
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location('close', ROOT/'scripts/integrate_movie_close.py')
close = importlib.util.module_from_spec(spec)
spec.loader.exec_module(close)
PINNED = {**close.BODY_SHA,
    0x4abe50: '600f2e534afb97e6524168ac93514e36d75b3cb329a020433c35b4c1ec88e218',
    0x4d9860: '9ed974f276e2884cec8eb984fdbe6c087a0f7aa76c0a66cfc5f17dc8fce9bca7',
    0x4d9bf8: '2c34819ec4680f3c156556d7a45301063a00c76457fd990859f1df66e2c15665',
    0x4abd10: '201428321d1c381058ed1f93c9f5de059f3853b93bd363d5fc79736583ca347b',
}
PREFIX = r'''
#define RECOMP_GENERATED_CODE
#include "win32hle.h"
#include "recomp_funcs.h"
#include <assert.h>
uint32_t g_eax,g_ecx,g_edx,g_esp,g_ebx,g_esi,g_edi,g_ebp;
recomp_fp_t g_st[8];int g_fp_top;uint16_t g_fpu_cw=0x037f;
uint16_t g_seg_cs,g_seg_ds,g_seg_es,g_seg_fs,g_seg_gs,g_seg_ss;
uint32_t g_fs_base,g_gs_base,g_cur_func;
ptrdiff_t g_mem_base;
uint32_t g_icall_trace[ICALL_TRACE_SIZE],g_icall_from[ICALL_TRACE_SIZE],g_icall_trace_idx,g_icall_count;
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--exe', type=Path, required=True)
    parser.add_argument('--generated', type=Path, default=ROOT/'generated')
    parser.add_argument('--sanitize', action='store_true')
    parser.add_argument('--report', type=Path)
    args = parser.parse_args()
    if hashlib.sha256(args.exe.read_bytes()).hexdigest() != close.EXE_SHA:
        raise ValueError('Unsupported original executable')
    found = {}
    for path in args.generated.glob('recomp_*.c'):
        for match in close.PATTERN.finditer(path.read_text()):
            entry = int(match[1], 16)
            if entry not in PINNED:
                continue
            source = close.original(match[0]).replace('    gp_movie_unbind(); /* revoke native aliases before movie arena cleanup */\n', '')
            if entry in found or hashlib.sha256(source.encode()).hexdigest() != PINNED[entry]:
                raise ValueError(f'Changed or duplicate pinned original body {entry:08X}')
            found[entry] = source
    if set(found) != set(PINNED):
        raise ValueError('Missing pinned original body')
    with tempfile.TemporaryDirectory(prefix='gp-movie-close-') as directory:
        d = Path(directory)
        sources = []
        for entry, source in found.items():
            if entry in close.BODY_SHA:
                sources.append(source.replace(f'sub_{entry:08X}(void)', f'original_{entry:08X}(void)'))
                source = close.change(entry, source)
            sources.append(source)
        oracle = d/'oracle.c'
        oracle.write_text(PREFIX+'\n'.join(sources)+(ROOT/'tests/movie_close_fixture.c').read_text())
        command = ['cc', '-std=gnu11', '-O1', '-UNDEBUG', '-DRECOMP_X87_EXTENDED=1', '-DRECOMP_STRICT_DISPATCH=1',
                   '-I'+str(args.generated), '-I'+str(ROOT/'third_party/pcrecomp/runtime/win32hle'),
                   '-I'+str(ROOT/'third_party/pcrecomp/runtime/recomp32'), str(oracle), '-lm', '-o', str(d/'oracle')]
        if args.sanitize:
            command += ['-fsanitize=address,undefined', '-fno-omit-frame-pointer']
        subprocess.run(command, check=True)
        subprocess.run([str(d/'oracle')], env=dict(os.environ, ASAN_OPTIONS='detect_leaks=0'), check=True, timeout=20)
        generated = d/'generated'
        generated.mkdir()
        for entry in close.BODY_SHA:
            (generated/f'recomp_{entry:08x}.c').write_text(found[entry])
        state = lambda: {p.name: (hashlib.sha256(p.read_bytes()).hexdigest(), p.stat().st_mtime_ns) for p in generated.glob('*.c')}
        before = state()
        close.integrate(args.exe, generated, True)
        assert before == state()
        assert close.integrate(args.exe, generated)['files_updated'] == 3
        before = state()
        assert close.integrate(args.exe, generated)['files_updated'] == 0 and before == state()
        p = generated/'recomp_0046ad94.c'
        p.write_text(p.read_text().replace('0x118u', '0x11Cu', 1))
        before = state()
        try:
            close.integrate(args.exe, generated)
        except ValueError:
            assert before == state()
        else:
            raise AssertionError('Changed original body accepted')
        p.write_text(found[0x46ad94])
        (generated/'recomp_unknown.c').write_text('void sub_00500000(void) {\n'+close.CLOSE_ANCHOR+'}\n')
        before = state()
        try:
            close.integrate(args.exe, generated)
        except ValueError:
            assert before == state()
        else:
            raise AssertionError('Unknown original alias accepted')
    result = {'passed': True, 'sanitized': args.sanitize, 'original_sha256': close.EXE_SHA,
              'original_body_sha256': {f'0x{k:08X}': v for k, v in PINNED.items()},
              'checks': ['original completion and skip: identical event sequence, registers and memory',
                         'original movie decoder, cancellation and wrapper cleanup execute',
                         'cancellation precedes decoder cleanup before engine teardown',
                         'no post-exit reinitialization; original ExitProcess(0) endpoint',
                         'close during setup survives original decoder cancellation reset',
                         'missing/disabled movie and nonmovie close preserve behavior/ABI',
                         'dry-run, idempotence, changed-body and unknown-alias rejection before mutation']}
    if args.report:
        args.report.write_text(json.dumps(result, indent=2)+'\n')
    print(json.dumps(result, indent=2))


if __name__ == '__main__':
    main()
