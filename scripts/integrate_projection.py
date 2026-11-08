#!/usr/bin/env python3
"""Integrate native Hor+ at the original focal input, before camera construction."""
import argparse
import hashlib
import json
from pathlib import Path
import struct

ROOT=Path(__file__).resolve().parents[1]
SHA='7bfd6236c0f6fd04103b3f7d85427598a2a9cce2e67cb205bbc3beca4d099c25'
INCLUDE='#include "../src/projection.h"\n'
OLD='    edx = eax; /* 0x00469F5B: mov edx, eax */'
NEW='    edx = gp_projection_adjust_focal(eax); /* 0x00469F5B: mov edx, eax */'
CONTEXT=bytes.fromhex('89c2b800000800e8a9860200')

def verify(exe):
    raw=Path(exe).read_bytes()
    if hashlib.sha256(raw).hexdigest()!=SHA:raise ValueError('Unsupported OEM executable')
    # Check the entire original focal transfer/arena argument/camera call using
    # file-backed sections. No virtual-address equality or host pointer casts.
    pe=struct.unpack_from('<I',raw,0x3c)[0];sections=struct.unpack_from('<H',raw,pe+6)[0]
    optional=struct.unpack_from('<H',raw,pe+20)[0];table=pe+24+optional;rva=0x69f5b
    for i in range(sections):
        at=table+40*i;va,size,offset=struct.unpack_from('<III',raw,at+12)
        if va<=rva and rva+len(CONTEXT)<=va+size:
            if raw[offset+rva-va:offset+rva-va+len(CONTEXT)]!=CONTEXT:break
            return
    raise ValueError('Original focal/camera call context does not match')

def integrate(exe,directory,check=False):
    verify(exe);files={p:p.read_text() for p in sorted(Path(directory).glob('recomp_*.c'))}
    if not files:raise ValueError('No generated sources')
    cleaned={p:s.replace(NEW,OLD).replace(INCLUDE,'') for p,s in files.items()}
    if any('gp_projection_' in s for s in cleaned.values()):raise ValueError('Partial or unknown projection integration')
    count=sum(s.count(OLD) for s in cleaned.values())
    markers=sum(s.count('/* 0x00469F5B:') for s in cleaned.values())
    if count!=6 or markers!=6:raise ValueError(f'Focal input requires6 complete aliases; found {count}/{markers}')
    planned={}
    for p,s in cleaned.items():
        if OLD not in s:continue
        header='#include "recomp_types.h"\n'
        if s.count(header)!=1:raise ValueError('Missing unique register header')
        planned[p]=s.replace(OLD,NEW).replace(header,header+INCLUDE)
    changed=sum(files[p]!=s for p,s in planned.items())
    if not check:
        for p,s in planned.items():
            if files[p]!=s:p.write_text(s)
    return {'original_sha256':SHA,'site':'0x00469f5b','copies':count,'changed_files':changed,'check_only':check}

def main():
    ap=argparse.ArgumentParser(description=__doc__);ap.add_argument('--exe',type=Path,required=True)
    ap.add_argument('--generated',type=Path,default=ROOT/'generated');ap.add_argument('--check',action='store_true')
    ap.add_argument('--report',type=Path);args=ap.parse_args();result=integrate(args.exe,args.generated,args.check)
    if args.report:args.report.write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps(result,indent=2))
if __name__=='__main__':main()
