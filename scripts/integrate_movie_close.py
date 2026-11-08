#!/usr/bin/env python3
"""Unwind original movie ownership before completing an engine exit request.

The original WM_CLOSE path tears down audio/timers before its nested movie
decoder returns. Request the existing decoder cancellation first; defer normal
engine teardown until the original movie wrapper has released its resources.
"""
import argparse
import hashlib
import json
from pathlib import Path
import re

EXE_SHA = '7bfd6236c0f6fd04103b3f7d85427598a2a9cce2e67cb205bbc3beca4d099c25'
BODY_SHA = {
    0x4699f4: '620ae9ac57104f266d43ea4ff0e296cec6311984cd42aab82078818a7126af4a',
    0x46ad94: '413dcfe877687ca16c0f1892d56f6a9b1bd894f51540848996cee3797e9fa45b',
    0x4d9bf8: '2146cf00541943b6e03962dc9d2fd4d2aa87efb7d6be697d4bf1128ac57553c7',
}
PATTERN = re.compile(r'^void sub_([0-9A-F]+)\(void\) \{.*?^\}', re.M | re.S)
CLOSE_ANCHOR = '    MEM32(0x532684) = 1; /* 0x00469A1E: mov dword ptr [0x532684], 1 */\n'
RETURN_ANCHOR = '    _flag_a = (uint32_t)(esp); _flag_b = (uint32_t)(0x410u);\n    _cf = (uint32_t)((uint32_t)(_flag_a + _flag_b) < (uint32_t)_flag_a);\n    esp = esp + 0x410u; /* 0x00469A4A: add esp, 0x410 */'
MOVIE_ANCHOR = '    MEM32(0x53256C) = ebp; /* 0x0046AE93: mov dword ptr [0x53256c], ebp */\n'
DECODER_ANCHOR = '    MEM32(0x52A818) = edx; /* 0x004D9C26: mov dword ptr [0x52a818], edx */\n'
DEFER = '''    /* Native movie close: keep audio/timers/window alive until decoder unwind. */
    if (MEM32(0x53256C)) {
        RECOMP_CALL(sub_004ABE50);
        RECOMP_FLAGS_IN();
        goto L_NATIVE_MOVIE_CLOSE_RETURN;
    }
'''
RETURN_LABEL = 'L_NATIVE_MOVIE_CLOSE_RETURN:\n'
FINISH = '''    /* Original 4ABD10 has now released decoder, audio, video and arena. */
    if (MEM32(0x532684)) {
        RECOMP_CALL(sub_004699F4);
        RECOMP_FLAGS_IN();
        /* Same ExitProcess(0) endpoint as original WM_QUIT at 46A405. */
        PUSH32(esp, 0);
        RECOMP_ICALL(MEM32(0x4F8460));
        RECOMP_FLAGS_IN();
        goto L_0046AEF5; /* defensive fixture return; ExitProcess does not return */
    }
'''
PENDING = '''    /* A close during movie setup must survive the original cancel reset. */
    if (MEM32(0x53256C) && MEM32(0x532684)) {
        RECOMP_CALL(sub_004ABE50);
        RECOMP_FLAGS_IN();
    }
'''


def original(source):
    return source.replace(DEFER, '').replace(RETURN_LABEL, '').replace(FINISH, '').replace(PENDING, '')


def change(entry, source):
    source = original(source)
    if entry == 0x4699f4:
        if source.count(CLOSE_ANCHOR) != 1 or source.count(RETURN_ANCHOR) != 1:
            raise ValueError('Missing exact movie close/epilogue source anchor')
        return source.replace(CLOSE_ANCHOR, CLOSE_ANCHOR + DEFER).replace(RETURN_ANCHOR, RETURN_LABEL + RETURN_ANCHOR)
    if entry == 0x46ad94:
        if source.count(MOVIE_ANCHOR) != 1:
            raise ValueError('Missing exact postmovie source anchor')
        return source.replace(MOVIE_ANCHOR, MOVIE_ANCHOR + FINISH)
    if entry == 0x4d9bf8:
        if source.count(DECODER_ANCHOR) != 1:
            raise ValueError('Missing exact decoder cancellation reset anchor')
        return source.replace(DECODER_ANCHOR, DECODER_ANCHOR + PENDING)
    raise ValueError('Unexpected movie-close body')


def integrate(exe, directory, check=False):
    if hashlib.sha256(Path(exe).read_bytes()).hexdigest() != EXE_SHA:
        raise ValueError('Unsupported original executable')
    counts = {entry: 0 for entry in BODY_SHA}
    planned = []
    for path in sorted(Path(directory).glob('recomp_*.c')):
        before = path.read_text()
        pieces, last = [], 0
        for match in PATTERN.finditer(before):
            entry, source = int(match[1], 16), match[0]
            found = any(anchor in source for anchor in ('/* 0x00469A1E:', '/* 0x0046AE93:', '/* 0x004D9C26:'))
            if not found and entry not in BODY_SHA:
                continue
            if entry not in BODY_SHA:
                raise ValueError(f'Unknown movie-close source alias 0x{entry:08X}')
            clean = original(source)
            if hashlib.sha256(clean.encode()).hexdigest() != BODY_SHA[entry]:
                raise ValueError(f'Changed original movie-close body 0x{entry:08X}')
            counts[entry] += 1
            pieces.extend((before[last:match.start()], change(entry, clean)))
            last = match.end()
        pieces.append(before[last:])
        after = ''.join(pieces)
        if after != before:
            planned.append((path, after))
    if any(count != 1 for count in counts.values()):
        raise ValueError(f'Missing or duplicate original movie-close body: {counts}')
    if not check:
        for path, source in planned:
            path.write_text(source)
    return {'source_bodies': len(counts), 'source_seams': 3,
            'files_to_update': len(planned), 'files_updated': 0 if check else len(planned), 'check': check}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('exe', type=Path)
    parser.add_argument('generated', type=Path)
    parser.add_argument('--check', action='store_true')
    args = parser.parse_args()
    print(json.dumps(integrate(args.exe, args.generated, args.check), indent=2))


if __name__ == '__main__':
    main()
