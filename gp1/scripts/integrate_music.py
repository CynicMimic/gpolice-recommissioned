#!/usr/bin/env python3
"""Preserve native music time format around the verified OEM TOC reader.

Only the complete function entered at 0x412FF0 selects MSF. Alternate entry
functions starting later do not select it and must not restore an invented
scope. The original reader, table validation and error paths are retained.
"""
import argparse
import hashlib
import json
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
EXE_SHA = '7bfd6236c0f6fd04103b3f7d85427598a2a9cce2e67cb205bbc3beca4d099c25'
FUNCTION_SHA = 'aeb922ef7bcf0007a0a720ffa7d8d55e5747299b8e862c4f339f05560ced8d51'
FUNCTION = re.compile(r'^void sub_00412FF0\(void\) \{.*?^\}', re.M | re.S)
ENTER = '    RECOMP_ENTER(0x00412FF0u);\n    RECOMP_REGS_LOCALS'
LEAVE = '    RECOMP_FLAGS_OUT(); esp += 4; RECOMP_RETURN(); /* 0x00413285: ret  */'
BEGIN = ENTER + '\n    const gp_music_toc_scope gp_toc_scope = gp_music_toc_begin();'
END = '    gp_music_toc_end(gp_toc_scope);\n' + LEAVE
INCLUDE = '#include "../src/music.h"\n'


def transform(source):
    matches = list(FUNCTION.finditer(source))
    if len(matches) != 1:
        raise ValueError('Expected exactly one complete OEM TOC reader')
    match = matches[0]
    original = match[0].replace(BEGIN, ENTER).replace(END, LEAVE)
    if hashlib.sha256(original.encode()).hexdigest() != FUNCTION_SHA:
        raise ValueError('Unrecognized generated OEM TOC reader; no files changed')
    if original.count(ENTER) != 1 or original.count(LEAVE) != 1:
        raise ValueError('Unexpected OEM TOC scope boundaries')
    revised = original.replace(ENTER, BEGIN).replace(LEAVE, END)
    source = source[:match.start()] + revised + source[match.end():]
    source = source.replace(INCLUDE, '')
    marker = '#include "recomp_types.h"\n'
    if source.count(marker) != 1:
        raise ValueError('Missing or repeated generated register header')
    return source.replace(marker, marker + INCLUDE)


def integrate(exe, directory, check=False):
    if hashlib.sha256(Path(exe).read_bytes()).hexdigest() != EXE_SHA:
        raise ValueError('Unsupported original executable hash')
    files = [(p, p.read_text()) for p in sorted(Path(directory).glob('recomp_*.c'))]
    candidates = [(p, s) for p, s in files if FUNCTION.search(s)]
    if len(candidates) != 1:
        raise ValueError('Expected exactly one OEM TOC source file')
    path, old = candidates[0]
    new = transform(old)  # All guards run before any write.
    changed = old != new
    if changed and not check:
        path.write_text(new)
    return {'original_sha256': EXE_SHA, 'original_function_sha256': FUNCTION_SHA,
            'function': '0x00412FF0', 'return': '0x00413285', 'scope_pairs': 1,
            'files_to_update' if check else 'files_updated': int(changed)}


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--exe', type=Path, required=True)
    ap.add_argument('--generated', type=Path, default=ROOT / 'generated')
    ap.add_argument('--check', action='store_true')
    ap.add_argument('--report', type=Path)
    args = ap.parse_args()
    report = integrate(args.exe, args.generated, args.check)
    if args.report:
        args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report, indent=2))


if __name__ == '__main__':
    main()
