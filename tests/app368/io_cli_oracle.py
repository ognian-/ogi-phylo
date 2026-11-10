"""Independent original-mask/native-PB observations for App368 CLI clients.

This module is authored, never imported or executed by its author. The manifest
is emitted from the original fixture's literal tree/data, before producer work.
"""
import struct


def fields(data, edge=False):
    at = 0

    def integer():
        nonlocal at
        value = 0
        for shift in range(0, 70, 7):
            assert at < len(data), 'truncated native varint'
            byte = data[at]
            at += 1
            assert shift < 63 or byte & 127 <= 1
            value |= (byte & 127) << shift
            if not byte & 128:
                return value
        raise AssertionError('overlong native varint')

    while at < len(data):
        tag = integer()
        key, kind = tag >> 3, tag & 7
        assert key
        if kind == 0:
            yield key, integer()
        elif kind == 2:
            count = integer()
            assert count <= len(data) - at
            value = data[at:at + count]
            at += count
            yield key, value
        else:
            assert edge and key == 6 and kind == 5 and len(data) - at >= 4
            yield key, struct.unpack('<I', data[at:at + 4])[0]
            at += 4


def unique(entries):
    result = {}
    for key, value in entries:
        assert key not in result, ('duplicate native field', key)
        result[key] = value
    return result


def decode(data, manifest):
    names, edges = {}, []
    identity = reference = None
    for key, value in fields(data):
        if key == 3:
            assert identity is None
            identity = value
        elif key == 4:
            assert reference is None
            reference = value
        elif key == 2:
            row = unique(fields(value))
            assert row[1] not in names
            names[row[1]] = row.get(2, b'').decode()
        elif key == 1:
            row, changes = {}, []
            for field, payload in fields(value, edge=True):
                if field != 5:
                    assert field not in row
                    row[field] = payload
                    continue
                mutation = list(fields(payload))
                base = unique((k, v) for k, v in mutation if k != 3)
                alleles = [v for k, v in mutation if k == 3]
                if len(alleles) == 1 and isinstance(alleles[0], bytes):
                    alleles = list(alleles[0])
                assert alleles and len(alleles) == len(set(alleles))
                assert all(isinstance(x, int) and 0 <= x < 4 for x in alleles)
                changes.append((base[1] - 1, sum(1 << x for x in alleles)))
            edges.append((row[2], row[4], row.get(3, 0), changes))
    assert identity == bytes.fromhex(manifest['identity_hex'])
    assert reference == manifest['reference'].encode()
    leaves = manifest['names']
    incoming, children = set(), {}
    for parent, child, side, changes in edges:
        assert parent in names and child in names and parent != child
        assert child not in incoming
        incoming.add(child)
        assert len(changes) == len(dict(changes))
        assert all(0 <= site < len(reference) and 0 < mask < 16 for site, mask in changes)
        children.setdefault(parent, []).append((side, child, changes))
    root, = set(names) - incoming
    seen, observations = set(), {}

    def visit(node, masks):
        assert node not in seen
        seen.add(node)
        outgoing = sorted(children.get(node, []))
        if not outgoing:
            name = names[node]
            assert name in leaves and name not in observations
            observations[name] = masks
            return leaves.index(name)
        assert not names[node]
        assert [row[0] for row in outgoing] == ([0] if node == root else [0, 1])
        result = []
        for _, child, changes in outgoing:
            current = list(masks)
            for site, mask in changes:
                current[site] = mask
            result.append(visit(child, current))
        return result[0] if node == root else result

    tree = visit(root, [1 << b'ACGT'.index(x) for x in reference])
    assert seen == set(names)
    assert observations == dict(zip(leaves, manifest['masks']))
    assert len(names) == 2 * len(leaves) and len(edges) + 1 == len(names)
    return tree


def score(tree, manifest):
    infinity = 1 << 50

    def states(node, site):
        if isinstance(node, int):
            mask = manifest['masks'][node][site]
            return [0 if mask & (1 << state) else infinity for state in range(4)]
        left, right = (states(child, site) for child in node)
        return [min(left[s] + (s != parent) for s in range(4)) +
                min(right[s] + (s != parent) for s in range(4)) for parent in range(4)]

    total = ua = 0
    for site, letter in enumerate(manifest['reference']):
        row = states(tree, site)
        reference = 'ACGT'.index(letter)
        free = min(row)
        contribution = min(row[s] + (s != reference) for s in range(4))
        edge = int(row[reference] != free)
        assert contribution == free + edge
        total += contribution
        ua += edge
    return total, ua


def rows(output, tag):
    result = []
    for line in output.splitlines():
        if line.startswith(tag + ' '):
            pairs = [part.split('=', 1) for part in line.split() if '=' in part]
            assert len(pairs) == len(dict(pairs)), ('duplicate diagnostic key', line)
            result.append(dict(pairs))
    return result


def one(output, tag):
    result = rows(output, tag)
    assert len(result) == 1, (tag, result, output)
    return result[0]


def values(row, **wanted):
    for key, value in wanted.items():
        assert row[key] == str(value), (key, value, row)
