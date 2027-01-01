"""Import original HRC node poses and SRT mesh bindings without animation synthesis."""
import struct
import json


def hierarchy_nodes(data):
    if not data or len(data) % 40:
        raise ValueError('Invalid original HRC size')
    nodes, stack, names = [], [], set()
    for name, children, _, *values in struct.iter_unpack('<IIH9h3i', data):
        while stack and stack[-1][1] == 0:
            stack.pop()
        parent = stack[-1][0] if stack else -1
        if stack:
            stack[-1][1] -= 1
        if name in names or children > len(data)//40:
            raise ValueError('Invalid original HRC node')
        names.add(name)
        nodes.append((name, parent, values[:9], values[9:]))
        stack.append([len(nodes)-1, children])
    if any(count for _, count in stack):
        raise ValueError('Incomplete original HRC tree')
    return nodes


def export_hierarchies(disc, group, output):
    resources = disc.group(group)
    hierarchies, bindings, unsupported = {}, {}, []
    for rid in resources:
        kind = disc.resource_type(group, rid)
        if kind == 2263:
            data = disc.resource(group, rid)
            if len(data) % 40:
                unsupported.append(dict(resource=rid, bytes=len(data), reason='truncated HRC node'))
                continue
            hierarchies[rid] = hierarchy_nodes(data)
        elif kind == 2264:
            data = disc.resource(group, rid)
            if not data or len(data) % 20:
                raise ValueError('Invalid original SRT size')
            rows = list(struct.iter_unpack('<5I', data))
            for _, _, _, shape, _ in rows:
                if shape and (shape not in resources or disc.resource_type(group, shape) != 282):
                    raise ValueError('Original SRT references a non-shape resource')
            bindings[rid] = rows
    with output.open('wb') as f:
        f.write(b'WOJHRC1\0')
        f.write(struct.pack('<I', len(hierarchies)))
        for rid, nodes in sorted(hierarchies.items()):
            f.write(struct.pack('<II', rid, len(nodes)))
            for name, parent, matrix, origin in nodes:
                f.write(struct.pack('<Ii9i3i', name, parent, *matrix, *origin))
        f.write(struct.pack('<I', len(bindings)))
        for rid, rows in sorted(bindings.items()):
            f.write(struct.pack('<II', rid, len(rows)))
            for row in rows:
                f.write(struct.pack('<5I', *row))
    output.with_suffix('.json').write_text(json.dumps(dict(group=group, unsupported=unsupported),indent=2)+'\n', encoding="utf-8")
