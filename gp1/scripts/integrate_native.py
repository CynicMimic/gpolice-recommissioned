#!/usr/bin/env python3
"""Add guarded native integration points to freshly lifted OEM code."""
from pathlib import Path

root = Path(__file__).resolve().parents[1]
hooks = [
    ('    RECOMP_CALL(sub_004E9F70); /* 0x004D881C: call 0x4e9f70 */',
     '    gp_movie_bind(MEM32(0x52A65C), MEM32(0x802CD4)); /* verified generated movie kernels */'),
    ('    RECOMP_CALL(sub_004D8780); /* 0x004ABE27: call 0x4d8780 */',
     '    gp_movie_unbind(); /* revoke native aliases before movie arena cleanup */'),
]
for marker, hook in hooks:
    matches = []
    for path in sorted((root/'generated').glob('recomp_*.c')):
        source = path.read_text()
        if marker in source:
            matches.append((path, source))
    if sum(source.count(marker) for _, source in matches) != 1:
        raise SystemExit('Expected exactly one original movie call; refusing unverified integration: '+marker)
    path, source = matches[0]
    include = '#include "../src/movie_kernel.h"\n'
    source = source.replace(include, '')
    if hook not in source:
        source = source.replace(marker, marker+'\n'+hook)
    elif marker+'\n'+hook not in source:
        raise SystemExit('Unexpected existing native movie hook location')
    types = '#include "recomp_types.h"\n'
    if source.count(types) != 1:
        raise SystemExit('Expected original generated register header exactly once')
    source = source.replace(types, types+include)
    path.write_text(source)
    print(f'Native movie integration verified in {path.name}')
