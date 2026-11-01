"""Literal whole-tree App304 oracle. Authoring never executes/imports it.

Ordinary host-test code only. No production modules, existing test oracles,
datasets, scorer outputs, class packets or context rows are inputs.
"""
import struct

REFERENCE = b"AAA"
IDENTITY = b"scaffold-independent-literal-v1"
EXPECTED = ((13, 1),) + ((15, 3),) * 14 + ((14, 2),)


def name(leaf):
    return f"scaffold-leaf-{leaf:03d}"


def display(mask=0, ports=4):
    roots = []
    for p in range(ports):
        a, b, c = (name(3 * p + k) for k in range(3))
        roots.append((a, (b, c)) if mask & (1 << p) else ((a, b), c))
    # Balanced adjacent grouping, with an odd rightmost branch carried up.
    while len(roots) > 1:
        roots = [tuple(roots[i:i + 2]) if i + 1 < len(roots) else roots[i]
                 for i in range(0, len(roots), 2)]
    return roots[0]


def observations(ports=4, constant=False):
    literal = ((2, 2, 1), (2, 2, 2), (1, 1, 2))
    return {name(leaf): ((1, 1, 1) if constant else literal[leaf % 3])
            for leaf in range(3 * ports)}


def members(tree):
    return frozenset((tree,)) if isinstance(tree, str) else members(tree[0]) | members(tree[1])


def root_costs(tree, masks, site):
    """Whole-tree enumeration of each child's four endpoint states."""
    if isinstance(tree, str):
        return tuple(0 if masks[tree][site] & (1 << state) else 10 ** 9
                     for state in range(4))
    below = [root_costs(child, masks, site) for child in tree]
    return tuple(sum(min(row[state] + (state != parent) for state in range(4))
                     for row in below) for parent in range(4))


def score(tree, masks, reference_sequence=REFERENCE):
    total = ua = 0
    rows = []
    for site, letter in enumerate(reference_sequence):
        row = root_costs(tree, masks, site)
        inside = min(row)
        root_mask = sum(1 << state for state in range(4) if row[state] == inside)
        reference = b"ACGT".index(letter)
        adjustment = int(not (root_mask & (1 << reference)))
        # Separate closed-label minimum checks TOTAL; its ties do not define UA.
        assert min(row[s] + (s != reference) for s in range(4)) == inside + adjustment
        total += inside + adjustment
        ua += adjustment
        rows.append(row)
    return dict(total=total, ua=ua, root_rows=tuple(rows))


def verify_literals():
    masks = observations()
    values = []
    for mask in range(16):
        value = score(display(mask), masks)
        assert (value["total"], value["ua"]) == EXPECTED[mask], (mask, value)
        mismatch = mask
        complement = 15 ^ mask
        h = lambda bits: int(bool(bits & 3)) + int(bool(bits & 12))
        assert value["root_rows"] == ((4 + h(mismatch), 4, 6, 6),) * 2 + ((4 + h(complement), 4, 6, 6),)
        values.append(value)
    assert min(v["total"] for v in values) == 13
    # Independent complete finite-language per-site minimization. This is a
    # relaxation across sites/classes, never a coherent witness score or UA.
    relaxed = sum(min(min(root_costs(display(mask), masks, site)[s] + (s != 0)
                              for s in range(4)) for mask in range(16))
                  for site in range(3))
    assert relaxed == 12 < 13
    assert all(score(display(mask), observations(constant=True))["total"] == 0
               for mask in range(16))
    for mask in (0, 15):
        tree = display(mask)
        assert decode(encode(tree, masks)) == (tree, masks)
    tied_masks = observations(constant=True)
    for leaf in (0, 1):
        tied_masks[name(leaf)] = (2, 2, 2)
    roots = [((name(3*p), name(3*p+1)), name(3*p+2)) for p in range(4)]
    tied_carrier = (roots[0], (roots[1], (roots[2], roots[3])))
    roots[0] = (name(0), (name(1), name(2)))
    tied_donor = (roots[0], (roots[1], (roots[2], roots[3])))
    first, second = score(tied_carrier, tied_masks, b"CCC"), score(tied_donor, tied_masks, b"CCC")
    assert first == dict(total=6, ua=3, root_rows=((1, 2, 3, 3),) * 3)
    assert second == dict(total=6, ua=0, root_rows=((2, 2, 3, 3),) * 3)
    return values


def _varint(value):
    out = bytearray()
    while value >= 128:
        out.append((value & 127) | 128)
        value >>= 7
    out.append(value)
    return bytes(out)


def _integer(field, value):
    return _varint(field << 3) + _varint(value)


def _message(field, data):
    return _varint(field << 3 | 2) + _varint(len(data)) + data


def encode(tree, masks):
    """Literal ordinary protobuf tree; all internal observations are A."""
    nodes, edges = [], []

    def emit(part):
        node = len(nodes) + 1
        nodes.append(part if isinstance(part, str) else None)
        if not isinstance(part, str):
            for side, child in enumerate(part):
                edges.append((node, emit(child), side))
        return node
    root = emit(tree)
    edges.insert(0, (0, root, 0))
    out = _message(3, IDENTITY) + _message(4, REFERENCE)
    for ordinal, (parent, child, side) in enumerate(edges):
        edge = (_integer(1, 7001 + ordinal * 17) + _integer(2, parent)
                + _integer(3, side) + _integer(4, child))
        leaf = nodes[child - 1]
        if leaf is not None:
            for site, mask in enumerate(masks[leaf], 1):
                alleles = b"".join(_varint(s) for s in range(4) if mask & (1 << s))
                mutation = _integer(1, site) + _integer(2, 0) + _message(3, alleles)
                edge += _message(5, mutation)
        out += _message(1, edge + _varint(6 << 3 | 5) + struct.pack("<f", 11.0))
    out += _message(2, _integer(1, 0))
    for node, leaf in enumerate(nodes, 1):
        out += _message(2, _integer(1, node) + (_message(2, leaf.encode()) if leaf else b""))
    return out


def _fields(data):
    position = 0

    def integer():
        nonlocal position
        result = shift = 0
        while True:
            assert position < len(data)
            byte = data[position]
            position += 1
            result |= (byte & 127) << shift
            if byte < 128:
                return result
            shift += 7
            assert shift < 70
    while position < len(data):
        tag = integer()
        field, kind = tag >> 3, tag & 7
        if kind == 0:
            value = integer()
        elif kind == 2:
            length = integer()
            assert length <= len(data) - position
            value = data[position:position + length]
            position += length
        elif kind in (1, 5):
            length = 8 if kind == 1 else 4
            assert length <= len(data) - position
            value = data[position:position + length]
            position += length
        else:
            raise AssertionError("unexpected native wire kind")
        yield field, value


def decode(data):
    """Read owned checkpoint topology/masks without production parsers."""
    names, edges, reference, identity = {}, [], None, None
    leaf_names = set()
    for field, payload in _fields(data):
        if field == 4:
            assert reference is None
            reference = payload
        elif field == 3:
            assert identity is None
            identity = payload
        elif field == 2:
            entries = list(_fields(payload))
            assert len(entries) == len({key for key, _ in entries})
            row = dict(entries)
            assert 1 in row and row[1] not in names
            value = row.get(2, b"").decode()
            if 2 in row:
                assert value and value not in leaf_names
                leaf_names.add(value)
            names[row[1]] = value
        elif field == 1:
            row, changes = {}, []
            for key, value in _fields(payload):
                if key == 5:
                    mutation = dict(_fields(value))
                    packed = mutation[3]
                    # Fixture/checkpoint alleles are 0..3, hence one byte each.
                    assert all(state < 4 for state in packed)
                    changes.append((mutation[1] - 1, sum(1 << s for s in packed)))
                else:
                    row[key] = value
            edges.append((row[2], row[4], row.get(3, 0), changes))
    assert reference == REFERENCE and identity == IDENTITY
    children, incoming = {}, set()
    for parent, child, side, changes in edges:
        assert parent in names and child in names and parent != child
        assert child not in incoming
        assert len(changes) == len({site for site, _ in changes})
        assert all(0 <= site < len(REFERENCE) and 0 < mask < 16 for site, mask in changes)
        children.setdefault(parent, []).append((side, child, changes))
        incoming.add(child)
    roots = set(names) - incoming
    assert len(roots) == 1
    ua, = roots
    assert not names[ua]
    masks, visited = {}, set()

    def visit(node, state):
        assert node not in visited
        visited.add(node)
        rows = sorted(children.get(node, []))
        if not rows:
            assert names[node]
            masks[names[node]] = tuple(state)
            return names[node]
        assert not names[node]
        assert [side for side, _, _ in rows] == ([0] if node == ua else [0, 1])
        output = []
        for _, child, changes in rows:
            value = list(state)
            for site, mask in changes:
                value[site] = mask
            output.append(visit(child, value))
        assert len(output) == (1 if node == ua else 2)
        return output[0] if node == ua else tuple(output)
    tree = visit(ua, [1, 1, 1])
    assert visited == set(names) and set(masks) == leaf_names
    assert len(edges) + 1 == len(names)
    return tree, masks


if __name__ == "__main__":
    import json
    values = verify_literals()
    print(json.dumps(dict(case="scaffold-independent-whole-oracle", whole_trees=len(values),
                          original_sites=3, weighted_classes=2, coherent_minimum=13,
                          full_grammar_relaxation=12, expected_values=EXPECTED), sort_keys=True))
