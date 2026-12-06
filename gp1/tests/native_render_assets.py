#!/usr/bin/env python3
"""Read-only owned OEM asset corpus check against the native indexed decoder.

No images or original payloads are published. RDA table locators are checked
against each target record, and only metadata/hashes go to the result file.
"""
import argparse
import collections
import ctypes as C
import hashlib
import json
from pathlib import Path
import struct

class Blob(C.Structure):
    _fields_=[('data',C.c_void_p),('size',C.c_size_t),('address',C.c_uint32),('revision',C.c_uint64)]
class Description(C.Structure):
    _fields_=[(n,C.c_uint) for n in ('width','height','flags','palette_count','palette_handle','bitmap_handle')]
class Image(C.Structure):
    _fields_=[('width',C.c_uint),('height',C.c_uint),('flags',C.c_uint),('bytes',C.c_size_t),('rgba',C.c_void_p)]

def main():
    ap=argparse.ArgumentParser();ap.add_argument('--data',type=Path,required=True);ap.add_argument('--library',type=Path,required=True);ap.add_argument('--out',type=Path,required=True);args=ap.parse_args()
    if args.out.exists():raise ValueError('Use a new result path')
    lib=C.CDLL(str(args.library.resolve()));lib.gp_engine_texture_describe.argtypes=[C.c_void_p,C.c_size_t,C.POINTER(Description),C.c_char_p,C.c_size_t]
    lib.gp_engine_texture_decode.argtypes=[C.POINTER(Description),C.POINTER(Blob),C.POINTER(Blob),C.POINTER(Image),C.c_char_p,C.c_size_t];lib.gp_engine_image_free.argtypes=[C.POINTER(Image)]
    rdi=(args.data/'RES.RDI').read_bytes();count=struct.unpack_from('<I',rdi,8)[0]
    assert len(rdi)>=20+49*count
    names={i:rdi[24+49*i:69+49*i].split(b'\0')[0].decode('ascii') for i in range(count)}
    assert all(struct.unpack_from('<I',rdi,20+49*i)[0]==i for i in range(count))
    files={name:(args.data/name).read_bytes() for name in ('RES.RDT','DISK1.RDT','DISK2.RDT')};seen=set();accepted=[];rejected=[];encoding=collections.Counter();tables=0
    def resource(locator):
        selector=((locator&0x3c)>>2)-1;offset=(locator&0xffffffc0)>>4
        if locator&3!=1 or locator<=257 or not 0<=selector<3:return None
        data=list(files.values())[selector]
        if offset+20>len(data):return None
        header=struct.unpack_from('<5I',data,offset)
        if header[0]!=locator or offset+20+header[1]+4*header[4]>len(data):return None
        return data[offset+20:offset+20+header[1]]
    for table_data in files.values():
        offset=0
        while True:
            offset=table_data.find(b'RDA2   \0',offset)
            if offset<0:break
            n=struct.unpack_from('<I',table_data,offset+8)[0]
            if not (7000<n<=count and offset+16+4*n<=len(table_data)):offset+=8;continue
            locators=struct.unpack_from('<'+str(n)+'I',table_data,offset+16);tables+=1;offset+=8
            for rid,name in names.items():
                if not name.startswith('TEX') or rid>=n:continue
                tex=resource(locators[rid])
                if tex is None or len(tex)!=32:continue
                palette_id,bitmap_id=struct.unpack_from('<II',tex,16)
                if max(palette_id,bitmap_id)>=n:continue
                pal,bmp=resource(locators[palette_id]),resource(locators[bitmap_id])
                if pal is None or bmp is None:continue
                digest=hashlib.sha256(tex+pal+bmp).hexdigest();key=(rid,digest)
                if key in seen:continue
                seen.add(key);description=Description();error=C.create_string_buffer(256);image=Image()
                buffers=[C.create_string_buffer(x) for x in (tex,pal,bmp)]
                blobs=[Blob(C.addressof(buf),len(data),0,1) for buf,data in zip(buffers,(tex,pal,bmp))]
                ok=lib.gp_engine_texture_describe(buffers[0],len(tex),C.byref(description),error,256)
                if ok:ok=lib.gp_engine_texture_decode(C.byref(description),C.byref(blobs[1]),C.byref(blobs[2]),C.byref(image),error,256)
                if not ok:
                    rejected.append({'id':rid,'name':name,'reason':error.value.decode(),'source_sha256':digest});continue
                try:
                    actual=C.string_at(image.rgba,image.bytes);packed=bool(description.flags&4);colours=[pal[4+i*3:7+i*3] for i in range(description.palette_count)]
                    values=[]
                    for value in bmp[12:]:values.extend((value&15,value>>4) if packed else (value,))
                    reference=bytes(channel for index in values for channel in (*[c*4 for c in colours[index]],0 if description.flags&1 and index==0 else 255))
                    assert actual==reference,(rid,name)
                    encoding['indexed4' if packed else 'indexed8']+=1
                    accepted.append({'id':rid,'name':name,'pixels':description.width*description.height,'source_sha256':digest,'native_rgba_sha256':hashlib.sha256(actual).hexdigest()})
                finally:lib.gp_engine_image_free(C.byref(image))
    # This known OEM descriptor disagrees with its payload packing. It is an
    # explicit unsupported resource, never inferred into an arbitrary format.
    assert accepted and {(x['id'],x['name']) for x in rejected}=={(7054,'TEX domestar')},rejected
    fonts=[x for x in accepted if 'font' in x['name'].lower()]
    result={'passed':True,'method':'Native C decoder byte-exact against independent palette/index reference; validated local RDI/RDA/RDT record spans','rda_tables':tables,'distinct_tex_pal_bmp_records':len(seen),'accepted':len(accepted),'encoding_counts':dict(encoding),'decoded_pixels':sum(x['pixels'] for x in accepted),'accepted_digest':hashlib.sha256(json.dumps(accepted,sort_keys=True).encode()).hexdigest(),'fonts':fonts,'explicit_unsupported':rejected,'sources':{name:hashlib.sha256(data).hexdigest() for name,data in {'RES.RDI':rdi,**files}.items()},'limits':'Resource decoder only; no game mission, replacement art, GPU residency trace or runtime archive ownership acceptance'}
    args.out.write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))

if __name__=='__main__':main()
