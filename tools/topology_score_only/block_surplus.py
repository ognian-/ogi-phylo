"""Combine independently certified surplus constraints on disjoint site blocks."""

import argparse
from collections import Counter, defaultdict
from dataclasses import dataclass
from functools import lru_cache
from itertools import combinations, product
import json
from pathlib import Path

from near_cutoff import Block, NearCutoff, load_near_cutoff, pin, replay_target, split_cells
from split_proof import Cover, bits, conflict


@dataclass(frozen=True)
class ThresholdConstraint:
    # At least one of these original blocks must pay the indicated surplus.
    terms: tuple


def canonical(clauses, count):
    unique = set()
    for constraint in clauses:
        terms = constraint.terms if isinstance(constraint, ThresholdConstraint) else constraint
        combined = {}
        for index, threshold in terms:
            if not 0 <= index < count:
                raise ValueError('surplus block outside its pinned partition')
            combined[index] = min(threshold, combined.get(index, threshold))
        if not combined:
            raise ValueError('a surplus constraint requires at least one alternative')
        if min(combined.values()) > 0:
            unique.add(tuple(sorted(combined.items())))
    # Within one pair of blocks, keep only the strongest threshold clauses
    # when comparable. A weaker requirement is implied by a stronger one.
    families = defaultdict(list)
    for clause in unique:
        families[tuple(index for index, _ in clause)].append(clause)
    result = []
    for clauses in families.values():
        for clause in clauses:
            unit = len(clause) == 2 and all(value == 1 for _, value in clause)
            if unit or not any(other != clause and all(a[1] >= b[1] for a, b in zip(other, clause))
                               for other in clauses):
                result.append(clause)
    return tuple(sorted(result))


def sum_constraints(indices, minimum):
    """Expand a small linked-group sum debit into monotone threshold clauses."""
    indices = tuple(indices)
    if not indices or len(set(indices)) != len(indices) or minimum < 0:
        raise ValueError('invalid linked surplus group')
    if not minimum:
        return ()

    def allocations(parts, remaining):
        if parts == 1:
            yield (remaining,)
            return
        for first in range(remaining + 1):
            for rest in allocations(parts - 1, remaining - first):
                yield (first, *rest)

    return tuple(ThresholdConstraint(tuple((index, value + 1) for index, value in zip(indices, allocation)))
                 for allocation in allocations(len(indices), minimum - 1))


def minimum_surplus(floors, clauses, *, work_limit=100_000):
    """Solve all charges jointly. On a cap retain a valid independent floor."""
    floors = tuple(floors)
    if any(value < 0 for value in floors) or work_limit < 0:
        raise ValueError('invalid surplus floors or allowance')
    constraints = canonical(clauses, len(floors))
    edges = [0] * len(floors)
    other = []
    for clause in constraints:
        if len(clause) == 2 and all(threshold == 1 for _, threshold in clause):
            first, second = (term[0] for term in clause)
            edges[first] |= 1 << second
            edges[second] |= 1 << first
        else:
            other.append(clause)
    unit = Cover(edges, work_limit)
    all_blocks = (1 << len(floors)) - 1
    unit_floor, unit_exact = unit.lower(all_blocks)
    occupied = packing = 0
    for clause in sorted(constraints, key=lambda row: (-min(value for _, value in row), len(row), row)):
        mask = sum(1 << index for index, _ in clause)
        if mask & occupied == 0:
            packing += min(value for _, value in clause)
            occupied |= mask
    fallback = max(unit_floor, packing)
    states = 0

    @lru_cache(maxsize=100_000)
    def exact(assigned):
        nonlocal states
        states += 1
        if states + unit.states > work_limit:
            return None
        paid = dict(assigned)
        missing = [clause for clause in other if all(paid.get(index, 0) < threshold for index, threshold in clause)]
        if not missing:
            settled = sum(paid.values())
            remaining = all_blocks ^ sum(1 << index for index in paid)
            unit.cap = max(0, work_limit - states)
            extra, complete = unit.lower(remaining)
            return settled + extra if complete and states + unit.states <= work_limit else None
        choice = min(missing, key=lambda row: (len(row), -min(value - paid.get(index, 0) for index, value in row), row))
        bound = None
        for index, value in choice:
            trial = exact(tuple(sorted((paid | {index: value}).items())))
            if trial is None:
                return None
            bound = trial if bound is None else min(bound, trial)
        return bound

    if not other:
        added = unit_floor if unit_exact else None
    else:
        added = exact(()) if unit_exact else None
    extra = fallback if added is None else added
    return dict(lower=sum(floors) + extra, base=sum(floors), extra=extra, unit_floor=unit_floor,
                packing=packing, complete=added is not None, threshold_states=states,
                cover_states=unit.states, clauses=len(constraints), unit_edges=sum(row.bit_count() for row in edges)//2,
                nonunit_clauses=len(other), work_limit=work_limit)


def bridge_clauses(basis, floors):
    clauses = []
    for index, block in enumerate(basis.blocks):
        for other in bits(basis.cover.edges[index] & ((1 << index) - 1)):
            terms = ((index, block.lower + 1 - floors[index]),
                     (other, basis.blocks[other].lower + 1 - floors[other]))
            if all(value > 0 for _, value in terms):
                clauses.append(ThresholdConstraint(terms))
    return clauses


def threshold_clauses(basis, floors, required, forbidden, proposals, *, deep=True):
    """Find low-cost block implications from numeric split-case bounds."""
    fixed = tuple(sorted(set(required)))
    banned = frozenset(forbidden)
    outside = split_cells(basis.universe, fixed)
    required_at = defaultdict(list)
    forbidden_at = defaultdict(list)
    for mask in sorted(set(proposals) - set(fixed) - banned):
        if any(conflict(mask, split) for split in fixed):
            continue
        new_fixed = tuple(sorted((*fixed, mask)))
        cells = split_cells(basis.universe, new_fixed)
        new_banned = banned | {mask}
        for index, block in enumerate(basis.blocks):
            # With no indexed observation or bridge requiring this cut,
            # the block's omission owner has no additional numerical term.
            if mask in block.bridges or any(split == mask for _, split, _ in block.binary):
                omission = basis._bound_block(block, fixed, new_banned, outside, deep)[0]
                if omission > floors[index]:
                    required_at[mask].append((index, omission - floors[index]))
            presence = basis._bound_block(block, new_fixed, banned, cells, deep)[0]
            if presence > floors[index]:
                forbidden_at[mask].append((index, presence - floors[index]))
    obligations = []
    for mask, a in sorted(required_at.items()):
        for left, right in product(a, forbidden_at[mask]):
            obligations.append((ThresholdConstraint((left, right)), ('opposite', hex(mask), hex(mask))))
    for (a, left), (b, right) in combinations(sorted(required_at.items()), 2):
        if conflict(a, b):
            for first, second in product(left, right):
                obligations.append((ThresholdConstraint((first, second)), ('crossing', hex(a), hex(b))))
    return obligations, dict(required=sum(map(len, required_at.values())), forbidden=sum(map(len, forbidden_at.values())))


def bridge_signature(adjacency, groups, reference_bit, work, duplicate=None):
    """Necessary named cuts in every spanning tree of the allowed graph."""
    universe = (reference_bit << 1) - 1
    result = set()
    visited = {}

    def visit(vertex, parent):
        visited[vertex] = low = len(visited)
        labels = groups[vertex]
        vertices = 1 << vertex
        for neighbor in bits(adjacency[vertex]):
            work.take()
            if neighbor == parent:
                continue
            if neighbor in visited:
                low = min(low, visited[neighbor])
                continue
            child, named, below = visit(neighbor, vertex)
            low = min(low, child)
            labels |= named
            vertices |= below
            if child <= visited[vertex] or (duplicate is not None and (duplicate & below).bit_count() == 1):
                continue
            side = universe ^ named if named & reference_bit else named
            if 1 < side.bit_count() < reference_bit.bit_length() - 1:
                result.add(side)
        return low, labels, vertices

    work.take(len(groups))
    visit(0, -1)
    return frozenset(result) if len(visited) == len(groups) else None


def low_cost_signatures(projected, width, reference_bit, certified, *, increment=0, work_limit=100_000):
    """Cover every topology at/below a checked intrinsic floor or connected floor+1."""
    from forced_block_bounds import ReplayLimit, Work

    count = len(projected)
    if not count or not 1 <= width <= 32 or min(certified, increment, work_limit) < 0:
        raise ValueError('invalid projected signature basis or allowance')
    unseen = certified - count + 1
    if unseen not in (0, 1, 2) or (increment and (unseen or increment != 1)):
        return dict(status='unsupported', signatures=None, work=0, graph_cases=0)
    if reference_bit <= 0 or reference_bit & (reference_bit - 1):
        raise ValueError('invalid fixed-reference rank')
    universe = 0
    for row, tips in projected.items():
        if row < 0 or row >> (2 * width) or not tips or tips & universe:
            raise ValueError('signature projection has repeated tips or invalid genomes')
        universe |= tips
    if universe != (reference_bit << 1) - 1:
        raise ValueError('signature projection omits named observations')
    work = Work(work_limit)
    signatures = []
    cells = 0

    def retain(adjacency, groups, duplicated=None):
        nonlocal cells
        cells += 1
        signature = bridge_signature(adjacency, groups, reference_bit, work, duplicated)
        if signature is not None and not any(existing <= signature for existing in signatures):
            signatures[:] = [existing for existing in signatures if not signature <= existing]
            signatures.append(signature)
        return bool(signatures and not signatures[0])

    def finish():
        return dict(status='complete', signatures=tuple(sorted(tuple(sorted(row)) for row in signatures)),
                    work=work_limit - work.left, graph_cases=cells)

    try:
        rows = tuple(sorted(projected))
        original = {row: index for index, row in enumerate(rows)}
        groups = [projected[row] for row in rows]
        adjacency = [0] * count
        contacts = defaultdict(int)
        for i, row in enumerate(rows):
            for shift in range(0, 2 * width, 2):
                for allele in (1, 2, 3):
                    work.take()
                    neighbor = row ^ (allele << shift)
                    if neighbor in original:
                        adjacency[i] |= 1 << original[neighbor]
                    else:
                        contacts[neighbor] |= 1 << i
        if unseen == 0:
            if retain(adjacency, groups) or not increment:
                return finish()

        def append(adjoined, mask):
            work.take(len(adjoined))
            index = len(adjoined)
            result = [edges | ((mask >> i & 1) << index) for i, edges in enumerate(adjoined)]
            result.append(mask)
            return result

        if unseen == 1 or increment:
            for genome, mask in sorted(contacts.items()):
                if retain(append(adjacency, mask), (*groups, 0)):
                    return finish()
        if increment:
            # One extra occurrence may carry an already observed genome.
            # A bridge separating its two copies cannot force a named cut.
            for index in range(count):
                if retain(append(adjacency, adjacency[index]), (*groups, 0), (1 << index) | (1 << count)):
                    return finish()
        if unseen == 2:
            # At the certified floor no selected unseen vertex can be a
            # leaf without a named observation, since it could be removed.
            # With only two unseen vertices both must contact observed rows.
            for (genome_a, mask_a), (genome_b, mask_b) in combinations(sorted(contacts.items()), 2):
                work.take()
                difference = genome_a ^ genome_b
                changed = (difference | difference >> 1) & 0x5555555555555555
                if changed & (changed - 1) == 0:
                    mask_b |= 1 << count
                if retain(append(append(adjacency, mask_a), mask_b), (*groups, 0, 0)):
                    return finish()
    except ReplayLimit:
        return dict(status='work_cap', signatures=None, work=work_limit - work.left, graph_cases=cells)
    return finish()


def signature_clauses(basis, floors, intrinsic, required, forbidden, *, block_limit=12, work_limit=2_000_000):
    """Use complete low-cost signature families to test linked pairs and triples."""
    from forced_block_bounds import ReplayLimit, Work

    work = Work(work_limit)
    banned = frozenset(forbidden)
    families = []
    obligations = []
    notes = []
    order = sorted(basis.blocks, key=lambda block: (-len(block.bridges), len(block.projected), block.index))
    connected = [(block, 1) for block in order if intrinsic[block.index] + 1 == len(block.projected)
                 and intrinsic[block.index] + 1 >= floors[block.index]]
    disconnected = [(block, 0) for block in order if 1 <= intrinsic[block.index] + 1 - len(block.projected) <= 2
                    and intrinsic[block.index] >= floors[block.index]]
    connected_limit = (block_limit + 1) // 2
    offers = connected[:connected_limit] + disconnected[:block_limit - connected_limit]
    for block, increment in offers:
        result = low_cost_signatures(block.projected, len(block.coordinates), basis.reference_bit,
                                     intrinsic[block.index], increment=increment,
                                     work_limit=min(work.left, 180_000))
        work.take(result['work'])
        limit = intrinsic[block.index] + increment
        row = dict(block=block.index, maximum=limit, degree=len(block.projected), **result)
        notes.append(row)
        if result['signatures'] is None:
            continue
        if result['signatures'] == ((),):
            continue
        compatible = tuple(signature for signature in result['signatures']
                           if not any(split in banned or any(conflict(split, forced) for forced in required)
                                      for split in signature))
        threshold = (block.index, limit + 1 - floors[block.index])
        if not compatible:
            obligations.append((ThresholdConstraint((threshold,)), ('signature', len(notes) - 1)))
        else:
            families.append((threshold, compatible, len(notes) - 1))

    @lru_cache(maxsize=32_768)
    def compatible(left, right):
        work.take(1 + len(left) * len(right))
        return not any(conflict(a, b) for a in left for b in right)

    pairs = set()
    pair_checks = triple_checks = 0
    completed = True
    try:
        for a, b in combinations(families, 2):
            if a[0][0] == b[0][0]:
                continue
            pair_checks += 1
            if not any(compatible(left, right) for left, right in product(a[1], b[1])):
                pairs.add(frozenset((a[2], b[2])))
                obligations.append((ThresholdConstraint((a[0], b[0])), ('signature', a[2], b[2])))
        for a, b, c in combinations(families, 3):
            if len({a[0][0], b[0][0], c[0][0]}) != 3 or any(frozenset(pair) in pairs for pair in
                                                                combinations((a[2], b[2], c[2]), 2)):
                continue
            triple_checks += 1
            if not any(compatible(first, second) and compatible(first, third) and compatible(second, third)
                       for first, second, third in product(a[1], b[1], c[1])):
                obligations.append((ThresholdConstraint((a[0], b[0], c[0])), ('signature', a[2], b[2], c[2])))
    except ReplayLimit:
        completed = False
    return obligations, dict(work=work_limit - work.left, pair_checks=pair_checks, triple_checks=triple_checks,
                             preparation=notes, completed=completed, block_limit=block_limit)


def ternary_cut_clauses(basis, floors, required, forbidden, *, cell_limit=8, clause_limit=2_000):
    """Link the alternatives of a proved three-child connector in binary trees."""
    from refinement_chart import hierarchy

    fixed = frozenset(required)
    banned = frozenset(forbidden)
    obligations = []
    checked = []
    regions = hierarchy(fixed, basis.full)
    eligible = sorted((cover for cover, pieces in regions.items() if len(pieces) == 3), key=int.bit_count)
    for cover in eligible[:cell_limit]:
        children = regions[cover]
        alternatives = tuple(a | b for a, b in combinations(children, 2) if a | b not in banned)
        if not alternatives:
            checked.append(dict(children=list(map(hex, children)), alternatives=[], clauses=0,
                                impossible_binary_connector=True))
            continue
        families = []
        for split in alternatives:
            parent = tuple(sorted(fixed | {split}))
            cells = split_cells(basis.universe, parent)
            thresholds = []
            for block in basis.blocks:
                lower = basis._bound_block(block, parent, banned, cells, True)[0]
                if lower > floors[block.index]:
                    thresholds.append((block.index, lower - floors[block.index]))
            families.append(thresholds)
        prior = len(obligations)
        for terms in product(*families):
            if len(obligations) == clause_limit:
                break
            obligations.append((ThresholdConstraint(terms), ('ternary_cut', cover, *alternatives)))
        checked.append(dict(children=list(map(hex, children)), alternatives=list(map(hex, alternatives)),
                            records_per_alternative=list(map(len, families)), clauses=len(obligations) - prior))
        if len(obligations) == clause_limit:
            break
    return obligations, dict(topology_basis='binary', eligible=len(eligible), checked=checked,
                             cell_limit=cell_limit, clause_limit=clause_limit)


def load_exchanged_basis(receipt, source, source_splits, exchanged):
    basis = load_near_cutoff(receipt, source, source_splits)
    if exchanged is None:
        return basis
    from forced_block_bounds import (Work, check_replacement, merge_projections, split_projection,
                                    unconditional_block)

    left, right = (basis.blocks[index] for index in exchanged['blocks'])
    if set(map(int, exchanged['replacements'])) != {left.index, right.index} or left.index == right.index:
        raise ValueError('surplus proof requires an exact exchange of two original blocks')
    work = Work(5_000_000)
    groups = split_projection(left, work) | split_projection(right, work)
    replacements = []
    for key, row in exchanged['replacements'].items():
        coordinates = tuple(row['coordinates'])
        projected = {0: basis.universe}
        for index, site in enumerate(coordinates):
            projected = merge_projections(projected, dict(groups[site]), index, work)
        replacements.append((int(key), coordinates, projected))
    check_replacement(left, right, replacements, basis)
    all_blocks = list(basis.blocks)
    for index, coordinates, projected in replacements:
        lower, bridges, _ = unconditional_block(projected, len(coordinates), basis, work)
        supplied = exchanged['replacements'][str(index)]
        if (lower, list(bridges), len(projected)) != (supplied['floor'], supplied['bridge_masks'], supplied['distinct']):
            raise ValueError('exchanged original block fails its exact input pin')
        reference = next(genome for genome, mask in projected.items() if mask & basis.reference_bit)
        binary = []
        for offset, site in enumerate(coordinates):
            states = basis.columns.get(site, ())
            if len(states) != 2:
                continue
            split = next(group for group in states if not group & basis.reference_bit)
            if 1 < split.bit_count() < basis.full.bit_count():
                binary.append((site, split, 3 << (2 * offset)))
        all_blocks[index] = Block(index, coordinates, lower, projected, reference, frozenset(bridges), tuple(binary))
    exchanged_basis = NearCutoff(all_blocks, basis.columns, basis.reference_bit, basis.candidates, basis.upper,
                                basis.pins, basis.original_floor)
    exchanged_basis.observations_sha256 = basis.observations_sha256
    exchanged_basis.reference_sha256 = basis.reference_sha256
    return exchanged_basis


def static_floors(basis, *, chart_work=10_000):
    from forced_block_bounds import Work, strengthen_block

    work = Work(20_000_000)
    return tuple(max(block.lower, strengthen_block(block, (), (), (basis.universe,), work,
                                                    chart_work=chart_work, metric=True,
                                                    shell_portfolio=True)['floor'])
                 for block in basis.blocks)


def case_floors(basis, required, forbidden, static):
    from cut_distance import cut_distance_floor
    from forced_block_bounds import Work, strengthen_block

    work = Work(12_000_000)

    def strengthen(block, parents, absent, cells):
        width = len(block.coordinates)
        distance = cut_distance_floor(block.projected, width, parents, basis.universe)
        removed = 0
        absent = frozenset(absent)
        for _, split, offset in block.binary:
            if split in absent or any(conflict(split, forced) for forced in parents):
                removed |= offset
        if removed:
            residual = defaultdict(int)
            for row, tips in block.projected.items():
                residual[row & ~removed] |= tips
            distance = max(distance, cut_distance_floor(residual, width, parents, basis.universe) + removed.bit_count())
        stronger = strengthen_block(block, parents, absent, cells, work, metric=True, shell_portfolio=True)['floor']
        return max(static[block.index], distance, stronger)

    proof = basis.floor(required, forbidden, True, strengthen=strengthen, detail=True)
    changed = {row['block']: row['lower'] for row in proof['blocks']}
    floors = tuple(changed.get(i, block.lower) for i, block in enumerate(basis.blocks))
    return floors, proof


def run_case(basis, floors, required, forbidden, proposals, *, work_limit, intrinsic=None,
             signature_blocks=0, signature_work=2_000_000, linked_cells=0):
    old = bridge_clauses(basis, floors)
    prior = minimum_surplus(floors, old, work_limit=work_limit)
    obligations, attribution = threshold_clauses(basis, floors, required, forbidden, proposals)
    signature_terms, signatures = [], None
    if signature_blocks:
        if intrinsic is None:
            raise ValueError('connector signatures need checked intrinsic block floors')
        signature_terms, signatures = signature_clauses(basis, floors, intrinsic, required, forbidden,
                                                        block_limit=signature_blocks, work_limit=signature_work)
    linked_terms, linked = [], None
    if linked_cells:
        linked_terms, linked = ternary_cut_clauses(basis, floors, required, forbidden, cell_limit=linked_cells)
    lifted = minimum_surplus(floors, (*old, *(row[0] for row in obligations + signature_terms + linked_terms)),
                             work_limit=work_limit)
    if lifted['lower'] < prior['lower']:
        lifted['lower'] = prior['lower']
        lifted['extra'] = prior['extra']
    return dict(control=prior, result=lifted, implications=attribution, signatures=signatures, linked=linked,
                proofs=[dict(terms=row.terms, rule=tag[0], left=tag[1], right=tag[2]) for row, tag in obligations],
                signature_proofs=[dict(terms=row.terms, cases=tag[1:]) for row, tag in signature_terms],
                linked_proofs=[dict(terms=row.terms, connector=hex(tag[1]), alternatives=list(map(hex, tag[2:])))
                               for row, tag in linked_terms],
                required=list(map(hex, required)), forbidden=list(map(hex, forbidden)), original_floors=list(floors))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('scope', type=Path, help='pinned repartitioned induction and pivot proof')
    parser.add_argument('--proposals', type=int, default=64)
    parser.add_argument('--work-limit', type=int, default=100_000)
    parser.add_argument('--partition', type=Path, help='independently replay a newer whole-partition proof')
    parser.add_argument('--signature-blocks', type=int, default=0)
    parser.add_argument('--signature-work', type=int, default=2_000_000)
    parser.add_argument('--linked-cells', type=int, default=0)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    if min(args.proposals, args.work_limit, args.signature_blocks, args.signature_work, args.linked_cells) < 0:
        parser.error('negative surplus allowance')
    scope = json.loads(args.scope.read_bytes())
    basis = load_exchanged_basis(*(scope['inputs'][name]['path'] for name in ('receipt', 'source', 'source_splits')),
                                 None if args.partition else scope.get('repartition'))
    if basis.pins != scope['inputs']:
        raise ValueError('scope proof uses another original basis')
    if args.partition:
        from partition_search import replay_partition
        basis = replay_partition(basis, json.loads(args.partition.read_bytes()))
    static = static_floors(basis)

    def static_callback(block, *_scope):
        return static[block.index]

    if not args.partition:
        replay_target(basis, scope['stage1'], strengthen=static_callback)
    if scope['stage1']['target'] != scope['target']:
        raise ValueError('stage 1 implications have another target')
    required = tuple(int(mask, 16) for mask in scope['stage1']['required'])
    forbidden = tuple(int(mask, 16) for mask in scope['stage3']['omitted']['forbidden'])
    pivot = int(scope['stage3']['pivot'], 16)
    if set(forbidden) != {int(mask, 16) for mask in scope['stage1']['forbidden']} | {pivot}:
        raise ValueError('saved omission uses different split conditions')
    weights = Counter(split for block in basis.blocks for _, split, _ in block.binary)
    weights.update(split for block in basis.blocks for split in block.bridges)
    saved_proposals = [int(row['split'], 16) for row in scope['stage3']['tentative_pivot_checks']]
    offers = saved_proposals + sorted(basis.candidates, key=lambda mask: (-weights[mask], mask.bit_count(), mask))
    evidence = dict(scope=pin(args.scope), inputs=basis.pins, target=scope['target'], cases={},
                    partition=pin(args.partition) if args.partition else None)
    for name in ('unrestricted',) if args.partition else ('unrestricted', 'weak_omission'):
        fixed, banned = ((), ()) if name == 'unrestricted' else (required, forbidden)
        proposals = tuple(dict.fromkeys(mask for mask in offers if mask not in banned and mask not in fixed
                                        and not any(conflict(mask, split) for split in fixed)))[:args.proposals]
        floors, baseline = (static, basis.floor(strengthen=static_callback)) if name == 'unrestricted' else (
            case_floors(basis, fixed, banned, static))
        if name == 'weak_omission' and baseline['lower'] != scope['stage3']['omitted_before_chart']:
            raise ValueError('independent weak-case baseline differs from saved scope')
        measured = run_case(basis, floors, fixed, banned, proposals, work_limit=args.work_limit, intrinsic=static,
                            signature_blocks=args.signature_blocks, signature_work=args.signature_work,
                            linked_cells=args.linked_cells)
        measured.update(proposals=list(map(hex, proposals)), baseline=baseline['lower'])
        evidence['cases'][name] = measured
        print(json.dumps(dict(case=name, baseline=baseline['lower'], proposals=len(proposals),
                              obligations=len(measured['proofs']), signature_proofs=len(measured['signature_proofs']),
                              linked_proofs=len(measured['linked_proofs']),
                              **measured['result'])), flush=True)
    args.output.parent.mkdir(exist_ok=True, parents=True)
    args.output.write_text(json.dumps(evidence, indent=2) + '\n')


if __name__ == '__main__':
    main()
