"""Operand layouts and authoring hints for shared retail mission actions."""

# The signature below describes the sequel row. PC ReArm uses two additional
# signed slots. Each format pads the record to a four-byte boundary.
COMMANDS = {
    "explode": (7, "e"),
    "flee": (8, "ee"),
    "crash": (13, "e"),
    "wreck": (14, "e"),
    "special": (20, "n"),
    "rearm": (29, "s" * 15),
    "onroad": (30, "ee"),
    "attackside": (32, "en"),
    "changelight": (33, "n"),
    "movecarfast": (35, "ee"),
    "sideflee": (36, "en"),
    "changecamview": (37, "e"),
    "putinalist": (39, "ee"),
}

HINTS = {
    7: ("actor or group to destroy",),
    8: ("fleeing actor or group", "threat"),
    13: ("actor or group ordered to crash",),
    14: ("entity (retail handler advances without effect)",),
    20: ("mode (1–3 lap, 4 timed mission, sequel 5 special flag)",),
    29: ("slot 0 (dock heading 0–3)",) + tuple(f"inventory slot {i} (signed byte)" for i in range(1,17)),
    30: ("road vehicle or group", "road destination"),
    32: ("attacker or group", "target side 0–3, add 4 to include placed objects"),
    33: ("light selector 0–255 (retail helper returns immediately)",),
    35: ("vehicle or group", "destination"),
    36: ("threat", "fleeing side 0–3 or -1 for all craft"),
    37: ("entity (retail handler advances without effect)",),
    39: ("aggressor or group", "recipient or group"),
}


def validate(code, values):
    if code == 32 and not 0 <= values[1] <= 7:
        raise ValueError(f"AttackSide operand 2 {values[1]!r} must be a side selector in 0..7")
    if code == 33 and not 0 <= values[0] <= 255:
        raise ValueError(f"ChangeLight operand 1 {values[0]!r} must be a light selector in 0..255")
    if code == 36 and not -1 <= values[1] <= 3:
        raise ValueError(f"SideFlee operand 2 {values[1]!r} must be -1 or a side in 0..3")


def flight_hint(game, name):
    """Live class/state observations shown below the argument list."""
    if game=="gp1":
        orders={"Attack":6,"OnRoad":12,"MoveCarFast":14,"AttackSide":13,"OffRoad":10,"Flee":4}
        if name in orders:
            return f"OEM · Classes 1, 3, 4, 5 and 6 stored order {orders[name]} both live and dormant. Dormant members had no live position."
        if name=="SideFlee":
            return "OEM · Deployed classes 1, 3 and 4 changed from attack to flee. Classes 5, 6 and dormant subjects kept attack."
        if name=="Special":
            return "OEM · 1 shows lap mode, 2 starts its clock, 3 records the elapsed lap, 4 starts the timed mission."
        if name=="Wrecked":return "OEM · Aircraft and road-vehicle wreck watchers stayed armed after destruction."
        return ""
    hints={
        "Wrecked":"PAL · Aircraft and placed-turret watchers stayed armed after Wreck, Crash and Explode.",
        "Seen":"PAL · Aircraft and placed-turret sight watchers stayed armed in the Story 14 trials.",
        "NotSeen":"PAL · Aircraft and placed-turret sight watchers stayed armed in the Story 14 trials.",
        "Attack":"Classes 0, 1, 3, 4, 5, 6, 12, 15 · Live and dormant members accepted the attack order. A deployed class-1 fighter hit the player.",
        "OffRoad":"Class 4 tracks a separate ground destination. A road order can coexist with its combat target.",
        "OnRoad":"Class 4 · Road destination changes while the preceding attack target survives. Classes 0, 1, 3, 5, 6, 12, 15 stored the ordinary order 30.",
        "MoveCarFast":"Classes 0, 1, 3, 4, 5, 6, 12, 15 · Stored order 35 in both states. Class 4 kept its previous road-return destination.",
        "AttackSide":"Classes 0, 1, 3, 4, 5, 6, 12, 15 · Live non-player classes acquired targets. The active class-0 handover and dormant subjects kept selector 4 without a target.",
        "GoCrazy":"Classes 0, 1, 3, 4, 5, 6, 12, 15 · Live and dormant subjects stored order 48 and the requested target.",
        "EppAttack":"Classes 0, 1, 3, 4, 5, 6, 12, 15 · With a group operand only deployed members enabled EPP attack. Dormant members stored attack order 2.",
        "SideFlee":"Live classes 1, 3, 4, 15 changed to flee. Classes 0, 5, 6, 12 and dormant subjects retained their orders.",
        "Flee":"Classes 0, 1, 3, 4, 5, 6, 12, 15 · Stored flee order 8 in both states. Class 4 retained its separate ground destination.",
        "Special":"1 shows lap mode, 2 starts timing, 3 records the lap, 4 starts the mission clock and 5 sets the sequel special flag.",
        "ReArm":"Raptor · A waypoint berth selects chase view, flashes white and restores the previous view after 6,500 game clocks.",
    }
    return hints.get(name,"")
