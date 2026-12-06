#!/usr/bin/env python3
"""Check source baseline metrics and the shared V/W atlas strip."""
import argparse, io, json, zipfile
from pathlib import Path
from fontTools.ttLib import TTFont
from PIL import Image
p=argparse.ArgumentParser();p.add_argument('--pack',type=Path,required=True);p.add_argument('--previews',type=Path,required=True);a=p.parse_args()
with zipfile.ZipFile(a.pack) as z:
 def font(face):return TTFont(io.BytesIO(z.read(next(n for n in z.namelist() if n.endswith(face+'/GP'+('InterfaceCondensed' if face=='interface-condensed' else 'BriefingWide')+'-Regular.ttf')))))
 f=font('interface-condensed');cm=f.getBestCmap();glyph=lambda c:f['glyf'][cm[ord(c)]]
 assert all((glyph(c).yMin,glyph(c).yMax)==(0,1000) for c in 'ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789')
 assert all(glyph(c).yMin==0 for c in 'acdefhiklmnorstuvwxz')
 assert glyph('i').xMax-glyph('i').xMin<110
 data=json.loads(z.read(next(n for n in z.namelist() if n.endswith('briefing-wide/glyph-outlines.json'))))
 assert data['T']['design_path']=='M 0 0 H 98 V 25 L 65 60'
im=Image.open(a.previews/'1429.png').getchannel('A')
assert im.crop((49*16,30*16,50*16,45*16)).getbbox() is None,'V/W shared UV strip must stay blank'
assert im.crop((42*16,30*16,49*16,45*16)).getbbox(),'V missing'
print('PASS: capital planes, lowercase baseline, i weight, connected T source and V/W guard strip')
# Measure real raster stems after the complete atlas mapping, not only TTF bounds.
rows=json.loads((Path(__file__).resolve().parents[1]/'assets/fonts/menu-glyph-layout.json').read_text())
stems={}
for ch in 'HNMEBIl inmd':
 if ch==' ':continue
 r=next(r for r in rows if r['face']==0 and r['char']==ord(ch))
 rid={0x51b114:1417,0x51b144:1429}[r['atlas']]
 im=Image.open(a.previews/f'{rid}.png').getchannel('A')
 yy=round((r['y']+(1.25 if rid==1417 else .25)+.115*65)*16)
 bits=[im.getpixel((r['x']*16+x,yy))>=128 for x in range(r['w']*16)]
 runs=[];n=0
 for v in bits+[False]:
  if v:n+=1
  elif n:runs.append(n);n=0
 stems[ch]=runs[0]
assert max(stems.values())-min(stems.values())<=2,stems
assert all(14<=v<=18 for v in stems.values()),stems
print('PASS: final atlas vertical stems',stems)
# Shared punctuation crops must preserve the original draw-relative placement.
im=Image.open(a.previews/'1444.png').getchannel('A')
period=im.crop((5*16,54*16,8*16,61*16)).getbbox()
assert period and period[3]<=2*16,period # destination already adds five pixels
comma=im.crop((9*16,50*16,13*16,57*16)).getbbox()
apostrophe=im.crop((9*16,54*16,13*16,61*16)).getbbox()
assert comma and apostrophe and comma[1]-apostrophe[1]==4*16
print('PASS: period offset and shared comma/apostrophe anchor')
# Original-code probe: capitals/digits are drawn at y+1, all lowercase at y.
# d alone uses a 13-pixel-high cell, so it must not get a special y offset.
bottoms={}
for r in rows:
 ch=chr(r['char'])
 if r['face'] or not ch.isalnum() or ch in 'gjpqy':continue
 rid={0x51b114:1417,0x51b144:1429,0x51b198:1450}[r['atlas']]
 im=Image.open(a.previews/f'{rid}.png').getchannel('A')
 x,y,w,h=(r[k] for k in ('x','y','w','h'))
 bb=im.crop((x*16,y*16,(x+w)*16,(y+h)*16)).point(lambda v:255 if v>=128 else 0).getbbox()
 assert bb,ch
 bottoms[ch]=bb[3]+(16 if ch.isupper() or ch.isdigit() else 0)
assert len(set(bottoms.values()))==1,bottoms
assert bottoms['d']==bottoms['b']==bottoms['K']==204,bottoms
print('PASS: shared screen baseline for',len(bottoms),'letters/digits including short-cell d')

# Bilinear texture samples straddle UV edges; retain transparent boundary pixels.
for r in rows:
 if r['face'] or not chr(r['char']).isalnum():continue
 rid={0x51b114:1417,0x51b144:1429,0x51b198:1450}[r['atlas']]
 im=Image.open(a.previews/f'{rid}.png').getchannel('A');x,y,w,h=(r[k]*16 for k in ('x','y','w','h'))
 assert im.crop((x,y,x+w,y+1)).getbbox() is None,chr(r['char'])+' top bleed'
 assert im.crop((x,y+h-1,x+w,y+h)).getbbox() is None,chr(r['char'])+' bottom bleed'
print('PASS: transparent vertical UV boundaries for condensed alphanumeric cells')
