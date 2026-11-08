#!/usr/bin/env python3
"""Verify native Mouse takeover against the hash-pinned original activity block.

Uses only the already captured original dx/dy/button edge. No game, input device,
renderer, state writes into a process, or original executable upload is needed.
"""
import argparse
import ast
import hashlib
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'scripts'))
from integrate_mouse_menu import hooks

def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--sanitize',action='store_true');a=ap.parse_args()
    old,new,count=hooks()[0];assert count==1
    source=(ROOT/'generated/recomp_0027.c').read_text().replace(new,old)
    body=source[source.index('L_0042CE71:'):source.index('L_0042CF73:')]
    assert hashlib.sha256(body.encode()).hexdigest()=='d9c353f9006c928778f90aeb2eb5e538f161aa504d861132197a94a7b3cdcd9e'
    assert body.count(old)==1
    tree=ast.parse((ROOT/'tests/native_render_line_original.py').read_text())
    prefix=next(ast.literal_eval(n.value) for n in tree.body if isinstance(n,ast.Assign) and any(isinstance(t,ast.Name) and t.id=='PREFIX' for t in n.targets))
    code=prefix+r'''
static unsigned ticks,clock_calls,active;
void sub_00482540(void){g_eax=ticks;++clock_calls;g_esp+=4;}
static int gp_mouse_menu_pointer_activity(int dx,int dy,unsigned edge){return active&&(dx||dy||edge);}
'''
    for name,block in [('original',body),('native',body.replace(old,new))]:
        code+='static void '+name+'(void){uint32_t _flag_a=0,_flag_b=0,_flag_k=0,_cf=0;\n'+block+'\nL_0042CF73:;\n}\n'
    code+=r'''
static void setup(unsigned now,unsigned next,int dx,int dy,unsigned edge){
    memset(hle_ptr(0x500000),0,0x40000);ticks=now;clock_calls=0;
    g_esp=0x700000;g_ebp=0x701000;
    MEM32(0x506e40)=now;MEM32(0x506e44)=next;
    MEM32(0x505234)=0x600000;MEM32(0x5052fc)=1;MEM32(0x506e54)=1;MEM32(0x506e4c)=51;
    MEM32(g_ebp-12)=(unsigned)dx;MEM32(g_ebp-8)=(unsigned)dy;MEM32(0x5052f4)=edge;
}
static unsigned output[18];
static void remember(void){
    memcpy(output,hle_ptr(0x506e40),24);memcpy(output+6,hle_ptr(0x5052f4),12);
    memcpy(output+9,hle_ptr(0x52d8a4),8);output[11]=MEM32(0x505624);output[12]=clock_calls;
    output[13]=g_eax;output[14]=g_ecx;output[15]=g_edx;output[16]=g_edi;output[17]=g_esp;
}
static void unchanged(unsigned now,unsigned next,int dx,int dy,unsigned edge,unsigned enabled){
    unsigned expected[18];active=enabled;setup(now,next,dx,dy,edge);original();remember();memcpy(expected,output,sizeof output);
    setup(now,next,dx,dy,edge);native();remember();assert(!memcmp(output,expected,sizeof output));
}
int main(void){
    void *arena=calloc(1,0x800000);assert(arena);g_mem_base=(ptrdiff_t)(uintptr_t)arena;
    unsigned checked=0;
    const int delta[][3]={{0,0,0},{1,0,0},{0,-1,0},{0,0,1},{-17,4,0},{0,0,4},{INT32_MIN,INT32_MAX,0}};
    for(unsigned now=0;now<200;++now)for(unsigned i=0;i<7;++i){
        int dx=delta[i][0],dy=delta[i][1];unsigned edge=(unsigned)delta[i][2];
        /* Outside Mouse: byte/register-equivalent to the unmodified block. */
        unchanged(now,100,dx,dy,edge,0);++checked;
        /* Due timers and quiet samples retain the original behavior exactly. */
        if(now>=100||!i){unchanged(now,100,dx,dy,edge,1);++checked;continue;}
        active=1;setup(now,100,dx,dy,edge);original();
        assert(MEM32(0x5052fc)==1&&MEM32(0x506e54)==1&&MEM32(0x506e4c)==51&&clock_calls==0);
        setup(now,100,dx,dy,edge);native();
        assert(!MEM32(0x5052fc)&&!MEM32(0x506e54)&&!MEM32(0x506e4c));
        assert(clock_calls==2&&MEM32(0x506e44)==now+100&&MEM32(0x505624)==now);
        assert(MEM32(0x52d8a4)==(unsigned)dx&&MEM32(0x52d8a8)==(unsigned)dy&&g_esp==0x700000);
        /* The next quiet poll cannot replay the consumed motion/button edge. */
        ticks=now+1;MEM32(0x506e40)=ticks;MEM32(g_ebp-12)=MEM32(g_ebp-8)=MEM32(0x5052f4)=0;
        native();assert(clock_calls==2&&!MEM32(0x5052fc)&&MEM32(0x505624)==now);++checked;
    }
    free(arena);printf("PASS: %u original activity comparisons; early consumed events, no replay, quiet/due/outside-editor parity\n",checked);
}
'''
    with tempfile.TemporaryDirectory(prefix='gp-mouse-activity-') as tmp:
        tmp=Path(tmp);(tmp/'oracle.c').write_text(code)
        command=['cc','-std=gnu11','-O1','-UNDEBUG','-DRECOMP_X87_EXTENDED=1','-DRECOMP_STRICT_DISPATCH=1',
            '-I'+str(ROOT/'src'),'-I'+str(ROOT/'src/render'),'-I'+str(ROOT/'generated'),
            '-I'+str(ROOT/'third_party/pcrecomp/runtime/win32hle'),'-I'+str(ROOT/'third_party/pcrecomp/runtime/recomp32')]
        if a.sanitize:command+=['-fsanitize=address,undefined','-fno-omit-frame-pointer']
        subprocess.run(command+[str(tmp/'oracle.c'),'-lm','-o',str(tmp/'oracle')],check=True)
        subprocess.run([str(tmp/'oracle')],check=True)

if __name__=='__main__':main()
