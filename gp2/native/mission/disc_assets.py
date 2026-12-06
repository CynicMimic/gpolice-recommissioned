"""Read the PAL sequel's original resource groups using the retail RDA2 index."""
from pathlib import Path
import struct
import sys
from functools import lru_cache

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT))
from pal_disc import (BOOT_HASH, BOOT_NAME, BOOT_SIZE, checked_member, data_track,
                      form1_data, root_files, resource_index)


class MissionDisc:
    def __init__(self, cue):
        self.track = data_track(Path(cue))
        with self.track.open('rb') as image:
            self.files = root_files(image)
            checked_member(image, self.files, BOOT_NAME, BOOT_SIZE, BOOT_HASH)
            index = form1_data(image, *self.files['RES.RDA'])
            self.archive = form1_data(image, *self.files['RES.RDT'])
        self.root = resource_index(index, self.archive)

    @lru_cache(maxsize=128)
    def group(self, group_id):
        start, size = self.root[group_id]
        return resource_index(self.archive[start + 20:start + 20 + size], self.archive)

    def resource_type(self, group_id, resource_id):
        offset, _ = self.group(group_id)[resource_id]
        return struct.unpack_from("<I", self.archive, offset + 12)[0] >> 16

    def resource(self, group_id, resource_id):
        offset, size = self.group(group_id)[resource_id]
        return bytes(self.archive[offset + 20:offset + 20 + size])

    def relocations(self, group_id, resource_id):
        offset, size = self.group(group_id)[resource_id]
        count, = struct.unpack_from('<I', self.archive, offset + 16)
        return struct.unpack_from(f'<{count}I', self.archive, offset + 20 + size)
