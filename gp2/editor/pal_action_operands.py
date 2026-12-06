"""Sequel-only MOB action records from the PAL format table and MAING dispatcher."""

COMMANDS = {
    "setmissionvar": (47, "en"),
    "gocrazy": (48, "ee"),
    "moveappearoffset": (52, "eennnr"),
    "moveappearoffsetrot": (53, "eennnr"),
    "teleport": (54, "ee"),
    "moveoffset": (55, "eennnr"),
    "missioncameraoffset": (56, "eennnr"),
    "trainingmessage": (57, "m"),
    "relativemotion": (58, "nnnr"),
    "inheritshield": (59, "ee"),
    "moveappearrandom": (60, "eennnr"),
    "reducebarossashield": (61, "n"),
    "removearncol": (62, "e"),
    "replacearncol": (63, "e"),
}

# These records contain a final physical word that this handler does not read.
# Preserve stock values (Story 11 MissionCameraOffset has 1 in this slot).
OPTIONAL_TAILS = {52, 55, 56, 58}
XYZ = ("X offset (game units)", "Y offset (game units)", "Z offset (game units)")
RAW = "retained word (default 0)"
HINTS = {
    47: ("object to remember", "mission variable slot (1 or 2)"),
    48: ("acting object", "target object"),
    52: ("actor to deploy", "origin object", *XYZ, RAW),
    53: ("actor to deploy", "origin object", *XYZ, "yaw (low 16 bits, 65536 per turn)"),
    54: ("live actor", "destination placement"),
    55: ("live aircraft or road vehicle", "destination object", *XYZ, RAW),
    56: ("camera origin", "look-at object", *XYZ, RAW),
    57: ("training message",),
    58: ("X drift (velocity units)", "Y drift (velocity units)", "Z drift (velocity units)", RAW),
    59: ("recipient object", "shield donor"),
    60: ("actor to deploy", "origin object", *XYZ, "random spread (0 wide, nonzero narrow)"),
    61: ("shield amount to subtract (starts at 10000)",),
    62: ("live aircraft",),
    63: ("live aircraft",),
}


def validate(code, values):
    if code == 47 and values[1] not in (1, 2):
        raise ValueError(f"SetMissionVar operand 2 {values[1]!r} expects mission variable slot 1 or 2")
