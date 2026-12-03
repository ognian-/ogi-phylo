"""Assignment-conditioned topology fingerprints for lane scheduling."""

from hashlib import sha256
from pathlib import Path


_ALLELE = {base: 1 << i for i, base in enumerate(b"ACGT")}


def _varint(data, pos):
    value = 0
    for shift in range(0, 70, 7):
        if pos == len(data):
            break
        octet = data[pos]
        pos += 1
        value |= (octet & 127) << shift
        if octet < 128 and value < 1 << 64:
            return value, pos
    raise ValueError("invalid native varint")


def _fields(data):
    at = 0
    while at < len(data):
        tag, at = _varint(data, at)
        number, wire = tag >> 3, tag & 7
        if not number:
            raise ValueError("invalid native field number")
        if wire == 0:
            value, at = _varint(data, at)
        else:
            if wire == 2:
                length, at = _varint(data, at)
            elif wire in (1, 5):
                length = 8 if wire == 1 else 4
            else:
                raise ValueError("unsupported native wire type")
            end = at + length
            if end > len(data):
                raise ValueError("truncated native field")
            value, at = data[at:end], end
        yield number, wire, value


def _mutation(data):
    site, mask = 0, 0
    for tag, wire, value in _fields(data):
        if tag == 1 and wire == 0:
            site = value
        elif tag == 3:
            if wire == 0 and value < 4:
                mask |= 1 << value
            elif wire == 2:
                pos = 0
                while pos < len(value):
                    allele, pos = _varint(value, pos)
                    if allele >= 4:
                        raise ValueError("invalid native allele")
                    mask |= 1 << allele
            else:
                raise ValueError("invalid native allele field")
    if site == 0 or mask == 0:
        raise ValueError("mutation needs a position and allele")
    return site - 1, mask


def _decode(data):
    names, children, attached = {}, {}, set()
    reference, reference_id = b"", b""
    for tag, wire, value in _fields(data):
        if wire != 2:
            continue
        if tag == 4:
            reference = bytes(value)
        elif tag == 3:
            reference_id = bytes(value)
        elif tag == 2:
            node, labels = 0, []
            for key, encoding, field in _fields(value):
                if key == 1 and encoding == 0:
                    node = field
                elif key == 2 and encoding == 2:
                    labels.append(bytes(field))
            if node in names:
                raise ValueError("repeated node in native TREE")
            names[node] = tuple(sorted(labels))
        elif tag == 1:
            parent, group, child = 0, 0, 0
            writes = {}
            for key, encoding, field in _fields(value):
                if encoding == 0:
                    if key == 2:
                        parent = field
                    elif key == 3:
                        group = field
                    elif key == 4:
                        child = field
                elif key == 5 and encoding == 2:
                    site, mask = _mutation(field)
                    writes[site] = mask
            groups = children.setdefault(parent, {})
            if child in attached or group in groups:
                raise ValueError("geometry requires a single native TREE")
            attached.add(child)
            groups[group] = (child, writes)
    roots = names.keys() - attached
    if len(roots) != 1 or not (children.keys() | attached) <= names.keys() or not reference:
        raise ValueError("native TREE has an invalid root, reference, or endpoint")
    root = next(iter(roots))
    if names[root] or len(children.get(root, {})) != 1:
        raise ValueError("expected one incoming edge to the biological root")
    return names, children, root, reference, reference_id


def _contract(names, children, root, reference):
    states = bytearray(_ALLELE[base] for base in reference)
    order = [root]
    effective = {root: []}
    total = ua = visited = 0
    pending = [(None, root, {})]
    while pending:
        parent, node, writes = pending.pop()
        if parent is None and node is None:
            for site, old in writes.items():
                states[site] = old
            continue
        visited += 1
        if visited > len(names):
            raise ValueError("cycle in native TREE")
        restore = {}
        for site, new in writes.items():
            if site >= len(states):
                raise ValueError("mutation outside native reference")
            if states[site] != new:
                restore[site] = states[site]
                states[site] = new
        total += len(restore)
        if parent == root:
            ua = len(restore)
        outgoing = children.get(node, {})
        collapsed = parent is not None and parent != root and outgoing and not names[node] and not restore
        if collapsed:
            into = parent
        else:
            into = node
            if parent is not None:
                effective[parent].append(node)
                effective[node] = []
                order.append(node)
        pending.append((None, None, restore))
        for child, changes in reversed(tuple(outgoing.values())):
            pending.append((into, child, changes))
    if visited != len(names):
        raise ValueError("disconnected native TREE")
    return effective, order, total, ua


def _digest(label, values):
    digest = sha256(label)
    for value in values:
        digest.update(len(value).to_bytes(8, "big"))
        digest.update(value)
    return digest.digest()


def contracted_profile(tree, *, byte_limit=128 << 20):
    """Fingerprint actual zero-change contraction, with literal Hamming TOTAL and UA.

    These fingerprints steer lane allocation. Native source embedding and the
    chart establish admission and exactness.
    """
    path = Path(tree["path"] if isinstance(tree, dict) else tree)
    with path.open("rb") as stream:
        data = stream.read(byte_limit + 1)
    if len(data) > byte_limit:
        raise ValueError("TREE exceeds geometry input budget")
    if isinstance(tree, dict) and (len(data) != tree["bytes"] or sha256(data).hexdigest() != tree["sha256"]):
        raise ValueError("TREE changed before geometry comparison")
    names, children, root, reference, reference_id = _decode(memoryview(data))
    if any(base not in _ALLELE for base in reference):
        raise ValueError("geometry requires a concrete native reference")
    emitted, order, score, ua = _contract(names, children, root, reference)
    partitions, covers, identities, heights, seen_names = set(), {}, {}, {}, set()
    diameter = 0
    for node in reversed(order):
        kids, labels = emitted[node], names[node]
        if not kids:
            if not labels or any(not name or name in seen_names for name in labels):
                raise ValueError("native TREE needs distinct named leaves")
            seen_names.update(labels)
            identities[node] = _digest(b"leaf", labels)
            covers[node] = int.from_bytes(identities[node], "big")
            heights[node] = 0
        else:
            lengths = sorted((heights.pop(child) + 1 for child in kids), reverse=True)
            heights[node] = lengths[0]
            diameter = max(diameter, sum(lengths[:2]))
            branches = sorted(covers.pop(child) for child in kids)
            shapes = sorted(identities.pop(child) for child in kids)
            combined = 0
            for cover in branches:
                combined ^= cover
            covers[node] = combined
            identities[node] = shapes[0] if len(shapes) == 1 and not labels else _digest(
                b"node", (*labels, b"", *shapes))
            if len(kids) > 1:
                partitions.add(_digest(b"partition", (i.to_bytes(32, "big") for i in branches)).hex())
    return {"identity": identities[root].hex(), "partitions": frozenset(partitions),
            "TOTAL": score, "actual_UA": ua, "names": len(seen_names), "diameter": diameter,
            "reference": _digest(b"reference", (reference_id, reference)).hex()}
