#!/usr/bin/env python3
"""Validate the exact OEM initial image, including Watcom's zero-pointer BSS.

Supply the original EXE and a prepared state. This tests original file-backed
sections byte-for-byte and checks the independently specified BSS addresses.
"""
import argparse, hashlib, pathlib, struct
ap=argparse.ArgumentParser(description=__doc__)
ap.add_argument('original',type=pathlib.Path)
ap.add_argument('snapshot',type=pathlib.Path)
a=ap.parse_args(); raw=a.original.read_bytes(); snap=a.snapshot.read_bytes()
assert hashlib.sha256(raw).hexdigest()=='7bfd6236c0f6fd04103b3f7d85427598a2a9cce2e67cb205bbc3beca4d099c25'
magic,base,size,entry,rr,rs,n=struct.unpack_from('<8s6I',snap)
assert (magic,base,size,entry,n)==(b'GPNAT001',0x400000,0x445000,0x4beb4c,144)
image=snap[32:32+size]
assert len(image)==size
assert image[:0x400]==raw[:0x400]
assert not any(image[0x12c000:0x403600]),'OEM BSS contains file bytes instead of zeros'
for va,offset,length in [(0x1000,0x400,0xf6e00),(0xf8000,0xf7200,0x1000),
                         (0xf9000,0xf8200,0x33000),(0x404000,0x12b200,0x15a00),
                         (0x41a000,0x140c00,0x2a800)]:
    assert image[va:va+length]==raw[offset:offset+length]
assert hashlib.sha256(snap).hexdigest()=='26102bf8b21a4cea8b9a8bbe197543568d135b45aa051d421e01116b2903eb64'
print('OEM state: initialized sections match original; complete BSS is zero; snapshot hash matches')
