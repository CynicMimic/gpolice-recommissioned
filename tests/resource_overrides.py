#!/usr/bin/env python3
"""Validate bounded C036 parser and source identity gates using synthetic bytes."""
import ctypes as C
import importlib.util
from pathlib import Path
import struct
import subprocess
import tempfile
import zlib
ROOT=Path(__file__).resolve().parents[1]
def crc_fixture(data,target):
    # Solve the 32-bit CRC linear transform for the final four bytes. These
    # synthetic bytes are test-only; they are not original artwork.
    base=zlib.crc32(data);basis={}
    for bit in range(32):
        probe=bytearray(data);probe[-4+bit//8]^=1<<(bit%8)
        value=zlib.crc32(probe)^base;mask=1<<bit
        while value:
            top=value.bit_length()-1
            if top not in basis:basis[top]=(value,mask);break
            v,m=basis[top];value^=v;mask^=m
    value=target^base;mask=0
    while value:
        v,m=basis[value.bit_length()-1];value^=v;mask^=m
    result=bytearray(data)
    for bit in range(32):
        if mask>>bit&1:result[-4+bit//8]^=1<<(bit%8)
    assert zlib.crc32(result)==target
    return bytes(result)
def main():
    with tempfile.TemporaryDirectory(prefix='gp-resource-') as tmp:
        spec=importlib.util.spec_from_file_location('resource_integration',ROOT/'scripts/integrate_resource_overrides.py')
        integration=importlib.util.module_from_spec(spec);spec.loader.exec_module(integration)
        generated=Path(tmp)/'recomp_0080.c'
        original_source=integration.HEADER+'void example(void) {\n'+integration.ANCHOR+'\n}\n'
        generated.write_text(original_source);integration.integrate(Path(tmp))
        integrated=generated.read_bytes();integration.integrate(Path(tmp))
        assert generated.read_bytes()==integrated
        assert integrated.count(integration.HOOK.encode())==1
        generated.write_text(original_source+integration.ANCHOR)
        rejected=generated.read_bytes()
        try:integration.integrate(Path(tmp))
        except ValueError:pass
        else:raise AssertionError('Duplicate source seam was accepted')
        assert generated.read_bytes()==rejected
        library=Path(tmp)/'overrides.so'
        subprocess.run(['cc','-shared','-fPIC','-O2','-Wall','-Wextra','-Werror','-I',str(ROOT/'src'),str(ROOT/'src/resource_overrides.c'),'-o',str(library)],check=True)
        lib=C.CDLL(str(library));lib.gp_resource_overrides_load.argtypes=[C.c_void_p,C.c_size_t]
        lib.gp_resource_overrides_apply.argtypes=[C.POINTER(C.c_uint32),C.c_void_p,C.c_size_t]
        lib.gp_resource_overrides_configure.argtypes=[C.c_int,C.c_char_p]
        header=bytes.fromhex('010040004000020009000200')
        original=crc_fixture(header+bytes(2060-12),0x8f1035de)
        replacement=header+bytes([7])*(2060-12)
        record=struct.pack('<IIII',6947,2060,0x8f1035de,zlib.crc32(replacement))+replacement
        pack=b'GPBMP001'+struct.pack('<I',1)+record
        def load(value):return lib.gp_resource_overrides_load(value,len(value))
        def apply(value=original,location=0x31c9e285,relocations=0,size=2060):
            buf=C.create_string_buffer(value);h=(C.c_uint32*5)(location,size,0,0,relocations)
            return lib.gp_resource_overrides_apply(h,buf,len(value)),buf.raw[:len(value)]
        assert load(pack)==1 and apply()==(1,replacement)
        assert apply(location=0)==(0,original)
        assert apply(relocations=1)==(0,original)
        assert apply(size=2059)==(0,original)
        corrupt=original[:-1]+bytes([original[-1]^1])
        assert apply(corrupt)==(0,corrupt)
        failures=[pack[:-1],pack+b'x',b'BADMAGIC'+pack[8:],pack[:8]+struct.pack('<I',0),
                  pack[:8]+struct.pack('<I',6),pack[:8]+struct.pack('<I',2)+record+record]
        for offset in [12,16,20,24,28,100]:
            bad=bytearray(pack);bad[offset]^=1;failures.append(bytes(bad))
        for bad in failures:
            assert load(pack)==1 and load(bad)==0
            assert lib.gp_resource_overrides_active()==0 and apply()==(0,original)
        for length in range(len(pack)):
            assert load(pack[:length])==0
        assert load(pack)==1
        assert lib.gp_resource_overrides_configure(0,None)==1 and apply()==(0,original)
        assert lib.gp_resource_overrides_configure(1,b'/nonexistent/gp-test-pack')==0
        print('PASS optional resource pack: valid replacement, identity/relocation/size/CRC gates, duplicate/trailing/corrupt/truncated rejection, atomic fallback')
if __name__=='__main__':main()
