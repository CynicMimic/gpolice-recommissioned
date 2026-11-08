#!/usr/bin/env python3
"""Make a new local asset-only view; original executables are never linked."""
import argparse
import hashlib
import json
from pathlib import Path

ap = argparse.ArgumentParser(description=__doc__)
ap.add_argument('source', type=Path)
ap.add_argument('destination', type=Path)
a = ap.parse_args()
source = a.source.resolve(strict=True)
dest = a.destination.absolute()
if not source.is_dir():
    ap.error('source must be a directory')
if dest.exists() or dest.is_symlink():
    ap.error('destination must be new; existing files are never replaced')
allowed = {'.rdr', '.rda', '.rdi', '.rdt', '.rdx', '.da', '.mpg', '.cfg', '.sav', '.hlp'}
names = {'title.bmp', 'gpdisk.bmp', 'data.tag'}
entries = sorted(p for p in source.iterdir()
                 if p.is_file() and (p.suffix.lower() in allowed or p.name.lower() in names))
required = {'res.rdr', 'res.rda', 'res.rdi', 'res.rdt', 'res.rdx', 'disk1.rdt', 'disk2.rdt'}
if required - {p.name.lower() for p in entries}:
    ap.error('source is missing required original resource files')
dest.mkdir(parents=True)
manifest = []
for p in entries:
    (dest / p.name).symlink_to(p.resolve())
    with p.open('rb') as stream:
        digest = hashlib.file_digest(stream, 'sha256').hexdigest()
    manifest.append({'name': p.name, 'size': p.stat().st_size,
                     'sha256': digest})
(dest / 'asset-view.json').write_text(json.dumps({
    'source': str(source), 'files': manifest,
    'scope': 'Read-through asset view. Runtime writes require a separate save overlay. No EXE, DLL, installer or executable launcher is included.'
}, indent=2) + '\n')
print(f'{len(entries)} asset files linked in {dest}')
