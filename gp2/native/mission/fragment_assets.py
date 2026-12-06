"""Authored urban destruction chunks and their later polygon splinters."""
from collections import defaultdict
import struct
from world_assets import polygons, u16, u32

GROUP_KEY = 0x10000

def fragment_parts(data, relocations):
    """GP3DGR d38a0/d33b0 centres, with references to material-sorted triangles."""
    faces = polygons(data, relocations)
    tagged = {u16(data,p)&0x6400 for p,_,_ in faces} - {0}
    if not tagged:
        return []
    scale, vertex = u16(data,2), u16(data,16)
    points = [struct.unpack_from('<3h',data,vertex+8*i) for i in range(data[8])]
    material_faces = defaultdict(list)
    for ordinal,(p,kind,indices) in enumerate(faces):
        material_faces[u32(data,p+4) if kind in (2,6) else -1].append((ordinal,len(indices)-2))
    triangles = {}; next_triangle = 0
    for material, rows in sorted(material_faces.items()):
        for ordinal,count in rows:
            triangles[ordinal] = list(range(next_triangle,next_triangle+count))
            next_triangle += count
    parts = []
    for mask in sorted(tagged):
        members = [i for i,(p,_,_) in enumerate(faces) if u16(data,p)&0x6400 == mask]
        first = [points[faces[i][2][0]] for i in members]
        centre = [((min(p[k] for p in first)+max(p[k] for p in first))>>1)*scale>>8 for k in range(3)]
        parts.append((GROUP_KEY|mask,mask,centre,[t for i in members for t in triangles[i]]))
    for ordinal,(p,_,indices) in enumerate(faces):
        mask = u16(data,p)&0x6400
        if not mask:
            continue
        corners = list(indices) if len(indices)==4 else [indices[0],*indices]
        centre = [(sum(points[i][k] for i in corners)>>2)*scale>>8 for k in range(3)]
        parts.append((ordinal,mask,centre,triangles[ordinal]))
    return parts

def export_fragment_parts(path, disc, group, models, compact):
    records = []
    for model in sorted(models):
        if model in compact:
            continue
        parts = fragment_parts(disc.resource(group,model),set(disc.relocations(group,model)))
        if parts:
            records.append((model,parts))
    with path.open('wb') as out:
        out.write(b'WOJFRG1\0');out.write(struct.pack('<I',len(records)))
        for model,parts in records:
            out.write(struct.pack('<2I',model,len(parts)))
            for key,mask,centre,triangles in parts:
                out.write(struct.pack('<2I3iI',key,mask,*centre,len(triangles)))
                out.write(struct.pack('<'+'I'*len(triangles),*triangles))
