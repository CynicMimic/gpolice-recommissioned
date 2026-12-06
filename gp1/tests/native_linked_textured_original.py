#!/usr/bin/env python3
"""Compare linked textured geometry/material against hash-pinned original routines."""
import argparse, hashlib, importlib.util, json, os, re, subprocess, tempfile
from pathlib import Path
import pefile
import native_textured_material_original as base
ROOT=Path(__file__).resolve().parents[1]
ENTRIES=(0x498430,0x498440,0x49a668,0x49a678)
HELPERS={0x4988e0:'acf59f3027412d30fe3b34106c7d96d12730252076f5f42e4148e979057dbbde',0x49ade0:'8e433524ac247e597460cd279f0cf548882328790a42fdc86c417a85ba7e18a0'}
MAIN=base.MAIN.replace('0x499138,0x499608,0x49b5e4,0x49b5f4','0x498430,0x498440,0x49a668,0x49a678').replace('sub_00499138,sub_00499608,sub_0049B5E4,sub_0049B5F4','sub_00498430,sub_00498440,sub_0049A668,sub_0049A678')
MAIN=MAIN.replace('int main(void){','int main(int argc,char **argv){')
MAIN=MAIN.replace('unsigned cases=0,events=0;', '''assert(argc==2);FILE *f=fopen(argv[1],"rb");assert(f);assert(fread(hle_ptr(0x400000),1,0x400000,f)>0);fclose(f);
    unsigned cases=0,events=0;''')
a=MAIN.index('        for(unsigned i=0;i<count;i++){');b=MAIN.index('        gp_engine_textured_material_input in=',a)
MAIN=MAIN[:a]+r'''
        MEM32(0x600000)=0x610000;
        for(unsigned i=0;i<count;i++){
            uint32_t edge=0x610000+i*24,a=0x620000+i*32,b=0x620000+((i+1)%count)*32;
            uint32_t aa=0x630000+i*16,ab=0x630000+((i+1)%count)*16;
            MEM32(edge)=i+1<count?edge+24:0;
            if(rng()&1){uint32_t t=a;a=b;b=t;t=aa;aa=ab;ab=t;}
            MEM32(edge+4)=a;MEM32(edge+8)=b;MEM32(edge+12)=aa;MEM32(edge+16)=ab;
            MEM32(0x630000+i*16)=rng()%(255*65535u);
            MEM32(0x630004+i*16)=rng()%(255*65535u);
            MEM32(0x620000+i*32)=10+i*20|((uint32_t)(uint16_t)(int16_t)-10<<16);
            MEM32(0x620000+i*32+0x1a)=(100+i*100)<<16;
        }
        /* Original edge streams need not be a closed connected ring. Cover
         * initial disconnection, later disconnection and a nonclosing tail,
         * keeping vertex/UV records valid and the linked list acyclic. */
        if(trial%4==1){
            MEM32(0x610000+24+4)=0x620000+2*32;
            MEM32(0x610000+24+8)=0x620000+2*32;
        }else if(trial%4==2){
            MEM32(0x610000+(count-1)*24+4)=0x620000;
            MEM32(0x610000+(count-1)*24+8)=0x620000;
        }else if(trial%4==3){
            for(unsigned i=0;i<count;i++){
                MEM32(0x610000+i*24+4)=0x620000+(rng()%count)*32;
                MEM32(0x610000+i*24+8)=0x620000+(rng()%count)*32;
            }
        }
        write_float(record+0x2c,1.f/255.f);write_float(record+0x30,1.f/255.f);
''' +MAIN[b:]
MAIN=MAIN.replace('eax=0x600500;ebx=0x11223344;ecx=0x22334455;edx=0x33445566;',r'''
        gp_engine_view view={reader,NULL,0,640,480,320,240,0,1,1000};
        gp_engine_face face;uint8_t tint[4]={255,255,255,(family&1)?in.opacity:255};
        if(family<2){tint[0]=MEM32(0x53e01c);tint[1]=MEM32(0x53e00c);tint[2]=MEM32(0x53e004);}
        assert(gp_engine_decode_textured_face(&view,0x600000,tint,&face,error,sizeof error));
        eax=0x600000;ebx=0x11223344;ecx=0x22334455;edx=0x600500;''')
MAIN=MAIN.replace('        events+=n;cases++;',r'''
        for(unsigned i=0;i<count;i++){
            float original[8];memcpy(original,hle_ptr(0x650000+i*32),32);
            gp_render_vertex *v=&face.vertices[i];
            uint32_t rgba=(uint32_t)v->rgba[3]<<24|(uint32_t)v->rgba[0]<<16|(uint32_t)v->rgba[1]<<8|v->rgba[2];
            if(original[0]!=v->x||original[1]!=v->y||fabsf(original[6]-v->u)>2e-7f||fabsf(original[7]-v->v)>2e-7f||MEM32(0x650010+i*32)!=rgba){
                fprintf(stderr,"geometry mismatch family%u trial%u vertex%u original xy%g,%g uv%g,%g rgba%08x native xy%g,%g uv%g,%g rgba%08x\n",family,trial,i,original[0],original[1],original[6],original[7],MEM32(0x650010+i*32),v->x,v->y,v->u,v->v,rgba);abort();
            }
        }
        events+=n;cases++;''')
MAIN=MAIN.replace('PASS OEM textured material:', 'PASS OEM linked textured geometry/material:')
def main():
    ap=argparse.ArgumentParser(description=__doc__);ap.add_argument('--exe',type=Path,required=True);ap.add_argument('--sanitize',action='store_true');ap.add_argument('--report',type=Path);args=ap.parse_args()
    manifest=json.loads((ROOT/'src/render/oem-seams.json').read_text())
    if hashlib.sha256(args.exe.read_bytes()).hexdigest()!=manifest['original_sha256']:raise ValueError('Unsupported original')
    spec=importlib.util.spec_from_file_location('integrator',ROOT/'scripts/integrate_native_render.py');mod=importlib.util.module_from_spec(spec);spec.loader.exec_module(mod)
    found={}
    for p in (ROOT/'generated').glob('recomp_*.c'):
        for m in re.finditer(r'^void sub_([0-9A-F]+)\(void\) \{.*?^\}',p.read_text(),re.M|re.S):
            e=int(m[1],16)
            if e not in (*ENTRIES,*HELPERS):continue
            body=m[0]
            if e in ENTRIES:body=body.replace(mod.hook(e),'').replace(f'    gp_native_session_require_frame(0x{e:08X}u);\n','')
            pin=HELPERS.get(e) or manifest['primitive_entry_source_sha256'][f'0x{e:08X}']
            if hashlib.sha256(body.encode()).hexdigest()!=pin:raise ValueError(f'Changed original {e:x}')
            if e in found:raise ValueError('Duplicate original')
            found[e]=body
    if len(found)!=6:raise ValueError('Missing original')
    with tempfile.TemporaryDirectory(prefix='gp-linked-textured-') as td:
        p=Path(td);src=p/'oracle.c';image=p/'image.bin';binary=p/'oracle'
        src.write_text(base.PREFIX+'\n#include "engine_geometry.h"\n'+'\n'.join(found[e] for e in (*HELPERS,*ENTRIES))+MAIN)
        image.write_bytes(pefile.PE(str(args.exe)).get_memory_mapped_image())
        san=['-fsanitize=address,undefined','-fno-omit-frame-pointer'] if args.sanitize else []
        includes=['-I'+str(ROOT/x) for x in ('src/render','generated','third_party/pcrecomp/runtime/win32hle','third_party/pcrecomp/runtime/recomp32')]
        objects=[]
        for name in ('engine_textured_material','engine_geometry'):
            obj=p/(name+'.o');objects.append(str(obj));subprocess.run(['cc','-std=c11','-O1','-UNDEBUG',*includes,*san,'-c',str(ROOT/'src/render'/(name+'.c')),'-o',str(obj)],check=True)
        subprocess.run(['cc','-std=gnu11','-O1','-UNDEBUG','-DRECOMP_X87_EXTENDED=1','-DRECOMP_STRICT_DISPATCH=1',*includes,*san,*( ['-fno-sanitize=alignment'] if args.sanitize else []),str(src),*objects,'-lm','-o',str(binary)],check=True)
        subprocess.run([str(binary),str(image)],check=True,env=os.environ|{'ASAN_OPTIONS':'detect_leaks=0:halt_on_error=1','UBSAN_OPTIONS':'halt_on_error=1:print_stacktrace=1'})
    if args.report:args.report.write_text(json.dumps({'passed':True,'cases':32768,'sanitized':args.sanitize,'original_sha256':manifest['original_sha256'],'helper_sha256':{hex(k):v for k,v in HELPERS.items()}},indent=2)+'\n')
if __name__=='__main__':main()
