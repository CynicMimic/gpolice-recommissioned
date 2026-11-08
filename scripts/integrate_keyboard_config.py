#!/usr/bin/env python3
"""Apply optional native keyboard configuration after the OEM CFG reader."""
import argparse
import hashlib
import json
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
SHA='7bfd6236c0f6fd04103b3f7d85427598a2a9cce2e67cb205bbc3beca4d099c25'
OLD='    RECOMP_CALL(sub_0041D9D4); /* 0x00424D76: call 0x41d9d4 */'
NEW=OLD+'\n    gp_keyboard_config_loaded();'
HEADER='#include "recomp_types.h"\n'
INCLUDE='#include "../src/keyboard_config.h"\n'
def integrate(directory):
    files={p:p.read_text().replace(NEW,OLD) for p in sorted(directory.glob('recomp_*.c'))}
    if sum(s.count(OLD) for s in files.values())!=1:raise ValueError('Expected exactly one OEM config-load seam424D76')
    prepared={}
    for p,s in files.items():
        if OLD not in s:continue
        s=s.replace(INCLUDE,'')
        if s.count(HEADER)!=1:raise ValueError('Missing unique register header: '+p.name)
        prepared[p]=s.replace(HEADER,HEADER+INCLUDE).replace(OLD,NEW)
    for p,s in prepared.items():
        if s!=p.read_text():p.write_text(s)
    return {'marker':OLD.strip(),'copies':1}
def main():
    ap=argparse.ArgumentParser(description=__doc__);ap.add_argument('--exe',type=Path,required=True)
    ap.add_argument('--generated',type=Path,default=ROOT/'generated')
    ap.add_argument('--report',type=Path,default=ROOT/'evidence/keyboard-config-integration.json');a=ap.parse_args()
    if hashlib.sha256(a.exe.read_bytes()).hexdigest()!=SHA:raise ValueError('Unsupported original OEM executable')
    result=integrate(a.generated);a.report.write_text(json.dumps({'original_sha256':SHA,'hook':result},indent=2)+'\n')
    print('Verified native keyboard config integration: 1 seam, 1 copy')
if __name__=='__main__':main()
