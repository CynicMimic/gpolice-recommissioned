#!/usr/bin/env python3
"""Repack accepted v4 interface glyph pixels for the native graphics page.
Existing OEM glyphs are copied without resampling. New punctuation uses the
same archived vector outlines and the v4 common baseline/anisotropic scale.
"""
import hashlib, io, json, struct, zipfile
from pathlib import Path
from PIL import Image
import cairo, gi
gi.require_version("Rsvg", "2.0")
from gi.repository import Rsvg
def svg_png(svg):
 surface=cairo.ImageSurface(cairo.FORMAT_ARGB32,256,288)
 viewport=Rsvg.Rectangle();viewport.x=viewport.y=0;viewport.width=256;viewport.height=288
 Rsvg.Handle.new_from_data(svg.encode()).render_document(cairo.Context(surface),viewport)
 out=io.BytesIO();surface.write_to_png(out);return out.getvalue()
ROOT=Path(__file__).resolve().parents[1]
def build():
 base=ROOT/'assets/fonts'; manifest=json.loads((base/'menu-fonts-manifest.json').read_text())
 raw=(base/'GPoliceMenuFonts.bin').read_bytes()
 assert hashlib.sha256(raw).hexdigest()==manifest['pack_sha256']
 ids=sorted({i for e in manifest['coverage'] for i in (e['resources'] if 'resources' in e else [e['atlas']])})
 assert raw[:8]==b'GPFONT01' and len(ids)==struct.unpack_from('<I',raw,8)[0]
 atlases={};at=12
 for rid in ids:
  _,_,_,w,h,n=struct.unpack_from('<Q5I',raw,at);at+=28
  if rid in (1417,1429,1450):atlases[rid]=Image.frombytes('RGBA',(w,h),raw[at:at+n]).getchannel('A')
  at+=n
 assert at==len(raw)
 rows={r['char']:r for r in json.loads((base/'menu-glyph-layout.json').read_text()) if r['face']==0 and r['w']}
 handles={0x51b114:1417,0x51b144:1429,0x51b198:1450}
 with zipfile.ZipFile(base/'g-police-interface-fonts-v4.zip') as z:
  outlines=json.loads(z.read(next(n for n in z.namelist() if n.endswith('interface-condensed/glyph-outlines.json'))))
 # Fixed 16 by 18 logical pixel cells, retained at the original 16x detail.
 atlas=Image.new('L',(4096,1728));advance=[];copied=[];extended=[]
 for ch in range(32,128):
  c=chr(ch);n=ch-32;dest=((n%16)*256,(n//16)*288)
  if ch==32:advance.append(5);continue
  r=rows.get(ch)
  if r and r['atlas'] in handles:
   rid=handles[r['atlas']];x,y,w,h=(r[k] for k in ('x','y','w','h'))
   glyph=atlases[rid].crop((x*16,y*16,(x+w)*16,(y+h)*16))
   atlas.paste(glyph,(dest[0],dest[1]+(16 if rid!=1417 else 0)))
   advance.append(w+1);copied.append(c)
  else:
   g=outlines.get(c,outlines['?']);w=min(15,max(3,round(g['advance']*.1)))
   svg=f'<svg xmlns="http://www.w3.org/2000/svg" width="256" height="288" viewBox="0 0 16 18"><path fill="white" d="{g["path"]}" transform="translate(.25 1.25) scale(.1 .115)"/></svg>'
   glyph=Image.open(io.BytesIO(svg_png(svg))).getchannel('A')
   atlas.paste(glyph,dest);advance.append(w+1);extended.append(c)
 data=b'GPUIF001'+bytes(advance)+atlas.tobytes()
 out=base/'ui/GraphicsInterface.bin';out.write_bytes(data)
 (base/'ui/graphics-font-manifest.json').write_text(json.dumps({'format':'GPUIF001: 96 byte advances; 4096x1728 alpha; fixed 16x detail','source_pack_sha256':manifest['pack_sha256'],'sha256':hashlib.sha256(data).hexdigest(),'copied':''.join(copied),'extended':''.join(extended)},indent=2)+'\n')
 print(out,len(data),len(copied),'pixel-identical source glyphs')
if __name__=='__main__':build()
