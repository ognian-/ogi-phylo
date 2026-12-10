"""Search and replay complete replacements of a disjoint original-column proof."""

import argparse
from collections import Counter, defaultdict
from functools import lru_cache
from heapq import nlargest
from itertools import combinations, product
import json
from pathlib import Path
import time

from forced_block_bounds import (ReplayLimit, Work, split_projection, strengthen_block,
                                 unconditional_block, with_position, without_position)
from near_cutoff import Block, NearCutoff, load_near_cutoff, split_cells
from split_proof import Cover, bits, conflict


def _scope(basis, branch_cases):
    result = []
    for required, forbidden in branch_cases:
        required, forbidden = tuple(sorted(set(required))), tuple(sorted(set(forbidden)))
        if any(s & ~basis.full or not 1 < s.bit_count() < basis.full.bit_count()
               for s in (*required, *forbidden)):
            raise ValueError('invalid branch split in partition search')
        if any(s in forbidden or any(conflict(s, t) for t in required[:i]) for i, s in enumerate(required)):
            raise ValueError('partition search requires a noncontradictory branch')
        result.append((required, forbidden))
    return tuple(result)


class _Projections:
    def __init__(self, original, work):
        self.basis = original
        self.work = work
        self.domains = {}
        for block in original.blocks:
            groups = split_projection(block, work)
            if self.domains.keys() & groups.keys():
                raise ValueError('pinned original blocks repeat a coordinate')
            self.domains.update(groups)
        if self.domains.keys() != original.columns.keys():
            raise ValueError('pinned original blocks do not cover the active columns')
        self.original = {tuple(block.coordinates): block for block in original.blocks}
        self.numerical = lru_cache(maxsize=2048)(self._numerical)

    def partition(self, coordinate_rows):
        rows = [tuple(row) for row in coordinate_rows]
        seen = set()
        for row in rows:
            self.work.take(len(row))
            if not 1 <= len(row) <= 32 or seen.intersection(row) or len(set(row)) != len(row):
                raise ValueError('partition repeats a coordinate or has invalid width')
            seen.update(row)
        if seen != self.domains.keys():
            raise ValueError('partition does not cover exactly the pinned active coordinates')
        blocks = [self.block(i, row) for i, row in enumerate(rows)]
        return self.assemble(blocks)

    def assemble(self, blocks):
        original = self.basis
        split_counts = sum(len(block.bridges) for block in blocks)
        distinct = len({split for block in blocks for split in block.bridges})
        self.work.take(len(blocks) + split_counts + distinct * (distinct - 1) // 2)
        assembled = NearCutoff(blocks, original.columns, original.reference_bit, original.candidates,
                               original.upper, original.pins, original.original_floor,
                               contact_work=original.contact_work, cover_states=original.cover.cap)
        self.work.take(min(assembled.cover.states, assembled.cover.cap))
        for attribute in ('observations_sha256', 'reference_sha256', 'replay_work'):
            if hasattr(original, attribute):
                setattr(assembled, attribute, getattr(original, attribute))
        return assembled

    def block(self, index, coordinates):
        projected, reference, lower, bridges, binary = self.numerical(tuple(coordinates))
        return Block(index, tuple(coordinates), lower, projected, reference, bridges, binary)

    def _numerical(self, coordinates):
        original = self.original.get(coordinates)
        if original is not None:
            proof = strengthen_block(original, (), (), (self.basis.universe,), self.work,
                                     metric=True, shell_portfolio=True)
            lower = max(original.lower, proof['floor'])
            if original.bridges and lower != original.lower:
                raise ValueError('metric bound exceeds a connected projected minimum')
            return original.projected, original.reference_genome, lower, original.bridges, original.binary
        projected = {0: self.basis.universe}
        reference = 0
        binary = []
        for position, site in enumerate(coordinates):
            groups = self.domains[site]
            projected = with_position(projected, groups, position, self.work)
            state = next(allele for allele, subset in groups if subset & self.basis.reference_bit)
            reference |= state << (2 * position)
            if len(groups) == 2:
                split = next(subset for _, subset in groups if not subset & self.basis.reference_bit)
                if 1 < split.bit_count() < self.basis.full.bit_count():
                    binary.append((site, split, 3 << (2 * position)))
        lower, bridges, _ = unconditional_block(projected, len(coordinates), self.basis, self.work)
        return projected, reference, lower, frozenset(bridges), tuple(binary)


def _rows(basis, seed):
    if seed is None:
        return [block.coordinates for block in basis.blocks]
    if not isinstance(seed, dict):
        return seed
    if set(seed) - set(range(len(basis.blocks))):
        raise ValueError('seed replaces an unknown block')
    return [selected for block in basis.blocks
            if (selected := seed.get(block.index, block.coordinates)) is not None]


def seed_from_portfolio(portfolio):
    """Convert the earlier verified single-repartition format to coordinate overrides."""
    return {int(i): row['coordinates'] if row is not None else None
            for i, row in portfolio['repartition']['best']['replacements'].items()}


def _plan(state, changes):
    rows = {}
    offsets = set()
    for block, position, incoming in changes:
        if (block, position) in offsets:
            raise ValueError('partition proposal changes one position twice')
        offsets.add((block, position))
        coords = rows.setdefault(block, list(state.blocks[block].coordinates))
        coords[position] = incoming
    original = sorted(site for index in rows for site in state.blocks[index].coordinates)
    proposed = sorted(site for row in rows.values() for site in row)
    if original != proposed:
        raise ValueError('partition proposal changes its owned column domain')
    return {index: tuple(row) for index, row in rows.items()}


def _swap(a, at, b, bt):
    return tuple(sorted(((a.index, at, b.coordinates[bt]), (b.index, bt, a.coordinates[at]))))


class _Screen:
    def __init__(self, state, selected, columns, work):
        self.state, self.work = state, work
        self.selected = [state.blocks[index] for index in sorted(selected)]
        self.domains = columns
        self.drop = {block.index: [without_position(block.projected, at, work)
                                   for at in range(len(block.coordinates))] for block in self.selected}
        self.width = lru_cache(maxsize=32768)(self._width)

    def _width(self, index, at, incoming):
        retained = self.drop[index][at]
        groups = self.domains[incoming]
        self.work.take(len(retained) * len(groups))
        return sum(bool(tips & group) for tips in retained.values() for _, group in groups)

    def grade(self, changes):
        self.work.take(1 + len(changes))
        return sum(self.width(i, at, incoming) - len(self.state.blocks[i].projected)
                   for i, at, incoming in changes)

    def single(self, per_pair, tally):
        choices = []
        for a, b in combinations(self.selected, 2):
            def candidates():
                for at, bt in product(range(len(a.coordinates)), range(len(b.coordinates))):
                    move = _swap(a, at, b, bt)
                    tally['swap_screened'] += 1
                    yield self.grade(move), move
            choices.extend(nlargest(per_pair, candidates()))
        return sorted(choices, reverse=True)

    def cycles(self, selected, per_block, count, tally):
        choices = []
        positions = {i: nlargest(per_block, range(len(self.drop[i])), key=lambda at: len(self.drop[i][at]))
                     for i in selected}
        for order in combinations(sorted(selected), 3):
            a, b, c = order
            def candidates():
                for at, bt, ct in product(positions[a], positions[b], positions[c]):
                    slots = ((a, at), (b, bt), (c, ct))
                    sites = tuple(self.state.blocks[index].coordinates[position] for index, position in slots)
                    for incoming in ((sites[1], sites[2], sites[0]), (sites[2], sites[0], sites[1])):
                        move = tuple((index, pos, site) for (index, pos), site in zip(slots, incoming, strict=True))
                        tally['cycle_screened'] += 1
                        yield self.grade(move), move
            choices.extend(nlargest(2, candidates()))
        return nlargest(count, choices)


class _Evaluation:
    def __init__(self, state, projections, cases, work):
        self.state, self.projections, self.work = state, projections, work
        self.cases = []
        for required, forbidden in cases:
            cells = split_cells(state.universe, required)
            forbidden = frozenset(forbidden)
            original = [_conditional_block(state, block, required, forbidden, cells, work)
                        for block in state.blocks]
            paid = sum(1 << i for i, cost in enumerate(original) if cost > state.blocks[i].lower)
            self.cases.append((required, forbidden, cells, original, sum(original), paid))

    def _cover_for(self, changed):
        state = self.state
        if all(block.bridges == state.blocks[i].bridges for i, block in changed.items()):
            return state.cover
        edges = list(state.cover.edges)
        for i, block in changed.items():
            for other, previous in enumerate(state.blocks):
                if i == other:
                    continue
                sibling = changed.get(other, previous)
                self.work.take(1 + len(block.bridges) * len(sibling.bridges))
                if any(conflict(a, b) for a in block.bridges for b in sibling.bridges):
                    edges[i] |= 1 << other
                    edges[other] |= 1 << i
                else:
                    edges[i] &= ~(1 << other)
                    edges[other] &= ~(1 << i)
        return Cover(edges, min(250000, self.work.left))

    def _cover(self, owner, active):
        before = owner.states
        self.work.take()
        lower, _ = owner.lower(active)
        self.work.take(min(owner.states - before, owner.cap))
        return lower

    def score(self, changes):
        state = self.state
        plan = _plan(state, changes)
        changed = {i: self.projections.block(i, coords) for i, coords in plan.items()}
        cover = self._cover_for(changed)
        base = state.base + sum(block.lower - state.blocks[i].lower for i, block in changed.items())
        lower = max(state.original_floor, base + self._cover(cover, state.all_blocks))
        if lower > state.upper:
            raise ValueError('partition bound contradicts the checked upper score')
        scores = []
        for required, forbidden, cells, starting, total, paid in self.cases:
            for i, block in changed.items():
                cost = _conditional_block(state, block, required, forbidden, cells, self.work)
                total += cost - starting[i]
                if cost > block.lower:
                    paid |= 1 << i
                else:
                    paid &= ~(1 << i)
            scores.append(max(lower, total + self._cover(cover, state.all_blocks ^ paid)))
        return lower, tuple(scores), changed


def _receipt_scope(cases):
    return [dict(required=list(map(hex, required)), forbidden=list(map(hex, forbidden)))
            for required, forbidden in cases]


def _read_scope(cases):
    return tuple((tuple(int(mask, 16) for mask in row['required']),
                  tuple(int(mask, 16) for mask in row['forbidden'])) for row in cases)


def _conditional_block(basis, block, required, forbidden, cells, work):
    work.take(1 + len(block.projected) * len(cells) + (len(block.binary) + len(block.bridges)) * (1 + len(required)))
    return basis._bound_block(block, required, forbidden, cells, False)[0]


def _result(basis, cases, work):
    outcomes = []
    for required, forbidden in cases:
        cells = split_cells(basis.universe, required)
        terms = sum((1 + len(block.projected) * len(cells)
                     + (len(block.binary) + len(block.bridges)) * (1 + len(required))) for block in basis.blocks)
        work.take(terms)
        before = basis.cover.states
        outcomes.append(basis.floor(required, forbidden)['lower'])
        work.take(min(basis.cover.states - before, basis.cover.cap))
    return basis.unconditional, tuple(outcomes)


def _rank(lower, scores, objective):
    return ((lower, *sorted(scores)) if objective == 'global' else (*sorted(scores), lower))


def _ledger(basis, scores):
    lower, scores = scores
    return dict(blocks=[dict(coordinates=block.coordinates, lower=block.lower, distinct=len(block.projected),
                             bridges=list(map(hex, sorted(block.bridges)))) for block in basis.blocks],
                lower=lower, case_floors=scores, base=basis.base,
                conflict_cover=basis.cover.lower(basis.all_blocks)[0])


def _selected(state, original, cases, width, work):
    changed = {i for i, (a, b) in enumerate(zip(state.blocks, original.blocks)) if a.coordinates != b.coordinates}
    if cases:
        required, forbidden = cases[0]
        cells = split_cells(state.universe, required)
        forbidden = frozenset(forbidden)
        paid = {i: _conditional_block(state, block, required, forbidden, cells, work) - block.lower
                for i, block in enumerate(state.blocks)}
    else:
        paid = defaultdict(int)
    strengths = sorted(range(len(state.blocks)), key=lambda i: (
        i in changed, paid[i], state.blocks[i].lower - len(state.blocks[i].projected) + 1,
        len(state.blocks[i].projected), -i), reverse=True)
    return strengths[:width]


def _round(state, original, projections, cases, objective, work, options, tally, current_scores):
    ordering_cases = ()
    if objective == 'weakest':
        lowest = min(range(len(cases)), key=current_scores[1].__getitem__)
        ordering_cases = (cases[lowest],)
    selected = _selected(state, original, ordering_cases, options['width'], work)
    screen = _Screen(state, selected, projections.domains, work)
    stage = _Evaluation(state, projections, cases, work)
    current = _rank(*current_scores, objective)
    best = None
    measured = []

    def assess(family, heuristic, moves):
        nonlocal best
        lower, case_floors, changed = stage.score(moves)
        tally[family + '_measured'] += 1
        key = _rank(lower, case_floors, objective)
        if best is None or key > best[0]:
            best = key, family, moves, lower, case_floors, changed
        return key, heuristic, moves

    try:
        candidates = screen.single(options['per_pair'], tally)
        for grade, move in candidates[:options['single_trials']]:
            measured.append(assess('swap', grade, move))
        for grade, move in screen.cycles(selected[:options['cycle_blocks']], options['cycle_positions'],
                                         options['cycle_trials'], tally):
            assess('cycle', grade, move)
        ranked = nlargest(options['bundle_pool'], measured)
        bundles = defaultdict(list)
        seen = set()
        for (_, grade_a, a), (_, grade_b, b) in combinations(ranked, 2):
            work.take()
            if {(i, j) for i, j, _ in a} & {(i, j) for i, j, _ in b}:
                continue
            move = tuple(sorted((*a, *b)))
            if move in seen:
                continue
            seen.add(move)
            changed = len({i for i, _, _ in move})
            family = {2: 'two_site', 3: 'coupled', 4: 'disjoint'}[changed]
            tally[family + '_screened'] += 1
            bundles[family].append((grade_a + grade_b, move))
        for family in ('two_site', 'coupled', 'disjoint'):
            for grade, move in nlargest(options['bundle_trials'], bundles[family]):
                assess(family, grade, move)
    except ReplayLimit:
        # A partial scan may retain an already evaluated candidate only if
        # its complete rebuilt partition also fits the remaining allowance.
        return best if best is not None and best[0] > current else None, False
    return best if best is not None and best[0] > current else None, True


def search_partition(basis, work, *, seed=None, branch_cases=(), objective='global', rounds=4,
                     width=24, per_pair=4, single_trials=140, cycle_blocks=8, cycle_positions=4,
                     cycle_trials=48, bundle_pool=40, bundle_trials=28):
    """Rebuild each accepted exchange before using it as a new search state."""
    cases = _scope(basis, branch_cases)
    options = dict(width=width, per_pair=per_pair, single_trials=single_trials, cycle_blocks=cycle_blocks,
                   cycle_positions=cycle_positions, cycle_trials=cycle_trials,
                   bundle_pool=bundle_pool, bundle_trials=bundle_trials)
    if min(rounds, *options.values()) < 0 or objective not in ('global', 'weakest') or (objective == 'weakest' and not cases):
        raise ValueError('invalid partition search allowance or objective')
    began = time.monotonic()
    opening = work.left
    projections = _Projections(basis, work)
    state = projections.partition(_rows(basis, seed))
    current_scores = _result(state, cases, work)
    initial_lower, initial_cases = current_scores
    accepted = []
    tally = Counter()
    complete = True
    for _ in range(rounds):
        try:
            candidate, done = _round(state, basis, projections, cases, objective, work, options, tally, current_scores)
            complete &= done
            if candidate is None:
                break
            _, family, moves, trial, conditions, changed = candidate
            # Directly reproject changed blocks from pinned columns. The
            # unchanged blocks were already reconstructed in this partition.
            projections.numerical.cache_clear()
            blocks = [projections.block(i, changed[i].coordinates) if i in changed else block
                      for i, block in enumerate(state.blocks)]
            actual = projections.assemble(blocks)
            actual_scores = _result(actual, cases, work)
            if actual_scores != (trial, conditions):
                raise ValueError('reconstructed partition differs from the speculative proof')
            state = actual
            current_scores = actual_scores
            accepted.append(dict(family=family, moves=moves, lower=trial, case_floors=conditions))
        except ReplayLimit:
            complete = False
        if not complete:
            break
    return dict(kind='complete_disjoint_partition_v1', inputs=basis.pins, upper=basis.upper,
                observations_sha256=getattr(basis, 'observations_sha256', None),
                reference_sha256=getattr(basis, 'reference_sha256', None),
                objective=objective, conditions=_receipt_scope(cases), initial_lower=initial_lower,
                initial_case_floors=initial_cases, rounds=rounds, accepted=accepted, tally=dict(tally),
                work=opening - work.left, completed=complete, wall_seconds=time.monotonic() - began,
                **_ledger(state, current_scores))


def replay_partition(original_basis, receipt, work=None):
    """Verify every original coordinate, block floor, conflict debit and branch."""
    if (receipt['kind'] != 'complete_disjoint_partition_v1' or receipt['inputs'] != original_basis.pins or
            receipt['upper'] != original_basis.upper or
            receipt['observations_sha256'] != getattr(original_basis, 'observations_sha256', None) or
            receipt['reference_sha256'] != getattr(original_basis, 'reference_sha256', None)):
        raise ValueError('partition proof uses different pinned observations')
    if work is None:
        work = Work(80_000_000)
    projections = _Projections(original_basis, work)
    state = projections.partition(row['coordinates'] for row in receipt['blocks'])
    cases = _scope(state, _read_scope(receipt['conditions']))
    actual = _ledger(state, _result(state, cases, work))
    recorded = {key: receipt[key] for key in actual}
    if json.dumps(recorded, sort_keys=True) != json.dumps(actual, sort_keys=True):
        raise ValueError('recomputed partition proof differs')
    return state


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('receipt', type=Path)
    parser.add_argument('source', type=Path)
    parser.add_argument('source_splits', type=Path)
    parser.add_argument('--seed', type=Path, help='earlier single-exchange or complete partition proof')
    parser.add_argument('--conditions', type=Path, help='JSON array of required/forbidden hex split lists')
    parser.add_argument('--objective', choices=('global', 'weakest'), default='global')
    parser.add_argument('--rounds', type=int, default=4)
    parser.add_argument('--width', type=int, default=24)
    parser.add_argument('--single-trials', type=int, default=140)
    parser.add_argument('--cycle-trials', type=int, default=48)
    parser.add_argument('--bundle-trials', type=int, default=28)
    parser.add_argument('--work', type=int, default=100_000_000)
    parser.add_argument('--output', type=Path)
    parser.add_argument('--verify', type=Path)
    args = parser.parse_args()
    if args.work <= 0:
        parser.error('work allowance must be positive')
    basis = load_near_cutoff(args.receipt, args.source, args.source_splits)
    work = Work(args.work)
    if args.verify:
        record = json.loads(args.verify.read_bytes())
        rebuilt = replay_partition(basis, record, work)
        print(json.dumps(dict(verified=True, blocks=len(rebuilt.blocks), lower=rebuilt.unconditional,
                              case_floors=record['case_floors'], work=args.work - work.left)))
        return
    conditions = _read_scope(json.loads(args.conditions.read_bytes())) if args.conditions else ()
    seed = None
    if args.seed:
        earlier = json.loads(args.seed.read_bytes())
        if earlier.get('kind') == 'complete_disjoint_partition_v1':
            seed = [row['coordinates'] for row in earlier['blocks']]
        else:
            seed = seed_from_portfolio(earlier)
    result = search_partition(basis, work, seed=seed, branch_cases=conditions, objective=args.objective,
                              rounds=args.rounds, width=args.width, single_trials=args.single_trials,
                              cycle_trials=args.cycle_trials, bundle_trials=args.bundle_trials)
    if args.output:
        args.output.write_text(json.dumps(result, indent=2) + '\n')
    print(json.dumps({key: value for key, value in result.items() if key != 'blocks'}))


if __name__ == '__main__':
    main()
