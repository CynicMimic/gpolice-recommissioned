"""Export the original briefing-group SHPs and textures for menu previews.

These are authored standalone preview shapes, not the live craft hierarchy.
All 45 briefing groups contain SHP/TEX resources and no HRC/SRT resources.
"""
from collections import defaultdict
from pathlib import Path
import struct
from catalog import briefing_catalog
from presentation_assets import decode_texture
from world_assets import mesh_faces, u16, u32


def export_menu_previews(disc, directory):
    folder=Path(directory)/'menu'/'previews';folder.mkdir(parents=True,exist_ok=True)
    records=[]
    for group in sorted({m.briefing_group for m in briefing_catalog(disc)}):
        resources=disc.group(group)
        if any(disc.resource_type(group,r) in (2263,2264) for r in resources):
            raise ValueError('Unexpected menu preview hierarchy; authored standalone shapes required')
        textures={r:decode_texture(disc,r,group) for r in resources if disc.resource_type(group,r)==118}
        shapes=[r for r in resources if disc.resource_type(group,r)==282]
        with (folder/(str(group)+'.bin')).open('wb') as out:
            out.write(b'WOJPRV1\0'+struct.pack('<I',len(textures)))
            for rid,(w,h,rgba) in sorted(textures.items()):
                image=disc.resource(group,u32(disc.resource(group,rid),20));flags=u16(image,6)
                mode=0 if flags&0x200 else 3 if flags&0x400 else 2 if flags&0x800 else 1
                out.write(struct.pack('<IHHI',rid,w,h,mode));out.write(rgba)
            out.write(struct.pack('<I',len(shapes)))
            for rid in shapes:
                raw=disc.resource(group,rid);flags=defaultdict(list)
                batches,surfaces=mesh_faces(raw,set(disc.relocations(group,rid)),[],textures,flags)
                scale=u16(raw,2)
                if not scale:raise ValueError('Zero menu preview shape scale')
                out.write(struct.pack('<III',rid,scale,len(batches)))
                for material,vertices in sorted(batches.items()):
                    if len(vertices)%3 or len(flags[material])*3!=len(vertices):raise ValueError('Menu preview triangle metadata mismatch')
                    out.write(struct.pack('<iI',material,len(vertices)))
                    for i,v in enumerate(vertices):
                        surface=surfaces[material][i//3]
                        normal=surface[i%3] if isinstance(surface,list) else surface
                        out.write(struct.pack('<8f4h',*v,*normal))
                    out.write(struct.pack('<'+'H'*len(flags[material]),*flags[material]))
                records.append(dict(group=group,model=rid,scale=scale,triangles=sum(len(v)//3 for v in batches.values())))
    return records
