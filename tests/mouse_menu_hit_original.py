#!/usr/bin/env python3
"""Execute the original hit test and original bottom-label drawing arithmetic.

This isolated data/geometry oracle does not launch the game or submit graphics.
"""
import hashlib
import ast
from pathlib import Path
import re
import subprocess
import tempfile
ROOT=Path(__file__).resolve().parents[1]
def main():
    s=(ROOT/'generated/recomp_0027.c').read_text()
    hit=re.search(r'^void sub_0042D008\(void\) \{.*?^\}',s,re.M|re.S)[0]
    assert hashlib.sha256(hit.encode()).hexdigest()=='c3ecd4b93f76ff201ca6ac63acbb5bdd53e2984decaae53a33d38a65b7c28c8e'
    s=(ROOT/'generated/recomp_0032.c').read_text()
    draw=s[s.index('L_004362A0:'):s.index('    /* cmp MEM32(ebp + 0x46), 1 */')]
    assert hashlib.sha256(draw.encode()).hexdigest()=='ef52509718675099c7997005489a0089cdcafb0af0812bb6e18130fd917842fd'
    tree=ast.parse((ROOT/'tests/native_render_line_original.py').read_text())
    prefix=next(ast.literal_eval(n.value) for n in tree.body if isinstance(n,ast.Assign) and any(isinstance(t,ast.Name) and t.id=='PREFIX' for t in n.targets))
    source=prefix+r'''
#include "mouse_menu_layout.h"
static unsigned drawn,positions[3][3];
void sub_00425F48(void){assert(drawn<3);positions[drawn][0]=g_eax;positions[drawn][1]=g_edx;positions[drawn++][2]=g_ebx;g_esp+=12;}
static void draw_bottom(void){uint32_t _flag_a=0,_flag_b=0,_cf=0,_flag_k=0;
'''+draw+'\n}\n'+hit+r'''
static unsigned select_at(unsigned x,unsigned y){
    g_esp=0x700000;g_eax=0x506234;g_edx=17;g_esi=0x1234;g_ebp=0x5678;g_ecx=0x9abc;g_ebx=0xdef0;
    MEM32(0x5052ec)=x-16;MEM32(0x5052f0)=y-16;sub_0042D008();
    assert(g_esp==0x700004&&g_esi==0x1234&&g_ebp==0x5678&&g_ecx==0x9abc&&g_ebx==0xdef0);return g_eax;
}
int main(void){
    void *arena=calloc(1,0x800000);assert(arena);g_mem_base=(ptrdiff_t)(uintptr_t)arena;
    const uint32_t original[17][4]={{120,157,230,170},{120,177,230,190},{120,197,230,210},{120,214,230,216},
      {120,220,230,232},{120,236,230,248},{120,252,230,264},{120,268,230,280},{120,284,230,296},
      {120,300,230,312},{120,316,230,328},{120,332,230,344},{120,348,230,360},{120,364,230,376},
      {490,398,510,410},{116,398,166,410},{241,146,396,158}};
    memcpy(hle_ptr(0x506234),original,sizeof original);
    assert(select_at(498,425)==128); /* Original visible OK is unreachable. */
    g_esp=0x700000;g_ebp=0x710000;g_edi=380;g_ebx=18;MEM32(g_ebp+0x72)=90;
    MEM8(g_ebp+0x7a)=4;MEM8(0x506953)=128;MEM32(g_ebp-0x42)=0x4fb4c8;MEM32(g_ebp-0x3e)=0x4fb4cc;
    draw_bottom();assert(drawn==3&&g_esp==0x700000);
    const unsigned expected[3][3]={{0x4fbf18,116,388},{0x4fb4c8,490,418},{0x4fb4cc,115,418}};
    assert(!memcmp(positions,expected,sizeof expected));
    memcpy(hle_ptr(0x506314),gp_mouse_bottom_rectangles,sizeof gp_mouse_bottom_rectangles);
    for(unsigned y=16;y<480;y++)for(unsigned x=16;x<640;x++){
        unsigned want=128;
        for(unsigned row=0;row<17;row++){
            const uint32_t *r=row<14?original[row]:gp_mouse_bottom_rectangles[row-14];
            if(x>=r[0]&&x<=r[2]&&y>=r[1]&&y<=r[3]){want=row;break;}
        }
        assert(select_at(x,y)==want);
    }
    assert(select_at(498,425)==15&&select_at(140,425)==16&&select_at(220,395)==14);
    for(unsigned i=0;i<3;i++)assert(select_at(positions[i][1],positions[i][2])==14+i);
    free(arena);puts("PASS: original bottom draw coordinates, 289536 original hit tests, cursor hotspot and preserved registers");
}
'''
    with tempfile.TemporaryDirectory(prefix='gp-mouse-hit-') as d:
        d=Path(d);(d/'oracle.c').write_text(source)
        subprocess.run(['cc','-std=gnu11','-O1','-UNDEBUG','-DRECOMP_X87_EXTENDED=1','-DRECOMP_STRICT_DISPATCH=1',
          '-I'+str(ROOT/'src'),'-I'+str(ROOT/'src/render'),'-I'+str(ROOT/'generated'),
          '-I'+str(ROOT/'third_party/pcrecomp/runtime/win32hle'),'-I'+str(ROOT/'third_party/pcrecomp/runtime/recomp32'),
          str(d/'oracle.c'),'-lm','-o',str(d/'oracle')],check=True)
        subprocess.run([str(d/'oracle')],check=True)
if __name__=='__main__':main()
