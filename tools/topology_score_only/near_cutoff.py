"""Original-column lower bounds for split cases near an inclusive cutoff."""

import argparse
from array import array
from collections import Counter, defaultdict
from csv import DictReader
from dataclasses import dataclass
from functools import lru_cache
from hashlib import sha256
import json
from pathlib import Path
import sys

from split_proof import Cover, bits, conflict, mandatory_bridges


@dataclass(frozen=True)
class Block:
    index: int
    coordinates: tuple
    lower: int
    projected: dict
    reference_genome: int
    bridges: frozenset
    binary: tuple


def pin(path):
    path = Path(path).resolve()
    return dict(path=str(path), sha256=sha256(path.read_bytes()).hexdigest())


def hamming(first, second):
    difference = first ^ second
    return ((difference | difference >> 1) & 0x5555555555555555).bit_count()


def split_cells(universe, required):
    cells = [universe]
    for split in required:
        cells = [piece for cell in cells for piece in (cell & split, cell & ~split) if piece]
    return tuple(cells)


class NearCutoff:
    def __init__(self, blocks, columns, reference_bit, candidates, upper, source_pins, original_floor,
                 contact_work=2_000, cover_states=500_000):
        self.blocks = tuple(blocks)
        self.columns = columns
        self.reference_bit = reference_bit
        self.full = reference_bit - 1
        self.universe = (reference_bit << 1) - 1
        self.candidates = tuple(sorted(candidates))
        self.upper = upper
        self.pins = source_pins
        self.original_floor = original_floor
        self.contact_work = contact_work
        self.contact_calls = 0
        self.cover_work = 0
        self.cover_capped = 0
        self.base = sum(block.lower for block in self.blocks)
        self.all_blocks = (1 << len(self.blocks)) - 1
        by_split = defaultdict(int)
        for block in self.blocks:
            for split in block.bridges:
                by_split[split] |= 1 << block.index
        edges = [0] * len(self.blocks)
        split_masks = tuple(by_split)
        for left, right in ((left, right) for i, left in enumerate(split_masks) for right in split_masks[:i]):
            if not conflict(left, right):
                continue
            a, b = by_split[left], by_split[right]
            assert not a & b
            for vertex in bits(a):
                edges[vertex] |= b
            for vertex in bits(b):
                edges[vertex] |= a
        self.cover = Cover(edges, cover_states)
        self.unconditional = max(original_floor, self.base + self.cover.lower(self.all_blocks)[0])
        self.contacts = lru_cache(maxsize=32_768)(self._connector_floor)

    def _connector_floor(self, genomes, shifts):
        from replay import ReplayLimit, Work
        from replay_multiblock import contact_index, cover_possible

        self.contact_calls += 1
        if len(genomes) <= 1:
            return (0, len(genomes), 0)
        pending = set(genomes)
        claimed = set(pending)
        neighborhood = defaultdict(int)
        components = 0
        while pending:
            reached = [min(pending)]
            pending.remove(reached[0])
            component = 1 << components
            for row in reached:
                for shift in shifts:
                    for delta in (1, 2, 3):
                        adjacent = row ^ (delta << shift)
                        if adjacent in pending:
                            pending.remove(adjacent)
                            reached.append(adjacent)
                        elif adjacent not in claimed:
                            neighborhood[adjacent] |= component
            components += 1
        if components == 1:
            return (len(genomes) - 1, 1, 0)
        contacts = set(neighborhood.values())
        capacity = max(map(int.bit_count, contacts))
        minimum = (components + capacity - 1) // capacity
        incidence = [0] * components
        for row in contacts:
            for index in bits(row):
                incidence[index] |= row
        packing = blocked = 0
        for index in sorted(range(components), key=lambda at: (incidence[at].bit_count(), at)):
            if not blocked & (1 << index):
                packing += 1
                blocked |= incidence[index]
        minimum = max(minimum, packing)
        meter = Work(self.contact_work)
        if minimum < components and components <= 18:
            try:
                indexed = contact_index(contacts, components, meter)
                while minimum < components and not cover_possible(indexed, minimum, meter):
                    minimum += 1
            except ReplayLimit:
                self.cover_capped += 1
        self.cover_work += self.contact_work - meter.left
        return (len(genomes) + minimum - 1, components, minimum)

    def _bound_block(self, block, required, disallowed, cells, deep):
        bridge = any(split in disallowed or any(conflict(split, forced) for forced in required)
                     for split in block.bridges)
        removed = count = 0
        for _, split, offset in block.binary:
            if split in disallowed or any(conflict(split, forced) for forced in required):
                removed |= offset
                count += 1
        lower = block.lower + bridge
        if not required and not removed:
            return lower, 0, 0
        projected = block.projected
        if removed:
            if required:
                # This uses the whole original block. It is an alternative
                # to the separated binary debit and residual projection.
                lower = max(lower, sum(sum(bool(group & cell) for group in projected.values()) - 1
                                       for cell in cells))
            projected = defaultdict(int)
            for genome, tips in block.projected.items():
                projected[genome & ~removed] |= tips
        floor = len(projected) - 1
        sides = [tuple(genome for genome, tips in projected.items() if tips & cell) for cell in cells]
        floor = max(floor, sum(len(side) - 1 for side in sides))
        if len(sides) == 2:
            a, b = sides
            distinct = len(a) + len(b) - 2
            # A walk from each cut endpoint to the first terminal on its
            # side can use only vertices beyond that side's distinct bound.
            if distinct + len(block.coordinates) > max(floor, lower - 2 * count):
                if set(a).isdisjoint(b):
                    distance = min(hamming(x, y) for x in a for y in b) if deep else 1
                    floor = max(floor, distinct + distance)
        connector = 0
        if deep:
            shifts = tuple(2 * i for i in range(len(block.coordinates)) if not removed & (3 << (2 * i)))
            if removed:
                connector = self.contacts(tuple(sorted(projected)), shifts)[0]
            if len(sides) > 1:
                connector = max(connector, sum(self.contacts(tuple(sorted(side)), shifts)[0] for side in sides))
            floor = max(floor, connector)
        # A removed binary coordinate and its residual block are disjoint.
        return max(lower, 2 * count + floor), count, connector

    def floor(self, required=(), forbidden=(), deep=False, *, strengthen=None, detail=False):
        """Seal a floor for the whole original basis under explicit split constraints."""
        required = tuple(sorted(set(required)))
        forbidden = tuple(sorted(set(forbidden)))
        if any(split & ~self.full or not 1 < split.bit_count() < self.full.bit_count()
               for split in (*required, *forbidden)):
            raise ValueError('invalid named split in proof case')
        disallowed = frozenset(forbidden)
        if any(split in disallowed or any(conflict(split, other) for other in required[:i])
               for i, split in enumerate(required)):
            return dict(lower=self.upper + 1, contradiction=True, extra=0, cover=0, cover_exact=True, cells=0)
        cells = split_cells(self.universe, required)
        details = []
        extra = paid = 0
        for block in self.blocks:
            lower, removed, connectors = self._bound_block(block, required, disallowed, cells, deep)
            if strengthen is not None:
                alternate = strengthen(block, required, forbidden, cells)
                if alternate is not None:
                    lower = max(lower, alternate)
            if lower > block.lower:
                extra += lower - block.lower
                paid |= 1 << block.index
                if detail:
                    details.append(dict(block=block.index, lower=lower, base=block.lower,
                                        removed_binary_columns=removed, residual_connector_floor=connectors))
        residual, exactly = self.cover.lower(self.all_blocks ^ paid)
        report = dict(lower=max(self.unconditional, self.base + extra + residual), contradiction=False,
                      extra=extra, cover=residual, cover_exact=exactly, cells=len(cells), paid=len(list(bits(paid))))
        if detail:
            report.update(blocks=details, required=list(map(hex, required)), forbidden=list(map(hex, forbidden)))
        return report

    def assess(self, mask, required=(), forbidden=(), deep=False, *, strengthen=None, detail=False):
        """Check both exhaustive alternatives of an individual split."""
        present = self.floor((*required, mask), forbidden, deep, strengthen=strengthen, detail=detail)
        omitted = self.floor(required, (*forbidden, mask), deep, strengthen=strengthen, detail=detail)
        return dict(split=hex(mask), present=present, omitted=omitted, lower=min(present['lower'], omitted['lower']))


def load_near_cutoff(receipt_path, source_path, source_splits_path, *, replay_dir=None,
                     replay_work=80_000_000, contact_work=2_000, cover_states=500_000):
    """Rebuild each original block from a checked Source derivation and receipt."""
    if replay_dir is None:
        replay_dir = Path(__file__).resolve().parents[2] / 'tests/topology_certify'
    if str(replay_dir) not in sys.path:
        sys.path.insert(0, str(replay_dir))
    from repl import bound, check_identity, receipt, require
    from replay import Work, native, parse_tree, sparse_score
    from replay_multiblock import Projection, verify_multiblock

    pins = dict(receipt=pin(receipt_path), source=pin(source_path), source_splits=pin(source_splits_path))
    header, rows = receipt(Path(receipt_path).read_text())
    graph = native(Path(source_path))
    require(header['incumbent'] == 'source', 'near-cutoff proof requires a checked Source incumbent')
    selected = parse_tree(graph, rows['topology_certify_choice'], header['source_sha256'])
    observations = selected[0]
    check_identity(header, observations, graph.reference, graph.reference_id)
    work = Work(replay_work)
    upper, ua = sparse_score(graph, selected, work)
    require((upper, ua) == (header['upper_bound'], header['actual_ua']), 'Source attainment scores changed')
    reference = graph.reference.upper()
    names = sorted(observations)
    active = bound['original_partitions']({name: observations[name] for name in names}, reference)
    proved = verify_multiblock(header, rows, observations, reference, active, work)
    require(proved == header['multiblock_lower'], 'disjoint block replay differs from saved lower')
    reference_bit = 1 << len(names)
    universe = (reference_bit << 1) - 1
    columns = {site: tuple(states) for site, states in active.items()}
    coordinates = defaultdict(list)
    for row in rows['topology_certify_count_site']:
        coordinates[row['block']].append(row['site'])
    covered = {site for part in coordinates.values() for site in part}
    deviations = {site: array('Q') for site in covered}
    for rank, name in enumerate(names):
        for site, state in observations[name]:
            if site in deviations:
                deviations[site].append((rank << 2) | (state.bit_length() - 1))

    def binary_columns(sites):
        terms = []
        for index, site in enumerate(sites):
            states = columns.get(site, ())
            if len(states) != 2:
                continue
            split = next(state for state in states if not state & reference_bit)
            if 1 < split.bit_count() < len(names):
                terms.append((site, split, 3 << (2 * index)))
        return tuple(terms)

    blocks = []
    for row in rows['topology_certify_count_block']:
        ordinal = row['ordinal']
        sites = tuple(coordinates[ordinal])
        projection = Projection(len(names), deviations, reference, sites, work)
        masks = defaultdict(int)
        for rank, genome in enumerate(projection.genomes):
            masks[genome] |= 1 << rank
        bridges = mandatory_bridges(masks, universe, reference_bit) if row['components'] == 1 else set()
        blocks.append(Block(ordinal, sites, row['lower'], dict(masks), projection.genomes[-1],
                            frozenset(bridges), binary_columns(sites)))
    for site in sorted(set(columns) - covered):
        # Leave uncovered columns as independent original-coordinate blocks.
        # Their observed alleles, including the reference, determine the floor.
        genotype = b'ACGT'.index(reference[site - 1])
        nonreference = [state for state in columns[site] if not state & reference_bit]
        ref_group = next(state for state in columns[site] if state & reference_bit)
        masks = {genotype: ref_group}
        for group in nonreference:
            lowest = group & -group
            observed = next(value for at, value in observations[names[lowest.bit_length() - 1]] if at == site)
            masks[observed.bit_length() - 1] = group
        binary = binary_columns((site,))
        bridges = frozenset(term[1] for term in binary)
        blocks.append(Block(len(blocks), (site,), len(masks) - 1, masks, genotype, bridges, binary))
    with Path(source_splits_path).open() as stream:
        candidates = {int(row['clade_mask'], 16) for row in DictReader(stream, delimiter='\t')}
    candidates.update(split for block in blocks for split in block.bridges)
    candidates.update(split for block in blocks for _, split, _ in block.binary)
    require(all(1 < split.bit_count() < len(names) and not split & ~(reference_bit - 1) for split in candidates),
            'Source split proposal lies outside the pinned basis')
    basis = NearCutoff(blocks, columns, reference_bit, candidates, upper, pins, proved,
                       contact_work=contact_work, cover_states=cover_states)
    basis.replay_work = replay_work - work.left
    basis.observations_sha256 = header['observations_sha256']
    basis.reference_sha256 = header['reference_sha256']
    return basis


def prove_target(basis, target=10_741, *, hints=None, near=20, rounds=2, tie_limit=32, strengthen=None):
    """Use only completed branch exclusions to propagate at this target."""
    if not 0 <= target < basis.upper or min(near, rounds, tie_limit) < 0:
        raise ValueError('invalid proof target or allowance')
    hints = hints or {}
    starting = basis.floor(strengthen=strengthen, detail=True)
    unconditional = starting['lower']
    if unconditional > target:
        return dict(target=target, upper=basis.upper, excluded=True, excluded_through=target,
                    unconditional_lower=unconditional, unrestricted_lower=unconditional,
                    required=[], forbidden=[], omission_ties=[], omission_ties_available=0,
                    checked={}, attempts=[], initial_joint=starting, stages=[], final_joint=starting)
    required = set()
    forbidden = set()
    attempts = []
    checked = Counter()

    def test(mask, branch, *, deep=False, under_assumptions=False):
        req = required if under_assumptions else ()
        ban = forbidden if under_assumptions else ()
        if branch == 'present':
            proof = basis.floor((*req, mask), ban, deep, strengthen=strengthen)
        else:
            proof = basis.floor(req, (*ban, mask), deep, strengthen=strengthen)
        checked['deep' if deep else 'shallow'] += 1
        row = dict(mask=hex(mask), branch=branch, proof=proof, deep=deep,
                   under_assumptions=under_assumptions, excluded=proof['lower'] > target)
        if under_assumptions:
            scope = [list(map(hex, sorted(req))), list(map(hex, sorted(ban)))]
            row['assumptions'] = scope
            row['assumptions_sha256'] = sha256(json.dumps(scope, separators=(',', ':')).encode('ascii')).hexdigest()
        if deep or row['excluded']:
            attempts.append(row)
        return row['excluded']

    def admit(mask, branch):
        if branch == 'present':
            forbidden.add(mask)
        else:
            required.add(mask)

    for mask in basis.candidates:
        hint = hints.get(mask)
        if hint is None and hints:
            continue
        for branch in ('omitted', 'present'):
            if hint is None or hint[branch] > target:
                if test(mask, branch):
                    admit(mask, branch)

    # Resolve exact ties in omission before other near-frontier candidates.
    # Saved trials order work only. Every bound above and below is computed.
    ranked_ties = sorted((mask for mask in basis.candidates if hints.get(mask, {}).get('omitted') == target),
                         key=lambda mask: (-hints[mask]['present'], mask.bit_count(), mask))
    omission_ties = ranked_ties[:tie_limit]
    for mask in omission_ties:
        if test(mask, 'omitted', deep=True):
            admit(mask, 'omitted')
    separate = []
    candidates = set(basis.candidates)
    for branch in ('omitted', 'present'):
        ranking = sorted((target - hint[branch], mask) for mask, hint in hints.items()
                         if mask in candidates and hint[branch] <= target
                         and (branch != 'omitted' or hints[mask]['omitted'] != target))
        separate.extend((mask, branch) for _, mask in ranking[:near])
    for mask, branch in separate:
        if test(mask, branch, deep=True):
            admit(mask, branch)

    initial_joint = basis.floor(required, forbidden, strengthen=strengthen, detail=True)
    joint = initial_joint
    stages = []
    propagation = [(mask, 'omitted') for mask in omission_ties] + separate
    for _ in range(rounds):
        if joint['lower'] > target:
            break
        joint = basis.floor(required, forbidden, True, strengthen=strengthen, detail=True)
        stage = dict(joint=joint, required=len(required), forbidden=len(forbidden), derived=0)
        stages.append(stage)
        if joint['lower'] > target:
            break
        for mask, branch in propagation:
            if mask in required or mask in forbidden:
                continue
            if test(mask, branch, deep=True, under_assumptions=True):
                other = 'present' if branch == 'omitted' else 'omitted'
                impossible = test(mask, other, deep=True, under_assumptions=True)
                admit(mask, branch)
                stage['derived'] += 1
                if impossible:
                    admit(mask, other)
                    break
        if not stage['derived']:
            break
        joint = basis.floor(required, forbidden, True, strengthen=strengthen, detail=True)
    return dict(target=target, upper=basis.upper, excluded=joint['lower'] > target,
                excluded_through=target if joint['lower'] > target else None,
                unconditional_lower=unconditional,
                unrestricted_lower=max(unconditional, target + 1 if joint['lower'] > target else 0),
                required=list(map(hex, sorted(required))), forbidden=list(map(hex, sorted(forbidden))),
                omission_ties=list(map(hex, omission_ties)), omission_ties_available=len(ranked_ties),
                checked=dict(checked), attempts=attempts,
                initial_joint=initial_joint, stages=stages, final_joint=joint)


def replay_target(basis, trial, *, strengthen=None):
    """Rebuild each sealed implication from a subset of prior verified cuts."""
    target = trial['target']
    required = set()
    forbidden = set()
    for row in trial['attempts']:
        scope = row.get('assumptions', [[], []])
        if row['under_assumptions']:
            pin_scope = sha256(json.dumps(scope, separators=(',', ':')).encode('ascii')).hexdigest()
            if row['assumptions_sha256'] != pin_scope:
                raise ValueError('recorded implication changed its assumption scope')
        elif scope != [[], []]:
            raise ValueError('unconditional implication claims assumptions')
        req, ban = (set(int(mask, 16) for mask in family) for family in scope)
        if not req <= required or not ban <= forbidden:
            raise ValueError('implication assumes a split before it was proved')
        mask = int(row['mask'], 16)
        if row['branch'] == 'present':
            req.add(mask)
            inferred = forbidden
        elif row['branch'] == 'omitted':
            ban.add(mask)
            inferred = required
        else:
            raise ValueError('unknown exclusive split branch')
        proof = basis.floor(req, ban, row['deep'], strengthen=strengthen)
        if row['proof'] != proof or row['excluded'] != (proof['lower'] > target):
            raise ValueError('recomputed split case differs from the saved proof')
        if proof['lower'] > target:
            inferred.add(mask)
    if trial['required'] != list(map(hex, sorted(required))) or trial['forbidden'] != list(map(hex, sorted(forbidden))):
        raise ValueError('recorded joint scope differs from the considered implications')
    final = trial['final_joint']
    # A shallow joint completion may have sealed the target before any
    # deep joint stage was required.
    proof = basis.floor(required, forbidden, bool(trial['stages']), strengthen=strengthen, detail=True)
    if final != proof or trial['excluded'] != (proof['lower'] > target):
        raise ValueError('recomputed joint floor differs from the saved proof')
    unconditional = basis.floor(strengthen=strengthen)['lower']
    if trial.get('unconditional_lower', unconditional) != unconditional or (
            trial['unrestricted_lower'] != max(unconditional, target + 1 if trial['excluded'] else 0)):
        raise ValueError('global floor differs from the completed target exclusion')
    return proof


def metric_block_floors(basis, work_limit, *, shell_portfolio=False):
    """Independently strengthen the same original disjoint blocks before branching."""
    from replay import ReplayLimit, Work
    from forced_block_bounds import strengthen_block

    work = Work(work_limit)
    strengths = []
    try:
        for block in basis.blocks:
            proof = strengthen_block(block, (), (), (basis.universe,), work, metric=True,
                                     shell_portfolio=shell_portfolio)
            strengths.append(dict(block=block.index, lower=max(block.lower, proof['floor']), method=proof['kind']))
    except ReplayLimit:
        pass
    return dict(blocks=strengths, complete=len(strengths) == len(basis.blocks),
                work_limit=work_limit, work=work_limit - work.left)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('receipt', type=Path)
    parser.add_argument('source', type=Path)
    parser.add_argument('source_splits', type=Path)
    parser.add_argument('--hints', type=Path, help='earlier split trials to guide replay order')
    parser.add_argument('--target', type=int, default=10_741)
    parser.add_argument('--targets', type=int, default=1)
    parser.add_argument('--near', type=int, default=20, help='near-cutoff proposals per split direction')
    parser.add_argument('--rounds', type=int, default=2)
    parser.add_argument('--tie-limit', type=int, default=32, help='maximum omission proposals tied at the cutoff')
    parser.add_argument('--contact-work', type=int, default=2_000)
    parser.add_argument('--metric-work', type=int, default=0, help='verify stronger unrestricted original-block floors')
    parser.add_argument('--shell-portfolio', action='store_true', help='try independent shell packing orders on each block')
    parser.add_argument('--hint-offset', type=int, default=0, help='shift old hints for ordering only')
    parser.add_argument('--output', type=Path)
    parser.add_argument('--verify', type=Path, help='replay recorded split implications and final joint floor')
    args = parser.parse_args()
    if min(args.contact_work, args.metric_work, args.near, args.rounds, args.tie_limit) < 0 or args.targets < 1:
        parser.error('invalid contact, metric, or case allowance')
    basis = load_near_cutoff(args.receipt, args.source, args.source_splits, contact_work=args.contact_work)
    metric = metric_block_floors(basis, args.metric_work, shell_portfolio=args.shell_portfolio) if args.metric_work else None
    static = {} if metric is None else {row['block']: row['lower'] for row in metric['blocks']}

    def strengthen(block, _required, _forbidden, _cells):
        return static.get(block.index)

    if args.verify:
        recorded = json.loads(args.verify.read_bytes())
        if recorded['inputs'] != basis.pins or recorded['contact_work'] != args.contact_work:
            parser.error('proof receipt uses another input or cover allowance')
        if recorded.get('metric') != metric or recorded.get('shell_portfolio', False) != args.shell_portfolio:
            parser.error('recomputed original-block metric ledger differs')
        for trial in recorded['targets']:
            proof = replay_target(basis, trial, strengthen=strengthen if metric else None)
            print(json.dumps(dict(target=trial['target'], excluded=trial['excluded'], joint=proof['lower'], verified=True)))
        return
    hints = None
    if args.hints:
        prior = json.loads(args.hints.read_bytes())
        if prior['receipt_sha256'] != basis.pins['receipt']['sha256']:
            parser.error('split proposal hints use another original receipt')
        hints = {int(row['split'], 16): dict(omitted=row['absent'] + args.hint_offset,
                                         present=row['present'] + args.hint_offset)
                 for row in prior['trials']}
    targets = []
    for target in range(args.target, min(basis.upper, args.target + args.targets)):
        trial = prove_target(basis, target, hints=hints, near=args.near, rounds=args.rounds,
                             tie_limit=args.tie_limit, strengthen=strengthen if metric else None)
        targets.append(trial)
        if not trial['excluded']:
            break
    result = dict(inputs=basis.pins, hints=pin(args.hints) if args.hints else None,
                  hint_offset=args.hint_offset, metric=metric, shell_portfolio=args.shell_portfolio,
                  unrestricted_lower=max([basis.floor(strengthen=strengthen if metric else None)['lower'],
                                          *(trial['unrestricted_lower'] for trial in targets)]),
                  observations_sha256=basis.observations_sha256, reference_sha256=basis.reference_sha256,
                  original_floor=basis.original_floor, cover_floor=basis.unconditional,
                  base_floor=basis.base, candidates=len(basis.candidates), blocks=len(basis.blocks),
                  upper=basis.upper, targets=targets, replay_work=basis.replay_work,
                  contact_work=args.contact_work, contact_calls=basis.contact_calls,
                  contact_cover_work=basis.cover_work, contact_cover_capped=basis.cover_capped,
                  residual_cover_states=basis.cover.states)
    text = json.dumps(result, indent=2) + '\n'
    if args.output:
        args.output.write_text(text)
    print(json.dumps({key: value for key, value in result.items() if key not in ('targets', 'metric')}))
    for trial in targets:
        print(json.dumps({key: trial[key] for key in ('target', 'excluded', 'unrestricted_lower', 'checked')}))


if __name__ == '__main__':
    main()
