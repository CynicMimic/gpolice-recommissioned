"""Execute original PAL Weapons of Justice gunship movement blocks against local disc members."""
import argparse
import hashlib
import json
import struct
from pathlib import Path

from unicorn import Uc, UC_ARCH_MIPS, UC_HOOK_CODE, UC_MODE_MIPS32
from unicorn.mips_const import (
    UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_RA, UC_MIPS_REG_S0,
    UC_MIPS_REG_S2, UC_MIPS_REG_SP,
)

GYRO = 0x80108C90
STACK = 0x801E0000
PLAYER = 0x801C0000
HASHES = {
    'SCES_016.25': '8c89fea443bb78b28a403a2a88b7eb02efab3804b760fb46f7a7bb26847256cb',
    'GAMEGYRO.BIN': '14b59e6143e1608793e6adc17fafee500250a5a4acf5094c6bce42e7cc142988',
}

class Original:
    def __init__(self, members):
        self.cpu = Uc(UC_ARCH_MIPS, UC_MODE_MIPS32)
        self.cpu.mem_map(0, 0x200000)
        for name, destination, skip in [('SCES_016.25', 0x10000, 0x800),
                                         ('GAMEGYRO.BIN', GYRO & 0x1fffff, 0)]:
            data = (members / name).read_bytes()
            if hashlib.sha256(data).hexdigest() != HASHES[name]:
                raise ValueError(f'Unexpected PAL member digest for {name}')
            self.cpu.mem_write(destination, data[skip:])
        self.write(PLAYER + 0x254, 'i', 0)
        self.cpu.reg_write(UC_MIPS_REG_SP, STACK)
        self.cpu.reg_write(UC_MIPS_REG_S2, PLAYER)
        self.target = (0, 0)
        self.cpu.hook_add(UC_HOOK_CODE, self.observe)

    def write(self, addr, fmt, value):
        self.cpu.mem_write(addr & 0x1fffff, struct.pack('<' + fmt, value))

    def read(self, addr, fmt):
        return struct.unpack('<' + fmt, self.cpu.mem_read(addr & 0x1fffff, struct.calcsize(fmt)))[0]

    def observe(self, cpu, pc, size, data):
        if pc == self.stop:
            self.ended = True
            cpu.emu_stop()
        if pc in (GYRO + 0x8b18, GYRO + 0x7e48):
            self.target = tuple(struct.unpack('<i', struct.pack('<I', cpu.reg_read(r)))[0]
                                for r in (UC_MIPS_REG_A0, UC_MIPS_REG_S0))

    def block(self, start, end, base=GYRO):
        self.stop, self.ended = base + end, False
        self.cpu.emu_start(base + start, 0, count=2000)
        if not self.ended:
            raise RuntimeError(f'Incomplete original block {start:x}..{end:x}')

    def step(self, button, thrust=False):
        self.write(PLAYER + 0x264, 'B', {'R': 1, 'L': 2, '-': 3}[button])
        self.block(0x6fac, 0x725c)
        start, end = (0x7c48, 0x8080) if thrust else (0x8970, 0x8d50)
        self.block(start, end)
        return [self.read(PLAYER + 0x254, 'i'), self.read(0x801173cc, 'h'),
                *self.target, self.read(STACK + 0x20, 'i'), self.read(STACK + 0x24, 'i')]

def integration(members):
    game = Original(members)
    # A fresh transform with an initial negative coordinate tests the low-byte carry.
    game.write(PLAYER + 0x4c, 'i', -500)
    game.write(PLAYER + 0x80, 'i', 4785)
    game.write(PLAYER + 0x84, 'i', -4785)
    game.write(PLAYER + 0x88, 'i', 1451)
    samples = {}
    for timestamp in [16, 31, 60, 120, 240, 1000]:
        game.cpu.reg_write(UC_MIPS_REG_A0, PLAYER)
        game.cpu.reg_write(UC_MIPS_REG_A1, timestamp)
        game.cpu.reg_write(UC_MIPS_REG_RA, 0x801ffff0)
        game.block(0x80020468, 0x801ffff0, base=0)
        xyz = [game.read(PLAYER + off, 'i') for off in (0x4c, 0x50, 0x54)]
        assert xyz == [-500 + timestamp * 4785 // 256, -timestamp * 4785 // 256,
                       timestamp * 1451 // 256]
        samples[str(timestamp)] = xyz
    return samples


def capture(members):
    scenarios = {}
    for name, phases, thrust, base_roll in [
        ('right_idle', 'R'*80, False, 0), ('left_idle', 'L'*80, False, 0),
        ('release_after_right', 'R'*80+'-'*160, False, 0),
        ('reverse_after_right', 'R'*80+'L'*80, False, 0),
        ('right_with_thrust', 'R'*80, True, 0),
        ('right_with_native_bank_3078', 'R'*80, False, 3078),
    ]:
        game = Original(members)
        game.write(0x800b2ed8, 'h', base_roll)
        rows = [game.step(button, thrust) for button in phases]
        milestones = (1, 2, 5, 10, 15, 20, 25, 32, 40, 60, 80, 81, 85, 90,
                      100, 110, 120, 140, 160, 180, 200, 240)
        scenarios[name] = {str(t):rows[t-1] for t in milestones if t <= len(rows)}
    assert scenarios['right_idle']['25'] == [-400, -3078, 4785, 1451, 4785, 1451]
    assert scenarios['left_idle']['25'] == [400, 3078, -4785, 1451, -4785, 1451]
    assert scenarios['right_with_thrust']['80'][-2:] == [3200, 1451]
    return {
        'members_sha256': HASHES,
        'columns': ['accumulator', 'bank', 'target_x', 'target_y', 'local_x', 'local_y'],
        'scenarios': scenarios,
        'position_integrator_xyz_by_clock': integration(members),
    }

if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('members', type=Path)
    args = parser.parse_args()
    print(json.dumps(capture(args.members), indent=2))
