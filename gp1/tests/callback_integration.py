#!/usr/bin/env python3
"""Regression: recover the actual omitted OEM callbacks, safely and repeatedly."""
from pathlib import Path
import argparse,json,os,re,sys,tempfile
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'scripts'))
from integrate_callbacks import integrate,REGISTRATIONS,IMMEDIATE_CALLBACK_SITES

def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--exe',type=Path,default=Path(os.environ.get('GP_ORIGINAL_EXE',
        ROOT/'local/oem-disc/GPOLICE.EXE')))
    a=ap.parse_args()
    target=0x43b7c0
    assert f'{{ 0x{target:08X}u, sub_{target:08X} }}' in (ROOT/'generated/recomp_dispatch.c').read_text()
    assert f'RECOMP_ENTER(0x{target:08X}u)' in (ROOT/'generated/recomp_callbacks.c').read_text()
    with tempfile.TemporaryDirectory(prefix='gpolice-callback-test-') as temp:
        d=Path(temp)
        for name in ('recomp_funcs.h','recomp_dispatch.c'):(d/name).write_bytes((ROOT/'generated'/name).read_bytes())
        report=integrate(a.exe,d)
        source=(d/'recomp_callbacks.c').read_text();rows=re.findall(r'\{ 0x([0-9A-F]+)u, (\w+) \}',(d/'recomp_dispatch.c').read_text());addresses=[int(a,16) for a,n in rows]
        assert addresses==sorted(set(addresses))
        for pc,target in REGISTRATIONS:
            assert target in addresses
            assert f'RECOMP_ENTER(0x{target:08X}u)' in source
        for pc,target,call_pc,callee in IMMEDIATE_CALLBACK_SITES:
            assert target in addresses
            assert f'RECOMP_ENTER(0x{target:08X}u)' in source
        assert 'PUSH32(esp, ebx); /* 0x0043B7C0: push ebx */' in source
        assert 'RECOMP_FLAGS_OUT(); esp += 4; RECOMP_RETURN(); /* 0x0043BEF1: ret' in source
        assert 'RECOMP_ICALL' in source and '/* FAILED */' not in source and 'UNIMPLEMENTED' not in source
        first={p.name:p.read_bytes() for p in d.iterdir()};integrate(a.exe,d)
        assert first=={p.name:p.read_bytes() for p in d.iterdir()}
        wrong=d/'wrong.exe';wrong.write_bytes(b'wrong original')
        try:integrate(wrong,d)
        except ValueError:pass
        else:raise AssertionError('Unsupported image was accepted')
        assert all((d/n).read_bytes()==b for n,b in first.items())
        print(json.dumps({'callback_registration_sites':len(REGISTRATIONS)+sum(callee==0x401054 for _,_,_,callee in IMMEDIATE_CALLBACK_SITES),
                          'callback_removal_sites':sum(callee==0x4010dc for _,_,_,callee in IMMEDIATE_CALLBACK_SITES),
                          'dispatch_entries':len(rows),'idempotent':True,'wrong_image_nonmutating':True,'passed':True}))
if __name__=='__main__':main()
