#!/usr/bin/env python3
"""Independent, phase-controlled App368 science. Root alone may execute.

No command chooses a seed, increases a quota, retries a failure or starts the
next forward phase. Every native admission needs a separate explicit Root grant.
The closed C334 helper supplies measurement/framing/mask audit/vector plumbing;
this file supplies the new exact language, retained-enrichment and replay tests.
"""
import argparse
import collections
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import subprocess
import struct
import signal
import sys
import time

sys.dont_write_bytecode = True
HERE = Path(__file__).resolve().parent
E = Path('/home/ogi-agent/github/ogi-phylo-results/campaign336-larch368.3fpm8w6p')
OLD = Path('/home/ogi-agent/github/ogi-phylo-results/campaign334-larch366.tx3pdmj5')
HELPER_SHA = '3bf0644308ca76827644e14a21793a4fc7c1f5b94419deb0313122dfd8c4e841'
OBS_SHA = '1a25bb62a98dc600443be2c185c3b3c015fb0e1651485f38d38b6dd357f57517'
CHECKER_SHA = '52ac5442ac7a92038893fb6f52b38aab2548fec93f86f142772203b714b5a7b3'
CHECKER_SOURCE_SHA = '90339b5de896dede1c5d25584c102116d609f6d10a3ad3fb3d98a7121c1d84d2'
SOURCE_FIRST_SHA = '71ca2108bec6a5f1d1d7f2877d63e9e48de3e9ee758dfa9d4fe94653d16c52d5'
SELECTION_SHA = 'e791c9fb857a0659a41fb8ecd1bc8609e2c4177b74356e9732e469149dad93b3'
SEED = 7566792160712757649
CAP = 600000000000
INPUT = Path('/home/ogi-agent/github/ogi-phylo-results/campaign335-larch367.7v_98euv/science-recovery3/continuation8')
PAIR = {
    'pb': (6658149, '29c65a16b0a5e528cc03b1af7f712150fa8dd663fa78eac52c5300b8ab1d39c1'),
    'bank': (419467839, '3fa4b2e1ab5bdab6786eaae22e9c6490e03d9e09fbd2a6899a9def107ee189f8'),
    'builder': (113899239, '35ce4e585f81cb265f084b70c0e71f1f1d14a69d4226118542d9c468f3553467'),
    'plan': (205731, '74e4ce5622b3e8661fda204130a551d50a480099129e36e688f60e307243be49')}
WINDOWS = dict(preflight=5400, pilot=3600, continue8=5400, finish16=5400,
               final=5400, replay=14400)
RANGES = dict(pilot=(0, 4), continue8=(4, 8), finish16=(8, 16))
NONE = (1 << 64)-1
sys.setrecursionlimit(200000)


def read(path):
    return json.loads(Path(path).read_text())


def sha(path):
    value = hashlib.sha256()
    with Path(path).open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            value.update(block)
    return value.hexdigest()


def rows(path):
    return [json.loads(line) for line in Path(path).read_text().splitlines()
            if line.startswith('{')]


def exact_members(values):
    values = tuple(values)
    assert values and values == tuple(sorted(set(values)))
    assert 0 <= values[0] <= values[-1] < 33039
    return values


def member_bits(members):
    value=0
    for rank in members:
        assert 0 <= rank < 33039
        bit=1<<rank; assert not value & bit
        value |= bit
    return value


def bits_members(bits):
    result=[]
    while bits:
        bit=bits & -bits; result.append(bit.bit_length()-1); bits ^= bit
    return tuple(result)


class Words:
    def __init__(self, data):
        self.data, self.at = data, 0
    def word(self):
        assert len(self.data)-self.at >= 8
        value = struct.unpack_from('<Q', self.data, self.at)[0]
        self.at += 8
        return value
    def take(self, count):
        assert 0 <= count <= len(self.data)-self.at
        value = self.data[self.at:self.at+count]
        self.at += count
        return value
    def record(self, width):
        return tuple(self.word() for _ in range(width))
    def end(self):
        assert self.at == len(self.data), 'trailing/undecoded archive bytes'


def framed(data, magic, marker):
    assert data[:8] == magic and data[-8:] == marker and len(data) >= 32
    length, expected = struct.unpack_from('<QQ', data, len(data)-24)
    assert length == len(data)-24
    actual = 14695981039346656037
    for byte in data[:length]:
        actual = ((actual ^ byte)*1099511628211) & NONE
    assert actual == expected
    return Words(data[:length])


def slice_range(bank, pair):
    first, count = pair
    assert first <= len(bank) and count <= len(bank)-first
    return bank[first:first+count]


def annotation_tree(nodes, keys, key_bits=None):
    assert nodes
    if key_bits is None: key_bits=tuple(member_bits(k[0]) for k in keys)
    values, members = [], []
    for i, (kind, value, left, right) in enumerate(nodes):
        if kind == 0:
            assert 0 <= value < 33039
            v, m = ('leaf', value), 1<<value
        elif kind == 2:
            assert 0 <= value < len(keys)
            v, m = ('reference', keys[value]), key_bits[value]
        else:
            assert kind == 1 and left < i and right < i
            assert not members[left] & members[right]
            v = ('binary', values[left], values[right])
            m = members[left] | members[right]
        values.append(v); members.append(m)
    seen, todo = set(), [len(nodes)-1]
    while todo:
        i = todo.pop()
        assert i not in seen, 'annotation is not an exact tree'
        seen.add(i)
        if nodes[i][0] == 1:
            todo.extend(nodes[i][2:4])
    assert len(seen) == len(nodes), 'unobserved stored annotation'
    return values[-1], bits_members(members[-1])


def canonical(raw):
    keys = [(exact_members(p['members']), p['role']) for p in raw['ports']]
    assert len({key[0] for key in keys}) == len(keys)
    assert all(role in ('M', 'O') for _, role in keys)
    key_bits=tuple(member_bits(k[0]) for k in keys)
    ports = []
    for ordinal, p in enumerate(raw['ports']):
        parent = None if p['parent'] == NONE else keys[p['parent']]
        strict_containers = [(len(k[0]), j) for j, k in enumerate(keys)
                             if key_bits[ordinal] != key_bits[j] and key_bits[ordinal] & key_bits[j] == key_bits[ordinal]]
        expected_parent = min(strict_containers)[1] if strict_containers else NONE
        assert p['parent'] == expected_parent
        assert p['depth'] == (1 if parent is None else raw['ports'][p['parent']]['depth']+1)
        partitions = []
        for partition in p['partitions']:
            geometry = tuple(exact_members(m) for m in partition['members'])
            assert not set(geometry[0]).intersection(geometry[1])
            assert tuple(sorted(geometry[0]+geometry[1])) == keys[ordinal][0]
            sides = []
            for side, contexts_ in enumerate(partition['contexts']):
                assert 0 < len(contexts_) <= 64
                alternatives = []
                for nodes in contexts_:
                    value, members = annotation_tree(nodes, keys, key_bits)
                    assert members == geometry[side]
                    alternatives.append(value)
                sides.append(tuple(alternatives))
            partitions.append((geometry, tuple(sides)))
        assert len({p[0] for p in partitions}) == len(partitions)
        assert sum(len(p[1][0])*len(p[1][1]) for p in partitions) <= 100000
        ports.append((keys[ordinal], parent, p['depth'], tuple(partitions)))
    outside, all_members = annotation_tree(raw['outside'], keys, key_bits)
    assert all_members == tuple(range(33039))
    return dict(ports=tuple(ports), outside=outside)


def values_payload(data):
    stream = Words(data); h = stream.record(23)
    assert h[0] == 1 and h[2:5] == (33039, 29903, 14966)
    assert h[6:8] == (13,1300) and h[11:14] == (64,64,100000)
    assert 0 < h[8] <= CAP and h[9:11] == (1000000,64)
    widths = (2, 10, 8, 4, 4, 4, 1)
    assert sum(n*w for n, w in zip(h[16:23], widths))*8 == len(data)-23*8
    banks = [[stream.record(width) for _ in range(count)] for count, width in zip(h[16:23], widths)]
    protected, port_rows, parts, ctx, nodes, outside, members = banks
    members = [m[0] for m in members]
    ports = []
    for row in port_rows:
        partitions = []
        for p in slice_range(parts, row[2:4]):
            context_sides = []
            for pair in (p[4:6], p[6:8]):
                context_sides.append([slice_range(nodes, c[:2]) for c in slice_range(ctx, pair)])
            partitions.append(dict(members=[slice_range(members, p[:2]), slice_range(members, p[2:4])], contexts=context_sides))
        assert row[9] in (0, 1)
        ports.append(dict(members=slice_range(members, row[:2]), parent=row[4], depth=row[5],
                          marker=row[6], role='O' if row[9] else 'M', partitions=partitions))
    stream.end()
    raw = dict(ports=ports, outside=outside)
    metadata = dict(primary=exact_members(slice_range(members,h[14:16])),
                    protected=tuple(exact_members(slice_range(members,p)) for p in protected))
    return canonical(raw), raw, h, metadata


def variable_annotations(stream, count):
    nodes = []
    for _ in range(count):
        kind = stream.word()
        if kind == 1:
            nodes.append((kind, 0, stream.word(), stream.word()))
        else:
            assert kind in (0, 2)
            nodes.append((kind, stream.word(), 0, 0))
    return nodes


def legacy_builder(path):
    data = Path(path).read_bytes()
    stream = framed(data, b'L3CCBL2\0', b'L3CCBE2\0')
    stream.take(8); assert stream.record(3) == (2, 1, 4)
    sections = []
    for tag in range(1, 5):
        assert stream.word() == tag
        sections.append(stream.take(stream.word()))
    stream.end()
    config = Words(sections[0]); conf = config.record(15); config.end()
    assert conf[3:5] == (13,1300) and conf[8:11] == (64,64,100000)
    plan = Words(sections[2]); count = plan.word(); assert count == conf[12]
    ports = []
    for ordinal in range(count):
        p = plan.record(9); assert p[0] == ordinal and p[2] in (0, 1) and p[5] == p[8]
        ports.append(dict(marker=p[1], role='O' if p[2] else 'M', parent=p[3], depth=p[4],
                          compiled_revision=p[7], members=plan.record(p[8]), partitions=[]))
    plan.end()
    grammar = Words(sections[3]); head = grammar.record(7); assert head[0] == count
    for ordinal in range(count):
        row = grammar.record(5); assert row[0] == ordinal
        for partition in range(row[4]):
            assert grammar.word() == partition
            members = [grammar.record(grammar.word()), grammar.record(grammar.word())]
            sides = []
            for _ in range(2):
                contexts_ = []
                for c in range(grammar.word()):
                    r = grammar.record(4); assert r[0] == c
                    contexts_.append(variable_annotations(grammar, r[3]))
                sides.append(contexts_)
            ports[ordinal]['partitions'].append(dict(members=members, contexts=sides))
    outside = variable_annotations(grammar, grammar.word())
    assert grammar.word() == count+1
    for ordinal in list(range(count))+[NONE]:
        fragment = grammar.record(6); assert fragment[0] == ordinal
        if ordinal != NONE:
            assert fragment[1] == ports[ordinal]['compiled_revision']
    grammar.end()
    raw = dict(ports=ports, outside=outside)
    return canonical(raw), raw, sections[1]


def local_archive(path, output=None):
    data = Path(path).read_bytes(); stream = framed(data, b'L3LOCA1\0', b'L3LOCE1\0')
    stream.take(8); h = stream.record(46)
    assert h[:3] == (1, 1, 4) and h[4:7] == (33039, 29903, 14966)
    assert h[3] in (0,1,2)
    assert h[9] == h[11] == CAP and h[10] <= CAP and h[12] <= CAP
    assert h[13] == CAP, 'per-operation policy stays separate from cumulative P remaining'
    assert h[14:22] == (1<<30,1<<30,4<<30,4<<30,1<<30,1<<30,512<<20,512<<20)
    assert h[25] == h[19] and sum(h[14:27])-h[25] <= 48<<30
    assert h[22:27] == (65552,4<<30,4<<30,1<<30,1<<30)
    assert h[27:31] == (0,100000000,400000000,64<<20)
    assert 0 < h[44] <= 1<<30 and 0 < h[45] <= h[44]
    assert all(h[31:35]) and sum(h[31:35]) == len(stream.data)-stream.at
    sections = [stream.take(n) for n in h[31:35]]; stream.end()
    value, raw, vh, metadata = values_payload(sections[2])
    epoch = Words(sections[3]); eh = epoch.record(35)
    assert eh[0] == 1 and eh[1] == 33039 and eh[2:6] == h[9:13]
    assert eh[12:14] == (1,1)  # baseline public whole_locus / owned_local enumerators
    assert eh[6] == SEED and eh[11] == 16 and eh[14:25] == (13,100,2,10,3,1,128,16,199,39601,12672320)
    assert eh[25] == 4 and eh[26] == 1 and eh[27:30] == (CAP,1000000,64)
    assert eh[30] <= 16
    durable_rows = [epoch.record(11) for _ in range(eh[30])]
    assert all(r[9] in (0,1) and r[10] in (0,1) for r in durable_rows)
    assert eh[8:11] == (sum(r[6] for r in durable_rows),sum(r[7] for r in durable_rows),sum(r[9] for r in durable_rows))
    assert h[36:40] == (sum(r[3] for r in durable_rows),sum(r[8] for r in durable_rows),
                        sum(r[8] == 0 and not r[9] for r in durable_rows),sum(r[10] for r in durable_rows))
    assert all(r[4] == (durable_rows[i-1][5] if i else SEED) for i,r in enumerate(durable_rows))
    assert eh[7] == (durable_rows[-1][5] if durable_rows else SEED)
    history = epoch.record(eh[31]); partmembers = epoch.record(eh[32]); changed = epoch.record(eh[33])
    keys = [exact_members(slice_range(partmembers, epoch.record(2))) for _ in range(eh[34])]
    roles = epoch.record(eh[34]); epoch.end(); assert all(r in (0,1) for r in roles)
    selected = [exact_members(slice_range(history, r[:2])) for r in durable_rows]
    assert len(set(selected)) == len(selected)
    current_keys = [p[0] for p in value['ports']]
    initial_keys = [(k, 'O' if r else 'M') for k,r in zip(keys,roles)]
    assert [k for k in initial_keys if k in current_keys] == current_keys
    assert all(k in current_keys for k in initial_keys if k[1] == 'M')
    changed_members=[]
    for row in durable_rows:
        indices=slice_range(changed,row[2:4]); assert all(i<len(keys) for i in indices)
        changed_members.append(tuple(keys[i] for i in indices))
    if output is not None:
        with Path(output).open('xb') as f:
            f.write(sections[0])
    return dict(language=value, raw=raw, header=h, epoch=eh, durable_rows=durable_rows,
                selected=selected, changed_members=changed_members,
                whole=sections[0], identity=sections[1], value_header=vh, metadata=metadata)


def carrier_model(events, label):
    header = [r for r in events if r.get('phase') == 'carrier' and r['label'] == label]
    assert len(header) == 1
    node_rows = [r for r in events if r.get('phase') == 'carrier_node' and r['label'] == label]
    nodes = {r['id']: r for r in node_rows}
    assert len(nodes) == len(node_rows) == header[0]['nodes']
    root = header[0]['root']; order, todo, seen = [], [root], set()
    while todo:
        node = todo.pop(); assert node in nodes and node not in seen
        seen.add(node); order.append(node)
        if nodes[node]['leaf'] == NONE:
            todo.extend((nodes[node]['right'], nodes[node]['left']))
    assert seen == set(nodes)
    members, values = {}, {}
    for node in reversed(order):
        row = nodes[node]
        if row['leaf'] != NONE:
            assert 0 <= row['leaf'] < 33039
            members[node], values[node] = 1<<row['leaf'], ('leaf', row['leaf'])
        else:
            a, b = row['left'], row['right']
            assert not members[a] & members[b]
            members[node] = members[a] | members[b]
            values[node] = ('binary', values[a], values[b])
    assert members[root] == (1<<33039)-1
    assert len(set(members.values())) == len(members)
    return dict(root=root, nodes=nodes, members=members, values=values,
                by_member_bits={v:k for k,v in members.items()}, preorder={n:i for i,n in enumerate(order)})


def pb_tree(held, data):
    fields = list(held.fields(data)); nodes, names, incoming = {}, {}, set()
    for tag, wire, value in fields:
        if tag == 2:
            row = list(held.fields(value)); identity = next(v for f,w,v in row if f == 1)
            assert identity not in nodes
            nodes[identity] = []; names[identity] = [v for f,w,v in row if f == 2]
    for tag, wire, value in fields:
        if tag != 1: continue
        scalars = {f:v for f,w,v in held.fields(value) if w == 0}
        parent, child, side = scalars[2], scalars[4], scalars[3]
        assert parent in nodes and child in nodes and child not in incoming
        nodes[parent].append((side, child)); incoming.add(child)
    roots = set(nodes)-incoming; assert len(roots) == 1
    ua = roots.pop(); assert len(nodes[ua]) == 1 and not names[ua]
    root = nodes[ua][0][1]; del nodes[ua]; del names[ua]
    leaf_names = [v[0] for node,v in names.items() if not nodes[node]]
    assert len(leaf_names) == len(set(leaf_names)) == 33039
    ranks = {name:rank for rank,name in enumerate(sorted(leaf_names))}
    order, todo, seen = [], [root], set()
    while todo:
        node = todo.pop(); assert node not in seen; seen.add(node); order.append(node)
        children = sorted(nodes[node])
        if children:
            assert [side for side,_ in children] == [0,1] and not names[node]
            todo.extend(child for _,child in reversed(children))
        else: assert len(names[node]) == 1
    assert seen == set(nodes)
    values = {}
    for node in reversed(order):
        children = sorted(nodes[node])
        values[node] = (('binary', values[children[0][1]], values[children[1][1]]) if children
                        else ('leaf', ranks[names[node][0]]))
    return values[root]


def bind_current(snapshot, events, label, held, frozen_markers=None):
    model = carrier_model(events, label)
    assert model['values'][model['root']] == pb_tree(held, snapshot['whole'])
    language = snapshot['language']; keys = [p[0] for p in language['ports']]
    cuts = {key:model['by_member_bits'][member_bits(key[0])] for key in keys}
    if 'metadata' in snapshot:
        assert member_bits(snapshot['metadata']['primary']) in model['by_member_bits']
        assert all(member_bits(m) in model['by_member_bits'] for m in snapshot['metadata']['protected'])
    refs = {cut:key for key,cut in cuts.items()}
    def projected(root, skip=None):
        out, stack = {}, [(root, False)]
        while stack:
            node, closing = stack.pop()
            if node in refs and node != skip:
                out[node] = ('reference', refs[node]); continue
            r = model['nodes'][node]
            if r['leaf'] != NONE:
                out[node] = ('leaf',r['leaf']); continue
            if closing:
                out[node] = ('binary',out[r['left']],out[r['right']])
            else:
                stack.extend(((node,True),(r['right'],False),(r['left'],False)))
        return out[root]
    bindings = []
    for (key,parent,depth,parts), raw in zip(language['ports'], snapshot['raw']['ports']):
        cut = cuts[key]; row = model['nodes'][cut]; assert row['leaf'] == NONE and parts
        geometry = (bits_members(model['members'][row['left']]),bits_members(model['members'][row['right']]))
        expected = (projected(row['left']),projected(row['right']))
        assert parts[0][0] == geometry, 'identity partition0 is not actual current carrier'
        assert all(parts[0][1][side][0] == expected[side] for side in range(2)), 'identity context0 differs from current carrier'
        if frozen_markers is not None:
            assert raw['marker'] == frozen_markers[key]
        bindings.append(dict(members=list(key[0]), role=key[1], actual_cut=cut,
                             actual_preorder=model['preorder'][cut], frozen_order_marker=raw['marker']))
    assert language['outside'] == projected(model['root']), 'outside differs from actual current carrier'
    return bindings


def ordered_survivors(initial, previous, current, adopted):
    """Exact consecutive survivor order; promotion requires verified adoption.

    bind_current separately proves current partition0/context0 are the actual
    whole carrier identity. Only those independently identified rows may move.
    """
    old_keys = [p[0] for p in initial['ports']]
    now_keys = [p[0] for p in current['ports']]
    assert all(key in old_keys for key in now_keys)
    assert [key for key in old_keys if key in now_keys] == now_keys
    assert all(key in now_keys for key in old_keys if key[1] == 'M')
    retired = {p[0] for p in previous['ports']}-{p[0] for p in current['ports']}
    assert all(key[1] == 'O' for key in retired)
    def references(value):
        found, todo = set(), [value]
        while todo:
            row = todo.pop()
            if row[0] == 'reference': found.add(row[1])
            elif row[0] == 'binary': todo.extend(row[1:])
        return found
    if not adopted:
        assert previous['outside'] == current['outside']
    previous_by_key = {p[0]:p[3] for p in previous['ports']}
    for key, parent, depth, partitions in current['ports']:
        assert key in previous_by_key
        before = previous_by_key[key]
        current_geometry = {p[0]:p[1] for p in partitions}
        for geometry, old_sides in before:
            survivors = [tuple(v for v in side if not references(v).intersection(retired)) for side in old_sides]
            if all(survivors):
                assert geometry in current_geometry, 'unrelated old partition disappeared'
                for old, now in zip(survivors,current_geometry[geometry]):
                    assert all(v in now for v in old), 'unrelated represented context disappeared'
        old_geometry = [p[0] for p in before]
        shared = [p[0] for p in partitions if p[0] in old_geometry]
        expected = [p for p in old_geometry if p in shared]
        promoted = partitions[0][0] if adopted else None
        assert shared == expected or (adopted and shared and shared[0] == promoted and shared[1:] == [p for p in expected if p != promoted])
        for geometry, sides in partitions:
            earlier = next((p[1] for p in before if p[0] == geometry), None)
            if earlier is None:
                continue
            for side, (old, now) in enumerate(zip(earlier, sides)):
                retained = [v for v in now if v in old]
                expected = [v for v in old if v in now]
                promoted = now[0] if adopted and geometry == partitions[0][0] else None
                assert retained == expected or (adopted and retained and retained[0] == promoted and retained[1:] == [v for v in expected if v != promoted])


def contexts(snapshot):
    return {(port, geometry, side, value)
            for port,parent,depth,partitions in snapshot['ports'] for geometry, choices in partitions
            for side, values in enumerate(choices) for value in values}


def retained_gate(initial, boundaries, locus_rows, changed_parts, historical):
    locus_members=[r['members'] for r in locus_rows]
    assert len(boundaries) == len(locus_members) == 4
    initial_values = contexts(initial)
    previous = initial_values
    ever_seen = set(initial_values)
    introduced = collections.defaultdict(set)
    fresh = []
    seen = set(historical)
    for ordinal, (snapshot, members) in enumerate(zip(boundaries, locus_members), 1):
        members = exact_members(members)
        is_fresh = members not in seen
        fresh.append(is_fresh)
        seen.add(members)             # repeated draws still consumed their locus ordinal
        current = contexts(snapshot)
        row=locus_rows[ordinal-1]
        eligible_parts={exact_members(p['members']) for p in changed_parts if p['locus'] == ordinal}
        for value in current - ever_seen:
            if is_fresh and row['new_contexts'] > 0 and value[0][0] in eligible_parts:
                introduced[value].add(ordinal)
        previous = current
        ever_seen.update(current)
    retained = contexts(boundaries[-1]) - initial_values
    retained = {v for v in retained if introduced[v]}
    parts = {v[0] for v in retained}
    partitions = {(v[0], v[1]) for v in retained}
    loci = set().union(*(introduced[v] for v in retained)) if retained else set()
    passed = len(parts) >= 2 and len(partitions) >= 2 and len(loci) >= 2
    return dict(passed=passed, currently_retained_new_contexts=len(retained),
                current_exact_parts=len(parts), current_exact_partitions=len(partitions),
                fresh_introducing_loci=sorted(loci), fresh_locus_flags=fresh,
                retired_or_history_counters_used_as_retention=False,
                comparison='complete ordered canonical members/partition/annotation values; hash only indexes')


def non_time(events):
    def clean(value):
        if isinstance(value, dict):
            return {k: clean(v) for k, v in value.items()
                    if k not in ('elapsed_ns', 'wall_ns', 'user_ns', 'system_ns', 'path', 'directory')}
        if isinstance(value, list):
            return [clean(v) for v in value]
        return value
    return clean(events)


def committed_originals(expected):
    repo = Path(subprocess.check_output(['git', '-C', str(HERE), 'rev-parse', '--show-toplevel'], text=True).strip())
    head = subprocess.check_output(['git', '-C', str(repo), 'rev-parse', 'HEAD'], text=True).strip()
    assert head == expected
    selected = [HERE/'acquire368.cpp', HERE/'run_science368.py', HERE/'README.md', HERE/'proposed-CMake.cmake',
                HERE.parent/'science367/acquire367.cpp']
    for path in selected:
        relative = path.relative_to(repo).as_posix()
        assert subprocess.check_output(['git', '-C', str(repo), 'cat-file', 'blob', head+':'+relative]) == path.read_bytes()
    return dict(repository=str(repo), commit=head, files=[str(p) for p in selected])


def helper():
    file = OLD/'originals-Science/run_science366.py'
    assert sha(file) == HELPER_SHA
    spec = importlib.util.spec_from_file_location('closed_independent_science366', file)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    assert sha(module.OLD_OBS) == OBS_SHA
    assert sha(OLD/'sankoff366') == CHECKER_SHA
    assert sha(OLD/'originals-Science/sankoff366.cpp') == CHECKER_SOURCE_SHA
    assert sha(module.MAT) == module.MAT_SHA
    assert sha(module.REF) == module.REF_SHA
    return module


def check_ledger(events,base_W=0,base_P=0,input_extra=0):
    ledger = [r for r in events if r.get('phase') == 'ledger']
    assert ledger
    actual_W,actual_P=base_W,base_P
    expected = dict(controller=1<<30,domain=1<<30,observations=4<<30,context=4<<30,
                    local_owner=1<<30,scratch=1<<30,primary=512<<20,alternate=512<<20)
    for row in events:
        phase=row.get('phase')
        if phase in ('legacy_BANK_import','legacy_builder_import'):
            assert 0 <= row['work'] <= CAP-actual_P
            actual_P+=row['work']; assert row['P_spent'] == actual_P
        elif phase and phase.startswith('inventory_'):
            assert 0 <= row['work'] <= CAP-actual_P
            actual_P+=row['work']
        elif phase == 'restore_attempt':
            assert row['extra_P'] == input_extra+row['work']
            assert 0 <= input_extra+row['work'] <= CAP-actual_P
            actual_P+=input_extra+row['work']
            assert row['W_spent'] == actual_W and row['P_spent'] == actual_P
        elif phase == 'local_checkpoint':
            assert row['source_work']+row['reload_work'] <= row['work'] <= CAP-actual_P
            actual_P+=row['work']
            assert row['W_spent'] == actual_W and row['P_spent'] == actual_P
        elif phase == 'ledger':
            assert row['W_limit'] == row['P_limit'] == CAP
            if row['operation'] == 'begin':
                assert base_W <= row['reported_work'] <= CAP
                actual_W=row['reported_work']
            elif row['operation'] == 'advance':
                assert 0 <= row['reported_work'] <= CAP-actual_W
                actual_W+=row['reported_work']
            else:
                assert row['operation'] in ('inspect','persistence')
                assert row['reported_work'] == actual_W
            assert row['W_spent'] == actual_W and row['P_spent'] == actual_P
        elif phase == 'budget' and row['role'] in expected:
            assert row['limit_bytes'] == expected[row['role']]
            assert row['current_bytes'] <= row['peak_bytes'] <= row['limit_bytes']
        elif phase == 'local_reservation':
            assert row['reserved_bytes'] <= row['aggregate_limit'] == 48<<30
    return ledger[-1]


def qualify(held, payload, directory, label, expected, domain, remaining, native):
    """Fresh original masks + a separately executed four-state DP + reload.

    These external independent checks have separately measured time/cost. Their
    work is not silently added to, or deducted from, the native epoch's W/P.
    """
    start = time.monotonic()
    original_audit = held.audit_observation_helper_domain(held.MAT, usher=True)
    candidate_audit = held.audit_observation_helper_domain(payload)
    obs, om = held.run(directory, label+'-original-observations',
                       [sys.executable, '-I', '-B', held.OLD_OBS, held.MAT, held.REF, payload], remaining())
    assert len(obs) == 1 and obs[0]['status'] == 'PASS'
    out = obs[0]['outputs']
    assert len(out) == 1 and out[0]['path'] == str(payload)
    assert out[0]['exact_sparse_rows_equal']
    assert (out[0]['leaves'], out[0]['reference_sites'], out[0]['implied_leaf_site_masks']) == (33039, 29903, 987965217)
    vector = directory/(label+'.sites.tsv')
    scored, sm = held.run(directory, label+'-independent-fourstate', [OLD/'sankoff366', payload, vector], remaining())
    assert len(scored) == 1
    score = scored[0]
    assert score['status'] == 'PASS' and score['method'] == 'independent_four_state_sankoff_raw_allele_masks'
    assert (score['leaves'], score['sites'], score['allowed_masks']) == (33039, 29903, 987965217)
    assert sum(score['mask_histogram']) == 987965217 and score['mask_histogram'][0] == 0
    assert (score['total'], score['ua']) == tuple(expected)
    mapped = held.vectors(vector, domain, directory/(label+'.weighted.tsv'))
    assert (mapped['total'], mapped['ua']) == tuple(expected)
    # The matching public local CP already executed fresh source and reload DP
    # under P. Calling a second adapter reload here would add uncharged native
    # work. Independent four-state execution above remains separate evidence.
    assert native['source_fresh'] and native['reload_fresh'] and native['reload_work'] > 0
    assert (native['source_TOTAL'],native['source_UA']) == tuple(expected)
    assert (native['reload_TOTAL'],native['reload_UA']) == tuple(expected)
    assert (native['leaves'], native['sites'], native['classes']) == (33039, 29903, 14966)
    return dict(payload=held.pin(payload), score=score, vector=held.pin(vector), mapped=mapped,
                original_observations=om, independent_fourstate=sm, P_charged_current_native_reload=native,
                original_audit=original_audit, candidate_audit=candidate_audit,
                external_independent_seconds=time.monotonic()-start,
                scope='fresh all987965217 original masks/names/coordinates and14966 weighted patterns; free internal labels + one fixed-reference UA edge')


def bank_carrier_matches(path, pb):
    stream = Words(Path(path).read_bytes())
    assert stream.take(8) == b'L3PBANK\0'
    h = stream.record(17); assert h[:2] == (2,1) and h[2:5] == (63,62,64)
    assert h[7] == CAP
    assert stream.word() == 1
    count, total = stream.word(),stream.word()
    assert 1 <= count <= 64 and total <= 100000
    for _ in range(count): stream.record(6)
    for _ in range(3):
        count = stream.word(); assert 1 <= count <= 33039
        for _ in range(count): stream.take(stream.word())
    payloads = []; normalization=None
    for ordinal in range(63):
        row = stream.record(4); assert row[0] == ordinal and row[1] in (0,1,2) and row[2] == 1
        payload = stream.take(row[3])
        if ordinal == 0:
            assert payload == Path(pb).read_bytes(); normalization=row[1]
        payloads.append(payload)
    assert len(set(payloads)) == 61
    assert stream.take(8) == b'L3PBEND\0'; stream.end()
    return normalization


def persisted_minima(previous,current):
    assert current['header'][3] == previous['header'][3], 'retained normalization changed'
    assert current['header'][44] <= previous['header'][44]
    assert current['header'][45] <= previous['header'][45]


def physical_inventory(row,expected):
    assert row['complete_scope'] and not row['cancelled']
    assert row['current_root_topologies'] == row['all_root_topologies'] == expected
    assert row['extra_topologies'] == 0
    assert row['backing_records'] >= expected


def domain_metadata(events):
    domain=dict(weights={},site_class={}); names=[]
    for r in events:
        if r.get('phase') == 'class': domain['weights'][r['id']] = r
        elif r.get('phase') == 'site_class': domain['site_class'][r['site']] = r['class']
        elif r.get('phase') == 'logical_name': names.append((r['rank'],r['hex']))
    assert len(names) == 33039 and sorted(names) == list(enumerate(sorted(set(n for _,n in names))))
    assert len(domain['weights']) == 14966 and set(domain['site_class']) == set(range(1,29904))
    counts=collections.Counter(domain['site_class'].values())
    assert all(counts[k] == r['weight'] and domain['site_class'][r['site']] == k for k,r in domain['weights'].items())
    return domain


def snapshots(directory, events, held, markers=None, *, existing_payloads=False, analysis_directory=None):
    analysis_started=time.monotonic()
    if existing_payloads:
        assert analysis_directory is not None
        assert Path(analysis_directory).resolve() != Path(directory).resolve()
    analysis_directory = Path(analysis_directory) if analysis_directory is not None else directory
    records = [r for r in events if r.get('phase') == 'archive_snapshot']
    checkpoints = [r for r in events if r.get('phase') == 'local_checkpoint']
    assert len(records) == len(checkpoints)
    result = {}
    costs=[]
    for record, native in zip(records,checkpoints):
        snapshot_started=time.monotonic()
        assert native['completed'] and native['published'] and native['source_fresh'] and native['reload_fresh']
        cp = directory/record['file']; output = cp.with_suffix('.pb')
        if existing_payloads:
            snapshot = local_archive(cp)
            assert output.read_bytes() == snapshot['whole'], 'existing PB differs from checkpoint whole'
        else:
            snapshot = local_archive(cp, output)
        assert (snapshot['header'][7],snapshot['header'][8]) == (record['TOTAL'],record['UA'])
        assert (native['source_TOTAL'],native['source_UA']) == (record['TOTAL'],record['UA'])
        assert (native['reload_TOTAL'],native['reload_UA']) == (record['TOTAL'],record['UA'])
        assert snapshot['epoch'][30] == record['committed_loci']
        assert (snapshot['header'][10],snapshot['header'][12]) == (native['W_spent'],native['P_spent'])
        bindings = bind_current(snapshot, events,record['label'],held,markers)
        snapshot.update(record=record, payload=output, bindings=bindings,native=native)
        assert record['label'] not in result
        result[record['label']] = snapshot
        costs.append(dict(label=record['label'],seconds=time.monotonic()-snapshot_started,
                          scope='external independent archive decode/extraction/full canonical language/current geometry'))
    held.write(analysis_directory/'language-analysis.json',dict(seconds=time.monotonic()-analysis_started,per_snapshot=costs))
    return result


def failure_record(held, directory, label, checkpoint, import_prior=0):
    stdout = directory/(label+'.stdout')
    events = []
    if stdout.exists():
        for line in stdout.read_text().splitlines():
            if not line.startswith('{'): continue
            try: events.append(json.loads(line))
            except json.JSONDecodeError: pass  # preserve every complete debit before a killed partial row
    restore = [r for r in events if r.get('phase') == 'restore_attempt']
    imports = [r for r in events if r.get('phase') in ('import_failure_debit','legacy_BANK_import','legacy_builder_import')]
    ledgers = [r for r in events if r.get('phase') == 'ledger']
    held.write(directory/'failure.json',dict(status='STOP_FAILED_PHASE_NO_AUTOMATIC_RETRY',
        same_checkpoint=(held.pin(checkpoint) if checkpoint is not None else None),
        same_checkpoint_extra_P=(restore[-1]['extra_P'] if restore else None),
        import_P_spent=(imports[-1]['P_spent'] if imports else import_prior),
        last_native_ledger=(ledgers[-1] if ledgers else None),
        failed_prefix_must_be_carried_on_explicit_root_retry=True,
        logs_preserved=True, fresh_locus_credit=0))


def phase_advance(held, adapter, checkpoint, directory, before, after, extra, remaining, markers):
    """Native waits after charged restore diagnostics until exact host equality.

    The unchanged reviewed wait4 runner stays single-threaded, including its
    Popen/preexec call. A separate host-only process inspects the ready archive
    before opening RNG. Parent separately measures and drains that checker.
    """
    saved = local_archive(checkpoint)
    command = [adapter,'advance',checkpoint,directory,before,after,extra]
    checker_started=time.monotonic(); checker=os.fork()
    if checker == 0:
        status=1
        try:
            while not (directory/'restored.ready').exists():
                remaining(); time.sleep(.1)
            check_started=time.monotonic()
            paused = rows(directory/'advance.stdout')
            current = local_archive(directory/'restored.local')
            assert current['language'] == saved['language'] and current['identity'] == saved['identity']
            assert current['whole'] == saved['whole']
            persisted_minima(saved,current)
            assert current['epoch'][6:11] == saved['epoch'][6:11] and current['metadata'] == saved['metadata']
            assert current['epoch'][30:] == saved['epoch'][30:] and current['durable_rows'] == saved['durable_rows']
            assert current['epoch'][3] == saved['epoch'][3] and current['epoch'][5] >= saved['epoch'][5]+extra
            bind_current(current,paused,'restored',held,markers)
            inv = held.one(paused,'inventory_restored')
            physical_inventory(inv,1)
            assert inv['committed_loci'] == before
            assert held.one(paused,'restored_before_rng')['committed_loci'] == before
            assert not any(r.get('phase') == 'locus' for r in paused)
            held.write(directory/'restore-admission.json',dict(status='EXACT_RESTORED_LANGUAGE_OUTSIDE_CARRIER_IDENTITY_BEFORE_RNG',
                       saved_checkpoint=held.pin(checkpoint), restored_checkpoint=held.pin(directory/'restored.local'),
                       extra_P=extra, cumulative_W=current['epoch'][3], cumulative_P=current['epoch'][5]))
            held.write(directory/'host-restore-analysis.json',dict(seconds=time.monotonic()-check_started,
                       scope='external independent SAME-checkpoint full-value/outside/identity/geometry gate while native paused'))
            (directory/'allow-rng').touch(exist_ok=False)
            status=0
        except BaseException as exc:
            (directory/'refuse-rng').touch(exist_ok=False)
            held.write(directory/'host-restore-failure.json',dict(error=repr(exc),rng_refused=True))
        finally:
            held.write(directory/'host-checker-exit.json',dict(exit_code=status,wall_seconds=time.monotonic()-checker_started))
            os._exit(status)
    native_error=None; completed=None
    try:
        completed=held.run(directory,'advance',command,remaining())
        if not (directory/'allow-rng').exists():
            raise RuntimeError('native process exited before independent restored-boundary admission')
    except BaseException as exc:
        native_error=exc
    finally:
        if native_error is not None:
            try: os.kill(checker,signal.SIGKILL)
            except ProcessLookupError: pass
        _,status,usage=os.wait4(checker,0)
        child_result=read(directory/'host-checker-exit.json') if (directory/'host-checker-exit.json').exists() else {}
        held.write(directory/'host-checker.measurement.json',dict(exit_code=os.waitstatus_to_exitcode(status),
                   wall_seconds=child_result.get('wall_seconds'),user_seconds=usage.ru_utime,
                   system_seconds=usage.ru_stime,peak_rss_kib=usage.ru_maxrss,process_drained=True,
                   scope='separate host-only restore checker; excludes native acquisition process'))
    if native_error is not None: raise native_error
    assert os.waitstatus_to_exitcode(status) == 0, 'independent host restore checker refused RNG'
    return completed


def check_start_accounting(row, starts):
    """Ten held attempts; a charged duplicate is not an additional genuine start."""
    assert row['starts_attempted'] == row['starts_finished'] == 10
    assert [r['ordinal'] for r in starts] == list(range(10))
    assert all(r['attempted'] and r['completed'] for r in starts)
    assert starts[0]['perturbations'] == 0 and all(r['perturbations'] == 1 for r in starts[1:])
    assert all(r['sweeps'] <= 3 for r in starts)
    duplicates=[]
    for i,start in enumerate(starts):
        draws=start['rng_draws']
        assert isinstance(draws,int) and draws >= (1 if i else 0)
        assert all(0 <= start[key] <= NONE for key in ('initial_rng','attempted_rng','next_rng'))
        if i:
            assert start['initial_rng'] == starts[i-1]['next_rng']
        else:
            assert draws == 0
        assert start['attempted_rng'] == ((start['initial_rng']+draws*0x9e3779b97f4a7c15)&NONE)
        assert start['next_rng'] == start['attempted_rng']
        if start['start_duplicate']:
            prior=start['duplicate_of']; assert isinstance(prior,int) and 0 <= prior < i
            original=starts[prior]
            assert original['attempted'] and original['completed'] and not original['start_duplicate']
            assert start['endpoint_duplicate']
            assert start['moves'] == start['sweeps'] == start['strict_steps'] == 0
            assert start['verified'] == original['verified']
            assert start['objective_status'] == original['objective_status']
            duplicates.append(dict(ordinal=i,duplicate_of=prior,rng_draws=draws,genuine_credit=0))
        else:
            assert start['duplicate_of'] == NONE
    genuine=10-len(duplicates)
    assert row['genuine_starts'] == row['starts'] == genuine
    assert row['start_duplicates'] == len(duplicates)
    assert starts[-1]['next_rng'] == row['next_rng']
    return dict(locus=row['ordinal'],attempted=10,finished=10,genuine=genuine,
                duplicates=len(duplicates),duplicate_rows=duplicates,no_refill=True)


def advance_postcheck(held,directory,events,measured,phase,saved,initial,previous,historical,ledger,markers,
                      *,extra=0,existing_payloads=False,analysis_directory=None):
    """Full host checks, shared by future admission and read-only evidence recovery."""
    before,after = RANGES[phase]
    found = snapshots(directory,events,held,markers,existing_payloads=existing_payloads,analysis_directory=analysis_directory)
    restored = found['restored']; assert restored['language'] == saved['language'] and restored['identity'] == saved['identity']
    loci = [r for r in events if r.get('phase') == 'locus']
    assert [r['ordinal'] for r in loci] == list(range(before+1,after+1))
    adoption_inventories=[r for r in events if r.get('phase') == 'inventory_adoption']
    assert [r['committed_loci'] for r in adoption_inventories] == [r['ordinal'] for r in loci if r['adopted']]
    for inventory in adoption_inventories: physical_inventory(inventory,2)
    snapshots_ = []; prev = restored; targets = []; start_accounting=[]
    for row in loci:
        ordinal = row['ordinal']; current = found['locus-'+str(ordinal)]
        persisted_minima(prev,current)
        assert row['committed'] and row['detail_available'] and row['whole_locus']
        assert row['member_count'] == row['selected_count'] == len(row['members'])
        assert 13 <= row['member_count'] <= 100
        starts = [r for r in events if r.get('phase') == 'start' and r['locus'] == ordinal]
        start_accounting.append(check_start_accounting(row,starts))
        assert current['identity'] == initial['identity']
        assert current['metadata'] == initial['metadata']
        assert (row['TOTAL'],row['UA']) == (current['header'][7],current['header'][8])
        assert current['selected'][-1] == exact_members(row['members'])
        assert current['durable_rows'][-1][9:11] == (row['adopted'],row['outside_changed'])
        durable=current['durable_rows'][-1]
        assert durable[4:9] == (row['initial_rng'],row['next_rng'],row['moves'],row['starts'],row['new_contexts'])
        assert row['initial_rng'] == prev['epoch'][7] and row['next_rng'] == current['epoch'][7]
        changed_rows=[r for r in events if r.get('phase') == 'changed_part' and r['locus'] == ordinal]
        assert [r['part'] for r in changed_rows] == list(range(row['changed_parts']))
        assert tuple(exact_members(r['members']) for r in changed_rows) == current['changed_members'][-1]
        gain = current['header'][7] < prev['header'][7]
        assert bool(row['adopted']) == gain
        if not row['adopted']: assert current['whole'] == prev['whole']
        ordered_survivors(initial['language'],prev['language'],current['language'],bool(row['adopted']))
        assert row['no_change'] == (row['new_contexts'] == 0 and not row['adopted'])
        if gain or ordinal == 16:
            targets.append(dict(file=current['payload'].name,TOTAL=row['TOTAL'],UA=row['UA'],locus=ordinal,
                                reason='whole_gain' if gain else 'final'))
        snapshots_.append(current['language']); prev=current
    assert ledger['committed_loci'] == after
    assert ledger['W_spent'] >= previous['ledger']['W_spent'] and ledger['P_spent'] >= previous['ledger']['P_spent']+extra
    result = dict(status='BOUNDED_PHASE_SAVED',measurement=measured,ledger=ledger,loci=loci,
                  adoption_inventories=adoption_inventories,qualification_targets=targets,completion_credit=False,
                  start_accounting=start_accounting,
                  attempted_starts=sum(r['attempted'] for r in start_accounting),
                  genuine_starts=sum(r['genuine'] for r in start_accounting),
                  start_duplicates=sum(r['duplicates'] for r in start_accounting),duplicate_start_credit=0)
    if phase == 'pilot':
        result['gate'] = retained_gate(initial['language'],snapshots_,loci,
                                      [r for r in events if r.get('phase') == 'changed_part'],historical)
        result['status'] = 'PILOT_GATE_PASS' if result['gate']['passed'] else 'STOP_FAILED_RETAINED_ENRICHMENT_GATE'
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('phase',choices=tuple(WINDOWS))
    parser.add_argument('--root',type=Path,required=True)
    parser.add_argument('--adapter',type=Path,required=True)
    parser.add_argument('--grant',type=Path,required=True)
    parser.add_argument('--originals-commit',required=True)
    parser.add_argument('--compile-record',type=Path,required=True)
    parser.add_argument('--link-record',type=Path,required=True)
    parser.add_argument('--history',type=Path,required=True)
    parser.add_argument('--history-sha',required=True)
    args = parser.parse_args()
    started=time.monotonic()
    assert not sys.flags.optimize, 'Python assertions are required admission checks'
    phase,root = args.phase,args.root.resolve(); grant = read(args.grant)
    assert grant['authorized_by'] == 'Root' and grant['phase'] == phase
    assert grant['science_root'] == str(root) and grant['originals_commit'] == args.originals_commit
    assert grant['source_first_sha256'] == SOURCE_FIRST_SHA and grant['native_drained_and_reserved'] is True
    assert grant['window_seconds'] == WINDOWS[phase]
    originals = committed_originals(args.originals_commit)
    assert sha(E/'source-first.json') == SOURCE_FIRST_SHA and sha(E/'selection.json') == SELECTION_SHA
    source = read(E/'source-first.json')
    assert source['status'] == 'PASS_ALL_FOUR_PRODUCTION_REVIEWED_RELEASE_COMPILED_LOCALLY_COMMITTED_SOURCE_FIRST'
    assert source['repository_heads']['ogi-phylo'] == 'b779a7010a9aebcbe286da2949d49b4c1cf6aa44'
    for suffix,(size,digest) in PAIR.items():
        path = INPUT/('final.'+suffix); assert path.stat().st_size == size and sha(path) == digest
    assert sha(args.history) == args.history_sha
    historical = [exact_members(m) for m in read(args.history)['exact_member_sets']]
    assert len(historical) == 30
    held = helper(); directory = root/phase; directory.mkdir(parents=True,exist_ok=False)
    pins = [held.pin(p) for p in (args.grant,args.adapter,args.compile_record,args.link_record,args.history,E/'source-first.json',E/'selection.json')]
    held.write(directory/'admission.json',dict(grant=grant,originals=originals,pins=pins))
    def remaining():
        seconds = WINDOWS[phase]-(time.monotonic()-started)
        assert seconds > 0, 'held phase window exhausted; no continuation admission'
        return seconds
    def unchanged():
        assert all(held.pin(p['path']) == p for p in pins)
    def accepted(events,base=None,extra=0):
        held.destroyed(events)
        value=check_ledger(events,base['header'][10] if base else 0,base['header'][12] if base else 0,extra)
        unchanged(); return value
    if phase == 'preflight':
        prior_w,prior = grant['prior_W'],grant['prior_P']
        assert prior_w == prior == 0, 'failed-prefix retry needs a separately reviewed exact-call protocol'
        normalization=bank_carrier_matches(INPUT/'final.bank',INPUT/'final.pb')
        try:
            events,measured = held.run(directory,'convert',[args.adapter,'convert',INPUT/'final.bank',INPUT/'final.builder',INPUT/'final.plan',directory,SEED,prior_w,prior],remaining())
            ledger = accepted(events)
        except BaseException:
            failure_record(held,directory,'convert',None,prior); raise
        got = snapshots(directory,events,held)['initial']
        legacy,legacy_raw,legacy_identity = legacy_builder(INPUT/'final.builder')
        assert legacy == got['language']
        # Legacy identity binds the ordered roster; local identity is a single
        # original observation snapshot. These different codecs are not equal.
        # Native snapshot_matched binds the frozen legacy bytes. Fresh original
        # masks/DP below binds the local carrier to the original input domain.
        assert legacy_identity
        assert [p['marker'] for p in legacy_raw['ports']] == [p['marker'] for p in got['raw']['ports']]
        assert pb_tree(held,Path(INPUT/'final.pb').read_bytes()) == pb_tree(held,got['whole'])
        assert (got['header'][7],got['header'][8]) == (59885,2)
        assert got['header'][3] == normalization
        assert ledger['next_rng'] == SEED and ledger['committed_loci'] == 0
        assert ledger['legacy_donors'] == 0 and ledger['carrier_handles'] == 1
        conversion = held.one(events,'conversion'); assert conversion['rng_draws'] == conversion['search_executed'] == 0
        inventory = held.one(events,'inventory_after_legacy_drop')
        physical_inventory(inventory,1)
        assert inventory['external_legacy_roots'] == inventory['legacy_handles'] == 0
        before_inventory=held.one(events,'inventory_before_legacy_drop')
        assert before_inventory['complete_scope'] and not before_inventory['cancelled']
        assert before_inventory['current_root_topologies'] == 1
        assert before_inventory['all_root_topologies'] == 1+before_inventory['extra_topologies']
        drained=before_inventory['all_root_topologies']-inventory['all_root_topologies']
        assert drained == before_inventory['extra_topologies'] > 0
        retired = held.one(events,'legacy_retirement')
        assert retired['builder_dropped'] and retired['BANK_retired'] and retired['carrier_alias_dropped'] and retired['paused_conditional_roots'] == 0
        qualified=qualify(held,got['payload'],directory,'initial-original-domain',(59885,2),
                         domain_metadata(events),remaining,got['native'])
        held.write(directory/'result.json',dict(status='PREFLIGHT_EXACT_LANGUAGE_AND_RETIRED_INVENTORY_SAVED',
                   measurement=measured,ledger=ledger,inventory=inventory,bindings=got['bindings'],
                   legacy_inventory=before_inventory,actual_obsolete_topologies_drained=drained,
                   initial_TOTAL=59885,initial_UA=2,initial_qualification=qualified,
                   legacy_identity_bytes=len(legacy_identity),language_complete_equal=True,completion_credit=False))
    elif phase in RANGES:
        before,after = RANGES[phase]
        prior = {'pilot':'preflight','continue8':'pilot','finish16':'continue8'}[phase]
        previous = read(root/prior/'result.json')
        if phase != 'pilot': assert read(root/'pilot/result.json')['gate']['passed']
        checkpoint = root/prior/'final.local'; saved = local_archive(checkpoint)
        assert previous['ledger']['committed_loci'] == before
        initial = local_archive(root/'preflight/final.local')
        markers = {p[0]:r['marker'] for p,r in zip(initial['language']['ports'],initial['raw']['ports'])}
        extra = grant['same_checkpoint_extra_P']; assert 0 <= extra <= CAP
        assert extra == 0, 'failed-prefix retry needs a separately reviewed exact-call protocol'
        assert grant['same_checkpoint_sha256'] == sha(checkpoint)
        try:
            events,measured = phase_advance(held,args.adapter,checkpoint,directory,before,after,extra,remaining,markers)
            ledger = accepted(events,saved,extra)
        except BaseException:
            failure_record(held,directory,'advance',checkpoint); raise
        result = advance_postcheck(held,directory,events,measured,phase,saved,initial,previous,historical,ledger,markers,extra=extra)
        held.write(directory/'result.json',result)
    elif phase == 'final':
        forward = read(root/'finish16/result.json'); assert forward['ledger']['committed_loci'] == 16
        assert read(root/'pilot/result.json')['gate']['passed']
        domain=domain_metadata(rows(root/'preflight/convert.stdout'))
        targets = []
        for prior in ('pilot','continue8','finish16'):
            result = read(root/prior/'result.json')
            actual = [r for r in result['loci'] if r['adopted'] or r['ordinal'] == 16]
            declared = result['qualification_targets']
            assert [r['ordinal'] for r in actual] == [r['locus'] for r in declared]
            native_rows=rows(root/prior/'advance.stdout')
            snapshot_rows=[r for r in native_rows if r.get('phase') == 'archive_snapshot']
            cp_rows=[r for r in native_rows if r.get('phase') == 'local_checkpoint']
            native_by_locus={r['committed_loci']:n for r,n in zip(snapshot_rows,cp_rows) if r['label'] != 'restored'}
            targets.extend((root/prior/r['file'],(r['TOTAL'],r['UA']),r,native_by_locus[r['locus']]) for r in declared)
        assert targets and targets[-1][2]['locus'] == 16
        verified=[qualify(held,payload,directory,'whole-'+str(i),value,domain,remaining,native)
                  for i,(payload,value,_,native) in enumerate(targets)]
        evidence=[read(root/'preflight/result.json')['initial_qualification']]+verified
        aliases=[]
        for prior in ('preflight','pilot','continue8','finish16'):
            for payload in sorted((root/prior).glob('*.pb')):
                witness=next((q for q in evidence if held.same_bytes(payload,q['payload']['path'])),None)
                assert witness is not None, 'a diagnostic embedded whole has no exact qualified-byte evidence'
                aliases.append(dict(payload=held.pin(payload),qualified_payload=witness['payload'],
                                    status='retained byte-identical evidence; zero fresh gain credit'))
        last = targets[-1][1]; unchanged()
        held.write(directory/'result.json',dict(status='FRESH_FINAL_AND_GAINS_QUALIFIED_REPLAY_PENDING',
            controls=dict(input_order_TOTAL=59887,lexical_TOTAL=59918,resolution_delta=31),
            ledger=forward['ledger'],qualifications=verified,diagnostic_aliases=aliases,
            TOTAL=last[0],UA=last[1],initial_TOTAL=59885,initial_UA=2,
            target=59699,gap=max(0,last[0]-59699),target_attained=last[0]<=59699,
            forced_improvement=False,no_global_optimum_or_plateau_claim=True,completion_credit=False))
    else:
        assert read(root/'final/result.json')['status'] == 'FRESH_FINAL_AND_GAINS_QUALIFIED_REPLAY_PENDING'
        initial = local_archive(root/'preflight/final.local')
        markers = {p[0]:r['marker'] for p,r in zip(initial['language']['ports'],initial['raw']['ports'])}
        comparisons=[]; previous=None
        for name in ('preflight','pilot','continue8','finish16'):
            dest=directory/name; dest.mkdir()
            if name == 'preflight':
                forward_grant=read(root/name/'admission.json')['grant']
                events,measured=held.run(dest,'convert',[args.adapter,'convert',INPUT/'final.bank',INPUT/'final.builder',INPUT/'final.plan',dest,SEED,forward_grant['prior_W'],forward_grant['prior_P']],remaining())
                label='convert'
            else:
                before,after=RANGES[name]
                forward_grant=read(root/name/'admission.json')['grant']; extra=forward_grant['same_checkpoint_extra_P']
                events,measured=phase_advance(held,args.adapter,previous/'final.local',dest,before,after,extra,remaining,markers)
                label='advance'
            accepted(events,local_archive(previous/'final.local') if previous is not None else None,
                     forward_grant['same_checkpoint_extra_P'] if name != 'preflight' else 0)
            snapshots(dest,events,held,markers)
            assert non_time(events) == non_time(rows(root/name/(label+'.stdout'))), ('non-time replay mismatch',name)
            files=sorted(p.name for p in (root/name).glob('*.local'))+sorted(p.name for p in (root/name).glob('*.pb'))
            assert files
            for file in files: assert held.same_bytes(root/name/file,dest/file),('whole/value archive mismatch',name,file)
            comparisons.append(dict(phase=name,measurement=measured,files=files)); previous=dest
        held.write(directory/'result.json',dict(status='EXACT_NATIVE_CALL_LEDGER_RNG_AND_WHOLE_VALUE_ARCHIVE_REPLAY_PASS',
                   comparisons=comparisons,fresh_locus_credit=0,separate_control_ledger=True,completion_credit=False))


if __name__ == '__main__':
    main()


