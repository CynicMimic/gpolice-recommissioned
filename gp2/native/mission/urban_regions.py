"""Resolve the regions attached to a PAL GP3DGR map."""
from dataclasses import dataclass
import struct


@dataclass(frozen=True)
class Dome:
    x: int
    z: int
    ceiling: int
    columns: int
    rows: int
    force_field: int
    cells: bytes
    gate_records: bytes
    link_records: bytes
    sky: tuple[int,int,int]


def read_regions(grid):
    _, count, table = struct.unpack_from("<HHI",grid)
    starts = struct.unpack_from(f"<{count}I",grid,table)
    if not count:
        raise ValueError("Empty urban region list")
    result = []
    for i, start in enumerate(starts):
        x,z,ceiling,columns,rows,from_count,to_count = struct.unpack_from("<3i4B",grid,start)
        # GP3DGR 800e1888 enumerates the two blocks of 16-byte records. Some
        # regions have inbound links only. Both counts precede the coarse map.
        gates = start+28
        links = gates+16*to_count
        data = links+16*from_count
        end = data+2*columns*rows
        limit = starts[i+1] if i+1<count else struct.unpack_from("<I",grid,20)[0]
        if not columns or not rows or (end+3)&~3 != limit:
            raise ValueError(f"Invalid PAL region {i} coarse-map bounds at {end}, next record at {limit}")
        field, = struct.unpack_from("<I",grid,start+20)
        result.append(Dome(x,z,ceiling,columns,rows,field,grid[data:end],
                           grid[gates:links],grid[links:data],tuple(grid[start+16:start+19])))
    return result
