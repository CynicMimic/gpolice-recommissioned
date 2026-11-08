#!/usr/bin/env python3
"""Check the compiled selector against every owned OEM TEX and write GPU fixtures.

Source archives remain read-only. The output inventory includes unselected images
and content aliases, so additions cannot silently classify other painted surfaces.
"""
import argparse,ctypes,hashlib,json,struct,subprocess,tempfile
from pathlib import Path
from bloom_resources import Resources,decode_texture
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--data',type=Path,default=ROOT/'local/oem-disc')
p.add_argument('--output',type=Path,required=True)
a=p.parse_args();a.output.mkdir(parents=True,exist_ok=True)
r=Resources(a.data)
catalog=json.loads((ROOT/'evidence/bloom-catalog-audit-20261106.json').read_text())
rows=catalog['textures'];selected={v['id']:v for v in rows}
# Use the production C matcher and bitsets, not a second Python implementation.
with tempfile.TemporaryDirectory(prefix='gpolice-bloom-audit-') as tmp:
 t=Path(tmp);(t/'match.c').write_text('''#include "bloom_catalog.h"
int match(unsigned w,unsigned h,const unsigned char *p,size_t n){const gp_bloom_asset *a=gp_bloom_match(w,h,p,n);return a?(int)(a-gp_bloom_assets):-1;}
int mask(int i,unsigned pixel){const gp_bloom_asset *a=&gp_bloom_assets[i];return a->mask<0?1:(gp_bloom_masks[a->mask+pixel/8]>>(pixel%8))&1;}
''')
 subprocess.run(['cc','-O2','-shared','-fPIC','-I',str(ROOT/'src/render'),str(t/'match.c'),'-o',str(t/'match.so')],check=True)
 lib=ctypes.CDLL(str(t/'match.so'));lib.match.argtypes=[ctypes.c_uint,ctypes.c_uint,ctypes.c_char_p,ctypes.c_size_t];lib.match.restype=ctypes.c_int
 inventory=[];decoded={};aliases=[];known={};mutations=0;decode_errors=[]
 available={rid for rid,loc in r.rows}
 for rid,name in r.names.items():
  if not name.startswith('TEX ') or rid not in available:continue
  try:w,h,pixels=decode_texture(r,rid)
  except (ValueError,IndexError) as e:
   decode_errors.append(dict(id=rid,name=name,error=str(e)));continue
  raw=bytes(pixels);decoded[rid]=(w,h,raw)
  found=lib.match(w,h,raw,len(raw))
  shifted=bytes(4 if i%4!=3 and not v else v for i,v in enumerate(raw))
  assert lib.match(w,h,shifted,len(shifted))==found,(rid,'runtime palette mismatch')
  if rid in selected:
   assert found>=0,(rid,'missing reviewed source');known[found]=selected[rid]
   assert hashlib.sha256(raw).hexdigest()==selected[rid]['rgba_sha256']
   # An RGB value outside the original RGB6 grid must reject the identity.
   changed=bytearray(raw);changed[0]=253;assert lib.match(w,h,bytes(changed),len(raw))==-1
   mutations+=1
  inventory.append(dict(id=rid,name=name,width=w,height=h,rgba_sha256=hashlib.sha256(raw).hexdigest(),catalog_index=found,explicit=rid in selected))
 assert [v['id'] for v in decode_errors]==[7054],decode_errors
 for v in inventory:
  if v['catalog_index']<0:v['classification']='unselected';continue
  source=known[v['catalog_index']];v['classification']=source['kind'];v['matched_source']=source['id']
  if not v['explicit']:aliases.append(v)
 assert {v['id'] for v in aliases}=={10792,12015,13265},'Review new content aliases before accepting coverage'
 # Hand-picked source coordinates: dim red tail lamp versus red bodywork;
 # headlamp versus red paint; GP-car bulb versus logo; dim rooms versus facade;
 # cruiser warm window versus blue hull. Full-image sources have no negative mask.
 probes={9797:((8,8),(2,2)),9794:((14,2),(16,15)),8636:((3,12),(32,12)),
         9226:((54,0),(16,16)),10703:((16,2),(2,2)),13933:((52,13),(2,2))}
 for rid in [7563,7576,9621,9972]:probes[rid]=((0,0),None)
 for name in ['TEX WRKFLM01','TEX wave1','TEX plashock1','TEX hpnoda1','TEX airx01']:
  candidates=[i for i,n in r.names.items() if n==name]
  if not candidates:
   prefix=name.rstrip('0123456789');candidates=[v['id'] for v in rows if v['name'].startswith(prefix) and not v['black']]
  assert candidates,name
  probes[candidates[0]]=((0,0),None)
 records=[];fixture=bytearray(struct.pack('<I',len(probes)))
 for rid,(pos,neg) in probes.items():
  w,h,raw=decoded[rid];index=lib.match(w,h,raw,len(raw));positive=pos[1]*w+pos[0];negative=neg[1]*w+neg[0] if neg else 0xffffffff
  assert index>=0 and lib.mask(index,positive),(rid,pos,'positive')
  if neg:assert not lib.mask(index,negative),(rid,neg,'negative')
  fixture+=struct.pack('<5I',rid,w,h,positive,negative)+raw
  records.append(dict(id=rid,name=r.names[rid],positive=pos,negative=neg))
 (a.output/'fixtures.bin').write_bytes(fixture)
 report=dict(decode_errors=decode_errors,total_textures=len(inventory),explicit=len(selected),matched=sum(v['catalog_index']>=0 for v in inventory),aliases=aliases,palette_variant_checks=len(inventory),rejected_mutations=mutations,gpu_fixtures=records,inventory=inventory)
 (a.output/'asset-audit.json').write_text(json.dumps(report,indent=2)+'\n')
 print(json.dumps({k:v for k,v in report.items() if k not in {'inventory','aliases','gpu_fixtures'}}))
 print('aliases:',[(v['id'],v['name'],v['matched_source'])for v in aliases])
