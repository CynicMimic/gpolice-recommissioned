#!/usr/bin/env python3
"""Prevent an old gamma-to-mask index from following a changed base catalogue."""
from pathlib import Path
import hashlib,json,re
ROOT=Path(__file__).resolve().parents[1]
e=json.loads((ROOT/'evidence/bloom-gamma-catalog-20261107.json').read_text())
base=(ROOT/'src/render/bloom_catalog.h').read_bytes()
gamma=(ROOT/'src/render/bloom_gamma_catalog.h').read_bytes()
assert hashlib.sha256(base).hexdigest()==e['base_catalog_sha256'], 'Regenerate gamma catalogue after changing base masks/gains'
assert hashlib.sha256(gamma).hexdigest()==e['header_sha256'], 'Gamma catalogue differs from generated evidence'
count=len(re.findall(rb'\{UINT64_C\(0x',base))
rows=[tuple(int(v,16 if i==0 else 10) for i,v in enumerate(row)) for row in
      re.findall(rb'\{UINT64_C\(0x([0-9a-f]+)\),(\d+),(\d+),(\d+)\}',gamma)]
assert len(rows)==e['unique_signatures']
assert rows==sorted(rows) and len({row[:3] for row in rows})==len(rows)
assert all(0<=row[3]<count for row in rows)
print('PASS gamma signatures sorted, unique, bounded and tied to exact reviewed masks/gains')
