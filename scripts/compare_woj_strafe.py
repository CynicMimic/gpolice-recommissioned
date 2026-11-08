#!/usr/bin/env python3
"""Compare the compiled native slide tick with matching PAL MIPS instructions."""
import argparse
import ctypes
import json
from pathlib import Path
import random
import subprocess
import tempfile

from probe_woj_strafe import Original, PLAYER, STACK

ROOT = Path(__file__).resolve().parents[1]
WRAPPER = """
#include "controls_strafe_math.h"
int compare_step(int *command, int direction, int thrust, int bank, int32_t velocity[3]) {
    gp_strafe_tick(command, direction, thrust, bank, velocity);
    return gp_strafe_bank(*command);
}
"""


def compare(members):
    seed = 0x160025
    rng = random.Random(seed)
    game = Original(members)
    with tempfile.TemporaryDirectory() as tmp:
        source = Path(tmp) / 'step.c'
        library = Path(tmp) / 'step.so'
        source.write_text(WRAPPER)
        subprocess.run(['cc', '-std=c11', '-O2', '-fPIC', '-shared', '-I', str(ROOT / 'src'),
                        str(source), '-lm', '-o', str(library)], check=True)
        step = ctypes.CDLL(str(library)).compare_step
        step.argtypes = (ctypes.POINTER(ctypes.c_int), ctypes.c_int, ctypes.c_int,
                         ctypes.c_int, ctypes.POINTER(ctypes.c_int32))
        cases = 0
        for thrust in (False, True):
            for direction, button in ((-1, 'L'), (0, '-'), (1, 'R')):
                for index in range(256):
                    previous = rng.randint(-400, 400)
                    bank = rng.randint(-8192, 8192)
                    # Force the two sides of the projection sign branch and exact zero.
                    if index < 3:
                        if direction < 0:
                            next_command = min(previous + 20, 400)
                        elif direction > 0:
                            next_command = max(previous - 20, -400)
                        else:
                            next_command = int(previous * 95 / 100)
                        bank = -int(3078 * next_command / 400) + (index - 1)
                    initial = [rng.randint(-16000, 16000) for _ in range(3)]
                    game.write(PLAYER + 0x254, 'i', previous)
                    game.write(0x800b2ed8, 'h', bank)
                    for axis, value in enumerate(initial):
                        game.write(STACK + 0x20 + axis*4, 'i', value)
                    cmd, roll, _, _, side, up = game.step(button, thrust)
                    surge = game.read(STACK + 0x28, 'i')
                    command = ctypes.c_int(previous)
                    velocity = (ctypes.c_int32 * 3)(*initial)
                    native_bank = step(ctypes.byref(command), direction, thrust, bank, velocity)
                    actual = (command.value, native_bank, *velocity)
                    expected = (cmd, roll, side, up, surge)
                    if actual != expected:
                        raise AssertionError((thrust, direction, previous, bank, initial, actual, expected))
                    cases += 1
    return {'verified_ticks': cases, 'seed': seed, 'outputs_per_tick': 5}


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('members', type=Path)
    print(json.dumps(compare(parser.parse_args().members), indent=2))
