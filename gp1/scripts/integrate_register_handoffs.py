"""Apply the audited native ABI at calls from the numbered lifted units."""
import argparse
import json
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
START = '/* Begin audited native register handoffs. */'
END = '/* End audited native register handoffs. */'
HOOK = re.compile(r'\b(gp_\w+)\s*\(')
GUEST = re.compile(r'\bRECOMP_CALL\((gp_\w+)\)')
ADDRESS = re.compile(r'\b(gp_\w+)\([^;\n]*?&(?:eax|ecx|edx|ebx|esp|ebp|esi|edi)\b')


def integrate(check_only=False):
    manifest = json.loads((ROOT / 'evidence/lifted-native-handoffs.json').read_text())
    observed = set()
    updates = {}
    for path in sorted((ROOT / 'generated').glob('recomp_0*.c')):
        original = path.read_text()
        source = re.sub(re.escape(START) + '.*?' + re.escape(END) + '\n\n', '', original, flags=re.S)
        head, marker, body = source.partition('void sub_')
        if not marker or '#include' in body:
            raise ValueError(f'Unexpected include or function layout in {path.name}')
        entries = body.count('    RECOMP_ENTER(')
        if entries != body.count('    RECOMP_REGS_LOCALS\n') or entries != body.count('    RECOMP_REGS_OUT();\n}'):
            raise ValueError(f'Missing local-register entry or fallthrough in {path.name}')
        if 'return;' in body:
            code = re.sub(r'/\*.*?\*/', '', body, flags=re.S)
            if re.search(r'\breturn\s*;', code):
                raise ValueError(f'Unpublished guest registers at a return in {path.name}')
        calls = set(HOOK.findall(body))
        guests = set(GUEST.findall(body))
        addresses = set(ADDRESS.findall(body))
        observed.update(calls | guests)
        wrappers = []
        for name in sorted(calls | guests):
            kind = manifest[name]['abi']
            if (name in guests) != (kind == 'guest-call') or (name in addresses) != (kind == 'local-address'):
                raise ValueError(f'Calling convention changed for {name} in {path.name}')
            if kind == 'publish':
                wrappers.append(f'#define {name}(...) (RECOMP_REGS_OUT(), ({name})(__VA_ARGS__))')
            elif kind == 'publish-reload':
                wrappers.append(f'#define {name}(...) do {{ RECOMP_REGS_OUT(); ({name})(__VA_ARGS__); RECOMP_REGS_IN(); }} while (0)')
            elif kind not in ('local-address', 'guest-call', 'arguments'):
                raise ValueError(f'Unknown handoff type for {name}')
        if wrappers:
            head += '\n'.join([START, '#ifdef RECOMP_LOCAL_REGS', *wrappers, '#endif', END, '', ''])
        result = head + marker + body
        if result != original:
            updates[path] = result
    if observed != set(manifest):
        raise ValueError(f'Missing lifted hooks: {sorted(set(manifest) - observed)}')
    if check_only and updates:
        raise ValueError(f'Stale native handoffs in {len(updates)} numbered units; rerun scripts/lift.sh')
    for path, result in updates.items():
        path.write_text(result)
    print(f'Verified {len(observed)} native handoffs; updated {len(updates)} lifted units.')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check', action='store_true', help='Verify generated source without writing')
    integrate(parser.parse_args().check)
