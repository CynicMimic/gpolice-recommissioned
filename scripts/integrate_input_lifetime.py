#!/usr/bin/env python3
"""Clear original input owners before final Release, including lifted aliases.

The original movie transition destroys its input interfaces. Retaining those
addresses lets WM_CLOSE call a new object that reused their storage. Clear the
owning globals once the Release receiver/vtable have been loaded. This changes
source ownership, not COM dispatch or allocator behavior.
"""
import argparse
import hashlib
import json
from pathlib import Path
import re

EXE_SHA='7bfd6236c0f6fd04103b3f7d85427598a2a9cce2e67cb205bbc3beca4d099c25'
BODY_SHA={
    0x483398:'dd2c0feae5a65ae1832a032e8f6e3e8ea41e1b1d060c49fa33fa69e05c68c27f',
    0x4833ab:'5259bdb695730e9223ffdda540266ca9abf232289bb1ec906b819aa3b359ffdf',
    0x4834e6:'0becc7a737baf13439bde21f12e251648b170e1e83ffb58154d1160436a0ee72',
}
SITES={0x4833c4:0x53b8fc,0x4834f5:0x53b8f8,0x483502:0x53b8f4}
EXPECTED={0x483398:set(SITES),0x4833ab:{0x4833c4,0x483502},0x4834e6:set(SITES)}
PATTERN=re.compile(r'^void sub_([0-9A-F]+)\(void\) \{.*?^\}',re.M|re.S)

def insertion(site):
    return f'    MEM32(0x{SITES[site]:X}) = 0; /* native input owner detached before Release 0x{site:08X} */\n'

def change(source):
    for site in SITES:
        marker=f'    RECOMP_BACKEDGE();\n    RECOMP_ICALL(MEM32(eax + 0x8)); /* 0x{site:08X}: call dword ptr [eax + 8] */'
        source=source.replace(marker,insertion(site)+marker)
    return source

def integrate(exe,directory,check=False):
    if hashlib.sha256(Path(exe).read_bytes()).hexdigest()!=EXE_SHA:raise ValueError('Unsupported original executable')
    counts={a:0 for a in BODY_SHA};planned=[];site_count=0
    for path in sorted(Path(directory).glob('recomp_*.c')):
        old=path.read_text();pieces=[];last=0
        for match in PATTERN.finditer(old):
            entry=int(match[1],16);source=match[0]
            found={site for site in SITES if f'/* 0x{site:08X}:' in source}
            if not found and entry not in BODY_SHA:continue
            if entry not in BODY_SHA or found!=EXPECTED[entry]:raise ValueError(f'Unknown input release alias 0x{entry:08X}')
            original=source
            for site in SITES:original=original.replace(insertion(site),'')
            if hashlib.sha256(original.encode()).hexdigest()!=BODY_SHA[entry]:raise ValueError(f'Changed original input lifetime body 0x{entry:08X}')
            updated=change(original)
            if sum(updated.count(insertion(site)) for site in SITES)!=len(found):raise ValueError('Missing exact Release source anchor')
            counts[entry]+=1;site_count+=len(found);pieces.extend((old[last:match.start()],updated));last=match.end()
        pieces.append(old[last:]);new=''.join(pieces)
        if new!=old:planned.append((path,new))
    if any(n!=1 for n in counts.values()):raise ValueError(f'Missing or duplicate original input lifetime body: {counts}')
    if not check:
        for path,new in planned:path.write_text(new)
    return {'source_bodies':len(counts),'release_owner_sites':site_count,'files_to_update':len(planned),'files_updated':0 if check else len(planned),'check':check}

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('exe',type=Path);p.add_argument('generated',type=Path);p.add_argument('--check',action='store_true');a=p.parse_args()
    print(json.dumps(integrate(a.exe,a.generated,a.check),indent=2))
if __name__=='__main__':main()
