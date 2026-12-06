#!/usr/bin/env python3
"""Build native text replacements from reviewed vector-rendered font packs."""
import argparse, hashlib, io, json, re, struct, zipfile
from pathlib import Path
from PIL import Image
import cairosvg
ROOT=Path(__file__).resolve().parents[1]
def fnv(b):
 h=0xcbf29ce484222325
 for c in b:h=((h^c)*0x100000001b3)&0xffffffffffffffff
 return h
def build(data,rects,out):
 files={n:(data/n).read_bytes() for n in ('RES.RDT','DISK1.RDT','DISK2.RDT','RES.RDA','RES.RDI')}
 u32=lambda b,o:struct.unpack_from('<I',b,o)[0]
 rdi=files['RES.RDI'];count=u32(rdi,8)
 names={i:rdi[24+49*i:69+49*i].split(b'\0')[0].decode('ascii') for i in range(count)}
 words=dict(cont='CONTINUE',contrl='CONTROL',graph='GRAPHICS',load='LOAD',main='MAIN',menu='MENU',miss='MISSION',new='NEW',opt='OPTIONS',quit='QUIT GAME',save='SAVE',setup='SETUP',snd='SOUND',train='TRAINING')
 selected={i:n for i,n in names.items() if re.fullmatch(r'TEX ('+'|'.join(words)+r')\d+',n) or i in (1417,1429,1444,1450,1457,1460,1463,1473,1476)}
 def payload(loc):
  sel=((loc&60)>>2)-1;off=(loc&0xffffffc0)>>4
  if loc&3!=1 or loc<=257 or not 0<=sel<3:return None
  b=files[('RES.RDT','DISK1.RDT','DISK2.RDT')[sel]]
  if off+20>len(b):return None
  h=struct.unpack_from('<5I',b,off)
  if h[0]!=loc or off+20+h[1]+4*h[4]>len(b):return None
  return b[off+20:off+20+h[1]]
 records={}
 for buf in list(files.values())[:4]:
  off=0
  while True:
   at=buf.find(b'RDA2   \0',off)
   if at<0:break
   off=at+8;n=u32(buf,at+8)
   if not 0<n<=count or at+16+4*n>len(buf):continue
   loc=struct.unpack_from('<'+'I'*n,buf,at+16)
   for rid,name in selected.items():
    if rid>=n:continue
    tex=payload(loc[rid])
    if tex is None:continue
    w,h,_,flags=struct.unpack_from('<4H',tex);pn,pid,bid=struct.unpack_from('<3I',tex,12)
    pal,bmp=payload(loc[pid]),payload(loc[bid]);assert pal and bmp
    rgba=bytearray()
    for j in range(w*h):
     idx=((bmp[12+j//2]>>(4*(j%2)))&15) if flags&4 else bmp[12+j]
     rgba.extend([*(c*4 for c in pal[4+idx*3:7+idx*3]),0 if flags&1 and idx==0 else 255])
    records[rid]=(name,Image.frombytes('RGBA',(w,h),bytes(rgba)))
 assert set(records)==set(selected)
 menu=zipfile.ZipFile(ROOT/'assets/fonts/g-police-menu-font-v3.zip');interface=zipfile.ZipFile(ROOT/'assets/fonts/g-police-interface-fonts-v4.zip')
 def glyph(z,face,ch):
  suffix=f'{face}/glyphs/U{ord(ch):04X}.png' if face else f'glyphs/{ch}.png'
  candidates=[n for n in z.namelist() if n.endswith(suffix)]
  if not candidates:return None
  im=Image.open(io.BytesIO(z.read(candidates[0]))).convert('RGBA');return im.crop(im.getbbox())
 replacements={};report=[]
 for prefix,text in words.items():
  tiles=sorted([(int(n[4+len(prefix):]),rid,im) for rid,(n,im) in records.items() if re.fullmatch('TEX '+prefix+r'\d+',n)])
  assert tiles
  src=Image.new('RGBA',(31*len(tiles),32))
  for i,(_,rid,im) in enumerate(tiles):
   im=im.copy();px=im.load()
   for y in range(32):
    for x in range(32):
     r,g,b,a=px[x,y]
     if r>150 and b>150 and g<80:px[x,y]=(0,0,0,0)
   src.paste(im.crop((0,0,31,32)),(31*i,0))
  bounds=src.getbbox();assert bounds
  letters=[Image.new('RGBA',(200,512)) if c==' ' else glyph(menu,'',c) for c in text];assert all(g is not None for g in letters)
  hh=512;letters=[g.resize((round(g.width*hh/g.height),hh),Image.Resampling.LANCZOS) for g in letters]
  label=Image.new('RGBA',(sum(g.width for g in letters)+16*(len(letters)-1),hh));x=0
  for g in letters:label.alpha_composite(g,(x,0));x+=g.width+16
  scale=8;dst=Image.new('RGBA',(src.width*scale,32*scale));x0,y0,x1,y1=bounds
  dst.alpha_composite(label.resize(((x1-x0)*scale,(y1-y0)*scale),Image.Resampling.LANCZOS),(x0*scale,y0*scale))
  for i,(_,rid,im) in enumerate(tiles):
   replacements[rid]=dst.crop((31*i*scale,0,(31*i+32)*scale,im.height*scale))
  report.append({'word':text,'resources':[t[1] for t in tiles],'source_ink_bounds':bounds})
 atlasids={0x51b114:1417,0x51b144:1429,0x51b198:1450,0x51b180:1444}
 outlines={face:json.loads(interface.read(next(n for n in interface.namelist() if n.endswith(face+'/glyph-outlines.json')))) for face in ('interface-condensed','briefing-wide')}
 for rid in atlasids.values():
  src=records[rid][1];scale=16;dst=src.resize((src.width*scale,src.height*scale),Image.Resampling.NEAREST);seen=set();rows=[];coverage=[]
  face='briefing-wide' if rid==1444 else 'interface-condensed'
  for row in rects:
   key=tuple(row[k] for k in ('x','y','w','h'));ch=chr(row['char'])
   if atlasids.get(row['atlas'])!=rid or not row['w'] or not row['h'] or key in seen or ch not in outlines[face]:continue
   
   if rid==1444 and not ch.isalnum():continue  # Shared punctuation is drawn once below.
   seen.add(key);rows.append(row)
  # Clear first, then keep shared UV strips blank for BOTH neighbours.
  for row in rows:
   x,y,w,h=(row[k] for k in ('x','y','w','h'))
   dst.paste((0,0,0,0),(x*scale,y*scale,(x+w)*scale,(y+h)*scale))
  for row in rows:
   x,y,w,h=(row[k] for k in ('x','y','w','h'));ch=chr(row['char']);g=outlines[face][ch]
   left,right=0.25,w-0.25
   for other in rows:
    ox,oy,ow,oh=(other[k] for k in ('x','y','w','h'))
    if other is row or oy>=y+h or oy+oh<=y:continue
    if x<ox<x+w:right=min(right,ox-x-0.125)
    if ox<x<ox+ow:left=max(left,ox+ow-x+0.125)
   # v4 fits source centrelines before stroking; one scale preserves stem weight.
   sx=(0.06 if rid==1444 else 0.1) if ch.isalnum() else (right-left)/g['advance'];sy=0.06 if rid==1444 else 0.115
   top=0.5 if rid==1444 else 1.25 if rid==1417 else 0.25
   svg=f'<svg xmlns="http://www.w3.org/2000/svg" width="{w*scale}" height="{h*scale}" viewBox="0 0 {w} {h}"><path fill="white" d="{g["path"]}" transform="translate({left} {top}) scale({sx} {sy})"/></svg>'
   im=Image.open(io.BytesIO(cairosvg.svg2png(bytestring=svg.encode()))).convert('RGBA')
   dst.alpha_composite(im,(x*scale,y*scale));coverage.append(ch)
  if rid==1444:
   # OEM period is the lower percent dot; apostrophe reuses the comma at a
   # different vertical origin. Draw each shared mark once at its actual anchor.
   dst.paste((0,0,0,0),(0,49*scale,28*scale,64*scale))
   dst.paste((0,0,0,0),(46*scale,42*scale,54*scale,49*scale))
   svg=interface.read(next(n for n in interface.namelist() if n.endswith('/native-briefing-punctuation.svg')))
   dst.alpha_composite(Image.open(io.BytesIO(cairosvg.svg2png(bytestring=svg))).convert('RGBA'))
   coverage.extend("%',-.*;")
  replacements[rid]=dst;report.append({'atlas':rid,'characters':''.join(coverage),'scale':scale,'placement':'constant glyph scale; guarded common baseline; shared punctuation anchors'})

 def label(face,text,width,height):
  gs=[glyph(interface,face,c) for c in text]
  assert all(g is not None for g in gs)
  gs=[g.resize((max(1,round(g.width*256/g.height)),256),Image.Resampling.LANCZOS) for g in gs]
  line=Image.new('RGBA',(sum(g.width for g in gs)+12*(len(gs)-1),256));xx=0
  for g in gs:line.alpha_composite(g,(xx,0));xx+=g.width+12
  line=line.resize((width,height),Image.Resampling.LANCZOS)
  white=Image.new('RGBA',line.size,'white');white.putalpha(line.getchannel('A'));return white
 # Actual variable-width UV cells in 425B0C..425C7A (both digit places).
 src=records[1457][1];dst=Image.new('RGBA',(1024,1024))
 digit_cells=[('0',14,25,15),('1',0,0,10),('2',11,0,14),('3',25,0,15),('4',40,0,14),('5',0,12,14),('6',14,12,14),('7',28,12,14),('8',42,12,14),('9',0,25,14)]
 for ch,x,y,w in digit_cells:
  dst.alpha_composite(label('mission-heading',ch,(w-1)*16,11*16),(x*16+8,y*16+8))
 replacements[1457]=dst;report.append({'atlas':1457,'characters':'1234567890','face':'mission-heading'})
 # Mission selection uses 18x21 bevelled number buttons (425782).
 for rid,start,total in ((1460,1,9),(1463,10,6)):
  src=records[rid][1];dst=src.resize((1024,1024),Image.Resampling.NEAREST)
  for i in range(total):
   x=i%3*18;y=i//3*21
   background=src.getpixel((x+2,y+2))
   dst.paste(background,((x+2)*16,(y+2)*16,(x+17)*16,(y+20)*16))
   text=str(start+i);w=(7 if len(text)==1 else 13)*16;h=15*16
   g=label('interface-condensed',text,w,h);px=(x+(18-w/16)/2)*16;py=(y+3)*16
   shadow=Image.new('RGBA',g.size,(16,16,24,255));shadow.putalpha(g.getchannel('A'))
   dst.alpha_composite(shadow,(round(px)-12,py-12));dst.alpha_composite(g,(round(px),py))
  replacements[rid]=dst;report.append({'atlas':rid,'labels':[str(start+i) for i in range(total)],'face':'interface-condensed'})
 for rid,lines,lineheight in ((1473,['EVALUA','TING','SYSTEM','SPEED'],32),(1476,['TRAINING','SECTS'],16)):
  src=records[rid][1];scale=8 if rid==1473 else 16;dst=Image.new('RGBA',(src.width*scale,src.height*scale))
  for i,text in enumerate(lines):
   bounds=src.crop((0,i*lineheight,src.width,(i+1)*lineheight)).getbbox()
   if not bounds:continue
   a,b,c,d=bounds;dst.alpha_composite(label('mission-heading',text,(c-a)*scale,(d-b)*scale),(a*scale,(i*lineheight+b)*scale))
  replacements[rid]=dst;report.append({'atlas':rid,'labels':lines,'face':'mission-heading'})
 out.parent.mkdir(parents=True,exist_ok=True)
 with out.open('wb') as f:
  f.write(b'GPFONT01'+struct.pack('<I',len(replacements)))
  for rid,im in sorted(replacements.items()):
   src=records[rid][1];identity=src.tobytes()
   if rid in {t for row in report if 'resources' in row for t in row['resources']}:identity=bytes(max(4,c) if j%4<3 and identity[j-j%4+3] else c for j,c in enumerate(identity))
   raw=im.tobytes();f.write(struct.pack('<Q5I',fnv(identity),src.width,src.height,im.width,im.height,len(raw)));f.write(raw)
 previews=out.parent/'previews';previews.mkdir(exist_ok=True)
 for rid in (1417,1429,1444,1450,1457):replacements[rid].save(previews/f'{rid}.png')
 (out.parent/'menu-fonts-manifest.json').write_text(json.dumps({'pack_sha256':hashlib.sha256(out.read_bytes()).hexdigest(),'entries':len(replacements),'coverage':report},indent=2)+'\n')
 print(f'{len(replacements)} text textures, {out.stat().st_size} bytes')
if __name__=='__main__':
 p=argparse.ArgumentParser();p.add_argument('--data',type=Path,required=True);p.add_argument('--rects',type=Path,required=True);p.add_argument('--output',type=Path,required=True);a=p.parse_args();build(a.data,json.loads(a.rects.read_text()),a.output)
