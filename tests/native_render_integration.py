#!/usr/bin/env python3
"""Non-mutating guards and idempotence for direct native renderer hooks."""
import argparse
from pathlib import Path
import hashlib
import json
import sys
import tempfile
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'scripts'))
import integrate_native_render as integration


def main():
    ap=argparse.ArgumentParser();ap.add_argument('--exe',type=Path,required=True);args=ap.parse_args()
    manifest=json.loads(integration.MANIFEST.read_text());addresses={int(a,16) for a in {**manifest['primitive_entry_source_sha256'],**manifest['resource_entry_source_sha256'],**manifest['session_entry_source_sha256'],**manifest['movie_entry_source_sha256']}}
    aliases={int(x,16) for x in manifest['inline_aliases']}
    checks={}
    with tempfile.TemporaryDirectory(prefix='gp-native-render-hooks-') as tmp:
        directory=Path(tmp)
        for path in (ROOT/'generated').glob('recomp_*.c'):
            source=path.read_text()
            if any(f'RECOMP_ENTER(0x{a:08X}u)' in source for a in addresses|aliases):
                for a in addresses:source=source.replace(integration.hook(a),'')
                (directory/path.name).write_text(source)
        def state():return {p.name:(hashlib.sha256(p.read_bytes()).hexdigest(),p.stat().st_mtime_ns) for p in directory.glob('*.c')}
        before=state();report=integration.integrate(args.exe,directory,True);checks['dry_run_nonmutating']=state()==before and report['files_to_update']>0
        integration.integrate(args.exe,directory);after=state();report=integration.integrate(args.exe,directory)
        checks['idempotent_no_write']=state()==after and report['files_updated']==0
        checks['supported_and_remaining_explicit']=report['implemented_entries']==manifest['implemented'] and len(report['implemented_entries'])==45 and report['explicit_unsupported_entries']==0 and report['diagnostic_session_entry_count']==22 and report['resource_entries']==['0x004A1CB4']
        checks['all_inline_aliases_covered']=len(report['inline_aliases'])==3 and all(
            f'L_{int(target,16):08X}:\n'+integration.hook(int(target,16)) in next(p.read_text() for p in directory.glob('*.c') if f'RECOMP_ENTER({alias}u)' in p.read_text())
            for alias,item in manifest['inline_aliases'].items() for target in item['entries'])
        decoder_file=next(p for p in directory.glob('*.c') if 'RECOMP_ENTER(0x004D8780u)' in p.read_text())
        decoder=next(m[0] for m in integration.PATTERN.finditer(decoder_file.read_text()) if int(m[1],16)==0x4d8780)
        normalized=decoder.replace(integration.MOVIE_INPUT_NATIVE,integration.MOVIE_INPUT_ORIGINAL)
        checks['original_movie_codec_preserved']=decoder.count(integration.MOVIE_INPUT_NATIVE)==1 and hashlib.sha256(normalized.encode()).hexdigest()==manifest['movie_entry_source_sha256']['0x004D8780']
        checks['image_resource_lifetime_outside_frames']=all('require_frame' not in integration.hook(a) for a in integration.IMAGE_ENTRIES-{0x4a6900,0x4a7168}) and all('require_frame' in integration.hook(a) for a in (0x4a6900,0x4a7168))
        saved_decoder=decoder_file.read_text();decoder_file.write_text(saved_decoder.replace(integration.MOVIE_INPUT_NATIVE,'if (1) goto L_004D879F; /* 0x004D8794:',1));before=state()
        try:integration.integrate(args.exe,directory)
        except ValueError:checks['unknown_movie_input_guard_nonmutating']=state()==before
        else:checks['unknown_movie_input_guard_nonmutating']=False
        decoder_file.write_text(saved_decoder)
        alias_file=next(p for p in directory.glob('*.c') if 'RECOMP_ENTER(0x00469EE4u)' in p.read_text())
        accepted=alias_file.read_text();alias_file.write_text(accepted.replace('L_004B0868:', 'L_004B0869:',1));before=state()
        try:integration.integrate(args.exe,directory)
        except ValueError:checks['missing_inline_alias_nonmutating']=state()==before
        else:checks['missing_inline_alias_nonmutating']=False
        alias_file.write_text(accepted)
        path=next(p for p in directory.glob('*.c') if 'RECOMP_ENTER(0x00496C30u)' in p.read_text())
        path.write_text(path.read_text().replace('RECOMP_ENTER(0x00496C30u)','RECOMP_ENTER(0x00496C31u)',1));before=state()
        try:integration.integrate(args.exe,directory)
        except ValueError:checks['unknown_function_nonmutating']=state()==before
        else:checks['unknown_function_nonmutating']=False
        wrong=directory/'wrong.exe';wrong.write_bytes(b'wrong executable')
        try:integration.integrate(wrong,directory)
        except ValueError:checks['wrong_executable_nonmutating']=state()==before
        else:checks['wrong_executable_nonmutating']=False
    assert all(checks.values()),checks
    print(json.dumps({'passed':True,'checks':checks,'primitive_entries':len(addresses)},indent=2))


if __name__=='__main__':main()
