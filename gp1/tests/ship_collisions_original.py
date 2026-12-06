#!/usr/bin/env python3
"""Execute OEM pair filtering and player/civilian health branches in an isolated arena.

Transform/deflection and audio calls are recorded, not simulated; no visual proof.
"""
import argparse,hashlib,json,os,re,subprocess,tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
PREFIX=r'''
#define RECOMP_GENERATED_CODE
#include "recomp_types.h"
#include "ship_collisions.h"
#include <assert.h>
#include <stdio.h>
uint32_t g_eax,g_ecx,g_edx,g_esp,g_ebx,g_esi,g_edi,g_ebp;
ptrdiff_t g_mem_base;
static unsigned pairs,deflections,sounds,deaths;
static void callback(uint32_t pc) {
 switch(pc) {
 case 0x47d5b8: pairs++;break;
 case 0x415b80: MEM16(edx)=0;eax=MEM32(MEM32(eax+0x32)+0x18)==0x3eb?31:0;break;
 case 0x47dbf0: break;
 case 0x413618: deaths++;break;
 case 0x4704e0: case 0x40bf70: case 0x4132d8: break;
 default: fprintf(stderr,"Unexpected original call %x\n",pc);abort();
 }
}
uint32_t hle_call_guest(uint32_t pc,int n,const uint32_t *args) {
 if(pc==0x41831c){assert(n==0);deflections++;}
 else {assert(pc==0x43e060 && n==2 && args[1]==0);sounds++;}
 return 0;
}
#undef RECOMP_ENTER
#define RECOMP_ENTER(pc) ((void)0)
#undef RECOMP_CALL
#define RECOMP_CALL(fn) callback((uint32_t)strtoul(#fn+4,NULL,16))
#undef RECOMP_FLAGS_IN
#define RECOMP_FLAGS_IN() ((void)0)
#undef RECOMP_FLAGS_OUT
#define RECOMP_FLAGS_OUT() ((void)0)
#undef RECOMP_BACKEDGE
#define RECOMP_BACKEDGE() ((void)0)
'''
MAIN=r'''
static const uint32_t p=0x600000,n=0x601000,pc=0x602000,nc=0x603000,hit=0x604000;
static void reset_regs(void){eax=edx=ebx=ecx=esi=edi=ebp=0;esp=0x700000;}
static void player(uint32_t mask,unsigned time){
 reset_regs();MEM32(hit+0x1a)=mask;MEM32(hit+0x32)=n;eax=p;edx=hit;ebx=time;sub_00441FD8();
}
static void civilian(unsigned time){
 reset_regs();MEM32(hit+0x1a)=1;MEM32(hit+0x32)=p;eax=n;edx=hit;ebx=time;sub_00414030();
}
int main(int argc,char **argv){
 assert(argc==2);unsigned char *mem=calloc(1,0x800000);assert(mem);g_mem_base=(ptrdiff_t)(uintptr_t)mem;
 FILE *f=fopen(argv[1],"rb");assert(f);assert(!fseek(f,32,SEEK_SET));assert(fread(mem+0x400000,1,0x110000,f)==0x110000);fclose(f);
 MEM32(n)=0x50066c;MEM32(n+0x18)=17;MEM32(n+0x34)=nc;MEM32(p+0x18)=0x3eb;MEM32(p+0x34)=pc;
 MEM32(pc+0x18)=0x50a81c;MEM32(pc+0xcc)=MEM32(nc+0xcc)=0xffffffff;
 const uint32_t bits[]={0x4000,0x200,0x10,0x80000,0x8000,0x400,0x20,0x100000};
 const uint32_t mission[]={0x1000,0x80,0x4,0x20000,0x2000,0x100,0x8,0x40000};
 for(unsigned enabled=0;enabled<2;enabled++){
  assert(gp_ship_collisions_configure(enabled));
  for(unsigned i=0;i<8;i++)for(unsigned reverse=0;reverse<2;reverse++){
   MEM32(nc+0x18)=0x50aa4c+40*i;reset_regs();eax=reverse?nc:pc;edx=reverse?pc:nc;ebx=hit;ecx=1234;pairs=0;
   sub_0047CD58();assert(pairs==enabled);assert(MEM32(hit)==(enabled?10:128));
  }
 }
 /* Execute the original selector in both directions through five attract
    entries, then prove ordinary gameplay resumes without reconfiguration. */
 for(unsigned demo=1;demo<=5;demo++)for(unsigned phase=0;phase<2;phase++) {
  MEM32(0x509e64)=1;MEM32(0x509e68)=0;MEM32(0x505350)=demo;MEM32(0x509e88)=46+demo;
  if(!phase)gp_ship_collision_mission_begin();else gp_ship_collision_attract(0);
  for(unsigned i=0;i<8;i++)for(unsigned reverse=0;reverse<2;reverse++) {
   MEM32(nc+0x18)=0x50aa4c+40*i;reset_regs();eax=reverse?nc:pc;edx=reverse?pc:nc;ebx=hit;ecx=1234;pairs=0;
   sub_0047CD58();assert(pairs==phase);assert(MEM32(hit)==(phase?10:128));
  }
 }
 for(unsigned i=0;i<8;i++){
  MEM32(p+0x1f3)=1000;MEM32(p+0x20f)=0;player(mission[i],1234);assert(MEM32(p+0x1f3)==1000);
  player(mission[i],1234);assert(MEM32(p+0x1f3)==900);
  MEM32(p+0x1f3)=1000;MEM32(p+0x20f)=0;player(bits[i],1234);assert(MEM32(p+0x1f3)==1000);
  player(bits[i],1234);assert(MEM32(p+0x1f3)==900);
  player(bits[i],1235);assert(MEM32(p+0x1f3)==900);
 }
 MEM32(n+0xd0)=100;MEM32(nc+0xc4)=1234;MEM32(nc+0xc8)=0;civilian(1234);assert(MEM32(n+0xd0)==100);
 MEM32(nc+0xc8)=1;civilian(1234);assert(MEM32(n+0xd0)==50);
 civilian(1234);assert(MEM32(n+0xd0)==0 && !deaths);
 civilian(1234);assert((int32_t)MEM32(n+0xd0)==-50 && deaths==1);
 assert(deflections==4 && sounds==4);
 assert(gp_ship_collisions_configure(0));MEM32(n+0xd0)=100;civilian(1234);assert(MEM32(n+0xd0)==69);
 assert(deflections==4 && sounds==4);
 free(mem);puts("PASS OEM execution: 192 directional filter cases including five attract entries and restores, 8 player health equivalence cases, civilian repeated damage and destruction, disabled original damage");
}
'''
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--sanitize',action='store_true');ap.add_argument('--report',type=Path);a=ap.parse_args()
 specs=[('0047CD58',79),('00441FD8',40),('00414030',11)]
 bodies=[];hashes={}
 for name,num in specs:
  s=(ROOT/f'generated/recomp_{num:04d}.c').read_text()
  m=re.search(r'void sub_'+name+r'\(void\) \{.*?(?=\nvoid |\Z)',s,re.S)
  if not m:
   for p in (ROOT/'generated').glob('recomp_*.c'):
    m=re.search(r'void sub_'+name+r'\(void\) \{.*?(?=\nvoid |\Z)',p.read_text(),re.S)
    if m:break
  assert m,name
  bodies.append(m[0]);hashes[name]=hashlib.sha256(m[0].encode()).hexdigest()
 with tempfile.TemporaryDirectory(prefix='gp-ship-original-') as d:
  d=Path(d);src=d/'oracle.c';exe=d/'oracle';src.write_text(PREFIX+'\n'.join(bodies)+MAIN)
  cmd=['cc','-std=gnu11','-O1','-I'+str(ROOT/'src'),'-I'+str(ROOT/'third_party/pcrecomp/runtime/recomp32'),'-I'+str(ROOT/'third_party/pcrecomp/runtime/win32hle'),str(src),str(ROOT/'src/ship_collisions.c'),'-o',str(exe)]
  if a.sanitize:cmd+=['-fsanitize=address,undefined','-fno-sanitize=alignment','-fno-omit-frame-pointer']
  subprocess.run(cmd,check=True);subprocess.run([str(exe),str(ROOT/'local/original-v2.gpn')],check=True,timeout=20,env=dict(os.environ,ASAN_OPTIONS='detect_leaks=0:halt_on_error=1',UBSAN_OPTIONS='halt_on_error=1'))
 report={'passed':True,'sanitized':a.sanitize,'regions_sha256':hashes,'limits':'Original pair and health branches executed; deflection and audio dispatch recorded, not executed.'}
 if a.report:a.report.write_text(json.dumps(report,indent=2)+'\n')
if __name__=='__main__':main()
