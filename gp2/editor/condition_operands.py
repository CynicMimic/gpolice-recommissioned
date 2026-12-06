"""Retail condition layouts. MOB scalar fields and offsets occupy 32-bit LE words."""
COMMANDS = {
    "timeactivated": (2, "fd"),
    "every": (3, "dd"),
    "wrecked": (8, "en"),
    "attacked": (9, "ee"),
    "seen": (11, "ee"),
    "notseen": (12, "ee"),
    "disabled": (20, "eb"),
    "attackedbyside": (23, "enn"),
    "notexistssideall": (24, "n"),
    "carbackonroad": (25, "en"),
    "dollyarrived": (26, "en"),
    "playerkillcount": (27, "bd"),
    "groundteamsent": (28, "EE"),
    "proximityoffset": (31, "eedddnnn"),
    "notproximityoffset": (32, "eedddnnn"),
    "isingame": (33, "eb"),
    "notisingame": (34, "eb"),
    "barossashielddown": (39, "d"),
    "nearest": (40, "eennn"),
}

_OFFSET = ("tested object/group", "reference object/group",
           "X half-extent (units)", "Y half-extent (units)", "Z half-extent (units)",
           "world X offset on reference", "world Y offset on reference", "world Z offset on reference")
_GROUP = ("actor or group", "0 any member / 1 all")
HINTS = {
    2: ("flag", "hold duration (2 mission polls per unit)"),
    3: ("interval (seconds)", "timer workspace (use 0)"),
    8: ("actor/group", "original auxiliary word (use 0)"),
    9: ("attacker/group", "victim/group"),
    11: ("live first actor/group", "live second actor/group"),
    12: ("live first actor/group", "live second actor/group"),
    20: _GROUP,
    23: ("victim/group", "attacking side 0–3", "original auxiliary word (use 0)"),
    24: ("side 0–3",),
    25: ("returning car/group", "original auxiliary word (use 0)"),
    26: ("moving camera", "original auxiliary word (use 0)"),
    27: ("kill counter 0 enemy / 1 civilian", "kill threshold"),
    28: ("selected target/group or -", "unused reference (use -)"),
    31: _OFFSET,
    32: _OFFSET,
    33: _GROUP,
    34: _GROUP,
    39: ("remaining shield threshold",),
    40: ("candidate group", "reference actor/point", "filter X word", "filter Y word", "filter Z word"),
}


def validate(code, values):
    if code == 3 and values[0] == 0:
        raise ValueError("interval 0 must be positive so each repeat has a later deadline")
    if code in (23, 24):
        side = values[1 if code == 23 else 0]
        if not 0 <= side <= 3:
            raise ValueError(f"side {side} must be 0..3")
