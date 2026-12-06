#!/usr/bin/env python3
"""Guarded direct renderer engine entry points, inactive by default.

Supported native primitives consume original engine data directly. The
explicit diagnostic session owns backend selection, state and frames; missing
operations stop rather than re-entering a legacy graphics path.
"""
import argparse
import hashlib
import json
from pathlib import Path
import re

ROOT=Path(__file__).resolve().parents[1]
MANIFEST=ROOT/'src/render/oem-seams.json'
PATTERN=re.compile(r'^void sub_([0-9A-F]+)\(void\) \{.*?^\}',re.M|re.S)
INCLUDE=''.join(f'#include "../src/render/{name}.h"\n' for name in ('engine_geometry','engine_texture','engine_lines','engine_line_variants','native_session','frontend_background','movie_frame','engine_rect','engine_tinted_sprite','engine_polygon_variants','engine_aux_primitives','engine_quad_family','engine_scaled_entry','engine_aux_triangle','engine_general_polygon'))
MOVIE_ENTRIES={0x4abe5c,0x4ac528,0x4d8920,0x4d8b28}
IMAGE_ENTRIES={0x4a62e0,0x4a6338,0x4a63ac,0x4a6434,0x4a64cc,0x4a6558,0x4a6614,0x4a6900,0x4a7168}
MOVIE_INPUT_ORIGINAL="if (TEST_NZ(_flag_a, _flag_b)) goto L_004D879F; /* 0x004D8794:"
MOVIE_INPUT_NATIVE="if (gp_native_movie_active() || TEST_NZ(_flag_a, _flag_b)) goto L_004D879F; /* 0x004D8794:"
SESSION_ENTRIES={0x469eb8,0x493ccc,0x494068,0x4949d4,0x494a18,0x494d84,0x494dc0,0x494e00,0x4a0524,0x4a1e10,0x4a1e50,0x4a202c,0x4afab0,0x4afb94,0x4afdbc,0x4afd68,0x4b0184,0x4b02a4,0x4b03bc,0x4b0868,0x4f7c20,0x4f7c26}


def raw_hook(address):
    if address==0x4d8780:return '' # Input ownership check is integrated inside this preserved decoder.
    if address in MOVIE_ENTRIES:
        return f'    {{ uint32_t native_result; if (gp_native_movie_entry(0x{address:08X}u, eax, edx, &native_result)) {{ eax=native_result; esp += 4; RECOMP_RETURN(); }} }}\n'
    if address in IMAGE_ENTRIES:
        cleanup=20 if address==0x4a6900 else 8 if address==0x4a7168 else 4
        return f'    {{ uint32_t native_result; if (gp_frontend_image_entry(0x{address:08X}u, eax, edx, ebx, ecx, esp, &native_result)) {{ eax=native_result; esp += {cleanup}; RECOMP_RETURN(); }} }}\n'

    if address==0x469f04:return '' # Mission dimensions are selected at the two original caller sites.
    if address in SESSION_ENTRIES:
        return f'    {{ uint32_t native_result; if (gp_native_session_entry(0x{address:08X}u, eax, edx, ebx, ecx, &native_result)) {{ eax=native_result; esp += {28 if address==0x4a0524 else 4}; RECOMP_RETURN(); }} }}\n'
    if address==0x493d28:return '' # Complete original installer is hash-pinned.
    if address in (0x4d54a0,0x4d54f4):return '' # Audited original traversal; dispatches native line callback.
    if address==0x49c2b8:return '' # Original intentional no-operation: a single RET.
    if address in (0x495274,0x495ca8):
        return f'    if (gp_native_line_entry(eax, edx, ebx, ecx, esp, {int(address==0x495ca8)})) {{ esp += 20; RECOMP_RETURN(); }}\n'
    if address in (0x495020,0x495568,0x4958a0,0x4960bc):
        return f'    if (gp_native_line_variant_entry(0x{address:08X}u, eax, edx, ebx, ecx, esp)) {{ esp += {12 if address in (0x495020,0x4958a0) else 32}; RECOMP_RETURN(); }}\n'
    if address==0x496c30:
        return '    if (gp_native_engine_flat_face(eax)) { esp += 4; RECOMP_RETURN(); }\n'
    if address in (0x496530,0x4968ac,0x497368,0x49777c,0x497bac,0x497fd4):
        return f'    if (gp_native_polygon_variant_entry(0x{address:08X}u, eax)) {{ esp += 4; RECOMP_RETURN(); }}\n'
    if address==0x49fd04:
        return '    if (gp_native_rectangle_entry(eax, edx, ebx, ecx, esp)) { esp += 20; RECOMP_RETURN(); }\n'
    if address in (0x498430,0x49a668):
        return f'    if (gp_native_engine_textured_face(eax, edx, {int(address==0x49a668)})) {{ esp += 4; RECOMP_RETURN(); }}\n'
    if address==0x496fc4:
        return '    if (gp_native_engine_flat_alpha(eax)) { esp += 4; RECOMP_RETURN(); }\n'
    if address in (0x498440,0x49a678):
        return f'    if (gp_native_engine_textured_alpha(eax, edx, {int(address==0x49a678)})) {{ esp += 4; RECOMP_RETURN(); }}\n'
    if address in (0x499138,0x499608,0x49b5e4,0x49b5f4):
        return f'    if (gp_native_textured_variant_entry(0x{address:08X}u, eax)) {{ esp += 4; RECOMP_RETURN(); }}\n'
    if address in (0x49d0b4,0x49da44):
        return f'    if (gp_native_scaled_entry(0x{address:08X}u, eax, edx, ebx, ecx, esp)) {{ esp += {28 if address==0x49d0b4 else 40}; RECOMP_RETURN(); }}\n'
    if address==0x49fa10:
        return '    if (gp_native_aux_triangle_entry(eax, edx, ebx, ecx, esp)) { esp += 52; RECOMP_RETURN(); }\n'
    if address==0x49f330:
        return '    if (gp_native_general_polygon_entry(eax)) { esp += 4; RECOMP_RETURN(); }\n'
    if address==0x49e9f0:
        return '    if (gp_native_engine_sprite(eax, edx, ebx, ecx, esp)) { esp += 40; RECOMP_RETURN(); }\n'
    if address==0x49c778:
        return '    if (gp_native_engine_flagged_sprite(eax, edx, ebx, ecx, esp)) { esp += 20; RECOMP_RETURN(); }\n'
    if address==0x49e480:
        return '    if (gp_native_tinted_sprite_entry(eax, edx, ebx, ecx, esp)) { esp += 32; RECOMP_RETURN(); }\n'
    if address==0x49c2d4:
        return '    if (gp_native_direct_quad_entry(eax, edx, ebx, ecx, esp)) { esp += 20; RECOMP_RETURN(); }\n'
    if address in (0x49efc8,0x4a00cc):
        return f'    if (gp_native_aux_primitive_entry(0x{address:08X}u, eax, edx, ebx, ecx, esp)) {{ esp += {16 if address==0x49efc8 else 36}; RECOMP_RETURN(); }}\n'
    if address==0x4a1cb4:
        return '    if (gp_native_engine_register_texture(eax, edx)) { esp += 4; RECOMP_RETURN(); }\n'
    return f'    gp_native_engine_require_primitive(0x{address:08X}u);\n'


def hook(address):
    prefix=''
    if address not in SESSION_ENTRIES|MOVIE_ENTRIES|(IMAGE_ENTRIES-{0x4a6900,0x4a7168}) and address not in (0x469f04,0x493d28,0x49c2b8,0x4a1cb4,0x4d8780):
        prefix=f'    gp_native_session_require_frame(0x{address:08X}u);\n'
    return prefix+raw_hook(address)


def integrate(exe,directory,check=False):
    manifest=json.loads(MANIFEST.read_text())
    if hashlib.sha256(Path(exe).read_bytes()).hexdigest()!=manifest['original_sha256']:
        raise ValueError('Unsupported original executable hash')
    expected={int(address,16):sha for address,sha in {**manifest['primitive_entry_source_sha256'],**manifest['resource_entry_source_sha256'],**manifest['session_entry_source_sha256'],**manifest['movie_entry_source_sha256']}.items()}
    aliases={int(address,16):item for address,item in manifest['inline_aliases'].items()}
    counts={address:0 for address in expected};alias_counts={address:0 for address in aliases};planned=[]
    mode_sites={0x46a1b6:0,0x46a349:0}
    mode_events={0x42848e:0,0x457e33:0}
    for path in sorted(Path(directory).glob('recomp_*.c')):
        old=path.read_text(); pieces=[];last=0;found=False
        for match in PATTERN.finditer(old):
            address=int(match[1],16);source=match[0]
            contained={int(x,16) for x in re.findall(r'^L_([0-9A-F]+):',source,re.M)}&expected.keys()-{address}
            if contained and (address not in aliases or contained!={int(x,16) for x in aliases[address]['entries']}):
                raise ValueError(f'Unknown inline renderer alias:0x{address:08X}')
            if address not in expected and address not in aliases:continue
            original=source
            for site in mode_sites:
                original=original.replace(f'    gp_native_session_dimensions(&eax, &edx, 0x{site:08x});\n','')
            for site in mode_events:
                original=original.replace(f'    gp_native_session_mode_event(0x{site:08x},eax);\n','')
            if address in expected:
                entry=f'    RECOMP_ENTER(0x{address:08X}u);\n    RECOMP_REGS_LOCALS\n';insertion=hook(address)
                previous=f'    gp_native_session_require_frame(0x{address:08X}u);\n    gp_native_engine_require_primitive(0x{address:08X}u);\n'
                original=original.replace(entry+previous,entry)
                original=original.replace(entry+insertion,entry)
                if address==0x469f04:
                    original=original.replace(entry+'    gp_native_session_dimensions(&eax, &edx);\n',entry)
                    original=original.replace(entry+'    gp_native_session_dimensions(&eax, &edx, MEM32(esp));\n',entry)
                if address==0x4d8780:original=original.replace(MOVIE_INPUT_NATIVE,MOVIE_INPUT_ORIGINAL)
            for target in contained:
                label=f'L_{target:08X}:\n';original=original.replace(label+hook(target),label)
            normalized=original.replace('edx = gp_projection_adjust_focal(eax); /* 0x00469F5B:', 'edx = eax; /* 0x00469F5B:')
            sha=expected[address] if address in expected else aliases[address]['source_sha256']
            if hashlib.sha256(normalized.encode()).hexdigest()!=sha:
                raise ValueError(f'Unknown original renderer function expansion:0x{address:08X}')
            new=original
            if address in expected:
                if original.count(entry)!=1:raise ValueError('Missing renderer entry marker')
                new=new.replace(entry,entry+insertion);counts[address]+=1
            for target in contained:
                label=f'L_{target:08X}:\n'
                if original.count(label)!=1:raise ValueError('Missing renderer inline label')
                new=new.replace(label,label+hook(target))
            if address==0x4d8780:
                if new.count(MOVIE_INPUT_ORIGINAL)!=1:raise ValueError('Unknown original movie input ownership check')
                new=new.replace(MOVIE_INPUT_ORIGINAL,MOVIE_INPUT_NATIVE)
            if address in aliases:alias_counts[address]+=1
            pieces.extend([old[last:match.start()],new]);last=match.end();found=True
        if not found and not any(f'0x{site:08X}: call 0x469f04' in old for site in mode_sites) and not any(f'0x{site:08X}: call 0x46afcc' in old for site in mode_events):continue
        new=''.join(pieces)+old[last:];new=re.sub(r'^#include "../src/render/(?:engine_geometry|engine_texture|engine_lines|engine_line_variants|native_session|frontend_background|movie_frame|engine_rect|engine_tinted_sprite|engine_polygon_variants|engine_aux_primitives|engine_quad_family|engine_scaled_entry|engine_aux_triangle|engine_general_polygon)\.h"\n','',new,flags=re.M)
        for site in mode_sites:
            needle=f'    RECOMP_CALL(sub_00469F04); /* 0x{site:08X}: call 0x469f04 */\n'
            insertion=f'    gp_native_session_dimensions(&eax, &edx, 0x{site:08x});\n'
            new=new.replace(insertion+needle,needle)
            mode_sites[site]+=new.count(needle)
            new=new.replace(needle,insertion+needle)
        for site in mode_events:
            needle=f'    RECOMP_CALL(sub_0046AFCC); /* 0x{site:08X}: call 0x46afcc */\n'
            insertion=f'    gp_native_session_mode_event(0x{site:08x},eax);\n'
            new=new.replace(insertion+needle,needle)
            mode_events[site]+=new.count(needle)
            new=new.replace(needle,insertion+needle)
        header='#include "recomp_types.h"\n'
        if new.count(header)!=1:raise ValueError('Unknown generated register header')
        new=new.replace(header,header+INCLUDE)
        if new!=old:planned.append((path,new))
    if any(count!=1 for count in [*counts.values(),*alias_counts.values()]):raise ValueError('Missing or repeated native renderer entry/alias')
    if mode_sites!={0x46a1b6:5,0x46a349:1}:raise ValueError('Missing or repeated mission dimension caller sites')
    if mode_events!={0x42848e:1,0x457e33:36}:raise ValueError('Missing or repeated original mode ownership sites')
    if not check:
        for path,source in planned:path.write_text(source)
    return {'implemented_entries':manifest['implemented'],'explicit_unsupported_entries':len(manifest['primitive_entry_source_sha256'])-len(manifest['implemented']),
            'resource_entries':list(manifest['resource_entry_source_sha256']),'inline_aliases':manifest['inline_aliases'],
            'files_to_update' if check else 'files_updated':len(planned),'runtime_code_patching':False,
            'automatic_engine_activation':False,'movie_entries':len(MOVIE_ENTRIES),'image_entries':len(IMAGE_ENTRIES),'diagnostic_session_entry_count':len(SESSION_ENTRIES),'original_sha256':manifest['original_sha256']}


def main():
    ap=argparse.ArgumentParser(description=__doc__);ap.add_argument('--exe',type=Path,required=True)
    ap.add_argument('--generated',type=Path,default=ROOT/'generated');ap.add_argument('--check',action='store_true');ap.add_argument('--report',type=Path)
    args=ap.parse_args();report=integrate(args.exe,args.generated,args.check)
    if args.report:args.report.write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))


if __name__=='__main__':main()
