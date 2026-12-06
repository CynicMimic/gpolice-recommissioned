"""Shared source/inspector value types for MOB mission commands."""
import struct
from functools import lru_cache

LABELS = {
    "e": "object or group", "E": "object or -", "t": "event", "T": "event or -", "m": "message",
    "n": "integer", "d": "nonnegative amount", "o": "objective", "f": "flag",
    "b": "any/all (0/1)", "s": "signed byte", "r": "signed 32-bit word",
}
LIMITS = {
    "n": (-8_000_000, 8_000_000), "d": (0, 8_000_000), "f": (0, 63),
    "b": (0, 1), "o": (1, 32), "s": (-128, 127), "r": (-2**31, 2**31-1),
}


def layout(signature):
    return struct.Struct("<" + "".join("b" if kind == "s" else "i" for kind in signature))


def numeric(kind, value, label, game=None):
    lo, hi = LIMITS[kind]
    if type(value) is not int or not lo <= value <= hi:
        raise ValueError(f"{label} {value!r} must be an integer in {lo}..{hi}")
    return value - 1 if kind == "o" else value


@lru_cache(maxsize=80)
def special_entities(kit):
    """Address original non-spatial records separately from editable scene placements."""
    result = {"@var1": -1, "@var2": -2} if kit.game=="gp2" else {}
    for index,offset in enumerate(kit.records):
        kind, = struct.unpack_from("<i", kit.script, offset + 4)
        if kind in (-3, -4):
            result["@first" if kind == -3 else "@second"] = offset
        if kind in (-1,-5):
            result[f"@{'group' if kind==-1 else 'team'}{index}"] = offset
    return result
