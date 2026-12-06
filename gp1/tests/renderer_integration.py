#!/usr/bin/env python3
"""Guard and idempotence tests using an isolated generated-source fixture."""
import argparse, hashlib, json, pathlib, sys, tempfile
ROOT=pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'scripts'))
import integrate_renderer as integration


def main():
    ap=argparse.ArgumentParser();ap.add_argument('--exe',required=True);ap.add_argument('--out',type=pathlib.Path,required=True);a=ap.parse_args();a.out.mkdir(parents=True,exist_ok=True)
    changes=integration.replacements(a.exe);results={}
    with tempfile.TemporaryDirectory(prefix='gpolice-renderer-integration-') as tmp:
        fixture=pathlib.Path(tmp)
        for path in (ROOT/'generated').glob('recomp_*.c'):
            source=path.read_text()
            if any(f'/* 0x{va:08X}:' in source for va in changes):
                # The live tree may already be integrated; create a pristine
                # fixture without editing the shared generated tree.
                for old,new in changes.values():source=source.replace(new,old)
                (fixture/path.name).write_text(source)
        files=sorted(fixture.glob('*.c'))
        def state():return {p.name:(hashlib.sha256(p.read_bytes()).hexdigest(),p.stat().st_mtime_ns) for p in files}
        initial=state();dry=integration.integrate(a.exe,fixture,True)
        results['dry_run_read_only']=state()==initial
        first=integration.integrate(a.exe,fixture);after=state();second=integration.integrate(a.exe,fixture)
        results['pristine_apply']=first['files_updated']==len(files) and first['instruction_sites']==116 and first['generated_copies']==605
        results['idempotent_no_writes']=second['files_updated']==0 and state()==after
        results['comparison_no_writes']=integration.integrate(a.exe,fixture,True)['files_to_update']==0 and state()==after
        # Restore all but the last file to old expansions, corrupt the last
        # file, and prove earlier candidates have not changed when it refuses.
        for p in files:
            source=p.read_text()
            for old,new in changes.values():source=source.replace(new,old)
            p.write_text(source)
        last=files[-1];source=last.read_text()
        old=next(old for old,new in changes.values() if old in source)
        last.write_text(source.replace(old,old.replace('    ','   ',1),1))
        before=state()
        try:integration.integrate(a.exe,fixture)
        except ValueError as error:results['unknown_expansion_refused_before_writes']='Unrecognized generated expansion' in str(error) and state()==before
        else:results['unknown_expansion_refused_before_writes']=False
        bad=fixture/'unsupported.exe';raw=bytearray(pathlib.Path(a.exe).read_bytes());raw[-1]^=1;bad.write_bytes(raw)
        try:integration.integrate(bad,fixture)
        except ValueError as error:results['unknown_binary_refused_before_writes']='Unsupported original executable hash' in str(error) and state()==before
        else:results['unknown_binary_refused_before_writes']=False
    report={'passed':all(results.values()),'checks':results,'pristine_integration':first}
    (a.out/'results.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({'passed':report['passed'],'checks':results},indent=2));return not report['passed']


if __name__=='__main__':sys.exit(main())
