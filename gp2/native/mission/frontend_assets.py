"""Original PAL front-end artwork for native PC campaign menus.

Only owned-disc pixels are exported, into the private mission cache. No card
images, card data or emulation are used. The fonts' packed glyph coordinates
are in frontend.cpp; dimensions below guard that contract.
"""
import struct
from presentation_assets import decode_texture

TEXTURES = {117:(64,64),175:(64,64),219:(64,64),133:(64,64),136:(64,64),139:(64,64),210:(64,64),213:(64,64),216:(32,32),
            192:(16,16),195:(16,16),157:(32,32),163:(32,32)}


def export_frontend(disc, directory):
    textures=[]
    for rid,expected in TEXTURES.items():
        w,h,rgba=decode_texture(disc,rid,112)
        if (w,h)!=expected:
            raise ValueError(f'Unexpected PAL front-end texture {rid}: {w}x{h}')
        textures.append((rid,w,h,rgba))
    prompt=disc.resource(17,19)
    if len(prompt)!=64*16*2:raise ValueError('Unexpected PAL title prompt')
    pixels=bytearray()
    for (value,) in struct.iter_unpack('<H',prompt):
        pixels.extend([(((value>>shift)&31)<<3)|(((value>>shift)&31)>>2) for shift in (0,5,10)])
        pixels.append(255 if value else 0)
    textures.append((19,64,16,pixels))
    raw=disc.resource(271,272)
    if len(raw)!=512*256*2:
        raise ValueError('Unexpected PAL front-end background')
    rgba=bytearray()
    for (value,) in struct.iter_unpack('<H',raw):
        for shift in (0,5,10):
            channel=(value>>shift)&31
            rgba.append((channel<<3)|(channel>>2))
        rgba.append(255)
    textures.append((272,512,256,rgba))
    with (directory/'frontend.bin').open('wb') as out:
        out.write(b'WOJUI001'+struct.pack('<I',len(textures)))
        for rid,w,h,rgba in textures:
            out.write(struct.pack('<IHH',rid,w,h));out.write(rgba)
