#!/usr/bin/env python3
"""Print derived evidence for the supplied PAL Weapons of Justice MODE2/2352 BIN."""

import argparse
import hashlib
import json
import mmap
from pathlib import Path
import re
import struct
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from pal_disc import resource_index as index_resources


BIN_SHA256 = "d8ab752890a3f186a97f42758632c072606b6f63703c2c5a4e9ac70938d9b20d"
SECTOR = 2352
BLOCK = 2048


def digest(data):
    return hashlib.sha256(data).hexdigest()


def u32(data, offset):
    return struct.unpack_from("<I", data, offset)[0]


def read_blocks(image, lba, length):
    blocks = []
    for sector in range(lba, lba + (length + BLOCK - 1) // BLOCK):
        start = sector * SECTOR
        if image[start + 15] != 2 or image[start + 18] & 0x20:
            raise ValueError(f"Expected Mode 2 Form 1 at sector {sector}")
        blocks.append(image[start + 24:start + 24 + BLOCK])
    return b"".join(blocks)[:length]


def inventory(image):
    pvd = read_blocks(image, 16, BLOCK)
    if pvd[:7] != b"\x01CD001\x01":
        raise ValueError("Missing ISO 9660 primary volume descriptor")
    files = {}

    def visit(records, prefix):
        offset = 0
        while offset < len(records):
            size = records[offset]
            if size == 0:
                offset += BLOCK - offset % BLOCK
                continue
            record = records[offset:offset + size]
            offset += size
            name = record[33:33 + record[32]]
            if name in (b"\x00", b"\x01"):
                continue
            path = prefix + name.decode("ascii").split(";")[0]
            extent = u32(record, 2), u32(record, 10)
            if record[25] & 2:
                visit(read_blocks(image, *extent), path + "/")
            else:
                files[path] = extent

    visit(read_blocks(image, u32(pvd, 158), u32(pvd, 166)), "")
    return pvd[40:72].decode("ascii").rstrip(), files


def inspect_resources(index, archive, dispatch, gameplay_groups):
    roots = index_resources(index, archive)
    groups = {}
    for gid, (start, size) in roots.items():
        groups[gid] = index_resources(archive[start + 20:start + 20 + size], archive)

    def record(gid, rid, markers):
        start, size = groups[gid][rid]
        payload = archive[start + 20:start + 20 + size]
        hits = {}
        for marker in markers:
            position = payload.index(marker.encode("ascii"))
            hits[marker] = start + 20 + position
        return dict(group=gid, resource=rid, header=start, payload_bytes=size,
                    payload_sha256=digest(payload), text_offsets=hits)

    menu = record(112, 182, ["Bonus Mission 1", "Bonus Mission 7", "Bonus 15",
                             "Raptor Alternative 1", "Raptor Alternative 2", "Tech staff delivery",
                             "Secret Name 11", "Secret Name 15", "Back on Patrol", "Gang Warfare"])
    mission = [record(275, 276, ["Balkr dome", "Follow your group leader"]),
               record(275, 381, ["Follow patrol leader", "Deal with Gang situation"]),
               record(4864, 381, ["Follow patrol leader", "Deal with Gang situation"])]
    retired = "OLD. NOT USED. Destroy Marine Gunboat unit"
    gunboat = [record(gid, 766, [retired]) for gid, table in groups.items() if 766 in table]
    if archive.count(retired.encode()) != len(gunboat):
        raise ValueError("Gunboat text also occurs outside the indexed objective records")

    # Resource type 5500 is the MOB script. Its event index is a table of
    # payload-relative offsets, including in-game movies and frontend demos.
    scripts=[]
    condition_27=[]
    objective_refs=[]
    for gid,table in groups.items():
        for rid,(start,size) in table.items():
            if u32(archive,start+12)>>16!=5500:
                continue
            payload=archive[start+20:start+20+size]
            count=struct.unpack_from("<H",payload,4)[0]
            objective_slots=set()
            for i in range(count):
                event=u32(payload,u32(payload,16)+4*i)
                if payload[event+2]==27:condition_27.append((gid,rid,i))
                if 766 in table:
                    for j in range(payload[event+3]):
                        action=u32(payload,u32(payload,event+8)+4*j)
                        if u32(payload,action) in (10,11,38):
                            objective_slots.add(u32(payload,action+4))
            scripts.append(dict(group=gid,resource=rid,event_count=count,
                                selectors=[i for i,g in enumerate(gameplay_groups) if g==gid]))
            if 766 in table:
                objective_refs.append(dict(group=gid,script=rid,objective=766,
                                           objective_action_slots=sorted(objective_slots)))
    first=gunboat[0]
    start=first["header"]+20
    marker=first["text_offsets"][retired]-start
    table=start+u32(archive,start)
    retired_slot,=(i for i in range(32) if u32(archive,table+4*i)==marker)
    event_scan=dict(script_count=len(scripts),event_count=sum(r["event_count"] for r in scripts),
                    condition_27=condition_27,retired_objective_slot=retired_slot,
                    retired_objective_scripts=objective_refs,scripts=scripts)

    variants = []
    for gid, gameplay_group, briefing, objective, radio in (
        (1182, 9853, "planetary defence compound", "Escort allied marine vehicle carrier", "refuelling towers"),
        (1185, 9854, "vehicle transporter", "Protect the ground team", "turret defence grid"),
        (1188, 9855, "Deliver a team of tech staff", "Drive the Tech staff", "tech lab"),
    ):
        variants.append([record(gid, gid + 1, [briefing]), record(gid, gid + 2, [objective]),
                         record(gameplay_group, gid + 2, [objective]),
                         record(gameplay_group, 4867, [radio])])

    training = []
    for route, (briefing, objective) in zip(dispatch[10:15], [
        ("A series of hoops", "Beat the best lap time of 1.00 minute"),
        ("A series of hoops", "Beat the best lap time of 45 seconds"),
        ("Raptor combat simulator", "Kill all 12 attack waves"),
        ("Corsair combat simulator", "Kill all 12 attack waves"),
        ("A series of hoops", "Beat the best lap time of 2.40 minutes"),
    ]):
        group = route["briefing_group"]
        rid = route["briefing_resource"]
        training.append({"slot": route["slot"], "briefing": record(group, rid, [briefing]),
                         "objectives": record(group, rid + 1, [objective]),
                         "gameplay_objectives": record(route["gameplay_group"], rid + 1, [objective])})
    def briefing_texts(gid):
        start, size = groups[gid][gid + 1]
        return re.findall(rb"[ -~]{50,}", archive[start + 20:start + 20 + size])

    comparisons = []
    for campaign, extra in [(770, 1182), (773, 1185), (945, 1188)]:
        campaign_objectives = record(campaign, campaign + 2, [])
        extra_objectives = record(extra, extra + 2, [])
        comparisons.append({"campaign_group": campaign, "extra_group": extra,
                            "first_briefing_text_equal": briefing_texts(campaign)[0] == briefing_texts(extra)[0],
                            "campaign_objectives": campaign_objectives,
                            "full_objective_payload_equal": (
                                campaign_objectives["payload_sha256"] == extra_objectives["payload_sha256"])})
    return dict(index_slots=u32(index, 8), root_groups=len(roots), menu=menu,
                first_mission=mission, retired_objective=gunboat, mission_event_scan=event_scan, additional_mission_bundles=variants,
                training_bundles=training, campaign_comparisons=comparisons)


def audit_disc(image):
    raw_hash = digest(image)
    if raw_hash != BIN_SHA256:
        raise ValueError(f"Unknown disc hash {raw_hash}. Fixed code offsets are PAL-build-specific.")
    volume, files = inventory(image)

    def read(name):
        return read_blocks(image, *files[name])

    front = read("FRONT.BIN")
    boot = read("SCES_016.25")
    main = read("MAING.BIN")
    archive = read("RES.RDT")
    # The resident overlay dispatcher loads the destination from 0x8001278c.
    address_bias = u32(boot, 0x18) - 2048
    front_base = u32(boot, 0x8001278c - address_bias)

    def pointer_strings(offset, count):
        names = []
        for i in range(count):
            start = u32(front, offset + 4 * i) - front_base
            end = front.index(b"\0", start)
            names.append(front[start:end].decode("ascii"))
        return names

    def words(data, offsets):
        return {hex(off): f"0x{u32(data, off):08x}" for off in offsets}

    def locate(data, markers):
        return {text: data.index(text.encode("ascii")) for text in markers}

    # Eight little-endian reward masks per campaign mission. The third word
    # is merged into the same 0x80040184 word that UTOPIA sets to 0x7fff.
    rewards = [u32(front, 0x8007ff98 - front_base + 32 * i + 8) for i in range(30)]

    def resource_id(data, table, selector):
        address = u32(data, table + selector * 4)
        return (address - 0x80040874) // 4

    selectors = front[0x22da4:0x22da4 + 15]
    if selectors != front[0x8b8:0x8b8 + 15]:
        raise ValueError("Database and briefing numbering tables disagree")
    routes = []
    for slot, selector in enumerate(selectors, 1):
        routes.append({"slot": slot, "internal_mission": selector,
                       "briefing_group": resource_id(front, 0x23894, selector),
                       "briefing_resource": resource_id(front, 0x23988, selector),
                       "gameplay_group": resource_id(boot, 0x309bc, selector)})
    return {
        "image": {"sha256": raw_hash, "bytes": len(image), "volume": volume, "iso_files": len(files)},
        "inspected_files": {name: {"lba": files[name][0], "iso_bytes": len(data), "sha256": digest(data)}
                            for name, data in [("SCES_016.25", boot), ("FRONT.BIN", front),
                                               ("MAING.BIN", main), ("RES.RDT", archive),
                                               ("RES.RDA", read("RES.RDA"))]},
        "resources": inspect_resources(read("RES.RDA"),archive,routes,
                                       [resource_id(boot,0x309bc,i) for i in range(61)]),
        "statistic_event": {"maing_address":"0x800a0c5c","words":words(main,[
            v-front_base for v in (0x800a0c5c,0x800a0ca8,0x800a0cb0,0x800a0cb8,
                                   0x800a0cc0,0x800a0cc8,0x800a0cd0,0x800a0cd8)])},
        "bonus_dispatch": {
            "database_slot_to_mission_front_offset": "0x22da4", "resource_slot_zero": "0x80040874",
            "database_selection_words": words(front, [0xb25c, 0xb270, 0xb274, 0xb278, 0xb27c, 0xb2a8]),
            "briefing_lookup_words": words(front, [0x30e0, 0x30ec, 0x30f0, 0x3128, 0x3134]),
            "gameplay_lookup_words": words(boot, [0x9014, 0x901c, 0x9028, 0x902c]),
            "slots": routes,
            "other_frontend_selectors": {
                "movie_menu_bytes": front[0x22ca4:0x22ca4 + 10].hex(" "),
                "cycling_table": list(struct.unpack_from("<5I", front, 0x23cb8)),
                "cycle_wrap_and_lookup_words": words(front, [0x2e78, 0x2e7c, 0x2e88,
                                                            0x2e98, 0x2ea4, 0x2eb8]),
                "gameplay_groups_for_internal_54_and_55": [
                    resource_id(boot, 0x309bc, mission) for mission in (54, 55)
                ],
            },
        },
        "bonus_reward_table": {
            "table_ram_address": "0x8007ff98", "row_stride": 32, "mask_offset": 8,
            "mission_numbers_by_slot": {
                str(slot + 1): [i + 1 for i, mask in enumerate(rewards) if mask & (1 << slot)]
                for slot in range(15)
            },
            "result_gate_and_merge_words": words(front, [0x1b0a8, 0x1b0d4, 0x1b0d8,
                0x1b0dc, 0x1df30, 0x1df34, 0x1e008, 0x1e014, 0x1e020, 0x1e028, 0x1e030]),
        },
        "password_verifier": {
            "front_load_address": hex(front_base),
            "regular_table_offset": "0x23ccc", "regular_entries": pointer_strings(0x23ccc, 31),
            "special_table_offset": "0x23d48", "special_entries": pointer_strings(0x23d48, 4),
            "special_return_codes": list(struct.unpack_from("<4i", front, 0x818)),
            "verifier_words_at_front_offsets": words(front, [0x19328, 0x1932c, 0x19364, 0x19368,
                    0x1937c, 0x19388, 0x1938c, 0x193b8, 0x193c0, 0x193c4, 0x193c8, 0x193cc]),
            "caller_words_at_front_offsets": words(front, [0x191c4, 0x191e4, 0x19200, 0x19208,
                                                          0x19210, 0x19228, 0x19238]),
            "unlock_words_at_front_offsets": words(front, [0x1decc, 0x1ded0, 0x1ded4,
                       0x1dedc, 0x1dee0, 0x1dee8, 0x1deec, 0x1def4, 0x1defc, 0x1df04,
                       0x1df0c, 0x1df14, 0x1df1c]),
        },
        "demo_recording": {
            "main_overlay_offsets": locate(main, ["RECORD DEMO", "FOLLOW CAM", "DROP CAM"]),
            "pause_dispatch_targets": [hex(u32(main, 0x8005d710 - front_base + 4 * i))
                                       for i in range(5)],
            "main_pause_and_write_words": words(main, [0x49b00, 0x49b44, 0x49b68, 0x49b6c,
                0x49b70, 0x49bb4, 0x49c74, 0x49c8c, 0x4e704, 0x4e708, 0x4e70c, 0x4e71c, 0x4e720]),
            "command_9_target": hex(u32(boot, 0x800110b4 - address_bias + 8 * 4)),
            "boot_offsets": locate(boot, [r"c:\gpdemos\demo.log", "RECORDING, TIME LEFT: %d"]),
            "boot_words_at_file_offsets": words(boot, [0x92b4, 0x92bc, 0x92c4, 0x92c8, 0x92d4,
                                                        0xa110, 0xa114, 0xaa00, 0xaa08]),
        },
        "front_disc_reference": {"path": r"\DECOMP.EXE;1",
                                 "front_offset": front.index(b"\\DECOMP.EXE;1"),
                                 "in_iso_directory": "DECOMP.EXE" in files},
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("bin", type=Path, help="Path to the unmodified raw PAL BIN")
    args = parser.parse_args()
    with args.bin.open("rb") as source, mmap.mmap(source.fileno(), 0, access=mmap.ACCESS_READ) as image:
        report = audit_disc(image)
    print(json.dumps(report, indent=2, ensure_ascii=False))


if __name__ == "__main__":
    main()
