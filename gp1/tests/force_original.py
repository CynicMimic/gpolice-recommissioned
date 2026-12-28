"""Compile just the original force dispatcher and its helpers for the hardware-free fixture."""
from pathlib import Path
import sys

out, force, generated = map(Path, sys.argv[1:])
parts = ['#define RECOMP_GENERATED_CODE', '#include "recomp_types.h"',
         '#include "recomp_funcs.h"', '#include "force_feedback.h"', '#include <string.h>']
for path, functions in [
    (force / 'recomp_0083.c', ('48404C',)),
    (force / 'recomp_0084.c', ('4846DC', '48475C', '4848F0')),
    (generated / 'recomp_0135.c', ('4C3950', '4C39EC', '4C3A88', '4C4918')),
]:
    text = path.read_text()
    for va in functions:
        start = text.index(f'void sub_00{va}(void) {{')
        parts.append(text[start:text.index('\n}', start)+2])
out.write_text('\n'.join(parts)+'\n')
