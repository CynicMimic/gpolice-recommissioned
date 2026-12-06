#!/usr/bin/env python3
"""Generate the native supplement from the small editable, untextured mesh."""
from pathlib import Path
import argparse,json,math
ROOT=Path(__file__).resolve().parents[1]
def build():
 data=json.loads((ROOT/'assets/cockpit/extension.json').read_text());out=['/* Authored additions only. See assets/cockpit/extension.json. */','static const struct Facet {double v[4][3]; unsigned n; uint8_t rgb[3]; int brace;} facets[]={']
 for f in data['faces']:
  v=f['vertices'];assert 3<=len(v)<=4 and all(len(p)==3 and all(math.isfinite(x) and abs(x)<32768 for x in p) for p in v)
  color=[60,60,60] if f['color']=='brace' else f['color'];assert len(color)==3 and all(type(c)==int and 0<=c<=255 for c in color)
  padded=v+[[0,0,0]]*(4-len(v));out.append('{ {'+','.join('{'+','.join(map(str,p))+'}' for p in padded)+'},'+str(len(v))+', {'+','.join(map(str,color))+'},'+str(int(f['color']=='brace'))+'},')
 out.append('};');return '\n'.join(out)+'\n'
if __name__=='__main__':
 ap=argparse.ArgumentParser();ap.add_argument('--check',action='store_true');a=ap.parse_args();p=ROOT/'src/cockpit_extension_data.inc';text=build()
 if a.check:
  if p.read_text()!=text:raise SystemExit('Cockpit data is stale')
 else:p.write_text(text)
 print('Cockpit mesh data verified')
