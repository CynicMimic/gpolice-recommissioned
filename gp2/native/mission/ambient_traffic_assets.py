"""Read the urban civilian vehicle selection, density and model data from the PAL disc."""
import struct

from pal_disc import checked_member, form1_data


def ambient_data(disc, mission):
    if mission.grid_id is None:
        return None
    with disc.track.open('rb') as image:
        overlay = checked_member(image,disc.files,'GP3DGR.BIN',340240,
                                 'd5e6880c4e152b67cc5db4f6be32eaf2cb06217f6e6a7c2867c68643c58932ec')
        main = form1_data(image,*disc.files["MAING.BIN"])
    mode = overlay[0x49740 + mission.selector]
    if mode not in (1,2,3):
        return None
    grid = disc.resource(mission.group,mission.grid_id)
    _, count, offset = struct.unpack_from('<HHI',grid)
    regions = struct.unpack_from(f'<{count}I',grid,offset)
    densities = bytes(grid[start+19] for start in regions)
    pool = struct.unpack_from('<2I',overlay,0x49778)
    order = overlay[0x55c:0x56d]
    rows = []
    for index in range(17):
        address, initial, profile = struct.unpack_from('<3I',overlay,0x494dc+(mode-1)*204+index*12)
        model = (address-0x80040874)//4
        if address%4 or initial!=profile:
            raise ValueError('Invalid PAL traffic model table')
        shape = disc.resource(mission.group,model)
        cft = disc.resource(mission.group,1275+profile)
        clearance = int(-struct.unpack_from('<H',shape,2)[0]*struct.unpack_from('<h',shape,30)[0]/256)
        hull, = struct.unpack_from('<H',cft,8)
        half = struct.unpack_from('<3h',cft,14)
        cruise, = struct.unpack_from('<i',cft,72)
        flags, = struct.unpack_from('<I',cft)
        collision_table = 0x5800c if (flags>>2)&1 else 0x57f6c
        contact, = struct.unpack_from('<I',main,collision_table+(flags&3)*40)
        rows.append((model,1275+profile,cruise,clearance,hull,*half,contact))
    return pool,densities,order,rows


def export_ambient(disc, stage, mission):
    data = ambient_data(disc,mission)
    if data is None:
        return
    pool,densities,order,rows = data
    with (stage/'ambient-traffic.bin').open('wb') as out:
        out.write(b'WOJCIV2\0'+struct.pack('<3I',*pool,len(densities))+densities+order)
        for row in rows:
            out.write(struct.pack('<9i',*row))
