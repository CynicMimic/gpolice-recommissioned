#!/usr/bin/env python3
"""Read-only OEM campaign/resource census. Parsing is never a gameplay pass.

No game process, save, generated source or original asset is modified. Outputs
contain metadata only; original payloads remain in their source containers.
"""
from __future__ import annotations

import argparse
import collections
import hashlib
import json
from pathlib import Path
import re
import struct

ROOT = Path(__file__).resolve().parents[1]
OEM_SHA = '7bfd6236c0f6fd04103b3f7d85427598a2a9cce2e67cb205bbc3beca4d099c25'
MAX_RESOURCES = 65536
MAX_RECORD_BYTES = 128 * 1024 * 1024
MAX_CONTAINER_BYTES = 256 * 1024 * 1024
SIGNATURES = {'RDR': b'RDR2   \0', 'RDA': b'RDA2   \0', 'RDI': b'RDI2   \0'}


class FormatError(ValueError):
    pass


def span(data, offset, size, label):
    if offset < 0 or size < 0 or offset > len(data) or size > len(data) - offset:
        raise FormatError(f'{label}: outside buffer ({offset}, {size}, {len(data)})')
    return data[offset:offset + size]


def u32(data, offset=0):
    return struct.unpack('<I', span(data, offset, 4, 'u32'))[0]


def sha(data):
    return hashlib.sha256(data).hexdigest()


def identity(data):
    return {'bytes': len(data), 'sha256': sha(data)}


def layout_digest(value):
    return sha(json.dumps(value, separators=(',', ':')).encode('ascii'))


def id_ranges(values):
    ranges = []
    for value in sorted(set(values)):
        if ranges and value == ranges[-1][1] + 1:
            ranges[-1][1] = value
        else:
            ranges.append([value, value])
    return ranges


def table(data, max_count=MAX_RESOURCES):
    if span(data, 0, 8, 'RDA signature') != SIGNATURES['RDA']:
        raise FormatError('Invalid RDA2 signature')
    count = u32(data, 8)
    if not 0 < count <= max_count:
        raise FormatError('Invalid RDA2 resource count')
    values = struct.unpack('<' + str(count) + 'I', span(data, 16, count * 4, 'RDA entries'))
    if len(data) != 16 + count * 4:
        raise FormatError('Unexpected RDA2 table length')
    return values


def catalog_names(data):
    if span(data, 0, 8, 'RDI signature') != SIGNATURES['RDI']:
        raise FormatError('Invalid RDI2 signature')
    count = u32(data, 8)
    if not 0 < count <= MAX_RESOURCES:
        raise FormatError('Invalid RDI2 resource count')
    span(data, 20, count * 49, 'RDI records')
    names = []
    for rid in range(count):
        offset = 20 + rid * 49
        if u32(data, offset) != rid:
            raise FormatError('RDI2 resource IDs are not sequential')
        raw = span(data, offset + 4, 45, 'RDI name')
        if b'\0' not in raw:
            raise FormatError('Unterminated RDI2 name')
        names.append(raw.split(b'\0', 1)[0].decode('ascii'))
    # The preserved RDI has trailing metadata. Retain its length explicitly,
    # rather than silently treating the unanalysed bytes as resource records.
    return names, len(data) - (20 + count * 49)


def container_names(data):
    if span(data, 0, 8, 'RDR signature') != SIGNATURES['RDR']:
        raise FormatError('Invalid RDR2 signature')
    count = u32(data, 8)
    # The locator reserves four selector bits, with zero meaning absent.
    if not 0 < count <= 15 or len(data) != 12 + count * 64:
        raise FormatError('Invalid RDR2 container count/span')
    names = []
    for i in range(count):
        raw = span(data, 12 + i * 64, 64, 'RDR filename')
        if b'\0' not in raw:
            raise FormatError('Unterminated RDR2 filename')
        name = raw.split(b'\0', 1)[0].decode('ascii')
        if not re.fullmatch(r'[A-Za-z0-9_]+\.RDT', name, re.I):
            raise FormatError('Unsafe or unexpected RDR2 filename')
        if name.casefold() in {n.casefold() for n in names}:
            raise FormatError('Duplicate RDR2 container filename')
        names.append(name)
    return names


def decode_record(locator, containers):
    if locator in (0, 1, 257) or locator & 3 != 1:
        raise FormatError('Not a file-backed resource locator')
    selector = ((locator & 0x3c) >> 2) - 1
    if not 0 <= selector < len(containers):
        raise FormatError('Resource locator selects an absent container')
    name, data = list(containers.items())[selector]
    offset = (locator & 0xffffffc0) >> 4
    header = struct.unpack('<5I', span(data, offset, 20, 'record header'))
    stored, size, unused, flags, reloc_count = header
    if stored != locator:
        raise FormatError('Resource header locator mismatch')
    if size > MAX_RECORD_BYTES or reloc_count > MAX_RECORD_BYTES // 4:
        raise FormatError('Resource record exceeds bounded parser limits')
    payload = span(data, offset + 20, size, 'record payload')
    raw_relocations = span(data, offset + 20 + size, reloc_count * 4, 'record relocations')
    relocations = tuple(v[0] for v in struct.iter_unpack('<I', raw_relocations))
    if len(set(relocations)) != len(relocations):
        raise FormatError('Duplicate relocation offset')
    for r in relocations:
        span(payload, r, 4, 'relocated word')
    return {'container': name, 'record_offset': offset, 'locator': locator,
            'payload_bytes': size, 'payload_sha256': sha(payload),
            'relocation_count': reloc_count, 'header_flags': flags,
            'header_reserved': unused}, payload


class OriginalImage:
    """Minimal bounded PE reader; only exact OEM file-backed VA reads allowed."""
    def __init__(self, data):
        if sha(data) != OEM_SHA:
            raise FormatError('Unsupported original executable SHA-256')
        if span(data, 0, 2, 'MZ') != b'MZ':
            raise FormatError('Invalid DOS signature')
        pe = u32(data, 0x3c)
        if span(data, pe, 4, 'PE') != b'PE\0\0':
            raise FormatError('Invalid PE signature')
        count = struct.unpack('<H', span(data, pe + 6, 2, 'section count'))[0]
        optsize = struct.unpack('<H', span(data, pe + 20, 2, 'optional size'))[0]
        self.base = u32(data, pe + 24 + 28)
        self.sections = []
        for i in range(count):
            s = span(data, pe + 24 + optsize + i * 40, 40, 'PE section')
            rva, size, offset = struct.unpack_from('<III', s, 12)
            if size and offset:
                self.sections.append((self.base + rva, span(data, offset, size, 'section data')))

    def read(self, va, size):
        for start, data in self.sections:
            if start <= va and va - start + size <= len(data):
                return span(data, va - start, size, 'PE virtual read')
        raise FormatError(f'VA {va:#x} is not in one file-backed section')

    def word(self, va):
        return u32(self.read(va, 4))

    def text(self, va):
        raw = self.read(va, 80)
        if b'\0' not in raw:
            raise FormatError('Unterminated original table label')
        return raw.split(b'\0', 1)[0].decode('ascii')

    def mission_selection(self, names):
        # 47F1F0 registers these non-contiguous 256-handle pages; 4714B4
        # resolves ID high/low bytes. 458168 indexes the mission selector.
        count = self.word(0x51daf0)
        if not 0 < count <= 256:
            raise FormatError('Invalid original resource page count')
        reverse = {}
        for page in range(count):
            start = self.word(0x51daf4 + page * 4)
            self.read(start, 1024)
            for item in range(256):
                handle = start + item * 4
                if handle in reverse:
                    raise FormatError('Overlapping original resource handle pages')
                reverse[handle] = page * 256 + item
        rows = []
        for slot in range(52):
            handle = self.word(0x509ec0 + slot * 4)
            rid = reverse.get(handle)
            if rid is None or rid >= len(names) or not names[rid].startswith('RDA '):
                raise FormatError(f'Invalid original mission selector slot {slot}')
            rows.append({'slot': slot, 'resource_id': rid, 'resource_name': names[rid]})
        return rows

    def script_tables(self):
        condition = [self.text(self.word(0x50a4d0 + i * 8)) for i in range(25)]
        commands = [self.text(self.word(0x50a598 + i * 8)) for i in range(41)]
        targets = [self.word(0x462b30 + i * 4) for i in range(41)]
        return condition, commands, targets


def mission_script(data, condition_names, command_names):
    """Inventory authored event/command pointers; never evaluate conditions."""
    span(data, 0, 20, 'MOB root')
    objects, groups, count = struct.unpack_from('<3H', data)
    if count > 4096:
        raise FormatError('MOB event count exceeds parser limit')
    event_table = u32(data, 16)
    span(data, event_table, count * 4, 'MOB event table')
    events = set()
    event_layout = []
    object_layout = []
    commands = collections.Counter()
    conditions = collections.Counter()
    if objects > 4096:
        raise FormatError('MOB object count exceeds parser limit')
    record = u32(data, 8)
    seen_records = set()
    for _ in range(objects):
        if not record or record in seen_records:
            raise FormatError('Null or cyclic MOB object record')
        seen_records.add(record)
        successor, object_id, flags, category = struct.unpack('<IiBB', span(data, record, 10, 'MOB object'))
        if object_id >= 0:
            object_layout.append([record, object_id, category])
        record = successor
    if record:
        raise FormatError('MOB object list exceeds declared count')
    for i in range(count):
        event = u32(data, event_table + i * 4)
        span(data, event, 12, 'MOB event')
        if event in events:
            raise FormatError('Duplicate MOB event pointer')
        events.add(event)
        condition, command_count = data[event + 2:event + 4]
        if condition >= len(condition_names):
            raise FormatError('Unknown MOB condition opcode')
        conditions[condition] += 1
        event_layout.append([i, event, data[event], condition])
        # Event+4 points to condition arguments, +8 to an array of commands.
        span(data, u32(data, event + 4), 0, 'MOB condition pointer')
        command_table = u32(data, event + 8)
        span(data, command_table, command_count * 4, 'MOB command table')
        for j in range(command_count):
            command = u32(data, command_table + j * 4)
            opcode = u32(data, command)
            if opcode >= len(command_names):
                raise FormatError('Unknown MOB command opcode')
            commands[opcode] += 1
    return {'authored_object_record_count': objects, 'group_count': groups,
            'event_count': count, 'command_count': sum(commands.values()),
            'object_layout_sha256': layout_digest(object_layout),
            'event_layout_sha256': layout_digest(event_layout),
            'condition_counts': {str(i): n for i, n in sorted(conditions.items())},
            'command_counts': {str(i): n for i, n in sorted(commands.items())}}


def audit(source, exe, generated):
    paths = {n: source / n for n in ('RES.RDR', 'RES.RDA', 'RES.RDI')}
    raw = {n: p.read_bytes() for n, p in paths.items()}
    names, trailing = catalog_names(raw['RES.RDI'])
    root = table(raw['RES.RDA'], len(names))
    if len(root) != len(names):
        raise FormatError('RDI and RDA counts disagree')
    containers = {}
    for name in container_names(raw['RES.RDR']):
        path = source / name
        if path.stat().st_size > MAX_CONTAINER_BYTES:
            raise FormatError('Container exceeds parser limit')
        containers[name] = path.read_bytes()
        paths[name] = path
    image_bytes = exe.read_bytes()
    image = OriginalImage(image_bytes)
    selections = image.mission_selection(names)
    condition_names, command_names, targets = image.script_tables()
    labels = set()
    for path in sorted(generated.glob('recomp_*.c')):
        labels.update(int(v, 16) for v in re.findall(r'^L_([0-9A-F]{8}):', path.read_text(), re.M))
    if not labels:
        raise FormatError('No generated instruction labels supplied')
    cache = {}

    def record(loc):
        if loc not in cache:
            cache[loc] = decode_record(loc, containers)
        return cache[loc]

    mission_ids = [i for i, n in enumerate(names) if re.fullmatch(r'RDA (?:M\d+|T\d+|S\d+|REC\d+)', n)]
    rows = []
    for rid in mission_ids:
        meta, payload = record(root[rid])
        entries = table(payload, len(names))
        resolved = []
        absent = collections.Counter()
        core = []
        scripts = []
        for dep, loc in enumerate(entries):
            if loc in (0, 1, 257):
                absent[str(loc)] += 1
                continue
            details, dep_data = record(loc)
            resolved.append((dep, loc))
            if names[dep].startswith(('MOB ', 'MOT ', 'GRD ', 'STB Mission')):
                core.append({'resource_id': dep, 'resource_name': names[dep], **details})
            if names[dep] == 'MOB Mission':
                scripts.append(mission_script(dep_data, condition_names, command_names))
        slots = [s['slot'] for s in selections if s['resource_id'] == rid]
        if len(scripts) > 1 or (slots and len(scripts) != 1):
            raise FormatError(f'{names[rid]} does not bind exactly one MOB Mission')
        family, number = re.fullmatch(r'RDA (M|T|S|REC)(\d+)', names[rid]).groups()
        rows.append({'key': family + number, 'family': family, 'number': int(number),
                     'resource_id': rid, 'selector_slots': slots,
                     'selection_status': 'original_loader_table' if slots else 'catalog_only',
                     'table': meta, 'table_resource_count': len(entries),
                     'bound_resource_count': len(resolved),
                     'bound_resource_id_ranges_inclusive': id_ranges(i for i, _ in resolved),
                     'bound_types': dict(sorted(collections.Counter(names[i].split(' ', 1)[0] for i, _ in resolved).items())),
                     'binding_sha256': sha(b''.join(struct.pack('<II', *pair) for pair in resolved)),
                     'placeholder_counts': dict(sorted(absent.items())),
                     'core_resources': core, 'script': scripts[0] if scripts else None,
                     'runtime_status': 'completed_primary' if family == 'M' and number == '1' else
                                       'briefing_reloaded' if family == 'M' and number == '2' else 'untested',
                     'runtime_evidence': 'evidence/mission1-completion.json' if family == 'M' and number in ('1', '2') else None})
    rows.sort(key=lambda r: (('M', 'T', 'S', 'REC').index(r['family']), r['number']))
    shared_layouts = collections.defaultdict(list)
    for row in rows:
        if row['script']:
            shared_layouts[(row['script']['object_layout_sha256'], row['script']['event_layout_sha256'])].append(row['key'])
    sources = {n: identity(b) for n, b in {**raw, **containers}.items()}
    for n, meta in sources.items():
        if sha(paths[n].read_bytes()) != meta['sha256']:
            raise FormatError(f'Source changed during audit: {n}')
    if sha(exe.read_bytes()) != OEM_SHA:
        raise FormatError('Original executable changed during audit')
    return {'schema_version': 1, 'scope': 'Static original OEM resource and script census; never gameplay acceptance.',
            'original_exe_sha256': OEM_SHA, 'sources': sources, 'source_hashes_unchanged_after_audit': True,
            'resource_catalog_count': len(names), 'rdi_unanalysed_trailing_bytes': trailing,
            'unique_validated_records': len(cache), 'mission_selection': selections,
            'shared_script_layout_groups': [group for group in shared_layouts.values() if len(group) > 1],
            'summary': {'campaign': 35, 'training_tables_selected': 5, 'secret': 6, 'recorded_demo_scenes': 5,
                        'catalog_only_training': 5, 'mission_tables_total': len(rows),
                        'completed_primary_campaign': ['M1'], 'briefing_only_campaign': ['M2']},
            'command_vocabulary': [{'opcode': i, 'name': name, 'handler_va': hex(targets[i]),
                                    'generated_label_present': targets[i] in labels} for i, name in enumerate(command_names)],
            'condition_vocabulary': [{'opcode': i, 'name': name} for i, name in enumerate(condition_names)],
            'missions': rows,
            'limits': ['RDA bindings are resource availability, not a transitive dependency proof or proof each asset is loaded.',
                       'MOB command IDs and top-level condition IDs are counted; argument semantics and nested conditions are not evaluated.',
                       'Generated handler label presence is static coverage, not proof of correct execution or complete callback reachability.',
                       'No original resource is rewritten, no save modified and no guest state forced.',
                       'Base acceptance is Mission 1 primary completion and Mission 2 copied-save briefing; optional probe rows add only their explicitly bounded scope.',
                       'M1 secondary objective, every other mission, optional branches and endings still require normal gameplay.']}


def apply_probe(report, probe):
    """Match read-only runtime layouts to original data, independent of dirname."""
    result_bytes = (probe / 'result.json').read_bytes()
    result = json.loads(result_bytes)
    observation_bytes = (probe / 'observations.jsonl').read_bytes()
    samples = [json.loads(line) for line in observation_bytes.splitlines() if line]
    matched = collections.defaultdict(list)
    for sample in samples:
        state = sample.get('state', {})
        if not state.get('mission_root_stable') or any(k in state for k in ('mission_records_error', 'mission_events_error')):
            continue
        root = int(state['mission_root_5321e8'], 16)
        objects = [[int(o['record'], 16) - root, o['id'], o['category']] for o in state['mission_objects']]
        events = [[e['index'], int(e['event'], 16) - root, e['id'], e['condition']] for e in state['mission_events']]
        signatures = layout_digest(objects), layout_digest(events)
        candidates = [r for r in report['missions'] if r['script'] and
                      (r['script']['object_layout_sha256'], r['script']['event_layout_sha256']) == signatures]
        if 'mission_selector_509e88' in state:
            if not state.get('mission_selector_stable'):
                continue
            selector=state['mission_selector_509e88']
            if not isinstance(selector,int) or not 0<=selector<52:
                continue
            candidates=[r for r in candidates if selector in r.get('selector_slots',[])]
        if len(candidates) == 1:
            matched[candidates[0]['key']].append(sample)
    if not matched:
        raise FormatError('Probe has no unambiguous original mission layout match')
    rows = []
    for key, found in sorted(matched.items()):
        positions = {tuple(s['state']['player_cached_position_i32']) for s in found if s['state'].get('player_cached_position_i32')}
        final = found[-1]['state']
        row = {'mission': key, 'matched_samples': len(found), 'first_at': found[0]['at'], 'last_at': found[-1]['at'],
               'distinct_player_positions': len(positions), 'last_position': final.get('player_cached_position_i32'),
               'last_pause': final.get('pause_532494'),
               'objective_completed_masks': sorted({s['state']['objectives_completed_5321b8'] for s in found}),
               'mission_accomplished_values': sorted({s['state']['mission_accomplished_5321a0'] for s in found})}
        rows.append(row)
        mission = next(m for m in report['missions'] if m['key'] == key)
        if mission['runtime_status'] != 'completed_primary':
            mission['runtime_status'] = 'loaded_movement_observed' if len(positions) > 1 else 'loaded_observed'
            mission['runtime_evidence'] = str(probe.relative_to(ROOT)) if probe.is_relative_to(ROOT) else probe.name
    return {'probe': str(probe.relative_to(ROOT)) if probe.is_relative_to(ROOT) else probe.name,
            'result_sha256': sha(result_bytes), 'observations_sha256': sha(observation_bytes),
            'binary_sha256': result['binary_sha256'], 'elapsed': result['elapsed'],
            'returncode_before_cleanup': result['returncode_before_cleanup'],
            'audio_nonzero_samples': result.get('audio_summary', {}).get('nonzero_samples'),
            'audio_hardware_free': result.get('audio_summary', {}).get('hardware_free'),
            'missions': rows, 'scope': 'Exact object/event layout identity, stable original selector when available, and observed movement/pause only; no completion inferred.'}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source', type=Path, required=True, help='Preserved original folder containing RES.RDI/RDA/RDR/RDT')
    parser.add_argument('--exe', type=Path, required=True)
    parser.add_argument('--generated', type=Path, default=ROOT / 'generated')
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--probe', type=Path, action='append', default=[], help='Completed private probe folder to classify from observed layouts')
    args = parser.parse_args()
    if args.output.resolve() == args.exe.resolve() or args.output.resolve().is_relative_to(args.source.resolve()):
        parser.error('Output must be outside original source assets/executable')
    result = audit(args.source, args.exe, args.generated)
    result['runtime_probes'] = [apply_probe(result, probe.resolve()) for probe in args.probe]
    result['summary']['briefing_only_campaign'] = [m['key'] for m in result['missions'] if m['family'] == 'M' and m['runtime_status'] == 'briefing_reloaded']
    result['summary']['loaded_movement_campaign'] = [m['key'] for m in result['missions'] if m['family'] == 'M' and m['runtime_status'] == 'loaded_movement_observed']
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(result, indent=2) + '\n')
    print(json.dumps({'summary': result['summary'], 'validated_records': result['unique_validated_records'],
                      'sources_unchanged': True, 'output': str(args.output)}, indent=2))


if __name__ == '__main__':
    main()
