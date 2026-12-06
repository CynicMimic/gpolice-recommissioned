"""Read only the requested RDA2 records from the sector-interleaved PAL disc."""
from functools import lru_cache
from pathlib import Path
import struct

from disc_assets import BOOT_HASH, BOOT_NAME, BOOT_SIZE, checked_member, data_track, form1_data, root_files


def locators(table):
    if table[:8] != b'RDA2   \0' or len(table) < 16:
        raise ValueError('Missing RDA2 signature')
    count, = struct.unpack_from('<I', table, 8)
    if len(table) != 16 + count * 4:
        raise ValueError('Invalid RDA2 table length')
    return {rid: value for rid, (value,) in enumerate(struct.iter_unpack('<I', table[16:]))
            if value not in (1, 257) and value & 3 == 1}


class FrontendDisc:
    def __init__(self, cue):
        self.track = data_track(Path(cue))
        with self.track.open('rb') as image:
            self.files = root_files(image)
            checked_member(image, self.files, BOOT_NAME, BOOT_SIZE, BOOT_HASH)
            self.root = locators(form1_data(image, *self.files['RES.RDA']))
        self.sector, self.length = self.files['RES.RDT']

    def read(self, offset, size):
        if offset < 0 or offset + size > self.length:
            raise ValueError('Resource extent outside the PAL archive')
        sector, skip = divmod(offset, 2048)
        with self.track.open('rb') as image:
            return bytes(form1_data(image, self.sector + sector, size + skip)[skip:])

    @lru_cache(maxsize=2048)
    def header(self, locator):
        offset = (locator & 0xffffffc0) >> 4
        stored, size, _, flags, relocations = struct.unpack('<5I', self.read(offset, 20))
        start = offset + 20
        if locator & 63 != 5 or stored != locator or start + size + 4 * relocations > self.length:
            raise ValueError('Invalid PAL resource record')
        return start, size, flags >> 16, relocations

    @lru_cache(maxsize=128)
    def group(self, group):
        start, size, _, _ = self.header(self.root[group])
        return locators(self.read(start, size))

    def resource_type(self, group, rid):
        return self.header(self.group(group)[rid])[2]

    def resource(self, group, rid):
        start, size, _, _ = self.header(self.group(group)[rid])
        return self.read(start, size)

    def relocations(self, group, rid):
        start, size, _, count = self.header(self.group(group)[rid])
        return struct.unpack(f'<{count}I', self.read(start + size, 4 * count))
