"""Verify an original-column cutoff using exact-floor connector signatures.

A checked sum of disjoint intrinsic floors equal to the cutoff fixes every
block at its own floor. Subdivide mutations to unit edges and contract zero
edges. Duplicate genotypes would allow their vertices to be identified and a
spanning tree to use fewer edges, contrary to the checked intrinsic floor.
Each block can therefore be described by a tree in one complete Hamming graph.

A graph bridge separating named tips is a physical split in every tree of
that graph. A physical split with a zero edge can divide the names of at most
one connected zero-change genotype. Other comparisons keep one graph fixed
but may choose different spanning trees for each cut, giving only necessary
checks. A single fully excluded block rejects the cutoff over all topologies.
"""

import argparse
from collections import Counter
from dataclasses import asdict
from itertools import combinations
import json
from pathlib import Path

from block_surplus import bridge_signature
from connector_signatures import floor_networks
from near_cutoff import load_near_cutoff, pin, replay_target
from partition_search import replay_partition
from split_proof import bits, conflict
from replay import Work, ReplayLimit


def crossing_genomes(projected, split):
    return tuple(sorted(genome for genome, tips in projected.items() if tips & split and tips & ~split))


class Network:
    """The complete unit graph of one allowed exact-floor realization."""

    def __init__(self, projected, connectors, width, universe):
        self.genomes = tuple(sorted(projected)) + tuple(sorted(connectors))
        self.index = {genome: index for index, genome in enumerate(self.genomes)}
        self.groups = tuple(projected.get(row, 0) for row in self.genomes)
        self.universe = universe
        if not projected or not 1 <= width <= 64 or len(self.index) != len(self.genomes):
            raise ValueError('invalid fixed connector realization')
        covered = 0
        for genome, tips in zip(self.genomes, self.groups):
            if not 0 <= genome < 1 << (2 * width) or tips & covered:
                raise ValueError('invalid genome or repeated observation')
            covered |= tips
        if covered != universe or (universe + 1) & universe:
            raise ValueError('connector realization has a foreign observation domain')
        self.reference_bit = 1 << (universe.bit_length() - 1)
        edges = []
        for row in self.genomes:
            neighbors = (row ^ (allele << shift) for shift in range(0, 2 * width, 2) for allele in (1, 2, 3))
            edges.append(sum(1 << self.index[other] for other in neighbors if other in self.index))
        self.edges = tuple(edges)
        self.unknown = sum(1 << index for index, tips in enumerate(self.groups) if not tips)

    def connected(self, region):
        if not region:
            return False
        seen = 0
        wave = region & -region
        while wave:
            seen |= wave
            ready = 0
            for index in bits(wave):
                ready |= self.edges[index]
            wave = ready & region & ~seen
        return seen == region

    def cut_possible(self, split, work=None):
        """Check one cut over every placement of every latent vertex.

        Positive cuts connect two disjoint spanning trees by one unit edge.
        A zero cut splits one genome's vertex into two copies. Its row may
        have named observations on both sides, on one side, or on neither.
        Separate cut checks can pick different spanning trees from this graph.
        """
        if not split or split & ~self.universe or split == self.universe:
            raise ValueError('invalid physical cut')
        if work:
            work.take(len(self.groups))
        rest = self.universe ^ split
        first = sum(1 << index for index, tips in enumerate(self.groups) if tips & split)
        second = sum(1 << index for index, tips in enumerate(self.groups) if tips & rest)
        common = first & second
        if common.bit_count() > 1:
            return False

        def allocations(unassigned):
            placed = unassigned
            while True:
                if work:
                    work.take(1 + len(self.groups))
                yield placed, unassigned ^ placed
                if not placed:
                    return
                placed = (placed - 1) & unassigned

        if not common:
            for left, right in allocations(self.unknown):
                a, b = first | left, second | right
                if any(self.edges[index] & b for index in bits(a)) and self.connected(a) and self.connected(b):
                    return True
        junctions = common if common else (1 << len(self.genomes)) - 1
        for index in bits(junctions):
            junction = 1 << index
            for left, right in allocations(self.unknown & ~junction):
                if self.connected(first | left | junction) and self.connected(second | right | junction):
                    return True
        return False

    def bridges(self, work):
        return bridge_signature(self.edges, self.groups, self.reference_bit, work)


def network_cut_possible(projected, connectors, width, split, universe):
    return Network(projected, connectors, width, universe).cut_possible(split)


def recover_scope(basis, near, closure):
    """Re-establish each cutoff implication from its checked parent scope."""
    if near['inputs'] != basis.pins or closure['inputs'] != basis.pins:
        raise ValueError('signature proof uses a foreign split scope')
    prior, = near['targets']
    target = prior['target']
    if target != closure['target'] or closure['upper'] != basis.upper:
        raise ValueError('split assumptions have another cutoff or upper bound')
    replay_target(basis, prior)
    required = {int(mask, 16) for mask in prior['required']}
    forbidden = {int(mask, 16) for mask in prior['forbidden']}
    first = tuple(sorted(required)), tuple(sorted(forbidden))
    for row in closure['implications']:
        defined = [{int(mask, 16) for mask in row[key]} for key in ('required', 'forbidden')]
        if defined != [required, forbidden]:
            raise ValueError('saved implication differs from the checked parent scope')
        split = int(row['split'], 16)
        if row['excluded'] == 'present':
            replayed = basis.floor((*required, split), forbidden, deep=row['deep'])
            target_set = forbidden
        elif row['excluded'] == 'omitted':
            replayed = basis.floor(required, (*forbidden, split), deep=row['deep'])
            target_set = required
        else:
            raise ValueError('unknown checked split branch')
        if replayed != row['proof'] or replayed['lower'] <= target:
            raise ValueError('split implication is unproved at the cutoff')
        target_set.add(split)
    final = tuple(sorted(required)), tuple(sorted(forbidden))
    if tuple(list(map(hex, row)) for row in final) != (closure['required'], closure['forbidden']):
        raise ValueError('final split assumptions differ from their proof path')
    return target, first, final


def repeated_junctions(basis, required):
    """At an intrinsic minimum, distinct genotypes cannot share a cut edge."""
    contradictions = []
    for block in basis.blocks:
        for split in required:
            crossing = crossing_genomes(block.projected, split)
            if len(crossing) > 1:
                contradictions.append(dict(block=block.index, coordinates=list(block.coordinates),
                    floor=block.lower, split=hex(split), split_size=split.bit_count(),
                    crossing=[dict(genome=hex(row), names_inside=hex(block.projected[row] & split),
                                   names_outside=hex(block.projected[row] & ~split)) for row in crossing]))
    return contradictions


def compatible_signatures(first, second):
    return not any(conflict(a, b) for a in first for b in second)


def binary_arm_cover(arms, banned_by_family):
    """Find which explicitly exhaustive binary alternatives have no family ban.

    The caller must establish that an in-budget binary tree has at least one
    listed arm. A None family contributes no exclusion.
    """
    banned = set().union(*(row for row in banned_by_family if row is not None))
    return tuple(sorted(set(arms) - banned))


def compare_scope(basis, scope, catalogs, work, extra_cuts=()):
    """Check all named cuts independently in each coherent genome family."""
    required, forbidden = scope
    banned = frozenset(forbidden)
    contradictions = repeated_junctions(basis, required)
    group_conflicts = {row['block']: row for row in contradictions}
    # Exclude first on cuts that most constrain where observed genotypes go.
    required = tuple(sorted(required, key=lambda mask: (-mask.bit_count(), mask)))
    rows = {}
    comparable = {}
    start = work.left
    for index, catalog in catalogs.items():
        block = basis.blocks[index]
        exclusions = Counter()
        excluded_choices = []
        retained = []
        complete = catalog.complete
        completed_votes = 0
        all_banned = set(extra_cuts) if complete else set()
        if index in group_conflicts:
            row = group_conflicts[index]
            rows[index] = dict(complete=True, checked=0, retained=[], excluded=dict(shared_junction='all'),
                               decisive_split=row['split'], exclusions=[],
                               always_banned=list(map(hex, sorted(extra_cuts))))
            continue
        try:
            for choice, connectors in enumerate(catalog.configurations):
                work.take((len(connectors) + len(block.projected)) * len(block.coordinates))
                network = Network(block.projected, connectors, len(block.coordinates), basis.universe)
                bridges = network.bridges(work)
                if bridges is None:
                    raise ValueError('catalog contains a disconnected realization')
                blocked = bridges & banned
                crossing = next(((a, b) for a in sorted(bridges) for b in required if conflict(a, b)), None)
                if blocked:
                    exclusions['forbidden_bridge'] += 1
                    excluded_choices.append(dict(configuration=choice, reason='forbidden_bridge',
                                                 bridge=hex(min(blocked))))
                elif crossing:
                    exclusions['crossing_bridge'] += 1
                    a, b = crossing
                    excluded_choices.append(dict(configuration=choice, reason='crossing_bridge',
                                                 bridge=hex(a), required=hex(b)))
                elif (missing := next((mask for mask in required if not network.cut_possible(mask, work)), None)):
                    exclusions[hex(missing)] += 1
                    excluded_choices.append(dict(configuration=choice, reason='required_cut_unavailable',
                                                 required=hex(missing)))
                else:
                    retained.append((choice, tuple(sorted(bridges))))
                    all_banned = {mask for mask in all_banned if not network.cut_possible(mask, work)}
                completed_votes += 1
        except ReplayLimit:
            complete = False
        if complete:
            comparable[index] = retained
        rows[index] = dict(complete=complete, checked=completed_votes,
                           retained=[dict(configuration=choice, bridges=list(map(hex, bridges)))
                                     for choice, bridges in retained], excluded=dict(exclusions),
                           exclusions=excluded_choices,
                           always_banned=list(map(hex, sorted(all_banned))) if complete else None)
    paired = []
    for (a, first), (b, second) in combinations(comparable.items(), 2):
        if not first or not second:
            continue
        try:
            for one, left in first:
                for two, right in second:
                    work.take(1 + len(left) * len(right))
                    if compatible_signatures(left, right):
                        break
                else:
                    continue
                paired.append(dict(blocks=[a, b], excluded=False, witness=[one, two]))
                break
            else:
                paired.append(dict(blocks=[a, b], excluded=True, witness=None))
        except ReplayLimit:
            paired.append(dict(blocks=[a, b], excluded=None, witness=None))
    excluded = bool(contradictions or any(not family for family in comparable.values()) or
                    any(row['excluded'] for row in paired))
    return dict(required=len(required), forbidden=len(forbidden), excluded=excluded,
                repeated_junctions=contradictions, families={str(index): row for index, row in rows.items()},
                paired_bridges=paired, work=start - work.left)


def make_proof(partition_path, near_path, closure_path, selected, catalog_work, signature_work):
    partition = json.loads(partition_path.read_bytes())
    near = json.loads(near_path.read_bytes())
    closure = json.loads(closure_path.read_bytes())
    if closure['prior'] != pin(near_path) or near.get('metric') or near.get('shell_portfolio'):
        raise ValueError('unsupported or changed initial split deductions')
    paths = (partition['inputs'][key]['path'] for key in ('receipt', 'source', 'source_splits'))
    original = load_near_cutoff(*paths, contact_work=near['contact_work'])
    target, initial, closed = recover_scope(original, near, closure)
    basis = replay_partition(original, partition)
    if basis.base != target or near['upper'] != basis.upper or not target < basis.upper:
        raise ValueError('cutoff does not fix every original block at its checked intrinsic floor')
    selected = tuple(sorted(set(selected)))
    if any(not 0 <= index < len(basis.blocks) for index in selected):
        raise ValueError('unknown block selected for realization catalog')
    catalogs = {}
    for index in selected:
        block = basis.blocks[index]
        catalogs[index] = floor_networks(block.projected, len(block.coordinates), block.lower, Work(catalog_work))
    first = compare_scope(basis, initial, catalogs, Work(signature_work))
    final = compare_scope(basis, closed, catalogs, Work(signature_work))
    return dict(kind='exact_floor_signature_cases_v1',
                inputs=dict(partition=pin(partition_path), near=pin(near_path), closure=pin(closure_path),
                            original=basis.pins, observations_sha256=basis.observations_sha256,
                            reference_sha256=basis.reference_sha256),
                options=dict(blocks=list(selected), catalog_work=catalog_work, signature_work=signature_work),
                target=target, upper=basis.upper, lower=target + int(first['excluded'] or final['excluded']),
                no_tree_materialized=True, original_block_count=len(basis.blocks), intrinsic_floor=basis.base,
                catalogs={str(index): asdict(catalog) for index, catalog in catalogs.items()},
                checked_implications=len(closure['implications']), initial=first, closed=final)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('partition', type=Path, nargs='?')
    parser.add_argument('near', type=Path, nargs='?')
    parser.add_argument('closure', type=Path, nargs='?')
    parser.add_argument('--blocks', nargs='*', type=int, default=[0, 1, 4, 38, 41])
    parser.add_argument('--catalog-work', type=int, default=5_000_000)
    parser.add_argument('--signature-work', type=int, default=30_000_000)
    parser.add_argument('--output', type=Path)
    parser.add_argument('--verify', type=Path)
    args = parser.parse_args()
    if args.verify:
        saved = json.loads(args.verify.read_bytes())
        paths = (Path(saved['inputs'][key]['path']) for key in ('partition', 'near', 'closure'))
        options = saved['options']
        try:
            rebuilt = make_proof(*paths, options['blocks'], options['catalog_work'], options['signature_work'])
        except ReplayLimit:
            print(json.dumps(dict(verified=False, status='independent_work_limit')))
            return 2
        if json.dumps(saved, sort_keys=True) != json.dumps(rebuilt, sort_keys=True):
            raise ValueError('recomputed exact-floor signature evidence differs')
        print(json.dumps(dict(verified=True, target=rebuilt['target'], lower=rebuilt['lower'],
                              upper=rebuilt['upper'], repeated_junctions=rebuilt['closed']['repeated_junctions'],
                              original_block_count=rebuilt['original_block_count'])))
        return 0
    if not all((args.partition, args.near, args.closure)) or min(args.catalog_work, args.signature_work) < 0:
        parser.error('provide all three proof inputs and nonnegative work allowances')
    try:
        proof = make_proof(args.partition, args.near, args.closure, args.blocks,
                           args.catalog_work, args.signature_work)
    except ReplayLimit:
        print(json.dumps(dict(verified=False, status='independent_work_limit')))
        return 2
    document = json.dumps(proof, indent=2, sort_keys=True) + '\n'
    if args.output:
        args.output.write_text(document)
    else:
        print(document, end='')
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
