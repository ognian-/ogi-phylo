#!/usr/bin/env python3
"""Replay conditional split lower bounds on the selected disjoint partition."""

import argparse
from collections import defaultdict
from csv import DictReader
from functools import lru_cache
from hashlib import sha256
import json
from pathlib import Path
import sys


def bits(mask):
    while mask:
        bit = mask & -mask
        yield bit.bit_length() - 1
        mask ^= bit


def conflict(left, right):
    # Both sides exclude the same fixed-reference terminal.
    return bool(left & right and left & ~right and right & ~left)


def mandatory_bridges(projected, universe, reference):
    adjacency = {row: [] for row in projected}
    positions = range(0, 2 * max(1, (max(projected).bit_length() + 1) // 2), 2)
    for row in adjacency:
        for shift in positions:
            for change in (1, 2, 3):
                candidate = row ^ (change << shift)
                if candidate in projected:
                    adjacency[row].append(candidate)
    visited = {}
    result = set()

    def visit(row, parent):
        visited[row] = low = len(visited)
        side = projected[row]
        for neighbor in adjacency[row]:
            if neighbor == parent:
                continue
            if neighbor in visited:
                low = min(low, visited[neighbor])
                continue
            child, below = visit(neighbor, row)
            low = min(low, child)
            side |= below
            if child > visited[row] and min(below.bit_count(), (universe ^ below).bit_count()) > 1:
                result.add(universe ^ below if below & reference else below)
        return low, side

    visit(next(iter(projected)), None)
    assert len(visited) == len(projected)
    for side in result:
        left = {row for row, tips in projected.items() if tips & side}
        assert all(projected[row] & side == projected[row] for row in left)
        assert sum(neighbor not in left for row in left for neighbor in adjacency[row]) == 1
    return result


class Cover:
    def __init__(self, edges, cap):
        self.edges = edges
        self.states = 0
        self.cap = cap

    @lru_cache(maxsize=250_000)
    def minimum(self, pending):
        self.states += 1
        if self.states > self.cap:
            raise RuntimeError('exact cover state cap')
        paid = 0
        while pending:
            largest = None
            width = 0
            forced = None
            for vertex in bits(pending):
                neighbors = self.edges[vertex] & pending
                count = neighbors.bit_count()
                if not count:
                    pending ^= 1 << vertex
                elif count == 1:
                    forced = neighbors
                    break
                elif count > width:
                    width = count
                    largest = vertex
            if forced is not None:
                # With a degree-one vertex, some minimum cover uses its neighbor.
                pending ^= forced
                paid += 1
                continue
            if largest is None:
                return paid
            without_vertex = pending ^ (1 << largest)
            neighbors = self.edges[largest] & without_vertex
            return paid + min(1 + self.minimum(without_vertex), width + self.minimum(without_vertex ^ neighbors))
        return paid

    def matching(self, pending):
        matched = 0
        for vertex in bits(pending):
            bit = 1 << vertex
            if not pending & bit:
                continue
            neighbors = self.edges[vertex] & pending
            if neighbors:
                pending ^= bit | (neighbors & -neighbors)
                matched += 1
        return matched

    def lower(self, pending):
        try:
            return self.minimum(pending), True
        except RuntimeError:
            return self.matching(pending), False


def parse_receipt(path):
    hdr = None
    blocks = []
    choices = []
    for line in path.read_text().splitlines():
        words = line.split()
        if not words or words[0] not in {'topology_certify', 'topology_certify_choice', 'topology_certify_count_block',
                                        'topology_certify_count_site'}:
            continue
        if words[0] == 'topology_certify':
            hdr = dict(item.split('=', 1) for item in words[2:])
            continue
        row = dict((k, int(v)) for k, v in (item.split('=', 1) for item in words[2:]))
        if words[0] == 'topology_certify_choice':
            assert row['ordinal'] == len(choices)
            choices.append(row)
        elif words[0] == 'topology_certify_count_block':
            assert row['ordinal'] == len(blocks)
            blocks.append(dict(row, coordinates=[]))
        else:
            ordered = blocks[row['block']]['coordinates']
            assert row['ordinal'] == len(ordered)
            ordered.append(row['site'])
    assert hdr and len(blocks) == int(hdr['multiblock_rows'])
    assert all(len(block['coordinates']) == block['width'] for block in blocks)
    return hdr, blocks, choices


def witness_splits(graph, children, root, ranks, universe, reference):
    def visit(node):
        if not children[node]:
            return 1 << ranks[graph.names[node]]
        mask = 0
        for child in children[node]:
            mask |= visit(child)
        if min(mask.bit_count(), (universe ^ mask).bit_count()) > 1:
            splits.add(mask)
        return mask

    splits = set()
    assert visit(root) == universe ^ reference
    return splits


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('receipt', type=Path)
    parser.add_argument('input', type=Path)
    parser.add_argument('--source', action='store_true', help='replay the receipt choices on the Source DAG')
    parser.add_argument('--source-splits', type=Path, help='optional checked Source clade census, TSV')
    parser.add_argument('--joint-cutoffs', type=int, default=0, help='number of successive joint proof targets')
    parser.add_argument('--replay-dir', type=Path,
                        default=Path(__file__).resolve().parents[2] / 'tests/topology_certify')
    args = parser.parse_args()
    sys.path.insert(0, str(args.replay_dir))
    from replay import Work, literal_pin, native, parse_tree, sparse_score
    from repl import check_identity

    header, blocks, choices = parse_receipt(args.receipt)
    graph = native(args.input)
    if args.source:
        assert header['incumbent'] == 'source' and choices
        tree = parse_tree(graph, choices=choices, source_digest=header['source_sha256'])
        upper, ua = sparse_score(graph, tree, Work(10**9))
    else:
        tree = parse_tree(graph, literal=True)
        assert literal_pin(graph, tree) == header['witness_sha256']
        upper, ua = tree[-2:]
    observations, children, root, _, _ = tree
    check_identity(header, observations, graph.reference, graph.reference_id)
    names = sorted(observations)
    rows = [dict(observations[name]) for name in names] + [{}]
    ref = 1 << len(names)
    universe = 2 * ref - 1
    assert upper == int(header['upper_bound']) and ua == int(header['actual_ua'])
    sites = sorted({site for row in rows for site in row})
    reference = {site: 1 << b'ACGT'.index(graph.reference[site - 1:site]) for site in sites}
    columns = {}
    for site in sites:
        alleles = defaultdict(int)
        for rank, row in enumerate(rows):
            alleles[row.get(site, reference[site])] |= 1 << rank
        values = sorted(alleles.values())
        split = next((value for value in values if not value & ref), 0) if len(values) == 2 else 0
        columns[site] = len(values) - 1, split

    consumed = set()
    for block in blocks:
        coordinates = block['coordinates']
        assert len(set(coordinates)) == len(coordinates) and not set(coordinates) & consumed
        consumed.update(coordinates)
    remaining = set(sites) - consumed
    table = []
    for block in [*blocks, *(dict(coordinates=[site], distinct=columns[site][0] + 1,
                                 lower=columns[site][0], components=1) for site in sorted(remaining))]:
        coordinates = block['coordinates']
        projected = defaultdict(int)
        for rank, row in enumerate(rows):
            genome = sum((row.get(site, reference[site]).bit_length() - 1) << (2 * index)
                         for index, site in enumerate(coordinates))
            projected[genome] |= 1 << rank
        assert len(projected) == block['distinct']
        mandatory = mandatory_bridges(projected, universe, ref) if block['components'] == 1 else set()
        binary = [(site, columns[site][1], 3 << (2 * index)) for index, site in enumerate(coordinates)
                  if columns[site][1] and min(columns[site][1].bit_count(),
                                              (universe ^ columns[site][1]).bit_count()) > 1]
        table.append((block['lower'], projected, mandatory, binary))

    baseline = sum(lower for lower, *_ in table)
    assert baseline == int(header['multiblock_lower']) - int(header['multiblock_pair_rows'])
    signatures = defaultdict(int)
    for index, (_, _, mandatory, _) in enumerate(table):
        for split in mandatory:
            signatures[split] |= 1 << index
    graph_edges = [0] * len(table)
    splits = sorted(signatures)
    for i, left in enumerate(splits):
        for right in splits[:i]:
            if not conflict(left, right):
                continue
            a, b = signatures[left], signatures[right]
            assert not a & b
            for vertex in bits(a):
                graph_edges[vertex] |= b
            for vertex in bits(b):
                graph_edges[vertex] |= a
    all_blocks = (1 << len(table)) - 1
    cover = Cover(graph_edges, 250_000)
    charge, complete = cover.lower(all_blocks)
    unconditional = baseline + charge
    native_lower = int(header['lower_bound'])
    assert native_lower <= unconditional <= upper

    def assess(split):
        absent_paid = present_paid = absent_gain = present_gain = 0
        present_overlap = present_binary = absent_binary = 0
        outside = universe ^ split
        for index, (lower, genomes, bridged, binary) in enumerate(table):
            omitted = int(split in bridged)
            present = int(any(conflict(split, forced) for forced in bridged))
            shared_genomes = sum(bool(tips & split and tips & outside) for tips in genomes.values())
            separated = len(genomes) + shared_genomes - 2
            present_overlap += max(0, separated - lower)
            present = max(present, separated - lower)
            remove_present = remove_absent = count_present = count_absent = 0
            for _, state, mask in binary:
                if state == split:
                    remove_absent |= mask
                    count_absent += 1
                elif conflict(split, state):
                    remove_present |= mask
                    count_present += 1
            if remove_absent:
                cost = len({genome & ~remove_absent for genome in genomes}) - 1 + 2 * count_absent
                absent_binary += max(0, cost - lower)
                omitted = max(omitted, cost - lower)
            if remove_present:
                cost = len({genome & ~remove_present for genome in genomes}) - 1 + 2 * count_present
                present_binary += max(0, cost - lower)
                present = max(present, cost - lower)
            if omitted:
                absent_paid |= 1 << index
                absent_gain += omitted
            if present:
                present_paid |= 1 << index
                present_gain += present
        a, checked_a = cover.lower(all_blocks ^ absent_paid)
        p, checked_p = cover.lower(all_blocks ^ present_paid)
        absence = max(unconditional, baseline + absent_gain + a)
        presence = max(unconditional, baseline + present_gain + p)
        return dict(split=hex(split), size=split.bit_count(), absent=absence, present=presence,
                    lower=min(absence, presence), excess_if_absent=absent_gain,
                    excess_if_present=present_gain, absent_cover=a, present_cover=p,
                    branch_cover_exact=checked_a and checked_p, seen_in_witness=split in seen,
                    proposed_by_source_clade=split in graph_clades,
                    absence_binary=absent_binary, presence_binary=present_binary, presence_overlap=present_overlap)

    seen = witness_splits(graph, children, root, {name: i for i, name in enumerate(names)}, universe, ref)
    graph_clades = set()
    if args.source_splits:
        with args.source_splits.open() as handle:
            graph_clades = {int(row['clade_mask'], 16) for row in DictReader(handle, delimiter='\t')}
        assert seen <= graph_clades
        assert all(1 < mask.bit_count() < len(names) and not mask & ~ (ref - 1) for mask in graph_clades)
    binary_splits = {value for _, value in columns.values() if 1 < value.bit_count() < universe.bit_count() - 1}
    candidates = sorted(set(splits) | seen | graph_clades | binary_splits)
    trials = [assess(split) for split in candidates]
    for row in trials:
        assert row['lower'] <= upper
        assert not row['seen_in_witness'] or row['present'] <= upper
        assert row['seen_in_witness'] or row['absent'] <= upper
    trials.sort(key=lambda result: (result['lower'], result['absent'], result['present']), reverse=True)

    def joint(target):
        required = [int(row['split'], 16) for row in trials if row['absent'] > target]
        forbidden = {int(row['split'], 16) for row in trials if row['present'] > target}
        contradiction = any(split in forbidden or any(conflict(split, other) for other in required[:i])
                            for i, split in enumerate(required))
        if contradiction:
            return dict(target=target, required=len(required), forbidden=len(forbidden), contradiction=True,
                        joint_floor=target + 1, excluded=True)
        cells = [universe]
        for split in required:
            cells = [side for cell in cells for side in (cell & split, cell & ~split) if side]
        extra, paid = 0, 0
        for index, (lower, genomes, bridged, binary) in enumerate(table):
            excess = int(any(split in forbidden or any(conflict(split, fixed) for fixed in required)
                             for split in bridged))
            segregated = sum(sum(bool(leaves & cell) for leaves in genomes.values()) - 1 for cell in cells)
            extra_positions, count_positions = 0, 0
            for _, split, mask in binary:
                if split in forbidden or any(conflict(split, fixed) for fixed in required):
                    extra_positions |= mask
                    count_positions += 1
            removed = len({genome & ~extra_positions for genome in genomes}) - 1 + 2 * count_positions
            excess = max(excess, segregated - lower, removed - lower)
            if excess:
                extra += excess
                paid |= 1 << index
        residual, exactly = cover.lower(all_blocks ^ paid)
        floor = max(unconditional, baseline + extra + residual)
        return dict(target=target, required=len(required), forbidden=len(forbidden), cells=len(cells),
                    contradiction=False, joint_floor=floor, excess=extra, cover=residual, cover_exact=exactly,
                    excluded=floor > target)

    prior = trials[0]['lower']
    jointly = []
    for target in range(prior, min(upper, prior + args.joint_cutoffs)):
        jointly.append(joint(target))
    strongest = max([prior, *(row['target'] + 1 for row in jointly if row['excluded'])])
    print(json.dumps(dict(receipt=str(args.receipt), receipt_sha256=sha256(args.receipt.read_bytes()).hexdigest(),
                          input=str(args.input), input_file_sha256=sha256(args.input.read_bytes()).hexdigest(),
                          incumbent_from_source=args.source, source_choice_rows=len(choices) if args.source else 0,
                          source_splits=str(args.source_splits) if args.source_splits else None,
                          source_splits_sha256=sha256(args.source_splits.read_bytes()).hexdigest()
                              if args.source_splits else None,
                          upper=upper, ua=ua,
                          native_lower=native_lower, base_floor=baseline, conditional_lower=trials[0]['lower'],
                          cover_blocks=len(table), residual_singletons=len(remaining), split_masks=len(splits),
                          block_conflict_edges=sum(row.bit_count() for row in graph_edges) // 2,
                          cover_exact=complete, cover_gain=charge, unconditional_lower=unconditional,
                          cover_states=cover.states, witness_splits=len(seen), source_clades=len(graph_clades),
                          binary_splits=len(binary_splits), tested_splits=len(candidates),
                          max_absent=max(trial['absent'] for trial in trials),
                          max_present=max(trial['present'] for trial in trials),
                          strongest_lower=strongest, joint_targets=jointly, trials=trials), indent=2))


if __name__ == '__main__':
    main()
