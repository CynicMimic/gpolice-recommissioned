#!/usr/bin/env python3
"""Pin player-shadow update, enqueue and resolved shape draw callsites.

This edits only generated source, after the renderer integrator. It never
rewrites an OEM binary or an original SHP resource. Idempotent on the pinned
v1.19.2 lift; an unknown callsite fails before any file is written.
"""
import argparse
import hashlib
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]
EXE_SHA='7bfd6236c0f6fd04103b3f7d85427598a2a9cce2e67cb205bbc3beca4d099c25'
INCLUDE='#include "../src/render/shadows/native_shadow_live.h"\n'
SITES={
    'recomp_0040.c':(
        ('    RECOMP_CALL(sub_00449E54); /* 0x00440CDF: call 0x449e54 */\n'
         '    RECOMP_FLAGS_IN();\n',
         '    RECOMP_CALL(sub_00449E54); /* 0x00440CDF: call 0x449e54 */\n'
         '    RECOMP_FLAGS_IN();\n'
         '    gp_native_shadow_live_update(esi);\n'),
    ),
    'recomp_0077.c':(
        ('L_0047A2D8:\n'
         '    eax = ecx; /* 0x0047A2D8: mov eax, ecx */\n',
         'L_0047A2D8:\n'
         '    gp_native_shadow_caster_created(ecx);\n'
         '    eax = ecx; /* 0x0047A2D8: mov eax, ecx */\n'),
        ('L_0047A2E4:\n'
         '    PUSH32(esp, edx); /* 0x0047A2E4: push edx */\n',
         'L_0047A2E4:\n'
         '    gp_native_shadow_caster_destroyed(eax);\n'
         '    PUSH32(esp, edx); /* 0x0047A2E4: push edx */\n'),
        ('    RECOMP_CALL(sub_0048F6F8); /* 0x0047A51C: call 0x48f6f8 */\n'
         '    RECOMP_FLAGS_IN();\n',
         '    gp_native_shadow_live_queue_begin(eax);\n'
         '    RECOMP_CALL(sub_0048F6F8); /* 0x0047A51C: call 0x48f6f8 */\n'
         '    RECOMP_FLAGS_IN();\n'
         '    gp_native_shadow_live_queue_end();\n'),
        ('    RECOMP_CALL(sub_0048FF4C); /* 0x0047A526: call 0x48ff4c */\n'
         '    RECOMP_FLAGS_IN();\n',
         '    gp_native_shadow_live_queue_begin(eax);\n'
         '    RECOMP_CALL(sub_0048FF4C); /* 0x0047A526: call 0x48ff4c */\n'
         '    RECOMP_FLAGS_IN();\n'
         '    gp_native_shadow_live_queue_end();\n'),
    ),
    'recomp_0050.c':(
        ('L_00458A44:\n'
         '    SET_HI8(ecx, MEM8(0x5324AD)); /* 0x00458A44: mov ch, byte ptr [0x5324ad] */\n',
         'L_00458A44:\n'
         '    gp_native_shadow_live_world_complete();\n'
         '    SET_HI8(ecx, MEM8(0x5324AD)); /* 0x00458A44: mov ch, byte ptr [0x5324ad] */\n',36),
        # Cockpit shadows (docs/SHADOWS.md#cockpit-shadows) bracket the original
        # cockpit draw, around the camera tools' free-camera guard.
        ('    if (!gp_camera_tools_hide_cockpit()) {\n'
         '    RECOMP_CALL(sub_00450400); /* 0x00458A85: call 0x450400 */\n'
         '    } else { RECOMP_FLAGS_OUT(); }\n',
         '    gp_native_shadow_live_cockpit_begin();\n'
         '    if (!gp_camera_tools_hide_cockpit()) {\n'
         '    RECOMP_CALL(sub_00450400); /* 0x00458A85: call 0x450400 */\n'
         '    } else { RECOMP_FLAGS_OUT(); }\n'
         '    gp_native_shadow_live_cockpit_finish();\n',36),
    ),
}
# Seven lifted queue-drain copies have two shape paths each; five direct
# copies share the third path. All retain original setup/unlock side effects.
SITES['recomp_0090.c']=tuple(
    (f'    RECOMP_CALL(sub_00487988); /* 0x{site}: call 0x487988 */\n'
     '    RECOMP_FLAGS_IN();\n',
     '    gp_native_shadow_live_draw_begin(eax);\n'
     f'    RECOMP_CALL(sub_00487988); /* 0x{site}: call 0x487988 */\n'
     '    RECOMP_FLAGS_IN();\n'
     '    gp_native_shadow_live_draw_end();\n',count)
    for site,count in [('0048FBBE',7),('0048FBDC',7),('004901C0',5)])
# Debris has a separate single-polygon renderer; capture its exact queued pose
# and ownership too. Its resource is already resolved at this callsite.
SITES['recomp_0090.c'] += ((
    '    RECOMP_CALL(sub_0048E6C4); /* 0x0048FB35: call 0x48e6c4 */\n'
    '    RECOMP_FLAGS_IN();\n',
    '    gp_native_shadow_live_draw_begin(eax);\n'
    '    RECOMP_CALL(sub_0048E6C4); /* 0x0048FB35: call 0x48e6c4 */\n'
    '    RECOMP_FLAGS_IN();\n'
    '    gp_native_shadow_live_draw_end();\n',7),)
def integrate(exe,directory,check=False):
    if hashlib.sha256(Path(exe).read_bytes()).hexdigest()!=EXE_SHA:
        raise ValueError('Unsupported original executable hash')
    changes=[]
    for name,sites in SITES.items():
        path=Path(directory)/name
        source=path.read_text()
        new=source
        for site in sites:
            original,replacement=site[:2]
            count=site[2] if len(site)==3 else 1
            if new.count(replacement)==count:
                continue
            if new.count(original)!=count:
                raise ValueError(f'Unknown or duplicated original shadow callsite in {name}')
            new=new.replace(original,replacement,count)
        if INCLUDE not in new:
            marker='#include "recomp_types.h"\n'
            if new.count(marker)!=1:raise ValueError(f'Unknown generated header in {name}')
            new=new.replace(marker,marker+INCLUDE,1)
        if new!=source:changes.append((path,new))
    if not check:
        for path,new in changes:path.write_text(new)
    return len(changes)
def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--exe',required=True)
    parser.add_argument('--directory',type=Path,default=ROOT/'generated')
    parser.add_argument('--check',action='store_true')
    args=parser.parse_args()
    print(f'native shadow source files {integrate(args.exe,args.directory,args.check)} changed')
if __name__=='__main__':main()
