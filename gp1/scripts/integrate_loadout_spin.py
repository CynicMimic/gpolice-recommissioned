#!/usr/bin/env python3
"""Bind the exact OEM loadout weapon-angle update to wall-clock motion."""
import argparse
import hashlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
OEM_SHA = '7bfd6236c0f6fd04103b3f7d85427598a2a9cce2e67cb205bbc3beca4d099c25'
HEADER = '#include "recomp_types.h"\n'
INCLUDE = '#include "../src/loadout_spin.h"\n'
OLD = '''    _flag_a = (uint32_t)(MEM16(eax + 0x20)) << 16; _flag_b = (uint32_t)(0x164u) << 16;
    _cf = (uint32_t)((uint32_t)(_flag_a + _flag_b) < (uint32_t)_flag_a);
    MEM16(eax + 0x20) = (uint16_t)(MEM16(eax + 0x20) + 0x164u); /* 0x00427890: add word ptr [eax + 0x20], 0x164 */
    _flag_k = FK_NARROW(FK_ADD, 16);'''
NEW = '''    { /* OEM 0x00427890: 356 angle units per frame at reference 30 fps. */
      uint16_t gp_old_angle = MEM16(eax + 0x20);
      uint16_t gp_new_angle = gp_loadout_spin_next(eax, gp_old_angle);
      uint16_t gp_step = (uint16_t)(gp_new_angle - gp_old_angle);
      _flag_a = (uint32_t)gp_old_angle << 16; _flag_b = (uint32_t)gp_step << 16;
      _cf = (uint32_t)((uint32_t)(_flag_a + _flag_b) < (uint32_t)_flag_a);
      MEM16(eax + 0x20) = gp_new_angle;
      _flag_k = FK_NARROW(FK_ADD, 16);
    }'''

BRIEF_OLD = """    _flag_a = (uint32_t)(ebx); _flag_b = (uint32_t)(0x164u);
    _cf = (uint32_t)((uint32_t)(_flag_a + _flag_b) < (uint32_t)_flag_a);
    ebx = ebx + 0x164u; /* 0x00427AAE: add ebx, 0x164 */
    _flag_k = FK_ADD;"""
BRIEF_NEW = """    { /* Briefing model uses a separate object and clock from loadout. */
      uint16_t gp_old_angle = LO16(ebx);
      uint16_t gp_new_angle = gp_briefing_spin_next(edx, gp_old_angle);
      uint16_t gp_step = (uint16_t)(gp_new_angle - gp_old_angle);
      _flag_a = ebx; _flag_b = gp_step;
      _cf = (uint32_t)((uint32_t)(_flag_a + _flag_b) < _flag_a);
      ebx += gp_step;
      _flag_k = FK_ADD;
    }"""

def integrate(path: Path):
    source = path.read_text()
    source = source.replace(INCLUDE, '')
    source = source.replace(NEW, OLD).replace(BRIEF_NEW, BRIEF_OLD)
    if source.count(OLD) != 1 or source.count(BRIEF_OLD) != 1 or source.count(HEADER) != 1:
        raise ValueError('Expected unique OEM loadout angle site and include anchor')
    result = source.replace(OLD, NEW).replace(BRIEF_OLD, BRIEF_NEW).replace(HEADER, HEADER + INCLUDE)
    if result != path.read_text():
        path.write_text(result)

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--exe', type=Path, required=True)
    parser.add_argument('--generated', type=Path, default=ROOT/'generated')
    args = parser.parse_args()
    if hashlib.sha256(args.exe.read_bytes()).hexdigest() != OEM_SHA:
        raise ValueError('Unsupported original executable hash')
    integrate(args.generated/'recomp_0025.c')
    print('Verified OEM loadout 0x00427890 and briefing 0x00427AAE; bound elapsed-time updates')

if __name__ == '__main__':
    main()
