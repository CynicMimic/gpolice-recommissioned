"""Native material timing, PAL surface normals and orbital detail for the editor."""
from functools import lru_cache
import struct
import numpy as np

from assets import first_frame
from media import u16, u32
from world_assets import COMPACT_GROUND, full_vertices, mesh_faces, vertex_normals


@lru_cache(maxsize=512)
def sequence(kit, material):
    if material is None or kit.kind(material) != "ATX":
        return None
    data = kit.get(material)
    offset, count, period = struct.unpack_from("<IHH", data)
    if not count or not period or offset+8*count > len(data):
        raise ValueError("Invalid material clock or frame table")
    return period, tuple(u32(data, offset+8*i) for i in range(count))


@lru_cache(maxsize=800)
def surfaces(kit, rid):
    data = kit.get(rid)
    refs = set(kit.reloc(rid))
    textures = {mat:kit.texture(first_frame(kit,mat)) for mat in {u32(data,p) for p in refs}
                if mat in kit.binding and kit.kind(mat) in ("TEX","ATX")}
    ground = ()
    if u16(data,0)==COMPACT_GROUND:
        ground = [tuple(round(v/4096)*4096 for v in xyz) for xyz in full_vertices(kit.get(4873))]
    groups, triangles = mesh_faces(data, refs, ground, textures)
    return groups, vertex_normals(triangles)


@lru_cache(maxsize=512)
def lit_batches(kit, rid, matrix=None, lamps=()):
    groups, normals = surfaces(kit,rid)
    output = {}
    for mat, vertices in groups.items():
        buf=np.asarray(vertices,dtype="f4").copy()
        n=np.frombuffer(normals[mat],dtype="i2").reshape(-1,4).astype("i4")
        world=n[:,:3] if matrix is None else np.rint(n[:,:3] @ (np.array(matrix).reshape(3,3)/16384)).astype("i4")
        if kit.grid:
            # Imported baseline used in an urban mission without scripted lighting.
            base=np.where(n[:,3]==2,112,np.where(n[:,3]==0,127,54+np.maximum(0,47*(world[:,1]-world[:,0]-world[:,2])/16384)))
            shade=np.repeat(base[:,None],3,axis=1)
            for strength,channel,colour,*normal in lamps:
                if not strength: continue
                direction=(-np.array(normal)*(strength+1))>>10
                lambert=np.maximum(0,(world@direction)>>14) * (n[:,3]!=0)
                rgb=np.array([(colour>>10)&31,(colour>>5)&31,colour&31])*8
                shade+=((127*((lambert[:,None]*rgb*16)>>12))>>12)
        else:
            factor=np.maximum(0,(world@np.array([-2365,2364,-2365]))>>14)
            shade=np.where(n[:,3]==0,127,np.minimum(255,(127*(640+((4080*factor)>>12)))>>12))[:,None]
        buf[:,5:8]*=np.clip(shade,0,255)/128
        buf[:,:3]/=16384
        output[None if mat==-1 else mat]=buf
    return output


@lru_cache(maxsize=1024)
def detail_chain(kit,rid):
    result=[]
    while rid:
        if any(i==rid for i,_ in result):raise ValueError("Cyclic orbital detail chain")
        raw=kit.get(rid)
        if not u16(raw,0)&0x100:return (*result,(rid,0x7fffffff))
        following,distance=struct.unpack_from("<Ii",raw,40)
        result.append((rid,distance));rid=following
    return tuple(result)


def orbital_level(chain,offset):
    x,y,z=(int(abs(v)) for v in offset)
    xy=max(x,y)+(min(x,y)>>1)
    distance=max(xy,z)+(min(xy,z)>>1)
    return next((i for i,(_,threshold) in enumerate(chain) if threshold>=distance),len(chain))
