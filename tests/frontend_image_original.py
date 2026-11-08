#!/usr/bin/env python3
"""Execute the hash-pinned original cached-background geometry, without graphics.

The oracle reads original prepared vertices only for comparison. The native
implementation uses whole original source images and never reads those buffers.
"""
import argparse
import ast
import hashlib
from pathlib import Path
import struct
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
OEM_SHA = '7bfd6236c0f6fd04103b3f7d85427598a2a9cce2e67cb205bbc3beca4d099c25'
BODY_SHA = '1c278db278d4ed7bc9e5f6922dd66913a0dd12b52b0b640fc17fcef9b9cffbd4'

def image_bytes(exe):
    data = exe.read_bytes()
    assert hashlib.sha256(data).hexdigest() == OEM_SHA
    pe, = struct.unpack_from('<I', data, 0x3c)
    assert data[pe:pe+4] == b'PE\0\0'
    count, = struct.unpack_from('<H', data, pe+6)
    optional_size, = struct.unpack_from('<H', data, pe+20)
    base, = struct.unpack_from('<I', data, pe+24+28)
    assert base == 0x400000
    image = bytearray(0x400000)
    for n in range(count):
        section = pe+24+optional_size+n*40
        _, va, size, offset = struct.unpack_from('<IIII', data, section+8)
        if not offset or va >= len(image):
            continue  # Original BSS and out-of-arena relocation/resources.
        assert va+size <= len(image) and offset+size <= len(data)
        image[va:va+size] = data[offset:offset+size]
    return image

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--exe', type=Path, required=True)
    args = parser.parse_args()
    lifted = (ROOT/'generated/recomp_0108.c').read_text()
    body = lifted[lifted.index('L_004A6900:'):lifted.index('\nL_004A6CF6:')]
    assert hashlib.sha256(body.encode()).hexdigest() == BODY_SHA
    colour = lifted[lifted.index('L_004A6823:'):lifted.index('\nL_004A68AF:')]
    assert hashlib.sha256(colour.encode()).hexdigest() == 'aaf642a377042486190338c15abd9c7f5038e54280073ccdabd3e36340f9926c'
    tree = ast.parse((ROOT/'tests/native_render_line_original.py').read_text())
    prefix = next(ast.literal_eval(n.value) for n in tree.body
                  if isinstance(n, ast.Assign)
                  and any(isinstance(t, ast.Name) and t.id == 'PREFIX' for t in n.targets))
    prefix = prefix.replace('void sub_004A0D08(void){abort();}void sub_004A08B8(void){abort();}',
                            'void sub_004A0D08(void){g_esp+=4;}void sub_004A08B8(void){g_esp+=4;}')
    colour_source = r'''
int gp_frontend_bgr555(const uint8_t *,size_t,unsigned,unsigned,uint8_t **,char *,size_t);
void original_colour(void){
 uint32_t _cf=0,_flag_a=0,_flag_b=0,_flag_k=FK_NONE;int _df=1;
''' + colour + '\n}\n'
    source = prefix + colour_source + r'''
void sub_00494ED4(void){g_esp+=4;}
void sub_004A6900(void){
    uint32_t _cf=0,_flag_a=0,_flag_b=0,_flag_k=FK_NONE;int _df=1;
''' + body + r'''
L_004A7050: abort(); /* This oracle exercises the original cached path only. */
L_004A6CF6: abort(); /* Cache creation/API code is not part of this oracle. */
}
int main(int argc,char **argv){
    assert(argc==2);void *arena=calloc(1,0x800000);assert(arena);g_mem_base=(ptrdiff_t)(uintptr_t)arena;
    FILE *file=fopen(argv[1],"rb");assert(file);assert(fread(hle_ptr(0x400000),1,0x400000,file)==0x400000);fclose(file);
    const uint32_t rects[6][4]={{0,0,256,256},{256,0,256,256},{512,0,128,256},
                               {0,256,256,224},{256,256,256,224},{512,256,128,224}};
    assert(!memcmp(hle_ptr(0x52577c),rects,sizeof rects));
    unsigned coverage[640*480]={0};
    for(unsigned test=0;test<64;test++){
        MEM32(0x57969c)=1;MEM8(0x57962c)=2;MEM8(0x5689f8)=0x80;
        MEM32(0x579678)=0x650000;MEM32(0x57968c)=0x660000;MEM32(0x579684)=0;MEM32(0x579688)=0;
        g_eax=0;g_edx=test*13;g_ebx=test*19;g_ecx=test*27;
        g_esi=0x1234;g_edi=0x5678;g_ebp=0x9abc;g_esp=0x700000;
        MEM32(g_esp)=RECOMP_RETADDR;MEM32(g_esp+4)=test*31;
        MEM32(g_esp+8)=test+3;MEM32(g_esp+12)=test+7;MEM32(g_esp+16)=1;
        g_fp_top=0;sub_004A6900();
        assert(g_esp==0x700014&&g_esi==0x1234&&g_edi==0x5678&&g_ebp==0x9abc);
        assert(MEM32(0x579684)==24&&MEM32(0x579688)==12);
        for(unsigned tile=0;tile<6;tile++)for(unsigned corner=0;corner<4;corner++){
            uint32_t a=0x650000+(tile*4+corner)*32;float x,y;
            memcpy(&x,hle_ptr(a),4);memcpy(&y,hle_ptr(a+4),4);
            assert(x==rects[tile][0]+((corner==1||corner==2)?rects[tile][2]:0));
            assert(y==rects[tile][1]+((corner>=2)?rects[tile][3]:0));
            assert(MEM32(a+16)==0xffffffffu);
        }
    }
    for(unsigned tile=0;tile<6;tile++)for(unsigned y=rects[tile][1];y<rects[tile][1]+rects[tile][3];y++)
      for(unsigned x=rects[tile][0];x<rects[tile][0]+rects[tile][2];x++)coverage[y*640+x]++;
    for(unsigned i=0;i<640*480;i++)assert(coverage[i]==1);
    /* Execute the actual OEM upload loop with RGB555 destination masks.
     * 4A66DB/6712/674A derive red/green/blue offsets at84/90/78 respectively.
     * LOW source bits feed red (EBX); HIGH bits feed blue (EDX). */
    for(unsigned i=0;i<65536;i++)MEM16(0x100000+i*2)=i;
    g_eax=0x100000;g_edi=0x130000;g_ebp=0;g_esp=0x700000;
    MEM32(g_esp+0x8c)=65536;MEM32(g_esp+0x94)=0;MEM32(g_esp+0x9c)=0;MEM32(g_esp+0x98)=0;
    MEM32(g_esp+0x84)=10;MEM32(g_esp+0x90)=5;MEM32(g_esp+0x78)=0;
    original_colour();uint8_t *rgba=NULL;char error[256];
    assert(gp_frontend_bgr555(hle_ptr(0x100000),131072,256,256,&rgba,error,sizeof error));
    for(unsigned i=0;i<65536;i++){unsigned original=MEM16(0x130000+i*2);
      assert(rgba[i*4]==((original>>10)&31)*255/31);
      assert(rgba[i*4+1]==((original>>5)&31)*255/31);
      assert(rgba[i*4+2]==(original&31)*255/31&&rgba[i*4+3]==255);
    }
    free(rgba);puts("PASS: all 65536 BGR555 colours match the original upload loop");
    free(arena);puts("PASS: original six background tiles cover640x480 exactly, ignore caller rectangle, preserve ABI;64 prepared-geometry cases");
}
'''
    with tempfile.TemporaryDirectory(prefix='gp-image-original-') as directory:
        directory = Path(directory)
        (directory/'oracle.c').write_text(source)
        (directory/'image.bin').write_bytes(image_bytes(args.exe))
        subprocess.run(['cc', '-std=gnu11', '-O1', '-UNDEBUG', '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections', '-DRECOMP_X87_EXTENDED=1',
                        '-DRECOMP_STRICT_DISPATCH=1',
                        *('-I'+str(ROOT/p) for p in ('src/render', 'generated',
                          'third_party/pcrecomp/runtime/win32hle', 'third_party/pcrecomp/runtime/recomp32')),
                        str(directory/'oracle.c'), str(ROOT/'src/render/frontend_background.c'), '-lm', '-o', str(directory/'oracle')], check=True)
        subprocess.run([str(directory/'oracle'), str(directory/'image.bin')], check=True)

if __name__ == '__main__':
    main()
