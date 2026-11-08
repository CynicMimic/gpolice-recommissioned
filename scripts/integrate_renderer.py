#!/usr/bin/env python3
"""Translate the OEM renderer's verified mutable operands into native data reads.

This does not decode guest instructions at runtime. The two register selectors
and JS/JNS selector have finite, checked native implementations; the remaining
sites use the pinned lifter's existing mutable imm32/disp32 support. Every copy
of an original instruction (including alternate entry functions) is replaced.
"""
import argparse
import hashlib
import json
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'third_party/pcrecomp'))
from capstone import Cs, CS_ARCH_X86, CS_MODE_32
from tools.lift.lift32 import Lifter
from tools.pe.pe_analyze import analyze_pe
from tools.disasm.disasm32 import Disassembler

MANIFEST = ROOT / 'evidence/renderer-operand-manifest.json'


def replacements(exe):
    manifest = json.loads(MANIFEST.read_text())
    raw = Path(exe).read_bytes()
    if hashlib.sha256(raw).hexdigest() != manifest['executable_sha256']:
        raise ValueError('Unsupported original executable hash')
    info = analyze_pe(str(exe))
    dis = Disassembler(raw, info.image_base, info.sections)
    md = Cs(CS_ARCH_X86, CS_MODE_32)
    md.detail = True
    result = {}
    # Check the stores as well as the consumers: an operand list is insufficient
    # evidence when a different binary could patch opcode bytes instead.
    for store in manifest['direct_code_stores']:
        expected = bytes.fromhex(store['bytes'])
        if dis.read_bytes(int(store['store'], 16), len(expected)) != expected:
            raise ValueError('Unexpected original renderer store')
    for row in manifest['instructions']:
        va = int(row['address'], 16)
        code = bytes.fromhex(row['bytes'])
        if dis.read_bytes(va, len(code)) != code:
            raise ValueError(f'Unexpected original renderer instruction at {va:08x}')
        insn = next(md.disasm(code, va))
        sites = {int(s, 16) for s in row['patches']}
        old = Lifter().lift_instruction(insn) if va != 0x4f21ca else []
        if va in (0x4f210e, 0x4f2112):
            first, second, dest = ('0x43', '0x42', 'eax') if va == 0x4f210e else ('0x4B', '0x4A', 'ecx')
            # Both original instructions can select EBX or EDX and offset 12
            # or 14. Unsupported mutation fails instead of silently guessing.
            new = [
                f'{{ uint8_t _rm = MEM8(0x{va+2:08X}u), _disp = MEM8(0x{va+3:08X}u);',
                f'  if ((_rm != {first} && _rm != {second}) || (_disp != 12 && _disp != 14)) abort();',
                f'  uint32_t _base = (_rm == {first}) ? ebx : edx;',
                f'  SET_LO16({dest}, MEM16(_base + (int8_t)_disp)); }} /* 0x{va:08X}: {insn.mnemonic} {insn.op_str} */',
            ]
        elif va == 0x4f21ca:
            # All generated aliases have the immediately preceding CMP as
            # their proven flag producer. Use the complete lazy flags anyway.
            old = ['if (CMP_S(_flag_a, _flag_b)) goto L_004F21DC; /* 0x004F21CA: js 0x4f21dc */']
            new = [
                '{ uint8_t _branch = MEM8(0x004F21CAu);',
                '  if (_branch != 0x78 && _branch != 0x79) abort();',
                '  if (recomp_cond(_flag_k, _flag_a, _flag_b, CC_S) == (_branch == 0x78)) goto L_004F21DC;',
                '} /* 0x004F21CA: js 0x4f21dc */',
            ]
        else:
            if sites != {va + insn.size - 4} or any(p['size'] != 4 for p in row['patches'].values()):
                raise ValueError(f'Unrecognized mutable operand shape at {va:08x}')
            new = Lifter(patch_sites=sites).lift_instruction(insn)
            if old == new:
                raise ValueError(f'Lifter did not translate mutable operand at {va:08x}')
        result[va] = ('\n'.join('    ' + s for s in old), '\n'.join('    ' + s for s in new))
    return result


def transform(source, changes):
    """Validate whole instruction expansions, including pre/post flag updates."""
    counts = {}
    for va, (old, new) in changes.items():
        count = source.count(f'/* 0x{va:08X}:')
        if not count:
            continue
        old_count, new_count = source.count(old), source.count(new)
        if old_count + new_count != count:
            raise ValueError(f'Unrecognized generated expansion at 0x{va:08X}: {old_count}+{new_count}!={count}')
        source = source.replace(old, new)
        counts[va] = count
    return source, counts


def integrate(exe, directory, check=False):
    changes = replacements(exe)
    planned = []
    counts = {va: 0 for va in changes}
    for path in sorted(Path(directory).glob('recomp_*.c')):
        old = path.read_text()
        new, found = transform(old, changes)
        for va, count in found.items():
            counts[va] += count
        if old != new:
            planned.append((path, new))
    missing = [f'0x{va:08X}' for va, count in counts.items() if not count]
    if missing:
        raise ValueError('Missing original renderer instructions: ' + ', '.join(missing))
    # Validate every file before writing any; unknown expansions must never
    # leave a partially integrated tree. A second apply performs zero writes.
    if not check:
        for path, source in planned:
            path.write_text(source)
    return {'instruction_sites': len(changes), 'generated_copies': sum(counts.values()),
            'files_to_update' if check else 'files_updated': len(planned),
            'copies': {f'0x{va:08X}': n for va, n in counts.items()}}


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--exe', required=True)
    ap.add_argument('--generated', type=Path, default=ROOT / 'generated')
    ap.add_argument('--check', action='store_true')
    ap.add_argument('--report', type=Path)
    args = ap.parse_args()
    try:
        report = integrate(args.exe, args.generated, args.check)
    except ValueError as error:
        raise SystemExit(str(error))
    if args.report:
        args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps({k: v for k, v in report.items() if k != 'copies'}, indent=2))


if __name__ == '__main__':
    main()
