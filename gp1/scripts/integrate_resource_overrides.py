#!/usr/bin/env python3
"""Bind C036 replacement to the OEM completed, pre-relocation resource load."""
import argparse
import hashlib
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
SHA='7bfd6236c0f6fd04103b3f7d85427598a2a9cce2e67cb205bbc3beca4d099c25'
ANCHOR='    edi = MEM32(ebp + 0x6A); /* 0x0047FAE6: mov edi, dword ptr [ebp + 0x6a] */'
HOOK='    gp_resource_overrides_loaded(ebp + 0x5Au, MEM32(ecx));\n'
HEADER='#include "recomp_types.h"\n'
INCLUDE='#include "../src/resource_overrides.h"\n'
def integrate(directory):
    path=directory/'recomp_0080.c'
    source=path.read_text().replace(INCLUDE,'').replace(HOOK,'')
    if source.count(ANCHOR)!=1 or source.count(HEADER)!=1:raise ValueError('OEM resource completion seam changed')
    result=source.replace(HEADER,HEADER+INCLUDE).replace(ANCHOR,HOOK+ANCHOR)
    if result!=path.read_text():path.write_text(result)
def main():
    ap=argparse.ArgumentParser(description=__doc__);ap.add_argument('--exe',type=Path,required=True)
    ap.add_argument('--generated',type=Path,default=ROOT/'generated');args=ap.parse_args()
    if hashlib.sha256(args.exe.read_bytes()).hexdigest()!=SHA:raise ValueError('Unsupported OEM executable')
    integrate(args.generated);print('Verified native optional resource override seam 0x47FAE6')
if __name__=='__main__':main()
