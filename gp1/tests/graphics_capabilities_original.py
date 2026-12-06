#!/usr/bin/env python3
"""Execute native capability statements and their original x86 consumers.

Only loading/auxiliary calls are mocked; this is not a full mission load test.
"""
from pathlib import Path
import hashlib, struct, subprocess, tempfile, sys
from unicorn import Uc, UC_ARCH_X86, UC_MODE_32, UC_HOOK_CODE
from unicorn.x86_const import UC_X86_REG_EAX, UC_X86_REG_EBP, UC_X86_REG_ESP, UC_X86_REG_EIP
ROOT = Path(__file__).resolve().parents[1]
source = Path(sys.argv[1]) if len(sys.argv)>1 else ROOT/'src/render/native_session.c'
block = source.read_text().split('case 0x4949d4: {',1)[1].split('break;}',1)[0]
with tempfile.TemporaryDirectory() as directory:
    p = Path(directory)
    (p/'caps.c').write_text('#include <stdint.h>\n#include <stdio.h>\n#include <string.h>\n'
        'static uint8_t memory[256];\n'
        'static void write_bytes(uint32_t a,const void*p,size_t n){memcpy(memory+a,p,n);}\n'
        'static void write32(uint32_t a,uint32_t v){memcpy(memory+a,&v,4);}\n'
        'int main(void){uint32_t eax=16;\n'+block+'\nfwrite(memory+eax,1,0x44,stdout);}\n')
    subprocess.run(['cc','-std=c11','-Wall','-Wextra','-Werror',str(p/'caps.c'),'-o',str(p/'caps')],check=True)
    caps = subprocess.check_output([str(p/'caps')])
assert len(caps)==0x44
budget = struct.unpack_from('<I',caps,0x38)[0]
assert budget==16*1024*1024, f'Animation capability budget is {budget}, expected 16 MiB'
assert struct.unpack_from('<I',caps,8)[0]&4
assert struct.unpack_from('<I',caps,24)[0]==1
assert struct.unpack_from('<I',caps,20)[0]==struct.unpack_from('<I',caps,64)[0]==0
raw=(ROOT/'local/original-v2.gpn').read_bytes()
assert hashlib.sha256(raw).hexdigest()=='26102bf8b21a4cea8b9a8bbe197543568d135b45aa051d421e01116b2903eb64'
u=Uc(UC_ARCH_X86,UC_MODE_32);u.mem_map(0x400000,0x200000);u.mem_write(0x400000,raw[32:32+0x110000]);u.mem_map(0x600000,0x10000)
put=lambda a,v:u.mem_write(a,struct.pack('<I',v&0xffffffff))
word=lambda a:struct.unpack('<I',u.mem_read(a,4))[0]
stack,frame=0x60f000,0x608000
selected=[]
def intercept(uc,address,size,context):
    if address not in (0x47f824,0x46074c):return
    if address==0x47f824:selected.append(uc.reg_read(UC_X86_REG_EAX))
    sp=uc.reg_read(UC_X86_REG_ESP);uc.reg_write(UC_X86_REG_EIP,word(sp));uc.reg_write(UC_X86_REG_ESP,sp+4)
hook=u.hook_add(UC_HOOK_CODE,intercept)
for level in range(4):
    selected.clear();u.reg_write(UC_X86_REG_EBP,frame);u.reg_write(UC_X86_REG_ESP,stack)
    u.mem_write(frame+0x12,caps);u.mem_write(0x504fe1,bytes([level]));put(0x509e88,3)
    for address in (0x509e70,0x509e74,0x51decc,0x51ded0):put(address,0)
    u.emu_start(0x457f78,0x458161,count=20000)
    assert u.reg_read(UC_X86_REG_EIP)==0x458161
    assert word(0x509e70)==[0xffffffff,1,1,2][level]
    assert selected==[[0x514140,0x514630,0x514638],
                      [0x514138,0x51462c,0x514634],
                      [0x514138,0x51462c,0x514634],
                      [0x51413c,0x51462c,0x514634]][level], (level,selected)
    assert word(0x51ded0)==[54,0,11,51][level]
    assert word(0x509e74)==(level!=0)
u.hook_del(hook)
u.mem_write(0x5319a4,caps);u.reg_write(UC_X86_REG_ESP,stack);put(stack,0x5ff000)
u.emu_start(0x43dafc,0x5ff000,count=1000)
assert u.reg_read(UC_X86_REG_EAX)==3, 'Extreme unavailable in original menu'
for haze in (0,1):
    for flare in (0,1):
        u.mem_write(0x5319a4,caps)
        u.mem_write(0x504fd8,b'\x01');u.mem_write(0x504fe0,b'\x01')
        u.mem_write(0x504fdc,bytes([haze]));u.mem_write(0x504fd9,bytes([flare]))
        u.emu_start(0x424e7d,0x424ef0,count=1000)
        assert u.mem_read(0x504fdc,1)==bytes([haze])
        assert u.mem_read(0x504fd9,1)==bytes([flare])
        assert u.mem_read(0x504fd8,1)==u.mem_read(0x504fe0,1)==b'\x00'
print('PASS four original animation/cockpit/scenery choices, Extreme menu limit, and four Haze/Lensflare combinations; legacy AA/filtering remain INI-owned')
