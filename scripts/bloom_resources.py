"""Read-only OEM resource archive access for bloom catalogue/audit tools."""
import hashlib,struct
from pathlib import Path
# Bounded OEM archive reader, shared format with the preserved resource study.
def u16(b,p): return struct.unpack_from('<H',b,p)[0]
def u32(b,p): return struct.unpack_from('<I',b,p)[0]
def sha(b): return hashlib.sha256(b).hexdigest()
class Resources:
 def __init__(self,source):
  self.source=Path(source)
  self.files={n:(self.source/n).read_bytes() for n in ['RES.RDT','DISK1.RDT','DISK2.RDT','RES.RDA','RES.RDI']}
  rdi=self.files['RES.RDI']; self.count=u32(rdi,8)
  self.names={i:rdi[24+49*i:69+49*i].split(b'\0')[0].decode('ascii') for i in range(self.count)}
  self.rows={}; fns=['RES.RDT','DISK1.RDT','DISK2.RDT']
  for buf in [self.files[n] for n in fns+['RES.RDA']]:
   start=0
   while True:
    off=buf.find(b'RDA2   \0',start)
    if off<0:break
    start=off+8; n=u32(buf,off+8)
    if not 0<n<=self.count or off+16+4*n>len(buf):continue
    for rid in range(n):
     loc=u32(buf,off+16+4*rid); sel=((loc&60)>>2)-1; pos=(loc&0xffffffc0)>>4
     if loc&3!=1 or loc<=257 or not 0<=sel<3:continue
     fn=fns[sel]; raw=self.files[fn]
     if pos+20>len(raw):continue
     h=struct.unpack_from('<5I',raw,pos)
     if h[0]!=loc or pos+20+h[1]+4*h[4]>len(raw):continue
     self.rows[(rid,loc)]={'id':rid,'name':self.names[rid],'container':fn,'record_offset':pos,'size':h[1],'relocations':list(struct.unpack_from('<'+'I'*h[4],raw,pos+20+h[1]))}
  self.by_id={};self.cache={}
  for (rid,location),row in self.rows.items():self.by_id.setdefault(rid,[]).append(row)
 def get(self,rid):
  if rid in self.cache:return self.cache[rid]
  rows=self.by_id.get(rid,[])
  if not rows:raise ValueError(f'Missing resource {rid}')
  variants={sha(self.payload(r)) for r in rows}
  if len(variants)!=1:raise ValueError(f'Resource {rid} has {len(variants)} variants')
  self.cache[rid]=(self.payload(rows[0]),rows[0]);return self.cache[rid]
 def payload(self,row):
  start=row['record_offset']+20
  return self.files[row['container']][start:start+row['size']]


def decode_texture(resources,rid):
 tex,_=resources.get(rid);w,h,_,flags=struct.unpack_from("<4H",tex);_,pid,bid=struct.unpack_from("<3I",tex,12)
 pal,_=resources.get(pid);bmp,_=resources.get(bid);rgba=bytearray()
 for i in range(w*h):
  ix=(bmp[12+i//2]>>(4*(i%2)))&15 if flags&4 else bmp[12+i]
  rgba.extend([*(c*4 for c in pal[4+3*ix:7+3*ix]),0 if flags&1 and ix==0 else 255])
 return w,h,rgba
