"""Retail mission command names in opcode order. See docs/GPED.md for table offsets."""

CONDITIONS = (
    "Startup", "TimeRelative", "TimeActivated", "Every", "Proximity", "NotProximity",
    "Identify", "Collided", "Wrecked", "Attacked", "Destroyed", "Seen", "NotSeen",
    "Count", "And", "Or", "Exists", "CheckFlagSet", "CheckFlagNotSet", "NotExists",
    "Disabled", "IsInDome", "IsNotInDome", "AttackedBySide", "NotExistsSideAll",
    "CarBackOnRoad", "DollyArrived", "PlayerKillCount", "GroundTeamSent", "ShieldGreater",
    "ShieldLessThan", "ProximityOffset", "NotProximityOffset", "IsInGame", "NotIsInGame",
    "Easy", "Normal", "Hard", "QuickTimeRelative", "BarossaShieldDown", "Nearest",
)
ACTIONS = (
    "ActivateEvent", "DeactivateEvent", "Attack", "Patrol", "Move", "Appear", "Disappear",
    "Explode", "Flee", "Communicate", "Objective Done", "Objective Fail", "MissionAcomplished",
    "Crash", "Wreck", "SetFlag", "UnSetFlag", "IncrementCount", "DecrementCount", "SetCount",
    "Special", "Stop", "OffRoad", "OpenGate", "CloseGate", "OpenAll", "CloseAll", "SetShield",
    "MoveAppear", "ReArm", "OnRoad", "SetMood", "AttackSide", "ChangeLight", "DeactivateAll",
    "MoveCarFast", "SideFlee", "ChangeCamView", "ObjectiveAvailable", "PutInAList", "MakeScanned",
    "AddObjectToTeam", "RemoveObjectFromTeam", "DollyFromToVel", "MissionCamera", "SetAmbient",
    "SetSun", "SetMissionVar", "GoCrazy", "TeamDefend", "GroundTeamAssign", "EppAttack",
    "MoveAppearOffset", "MoveAppearOffsetRot", "Teleport", "MoveOffset", "MissionCameraOffset",
    "TrainingMessage", "RelativeMotion", "InheritShield", "MoveAppearRandom", "ReduceBarossaShield",
    "RemoveArnCol", "ReplaceArnCol",
)


def names(game, condition):
    if condition:
        return CONDITIONS[:25] if game == "gp1" else CONDITIONS
    return ACTIONS[:41] if game == "gp1" else ACTIONS
