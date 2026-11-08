#!/usr/bin/env python3
"""Compare native bitmap glyph requests with the original44C184 text routine."""
import argparse
import ast
import hashlib
from pathlib import Path
import subprocess
import tempfile
from frontend_image_original import image_bytes

ROOT = Path(__file__).resolve().parents[1]

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--exe', type=Path, required=True)
    parser.add_argument('--sanitize', action='store_true')
    args = parser.parse_args()
    lifted = (ROOT/'generated/recomp_0045.c').read_text()
    body = lifted[lifted.index('L_0044C184:'):]
    body = body[:body.index('\n}')]
    assert hashlib.sha256(body.encode()).hexdigest() == '5b129d085e46fb1c652e3568a37c3937f55f17c337d8628e45cc33fd818658c3'
    tree = ast.parse((ROOT/'tests/native_render_line_original.py').read_text())
    prefix = next(ast.literal_eval(n.value) for n in tree.body
                  if isinstance(n, ast.Assign)
                  and any(isinstance(t, ast.Name) and t.id == 'PREFIX' for t in n.targets))
    prefix = prefix.replace('int gp_native_engine_view(gp_engine_view *view){(void)view;return 0;}',
                            'static int reader(void*,uint32_t,void*,size_t);\n'
                            'int gp_native_engine_view(gp_engine_view *view){*view=(gp_engine_view){.read=reader};return 1;}')
    source = prefix + r'''
#include "bitmap_text.h"
static gp_bitmap_glyph original[256],native[256];static size_t original_count,native_count;
int gp_native_engine_sprite_draw(uint32_t handle,const gp_engine_sprite *sprite){
    assert(native_count<256);native[native_count++]=(gp_bitmap_glyph){handle,*sprite};return 1;
}
void sub_0046C1C0(void){
    assert(original_count<256);gp_bitmap_glyph *g=&original[original_count++];g->handle=g_eax;
    g->sprite=(gp_engine_sprite){g_edx,g_ebx,g_ecx,MEM32(g_esp+4),MEM32(g_esp+8),MEM32(g_esp+12),MEM32(g_esp+16),MEM32(g_esp+20),
        {(uint8_t)MEM32(g_esp+28),(uint8_t)MEM32(g_esp+32),(uint8_t)MEM32(g_esp+36),(MEM32(g_esp+24)&1)?128:255}};
    g_esp+=40;
}
void sub_0044C184(void){uint32_t _cf=0,_flag_a=0,_flag_b=0,_flag_k=FK_NONE;
''' + body + r'''
}
int main(int argc,char **argv){
    assert(argc==2);void *arena=calloc(1,0x800000);assert(arena);g_mem_base=(ptrdiff_t)(uintptr_t)arena;
    FILE *file=fopen(argv[1],"rb");assert(file);assert(fread(hle_ptr(0x400000),1,0x400000,file)==0x400000);fclose(file);
    gp_engine_view view={.read=reader};unsigned cases=0;
    for(unsigned scale=1;scale<=32;scale++)for(unsigned ch=0;ch<256;ch++)for(unsigned mask=0;mask<2;mask++){
        char text[]={'A',(char)ch,'b',0};memcpy(hle_ptr(0x600000),text,sizeof text);
        uint8_t rgba[]={17,113,229,mask?128:255};
        MEM32(0x509c74)=scale;MEM32(0x509c60)=mask;g_eax=0x600000;g_edx=12;g_ebx=24;g_ecx=rgba[0];
        g_esi=0x1234;g_edi=0x5678;g_ebp=0x9abc;g_esp=0x700000;
        MEM32(g_esp)=RECOMP_RETADDR;MEM32(g_esp+4)=rgba[1];MEM32(g_esp+8)=rgba[2];MEM32(g_esp+12)=1;
        original_count=native_count=0;sub_0044C184();
        assert(g_esp==0x700010&&g_esi==0x1234&&g_edi==0x5678&&g_ebp==0x9abc);
        assert(gp_bitmap_text_draw(text,12,24,scale,rgba));
        assert(original_count==native_count);
        for(size_t i=0;i<native_count;i++)assert(!memcmp(&native[i],&original[i],sizeof native[i]));
        cases++;
    }
    gp_bitmap_glyph prepared[2];size_t count=999;const uint8_t white[]={255,255,255,255};
    assert(!gp_bitmap_text_prepare(&view,"ABC",0,0,1,white,prepared,2,&count)&&!count);
    assert(!gp_bitmap_text_prepare(&view,"A",INT32_MAX,0,1,white,prepared,2,&count));
    assert(!gp_bitmap_text_prepare(&view,"A",0,INT32_MAX,1,white,prepared,2,&count));
    assert(!gp_bitmap_text_prepare(&view,"A",0,0,0,white,prepared,2,&count));
    assert(!gp_bitmap_text_prepare(&view,"A",0,0,33,white,prepared,2,&count));
    char long_text[256];memset(long_text,'A',sizeof long_text);
    assert(!gp_bitmap_text_prepare(&view,long_text,0,0,1,white,prepared,2,&count));
    native_count=0;assert(!gp_bitmap_text_draw(long_text,0,0,1,white)&&!native_count);
    assert(gp_bitmap_text_prepare(&view," A",-12,-4,1,white,prepared,2,&count)&&count==1&&prepared[0].sprite.x==-6);
    free(arena);printf("PASS: %u original bitmap glyph cases, source atlases/coordinates/colours/alpha/spacing/ABI and bounded native draw\n",cases);
}
'''
    with tempfile.TemporaryDirectory(prefix='gp-bitmap-original-') as directory:
        directory = Path(directory)
        (directory/'oracle.c').write_text(source)
        (directory/'image.bin').write_bytes(image_bytes(args.exe))
        subprocess.run(['cc', '-std=gnu11', '-O1', '-UNDEBUG', '-DRECOMP_X87_EXTENDED=1',
                        '-DRECOMP_STRICT_DISPATCH=1',
                        *(['-fsanitize=address,undefined', '-g'] if args.sanitize else []),
                        *('-I'+str(ROOT/p) for p in ('src/render', 'generated',
                          'third_party/pcrecomp/runtime/win32hle', 'third_party/pcrecomp/runtime/recomp32')),
                        str(directory/'oracle.c'), str(ROOT/'src/render/bitmap_text.c'),
                        '-lm', '-o', str(directory/'oracle')], check=True)
        subprocess.run([str(directory/'oracle'), str(directory/'image.bin')], check=True)

if __name__ == '__main__':
    main()
