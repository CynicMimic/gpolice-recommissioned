#!/usr/bin/env python3
"""Face-loop hooks for the GPU-resident world (Rewrite 3, 11 December 2026).

Puts one call before and one after every lifted call of the two world face
loops, 489158 (ordinary faces) and 48866C (faces clipped against the view
frustum), at the call sites in the city cell routine 476A0C and in the model
routines 487988, 48E6C4 and 48EF80 (and their lifted entry copies). When
gp_resident_world_faces returns 1 the lifted call is skipped: since later on 11
December 2026 the resident path (on by default since its completion that day; GP_RESIDENT_WORLD=0 is off) draws city cells
at 476DD6 itself; every other call returns 0 and runs the lifted loop. See
docs/GPU-RESIDENT-GEOMETRY.md. Runs before integrate_register_handoffs.py; the
hooks take their arguments explicitly and read no lifted register. The faces
hook publishes the registers first (handoff type 'publish'), because the
resident path's draws can register a texture, which calls guest code on the
guest stack; the other three are type 'arguments'. Idempotent; no
executable-code writes."""
import argparse
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DECL = ('int gp_resident_world_faces(uint32_t site, uint32_t object);\n'
        'void gp_resident_world_faces_done(uint32_t site);\n'
        'int gp_resident_world_linked(uint32_t site, uint32_t object);\n'
        'void gp_resident_world_linked_done(uint32_t site);\n')
# (call site, callee, hook, expected lifted copies of the call site)
SITES = (
    ('00476DD6', '489158', 'faces', 1),    # city cells, 476A0C
    ('00488084', '489158', 'faces', 19),   # models, 487988 and its entry copies
    ('0048EF4C', '489158', 'faces', 11),   # models, 48E6C4 and its entry copies
    ('0048F270', '489158', 'faces', 1),    # models, 48EF80
    ('00476DAE', '48866C', 'linked', 1),
    ('00488063', '48866C', 'linked', 19),
    ('0048EF42', '48866C', 'linked', 11),
    ('0048F267', '48866C', 'linked', 1),
)


def integrate(directory):
    counts = {site: 0 for site, *_ in SITES}
    for path in sorted(directory.glob('recomp_0*.c')):
        original = path.read_text()
        text = original
        for site, callee, hook, _ in SITES:
            call = f'    RECOMP_CALL(sub_00{callee}); /* 0x{site}: call 0x{callee.lower()} */\n'
            hooked = (f'    if (!gp_resident_world_{hook}(0x{site}u, eax)) RECOMP_CALL(sub_00{callee}); '
                      f'/* 0x{site}: call 0x{callee.lower()} */\n'
                      f'    gp_resident_world_{hook}_done(0x{site}u);\n')
            counts[site] += text.count(call) + text.count(hooked)
            text = text.replace(call, hooked)
        if text != original or 'gp_resident_world_' in text:
            header = '#include "recomp_types.h"\n'
            if DECL not in text:
                if text.count(header) != 1:
                    raise ValueError(f'Missing unique register header: {path.name}')
                text = text.replace(header, header + DECL)
        if text != original:
            path.write_text(text)
    report = []
    for site, callee, hook, expected in SITES:
        if counts[site] != expected:
            raise ValueError(f'Expected {expected} lifted copies of the call at {site}, found {counts[site]}')
        report.append({'site': site, 'callee': callee, 'hook': hook, 'copies': expected})
    return report


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--generated', type=Path, default=ROOT / 'generated')
    ap.add_argument('--report', type=Path, default=ROOT / 'evidence/resident-world-integration.json')
    a = ap.parse_args()
    rows = integrate(a.generated)
    a.report.write_text(json.dumps({'sites': rows}, indent=2) + '\n')
    print('Verified resident-world face-loop hooks:', ', '.join(r['site'] for r in rows))


if __name__ == '__main__':
    main()
