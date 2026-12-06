"""Read the mission routes and English Database entries selected by the PAL frontend."""
from dataclasses import dataclass
import struct

from disc_assets import MissionDisc
from pal_disc import BOOT_HASH, BOOT_NAME, BOOT_SIZE, checked_member

FRONT_HASH = "19fff1aae38f7479c7019ac384fe92bf9b7a0765ed7ce7a44bb64a16ba089e40"


def word(data, offset):
    return struct.unpack_from("<I", data, offset)[0]


def cstring(data, offset):
    return data[offset:data.index(0, offset)].decode("latin1")


@dataclass(frozen=True)
class BriefingRoute:
    category: str
    number: int
    selector: int
    title: str
    database_name: str
    group: int
    briefing_group: int
    briefing_id: int

    def briefing(self, disc):
        if self.category == "movie":
            return ""
        data = disc.resource(self.briefing_group, self.briefing_id)
        for i in range(word(data, 0)):
            record = word(data, word(data, 4) + 4*i)
            if word(data, record + 4) == 1:
                return cstring(data, word(data, word(data, record)))
        raise ValueError(f"Missing English briefing in {self.briefing_group}/{self.briefing_id}")


@dataclass(frozen=True)
class Mission(BriefingRoute):
    objective_id: int
    script_id: int
    grid_id: int | None


def briefing_catalog(disc):
    with disc.track.open("rb") as stream:
        boot = checked_member(stream, disc.files, BOOT_NAME, BOOT_SIZE, BOOT_HASH)
        front = checked_member(stream, disc.files, "FRONT.BIN", 255084, FRONT_HASH)
    menu = disc.resource(112, 182)

    def menu_text(index):
        record = word(menu, word(menu, 4) + 4 * index)
        return cstring(menu, word(menu, record + 4))

    def lookup(source, table, selector):
        address = word(source, table + 4 * selector)
        if address < 0x80040874 or address % 4:
            raise ValueError(f"Invalid PAL route for selector {selector}")
        return (address - 0x80040874) // 4

    bonus = front[0x22da4:0x22da4 + 15]
    if bonus != front[0x8b8:0x8b8 + 15]:
        raise ValueError("Database and briefing selectors disagree")
    missions = []
    for category, selectors in (("story", range(30)), ("bonus", bonus)):
        for index, selector in enumerate(selectors):
            group = lookup(boot, 0x309bc, selector)
            brief_group = lookup(front, 0x23894, selector)
            brief_id = lookup(front, 0x23988, selector)
            title = menu_text((265 if category == "story" else 217) + index)
            detail = title if category == "story" else menu_text(232 + index)
            missions.append(BriefingRoute(category, index+1, selector, title, detail, group, brief_group, brief_id))
    return missions


def catalog(disc: MissionDisc):
    missions = []
    for route in briefing_catalog(disc):
        group = route.group
        master = disc.resource(group, 4865)
        resources = struct.unpack(f"<{len(master)//2}H", master)
        script, objective_list = resources[1:3]
        objective, = struct.unpack("<H", disc.resource(group, objective_list))
        if disc.resource(group, objective) != disc.resource(route.briefing_group, objective):
            raise ValueError(f"Objective string bundles disagree for selector {route.selector}")
        grids = [rid for rid in resources if disc.resource_type(group, rid) == 5780]
        if len(grids) > 1:
            raise ValueError(f"Ambiguous GRD resource for selector {route.selector}")
        missions.append(Mission(**vars(route), objective_id=objective, script_id=script, grid_id=next(iter(grids), None)))
    return missions


def movie_catalog(disc: MissionDisc):
    """The eight in-engine Database movie selectors, separate from the FMVs."""
    with disc.track.open("rb") as stream:
        boot = checked_member(stream, disc.files, BOOT_NAME, BOOT_SIZE, BOOT_HASH)
    movies = []
    for number, selector in enumerate(range(43, 51), 1):
        address = word(boot, 0x309bc + 4 * selector)
        if address < 0x80040874 or address % 4:
            raise ValueError("Invalid PAL movie route")
        group = (address - 0x80040874) // 4
        master = disc.resource(group, 4865)
        resources = struct.unpack(f"<{len(master)//2}H", master)
        script, objective_list = resources[1:3]
        objective, = struct.unpack("<H", disc.resource(group, objective_list))
        grids = [rid for rid in resources if disc.resource_type(group, rid) == 5780]
        if len(grids) > 1:
            raise ValueError("Ambiguous movie world")
        title = f"Scripted movie {number}"
        movies.append(Mission("movie", number, selector, title, title, group,
                              group, 0, objective, script, next(iter(grids), None)))
    return movies


def describe(disc, mission):
    script = disc.resource(mission.group, mission.script_id)
    entities, messages, events = struct.unpack_from("<3H", script)
    grid = disc.resource(mission.group, mission.grid_id) if mission.grid_id else None
    regions = struct.unpack_from("<H", grid, 2)[0] if grid else 0
    conditions, actions = set(), set()
    for i in range(events):
        event = word(script, word(script, 16) + 4*i)
        conditions.add(script[event+2])
        for j in range(script[event+3]):
            action = word(script, word(script, event+8) + 4*j)
            actions.add(word(script, action))
    return dict(entities=entities, messages=messages, events=events, grid_regions=regions,
                conditions=sorted(conditions), actions=sorted(actions))


def objective_rows(disc, mission):
    """List the objective slots referenced by this particular gameplay script."""
    script = disc.resource(mission.group, mission.script_id)
    text = disc.resource(mission.group, mission.objective_id)
    used = set()
    count = struct.unpack_from("<H", script, 4)[0]
    for i in range(count):
        event = word(script, word(script, 16) + 4*i)
        for j in range(script[event+3]):
            action = word(script, word(script, event+8) + 4*j)
            if word(script, action) in (10, 11, 38):
                used.add(word(script, action+4))
    if any(i >= 32 for i in used):
        raise ValueError("Objective index outside the English objective table")
    return [(i, cstring(text, word(text, word(text, 0) + 4*i))) for i in sorted(used)]


def print_catalog(cue, selection=None):
    disc = MissionDisc(cue)
    missions = catalog(disc)
    if selection is None:
        for m in missions:
            label = m.title if m.title == m.database_name else f"{m.title} — {m.database_name}"
            print(f"{m.category:5} {m.number:2}  {label}")
        return
    category, slot = selection
    chosen = next((m for m in missions if m.category == category and str(m.number) == slot), None)
    if chosen is None:
        raise ValueError("Select story 1..30 or bonus 1..15")
    print(chosen.title if chosen.title == chosen.database_name else f"{chosen.title} — {chosen.database_name}")
    print()
    print(chosen.briefing(disc).replace("^", "\n"))
    for i, line in objective_rows(disc, chosen):
        print(f"{i:2}  {line}")
