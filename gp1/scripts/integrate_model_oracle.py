#!/usr/bin/env python3
"""Entry hook for the model-path oracle (Rewrite 2 step 1, 9 December 2026).

Adds one branch at the entry of the lifted transform routine 4875B8 and of the
face routine 489434 (Rewrite 3 stage A2, 11 December 2026: native face
processing, src/native_faces.c), after their register locals. With
GP_MODEL_ORACLE unset and the native routines off the branch returns 0 and the
routine runs as before. Runs before integrate_register_handoffs.py, which adds
the audited 'publish' wrapper for the call (evidence/lifted-native-handoffs.json).
See docs/FRAMERATE-REWRITES.md. Idempotent; no executable-code writes."""
import argparse
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DECL = 'int gp_model_oracle_enter(uint32_t entry, void (*body)(void));\n'
HOOKS = ('4875B8', '489434')


def integrate(directory):
    report = []
    for routine in HOOKS:
        head = f'void sub_00{routine}(void) {{'
        enter = f'    RECOMP_ENTER(0x00{routine}u);\n'
        locals_line = '    RECOMP_REGS_LOCALS\n'
        old_hook = f'    if (gp_model_oracle_enter(0x00{routine}u, sub_00{routine})) return;\n'
        # After the register locals: the call publishes them (the audited
        # 'publish' handoff), and a handled call reloads the oracle's result
        # before the ordinary RECOMP_RETURN publishes it again.
        hook = (f'    if (gp_model_oracle_enter(0x00{routine}u, sub_00{routine})) '
                '{ RECOMP_REGS_IN(); RECOMP_RETURN(); }\n')
        found = []
        for path in sorted(directory.glob('recomp_*.c')):
            text = path.read_text()
            if head not in text:
                continue
            found.append(path)
            start = text.index(head)
            text = text.replace(old_hook, '')
            at = text.index(enter, start) + len(enter)
            if not text.startswith(locals_line, at):
                raise ValueError(f'Unexpected entry layout in sub_00{routine}')
            at += len(locals_line)
            if not text.startswith(hook, at):
                text = text[:at] + hook + text[at:]
            header = '#include "recomp_types.h"\n'
            if DECL not in text:
                if text.count(header) != 1:
                    raise ValueError(f'Missing unique register header: {path.name}')
                text = text.replace(header, header + DECL)
            if text != path.read_text():
                path.write_text(text)
        if len(found) != 1:
            raise ValueError(f'Expected one definition of sub_00{routine}, found {len(found)}')
        report.append({'routine': routine, 'file': found[0].name})
    return report


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--generated', type=Path, default=ROOT / 'generated')
    ap.add_argument('--report', type=Path, default=ROOT / 'evidence/model-oracle-integration.json')
    a = ap.parse_args()
    rows = integrate(a.generated)
    a.report.write_text(json.dumps({'hooks': rows}, indent=2) + '\n')
    print('Verified model-oracle integration:', ', '.join(r['routine'] for r in rows))


if __name__ == '__main__':
    main()
