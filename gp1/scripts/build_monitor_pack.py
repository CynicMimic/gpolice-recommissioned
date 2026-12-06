#!/usr/bin/env python3
"""Reproduce the lossless monitor RGB package from the preserved user PNG."""
import argparse,hashlib,json,struct,zlib
from pathlib import Path
from PIL import Image

ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--check',action='store_true',help='Verify source identities and package without writing')
a=p.parse_args();folder=ROOT/'assets/monitor'
manifest=json.loads((folder/'manifest.json').read_text())
for name,record in manifest.items():
    if not a.check and name not in ('g-police-hq-blind-artifacts-repaired-2773x1191.png',
                                    'crt shader research.odt'):continue
    data=(folder/name).read_bytes()
    if len(data)!=record['bytes'] or hashlib.sha256(data).hexdigest()!=record['sha256']:
        raise SystemExit('Preserved asset identity mismatch: '+name)
with Image.open(folder/'g-police-hq-blind-artifacts-repaired-2773x1191.png') as im:
    if im.size!=(2773,1191):raise SystemExit('Unexpected monitor source dimensions')
    rgb=im.convert('RGB').tobytes()
packed=struct.pack('<8sIII',b'GPCRT01\0',2773,1191,zlib.crc32(rgb))+rgb
expected=manifest['GPoliceMonitor.bin']
if len(packed)!=expected['bytes'] or hashlib.sha256(packed).hexdigest()!=expected['sha256']:
    raise SystemExit('Rebuilt monitor package does not match its preserved identity')
target=folder/'GPoliceMonitor.bin'
if a.check:
    if target.read_bytes()!=packed:raise SystemExit('Monitor package differs from the source RGB pixels')
else:
    temporary=target.with_suffix('.bin.tmp');temporary.write_bytes(packed);temporary.replace(target)
print('PASS preserved source, research document and lossless monitor RGB package')
