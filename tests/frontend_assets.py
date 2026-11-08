"""Confirm preserved user PNGs and master pack describe identical pixels."""
from pathlib import Path
import hashlib
import json
import struct
import unittest
import zlib
ROOT=Path(__file__).resolve().parents[1]
ASSETS=ROOT/'assets/menus'
class FrontendAssets(unittest.TestCase):
    def test_preserved_artwork_and_pixel_pack(self):
        manifest=json.loads((ASSETS/'manifest.json').read_text())
        self.assertEqual(len(manifest['files']),15)
        for row in manifest['files']:
            data=(ASSETS/row['file']).read_bytes()
            self.assertEqual(len(data),row['bytes'])
            self.assertEqual(hashlib.sha256(data).hexdigest(),row['sha256'])
        data=(ASSETS/'GPoliceMenus.bin').read_bytes()
        self.assertEqual(data[:12],b'GPMENU01'+struct.pack('<I',6));offset=12
        replacements=[next(row for row in manifest['mapping'] if row['id']==ident) for ident in manifest['pack_order']]
        for row in replacements:
            ident,width,height,size,crc=struct.unpack_from('<5I',data,offset);offset+=20
            pixels=data[offset:offset+size];offset+=size
            self.assertEqual((ident,width,height),(row['id'],row['replacement']['width'],row['replacement']['height']))
            self.assertEqual(size,width*height*4);self.assertEqual(zlib.crc32(pixels),crc)
            # Optional image decoder validates lossless pixels, never edits art.
            try:from PIL import Image
            except ImportError:continue
            with Image.open(ASSETS/row['replacement']['source_relative_path']) as image:
                self.assertEqual(image.convert('RGBA').tobytes('raw','BGRA'),pixels)
        self.assertEqual(offset,len(data))
if __name__=='__main__':unittest.main()
