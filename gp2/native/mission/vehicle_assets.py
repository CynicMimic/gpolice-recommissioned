"""Read the PAL player placement, rearm instructions and original overlay weapon labels."""
import struct
from functools import lru_cache
from catalog import word, cstring
from pal_disc import form1_data

# Offsets within the original overlay's two contiguous label-pointer arrays.
# For GAMEGYRO the two vehicle classes share the larger 21-entry array.
FAMILIES = {
    3038: ("Havoc", 0, "GAMEGYRO.BIN", 0x80108c90, 0xe694, 0, 15, 21),
    3365: ("Venom", 1, "GAMEGYRO.BIN", 0x80108c90, 0xe694, 0, 15, 21),
    782: ("Rhino", 3, "GAMEGYRO.BIN", 0x80108c90, 0xe694, 15, 6, 21),
    3483: ("Raptor", 7, "GAMERAPT.BIN", 0x80108c90, 0x16cf8, 0, 9, 9),
    953: ("Corsair", 6, "GP3DSP.BIN", 0x800b5b80, 0x3032c, 0, 7, 7),
}


def deployment(data):
    first = word(data, word(data, 16))
    action = word(data, word(data, first+8))
    if data[first+2:first+4] != b"\x00\x01" or word(data, action) != 5:
        raise ValueError("Expected an Appear instruction on first deployment")
    placed = word(data, action+4)
    model = word(data, placed+12)
    if word(data, placed+64) != FAMILIES[model][1]:
        raise ValueError("Player type differs from the expected original model")
    return placed, model


def placed_models(script):
    """Walk the PAL entity list, including players created after deployment."""
    count, = struct.unpack_from("<H", script)
    entity = word(script, 8)
    for _ in range(count):
        nxt, kind = struct.unpack_from("<Ii", script, entity)
        if kind >= 0:
            yield script[entity+9], word(script, entity+12)
        entity = nxt


def handover_models(script, initial):
    return sorted({model for role, model in placed_models(script)
                   if role in (0, 14) and model != initial and model in PLAYER_MOUNTS})


@lru_cache(maxsize=8)
def weapon_names(disc, model):
    _, _, file, base, table, start, count, stride = FAMILIES[model]
    with disc.track.open("rb") as stream:
        data = form1_data(stream, *disc.files[file])
    def label(slot):
        return cstring(data, word(data, table+4*slot)-base)
    return [(label(slot), label(slot+stride)) for slot in range(start,start+count)]


def rearm_actions(data):
    result = []
    for index in range(struct.unpack_from("<H", data, 4)[0]):
        event = word(data, word(data, 16)+index*4)
        for j in range(data[event+3]):
            action = word(data, word(data, event+8)+4*j)
            if word(data, action) == 29:
                result.append((index, j, list(struct.unpack_from("<15b", data, action+4))))
    return result


def export_raptor_gait(disc, path):
    """Original root and four normalized limb tracks for both Raptor gaits."""
    with disc.track.open("rb") as stream:
        image=form1_data(stream,*disc.files["GAMERAPT.BIN"])
    base=0x80108c90
    source=(0x8011fa50,0x8011fdd4)
    tracks=[image[va-base:va-base+30*6] for va in source]
    if any(len(t)!=30*6 for t in tracks):raise ValueError("Incomplete original Raptor gait")
    limbs=[]
    for run,va in enumerate(source):
        root=list(struct.iter_unpack("<3h",tracks[run]))
        for limb in range(4):
            keys=struct.iter_unpack("<3h",image[va-base+(limb+1)*180:va-base+(limb+2)*180])
            limbs.extend(struct.pack("<3h",x,y-(3468 if run else 3240),z-root[i][2])
                         for i,(x,y,z) in enumerate(keys))
    path.write_bytes(b"WOJRAP2\0"+b"".join(tracks)+b"".join(limbs))


# Named HRC nodes selected by the five original player constructors for the
# cannon, right/left rail, payload and alternate cannon in that order.
PLAYER_MOUNTS={
    3038:(3042,(0x100a2,0x100a4,0x100a6,0x100a5,0x100a2)),
    3365:(3370,(0x100c5,0x100c3,0x100c4,0x100c3,0x100c5)),
    3483:(3497,(0x100dd,0x100dd,0x100dc,0x100de,0x100dd)),
    782: (3654,(0x1010a,0x1010a,0x1010a,0x10104,0x1010a)),
    953: (3852,(0x1011d,0x1011f,0x10120,0x1011e,0x1011e)),
}


def export_weapons(disc,group,model,path):
    resource,names=PLAYER_MOUNTS[model]
    nodes=disc.resource(group,resource)
    basis=(16384,0,0,0,16384,0,0,0,16384)
    parents=[]
    centers={}
    for name,children,_,*values in struct.iter_unpack("<IIH9h3i",nodes):
        while parents and not parents[-1][0]:parents.pop()
        if parents:
            parents[-1][0]-=1
            _,parent,origin=parents[-1]
        else:
            origin=(0,0,0)
            parent=basis
        orientation=tuple(sum(values[3*r+k]*parent[3*k+c] for k in range(3))>>14
                          for r in range(3) for c in range(3))
        center=tuple(origin[c]+(sum(values[9+k]*parent[3*k+c] for k in range(3))>>14) for c in range(3))
        centers[name]=center
        parents.append([children,orientation,center])
    if any(unused for unused,_,_ in parents):raise ValueError("Incomplete player HRC hierarchy")
    with disc.track.open("rb") as stream:
        overlay=form1_data(stream,*disc.files["MAING.BIN"])
    start=0x800b3a6c-0x8005c20c
    profiles=[]
    for off in range(start,start+17*52,52):
        identifier,flags,rate,limit=struct.unpack_from("<4H",overlay,off)
        if not identifier:break
        city,space,launch,_,period,delay,damage,cruise=struct.unpack_from("<8i",overlay,off+16)
        profiles.append((identifier,flags,rate,limit,city,space,launch,period,delay,damage,cruise))
    if len(profiles)!=16:raise ValueError("Unexpected MAING missile profiles")
    with path.open("wb") as out:
        out.write(b"WOJGUN2\0")
        for name in names:out.write(struct.pack("<3i",*centers[name]))
        out.write(struct.pack("<I",len(profiles)))
        for profile in profiles:out.write(struct.pack("<11i",*profile))
