#!/usr/bin/env python3
"""Apply all portable source patches to pristine pinned files and compare them.

Uses only the existing local upstream Git objects; never resets the checkout.
The scheduling patch comes after the others, followed by the owner-read patch
(9 December 2026), which was made against the fully patched tree; bootstrap.sh
uses this order through --apply.
"""
from pathlib import Path
import argparse, json, os, subprocess, tempfile

parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--apply',action='store_true',help='Upgrade files matching a known patch stage; refuse unrelated edits')
args=parser.parse_args()

root=Path(__file__).resolve().parents[1]
upstream=root/'third_party/pcrecomp'
pin=(root/'evidence/pcrecomp-commit.txt').read_text().strip()
patches=sorted((root/'patches').glob('*.patch'))
tail=[root/'patches/pcrecomp-backedge-yield.patch',root/'patches/pcrecomp-owner-reads.patch']
for last in tail:patches.remove(last);patches.append(last)
paths=set()
for patch in patches:
    for line in patch.read_text().splitlines():
        if line.startswith(('--- a/','+++ b/')):paths.add(line[6:])
with tempfile.TemporaryDirectory(prefix='gpolice-patch-check-') as directory:
    target=Path(directory)
    subprocess.run(['git','init','-q',directory],check=True)
    for name in sorted(paths):
        old=subprocess.run(['git','-C',str(upstream),'show',pin+':'+name],capture_output=True)
        if old.returncode:
            # A file introduced by a patch has no object in the pristine tree.
            if not any('--- /dev/null\n+++ b/'+name+'\n' in p.read_text() for p in patches):
                raise RuntimeError(old.stderr.decode())
            continue
        path=target/name;path.parent.mkdir(parents=True,exist_ok=True);path.write_bytes(old.stdout)
    def contents(base,name):
        path=base/name
        return path.read_bytes() if path.exists() else None
    stages={name:{contents(target,name)} for name in paths}
    for patch in patches:
        subprocess.run(['git','-C',directory,'apply','--check',str(patch)],check=True)
        subprocess.run(['git','-C',directory,'apply',str(patch)],check=True)
        for name in paths:stages[name].add(contents(target,name))
    mismatches=[name for name in sorted(paths) if contents(target,name)!=contents(upstream,name)]
    if args.apply:
        unknown=[name for name in mismatches if contents(upstream,name) not in stages[name]]
        if unknown:raise RuntimeError('Refusing to overwrite unrecognized local edits: '+', '.join(unknown))
        # Validate every file before changing any of them. Atomic replacement
        # preserves unrelated checkout files and existing executable modes.
        for name in mismatches:
            data=contents(target,name);path=upstream/name
            if data is None:raise RuntimeError('Deletion patches require manual handling: '+name)
        for name in mismatches:
            path=upstream/name;path.parent.mkdir(parents=True,exist_ok=True)
            mode=path.stat().st_mode&0o777 if path.exists() else 0o644
            with tempfile.NamedTemporaryFile(dir=path.parent,delete=False) as stream:
                temporary=Path(stream.name);stream.write(contents(target,name))
            os.chmod(temporary,mode);os.replace(temporary,path)
    elif mismatches:raise RuntimeError('Patched tree differs from tested working tree: '+', '.join(mismatches))
print(json.dumps({'pin':pin,'patches':[p.name for p in patches],'files':len(paths),'updated':len(mismatches) if args.apply else 0,'passed':True},indent=2))
