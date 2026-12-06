#!/usr/bin/env python3
"""Add two audio settings to the English OEM Sound Setup, keeping its footer IDs."""
from pathlib import Path
import sys

HEADER = '#include "../src/sound_menu.h"\n'

def patches():
    # Insert after exact instructions. The original callbacks are emitted at
    # several entry points. Validate all copies before writing the source.
    return [
        ('MEM32(0x506E74) = ebx; /* 0x0042D109: mov dword ptr [0x506e74], ebx */',
         'gp_sound_menu_open();', 2),
        ('RECOMP_CALL(sub_0042D008); /* 0x0042D1AB: call 0x42d008 */\n    RECOMP_FLAGS_IN();',
         'eax = gp_sound_menu_hit(0);', 3),
        ('RECOMP_CALL(sub_0042D008); /* 0x0042D598: call 0x42d008 */\n    RECOMP_FLAGS_IN();',
         'eax = gp_sound_menu_hit(1);', 8),
        ('L_0042D243:', 'if (!gp_sound_menu_accept()) goto L_0042DC53;', 4),
        ('L_0042D478:', '''if (MEM8(0x5068F3) == 5 || MEM8(0x5068F3) == GP_SOUND_SCANNER_ROW) {
        MEM8(0x5068F3) = MEM8(0x5068F3) == 5 ? GP_SOUND_SCANNER_ROW : GP_SOUND_REMASTER_ROW;
        goto L_0042D49D;
    }''', 5),
        ('L_0042D508:', '''if (MEM8(0x5068F3) == GP_SOUND_SCANNER_ROW || MEM8(0x5068F3) == GP_SOUND_REMASTER_ROW) {
        MEM8(0x5068F3) = MEM8(0x5068F3) == GP_SOUND_SCANNER_ROW ? 5 : GP_SOUND_SCANNER_ROW;
        goto L_0042D52A;
    }
    if (MEM8(0x5068F3) == 6 || MEM8(0x5068F3) == 7) {
        MEM8(0x5068F3) = GP_SOUND_REMASTER_ROW;
        goto L_0042D52A;
    }''', 7),
        ('MEM32(0x506E70) = esi; /* 0x0042D5F6: mov dword ptr [0x506e70], esi */',
         'if (eax == GP_SOUND_SCANNER_ROW || eax == GP_SOUND_REMASTER_ROW) eax = 3; /* Reuse the reverb row input. */', 9),
        ('L_0042D970:', '''if (MEM32(0x506E68) == GP_SOUND_SCANNER_ROW || MEM32(0x506E68) == GP_SOUND_REMASTER_ROW) {
        gp_sound_menu_toggle(MEM32(0x506E68));
        goto L_0042D98A;
    }''', 10),
        ('L_0042E100:', '''RECOMP_REGS_OUT();
    gp_sound_menu_draw((int16_t)MEM16(ebp + 0x72), (int16_t)esi);
    RECOMP_REGS_IN();''', 7),
    ]

def layout_patches():
    # Both footer words and all original row labels can be drawn from multiple
    # entry points. Adjust their positions after the lifted coordinate calculation.
    return [
        ('MEM16(0x5068E4) = (uint16_t)(LO16(eax)); /* 0x0042DE46: mov word ptr [0x5068e4], ax */',
         'gp_sound_menu_panel();', 2),
        ('SET_LO16(eax, MEM16(0x5068E2)); /* 0x0042DE6F: mov ax, word ptr [0x5068e2] */',
         'SET_LO16(eax, LO16(eax) + GP_SOUND_VALUE_SHIFT);', 2),
        *[(f'eax = eax - 0xAu; /* 0x00{pc}: sub eax, 0xa */',
           'eax += GP_SOUND_LABEL_X - (210 + GP_SOUND_VALUE_SHIFT);', count)
          for pc, count in [('42E05F', 7), ('42E0D7', 7), ('42E254', 17)]],
        ('eax = eax - 0x19u; /* 0x0042E10B: sub eax, 0x19 */',
         'eax += GP_SOUND_LABEL_X - (195 + GP_SOUND_VALUE_SHIFT);', 7),
        ('eax = eax + 0xC8u; /* 0x0042E166: add eax, 0xc8 */',
         'eax += GP_SOUND_OK_X - (420 + GP_SOUND_VALUE_SHIFT);', 8),
        *[(f'edx = edx + 0xEu; /* 0x00{pc}: add edx, 0xe */',
           'edx += GP_SOUND_FOOTER_Y - 342;', count)
          for pc, count in [('42E10E', 7), ('42E16B', 8)]],
    ]

def integrate(directory):
    paths = [directory/f'recomp_{part:04}.c' for part in (27, 28)]
    originals = {p: p.read_text() for p in paths}
    files = {p: s.replace(HEADER, '') for p, s in originals.items()}
    for marker, addition, count in patches() + layout_patches():
        patched = marker + '\n    ' + addition
        files = {p: s.replace(patched, marker) for p, s in files.items()}
        actual = sum(s.count(marker) for s in files.values())
        if actual != count:
            raise ValueError(f'{marker}: expected {count} OEM copies, got {actual}')
        files = {p: s.replace(marker, patched) for p, s in files.items()}
    header = '#include "recomp_types.h"\n'
    for p, s in files.items():
        if s.count(header) != 1:
            raise ValueError('Missing register header')
        files[p] = s.replace(header, header + HEADER)
    for p, s in files.items():
        if s != originals[p]:
            p.write_text(s)

if __name__ == '__main__':
    integrate(Path(sys.argv[1]))
