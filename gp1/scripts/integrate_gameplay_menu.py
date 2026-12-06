"""Extend the OEM Options list while retaining its navigation and transitions."""
from pathlib import Path
import sys

HEADER = '#include "../src/gameplay_menu.h"\n'

def integrate(directory):
    path = directory / 'recomp_0026.c'
    source = path.read_text()
    updates = [
        ('MEM32(0x506E34) = 0x6Eu; /* 0x0042AEF1: mov dword ptr [0x506e34], 0x6e */',
         'if (gp_gameplay_menu_bounds) MEM32(0x506E34) = 80;'),
        ('edx = 4; /* 0x0042B5B9: mov edx, 4 */',
         'if (gp_gameplay_menu_bounds) {esi = gp_gameplay_menu_bounds; edx = 5;}'),
        ('edx = MEM32(ebp + 0x7C); /* 0x0042B746: mov edx, dword ptr [ebp + 0x7c] */',
         'if (gp_gameplay_menu_activate(MEM16(ebp + 0x7E))) goto L_0042B86F;'),
        ('MEM32(0x506C1C) = ecx; /* 0x0042B771: mov dword ptr [0x506c1c], ecx */',
         'if (gp_gameplay_menu_bounds && MEM32(0x506C18) == 0x506b6e) goto L_0042B7D7;'),
    ]
    for marker, extra in updates:
        if source.count(marker) != 1:
            raise ValueError('Unexpected Options code at ' + marker)
        hook = marker + '\n    ' + extra
        source = source.replace(hook, marker).replace(marker, hook)
    include = '#include "recomp_types.h"\n'
    if source.count(include) != 1:
        raise ValueError('Missing register header')
    source = source.replace(HEADER, '').replace(include, include + HEADER)
    if path.read_text() != source:
        path.write_text(source)

if __name__ == '__main__':
    integrate(Path(sys.argv[1]))
