"""Original PAL menu-idle scene routes; distinct from recorded player demos.

The frontend cycles selectors 51..54. Each has its own original actor/camera
script, no pilot-input recording, and a startup SetMood instruction. The native
importer can use these Mission-compatible records and export_attract_marker.
"""
from dataclasses import dataclass
import struct

from catalog import Mission, word
from pal_disc import BOOT_HASH, BOOT_NAME, BOOT_SIZE, checked_member


@dataclass(frozen=True)
class AttractMission(Mission):
    def briefing(self, disc):
        return ""


def attract_catalog(disc):
    with disc.track.open("rb") as source:
        boot = checked_member(source, disc.files, BOOT_NAME, BOOT_SIZE, BOOT_HASH)
    result = []
    for number, selector in enumerate(range(51, 55), 1):
        address = word(boot, 0x309bc + 4*selector)
        if address < 0x80040874 or address % 4:
            raise ValueError("Invalid PAL attract route")
        group = (address-0x80040874)//4
        master = disc.resource(group, 4865)
        resources = struct.unpack(f"<{len(master)//2}H", master)
        script, objective_list = resources[1:3]
        objective, = struct.unpack("<H", disc.resource(group, objective_list))
        grids = [rid for rid in resources if disc.resource_type(group, rid)==5780]
        if len(grids)>1:
            raise ValueError("Ambiguous PAL attract world")
        title = f"Attract demonstration {number}"
        result.append(AttractMission("attract", number, selector, title, title,
                                    group, group, 0, objective, script,
                                    next(iter(grids), None)))
    if [m.group for m in result] != [9943, 9976, 9978, 9981]:
        raise ValueError("Unexpected PAL attract group table")
    return result


def attract_mood(disc, mission):
    """Read the startup SetMood rather than assigning a Database movie track."""
    script = disc.resource(mission.group, mission.script_id)
    startup = word(script, word(script,16)+4)
    moods = []
    for i in range(script[startup+3]):
        action = word(script,word(script,startup+8)+4*i)
        if word(script,action)==31:
            moods.append(word(script,action+4))
    if len(moods)!=1 or not 0<=moods[0]<15:
        raise ValueError("Unexpected PAL attract startup soundtrack")
    return moods[0]


def export_attract_marker(disc, mission, directory):
    mood = attract_mood(disc, mission)
    (directory/"cinematic").write_text(f"{mood}\n", encoding="utf-8")
    (directory/"attract").write_text(f"{mission.number} {mission.selector}\n", encoding="utf-8")
