"""Rebuild block-surplus constraints from named observations and proof receipts."""

import argparse
from dataclasses import dataclass
from functools import lru_cache
from itertools import combinations, product
import json
from pathlib import Path

from block_surplus import bridge_clauses, canonical, minimum_surplus
from connector_signatures import floor_networks
from exact_connectors import exact_connector_bound
from forced_block_bounds import ReplayLimit, Work, strengthen_block
from near_cutoff import NearCutoff, load_near_cutoff, pin, split_cells
from partition_search import replay_partition
from signature_case_proof import Network, crossing_genomes
from split_proof import bits, conflict


def read(path):
    return json.loads(Path(path).read_bytes())


def require(condition, explanation):
    if not condition:
        raise ValueError(explanation)


@dataclass(frozen=True)
class Archive:
    basis: NearCutoff
    floors: tuple[int, ...]
    split_clauses: tuple[tuple[tuple[int, int], ...], ...]
    control: dict
    pins: dict


def _connector_gains(receipt, connectors):
    if connectors is None:
        return [(int(index), row['before'], row['lower'], row['coordinates'])
                for index, row in receipt.get('exact_block_gains', {}).items()]
    require(not receipt.get('exact_block_gains'), 'two connector ledgers for one partition')
    return [(row['block'], row['before'], row['report']['lower'], row['coordinates'])
            for row in read(connectors)['measured'] if row['report']['lower'] > row['before']]


def load_archive(partition_path, surplus_path, connectors_path=None):
    """Reconstruct intrinsic floors and unrestricted archived split clauses."""
    partition = read(partition_path)
    packed = read(surplus_path)
    old = packed.get('surplus', packed)
    require(not any(old[k] for k in ('required', 'forbidden', 'signature_proofs', 'linked_proofs')),
            'archived surplus must use unrestricted original blocks and split cases')
    paths = [partition['inputs'][key]['path'] for key in ('receipt', 'source', 'source_splits')]
    original = load_near_cutoff(*paths, replay_work=300_000_000)
    basis = replay_partition(original, partition, Work(120_000_000))
    meter = Work(25_000_000)
    floors = []
    for block in basis.blocks:
        try:
            row = strengthen_block(block, (), (), (basis.universe,), meter,
                                   metric=True, shell_portfolio=True)
        except ReplayLimit:
            floors.append(block.lower)
        else:
            floors.append(max(block.lower, row['floor']))
    for index, before, lower, coordinates in _connector_gains(packed, connectors_path):
        require(0 <= index < len(floors) and lower > before, 'invalid connector gain')
        block = basis.blocks[index]
        require(floors[index] == before and list(block.coordinates) == coordinates,
                'connector gain uses a different original block')
        trial = exact_connector_bound(set(block.projected), len(coordinates), before, Work(85_000_000),
                                      cutoff_steps=lower-before, max_unseen=9, vertex_limit=30000)
        require(trial.lower == lower and len(trial.trials) == lower-before and
                all(case.complete and case.excluded for case in trial.trials),
                'connector gain failed replay')
        floors[index] = lower
    require(floors == old['original_floors'], 'intrinsic floors differ from the archive')

    @lru_cache(maxsize=16384)
    def price(index, cut, present):
        fixed, omitted = ((cut,), frozenset()) if present else ((), frozenset({cut}))
        return basis._bound_block(basis.blocks[index], fixed, omitted,
                                  split_cells(basis.universe, fixed), True)[0]

    clauses = list(bridge_clauses(basis, floors))
    for row in old['proofs']:
        terms = tuple(map(tuple, row['terms']))
        (a, first), (b, second) = terms
        left, right = int(row['left'], 16), int(row['right'], 16)
        require(0 <= a < len(floors) and 0 <= b < len(floors) and a != b and min(first, second) > 0,
                'invalid archived split debit')
        require(all(0 < cut < basis.universe and cut & ~basis.universe == 0 and
                    cut & basis.reference_bit == 0 for cut in (left, right)), 'invalid named cut')
        present = row['rule'] == 'opposite'
        require(left == right if present else row['rule'] == 'crossing' and conflict(left, right),
                'unproved archived split disjunction')
        require(price(a, left, False) >= floors[a]+first and price(b, right, present) >= floors[b]+second,
                'archived split debit failed replay')
        clauses.append(terms)
    clauses = canonical(clauses, len(floors))
    unit = [row for row in clauses if len(row) == 2 and max(value for _, value in row) == 1]
    control = minimum_surplus(floors, unit, work_limit=old['result']['work_limit'])
    require(control['lower'] == old['result']['lower'] and control['complete'] and
            control['lower'] <= basis.upper,
            'archived control requires a different surplus proof')
    pins = dict(partition=pin(partition_path), surplus=pin(surplus_path))
    return Archive(basis, tuple(floors), clauses, control, pins)


def allocations_for_block(basis, block):
    """Label each named observation by its projected genotype."""
    labels = [-1] * basis.universe.bit_count()
    for index, named in enumerate(block.projected.values()):
        for rank in bits(named):
            require(rank < len(labels) and labels[rank] == -1, 'overlapping projected observation groups')
            labels[rank] = index
    require(-1 not in labels, 'incomplete named projection')
    return tuple(labels)


def incidence_rank(left, right, left_count, right_count):
    """Cycle rank of the simple bipartite graph on named projected labels."""
    require(len(left) == len(right), 'projection observation count changed')
    parents = list(range(left_count + right_count))

    def find(vertex):
        while parents[vertex] != vertex:
            parents[vertex] = parents[parents[vertex]]
            vertex = parents[vertex]
        return vertex

    cycles = 0
    for a, b in set(zip(left, right)):
        require(0 <= a < left_count and 0 <= b < right_count, 'foreign projected label')
        origin, target = find(a), find(left_count + b)
        if origin == target:
            cycles += 1
        else:
            parents[origin] = target
    return cycles


def replay_ranks(basis, rows):
    """Reprice each named incidence claim on the same disjoint ownership."""
    labels = {}
    ranks = []
    for row in rows:
        left, right = row['blocks']
        require(0 <= left < right < len(basis.blocks), 'invalid incidence block pair')
        for i in (left, right):
            if i not in labels:
                labels[i] = allocations_for_block(basis, basis.blocks[i])
        a, b = basis.blocks[left], basis.blocks[right]
        rank = incidence_rank(labels[left], labels[right], len(a.projected), len(b.projected))
        require(rank == row['rank'] and rank > 0, 'projected incidence rank changed')
        ranks.append((left, right, rank))
    return tuple(ranks)


def find_ranks(basis, pair_cap):
    """Propose full cycle ranks on the pinned partition under a pair cap."""
    require(pair_cap >= 0, 'negative incidence pair cap')
    eligible = [block for block in basis.blocks
                if sum(tips.bit_count() > 1 for tips in block.projected.values()) >= 2]
    labels = {block.index: allocations_for_block(basis, block) for block in eligible}
    for examined, (left, right) in enumerate(combinations(eligible, 2)):
        if examined == pair_cap:
            break
        rank = incidence_rank(labels[left.index], labels[right.index],
                              len(left.projected), len(right.projected))
        if rank:
            yield left.index, right.index, rank


class NetworkClaims:
    """Replay only the completed graph cases that enter a structural proof."""

    def __init__(self, archive, panel, work=None):
        self.basis = archive.basis
        self.floors = archive.floors
        require(panel['kind'] == 'catalogue_and_genotype_incidence_surplus_v1' and
                panel['inputs'] == archive.pins and panel['observation_pins'] == self.basis.pins and
                panel['upper'] == self.basis.upper and panel['exact_floor_sum'] == sum(self.floors),
                'network claims use different pinned original observations or floors')
        self.notes = {note['block']: note for note in panel['catalogues'] if note['complete']}
        self.local_cap = panel['query_budget']['catalog_local']
        require(type(self.local_cap) is int and self.local_cap >= 0, 'invalid local catalogue allowance')
        self.work = Work(100_000_000) if work is None else work
        self.catalogue = lru_cache(maxsize=None)(self._catalogue)
        self.admits = lru_cache(maxsize=80000)(self._admits)

    def _catalogue(self, index):
        require(0 <= index < len(self.floors) and index in self.notes, 'missing completed floor catalogue')
        block = self.basis.blocks[index]
        note = self.notes[index]
        floor = self.floors[index]
        if note['reason'] == 'replayed_connected_bridges':
            require(floor+1 == len(block.projected) and bool(block.bridges),
                    'invalid single-family bridge proof')
            return (tuple(sorted(block.bridges)),), ()
        budget = Work(min(self.local_cap, self.work.left))
        checked = floor_networks(block.projected, len(block.coordinates), floor, budget,
                                 network_limit=2000, prefix_limit=60000)
        self.work.take(checked.work)
        require(checked.complete and len(checked.configurations) == note['configurations'] and
                [list(map(hex, rows)) for rows in checked.configurations] == note['graph_rows'],
                'complete floor configurations did not replay')
        graphs = []
        for connectors in checked.configurations:
            self.work.take((len(block.projected)+len(connectors))*len(block.coordinates))
            graph = Network(block.projected, connectors, len(block.coordinates), self.basis.universe)
            signature = graph.bridges(self.work)
            require(signature is not None, 'disconnected floor catalogue graph')
            graphs.append((graph, tuple(sorted(signature))))
        family = tuple(sorted({signature for _, signature in graphs}))
        require(len(family) == note['unique_families'], 'coherent bridge signatures changed')
        return family, tuple(graphs)

    def _admits(self, index, number, cut):
        return self.catalogue(index)[1][number][0].cut_possible(cut, self.work)

    def verify(self, row):
        terms = tuple(map(tuple, row['terms']))
        rule = row['rule']
        if rule == 'empty_catalog':
            ((index, debit),) = terms
            require(debit == 1 and not self.catalogue(index)[0], 'nonempty floor family')
            return terms
        (a, first), (b, second) = terms
        require(a != b and first == 1 and second > 0 and 0 <= b < len(self.floors),
                'invalid coherent network clause')
        if rule == 'required_bridge_or_repeat':
            family = self.catalogue(a)[0]
            require(family and len(family) == len(row['witness']), 'partial bridge witnesses')
            block = self.basis.blocks[b]
            for signature, (mask, reported) in zip(family, row['witness'], strict=True):
                cut = int(mask, 16)
                require(cut in signature, 'missing mandatory bridge witness')
                self.work.take(len(block.projected))
                lower = max(0, len(crossing_genomes(block.projected, cut))-1)
                if not lower and self.floors[b] == block.lower:
                    self.work.take(len(block.bridges))
                    lower = int(any(conflict(cut, bridge) for bridge in block.bridges))
                require(lower == reported and lower >= second, 'bridge debit failed replay')
            return terms
        require(rule == 'finite_required_cut_feasibility' and second == 1, 'unknown network proof rule')
        left, right = self.catalogue(a)[1], self.catalogue(b)[1]
        require(left and right, 'cut feasibility needs both complete graph families')
        for (i, (_, first)), (j, (_, second)) in product(enumerate(left), enumerate(right)):
            self.work.take(1+len(first)*len(second))
            if any(conflict(x, y) for x in first for y in second):
                continue
            require(not (all(self.admits(b, j, cut) for cut in first)
                         and all(self.admits(a, i, cut) for cut in second)),
                    'compatible exact-floor alternatives survive')
        return terms


def freeze(archive, panel, work, incidence_pairs=0):
    basis = archive.basis
    claims = NetworkClaims(archive, panel, work)
    ranks = replay_ranks(basis, panel['ranks'])
    if incidence_pairs:
        ranks = tuple(sorted(set(ranks).union(find_ranks(basis, incidence_pairs))))
    clauses = canonical((*archive.split_clauses, *(claims.verify(row) for row in panel['network_evidence'])),
                        len(basis.blocks))
    lower = archive.control['lower']
    return dict(kind='frozen_block_surplus_model_v1', dataset=panel['dataset'],
                pins=dict(source=basis.pins, **archive.pins), floors=archive.floors,
                coordinates=[block.coordinates for block in basis.blocks],
                intrinsic_floor=sum(archive.floors), checked_upper=basis.upper,
                incoming=lower, archived_baseline=lower, clauses=clauses, ranks=ranks)


def check_site_allocation(basis, model, weighted, receipt):
    """Check a proposed integer allocation on the frozen original-site model."""
    require(weighted['kind'] == 'weighted_original_columns_v1' and
            weighted['inputs'] == basis.pins and weighted['upper'] == basis.upper and
            receipt['kind'] == 'frozen_original_site_integer_allocation_v1' and
            receipt['dataset'] == model['dataset'] and receipt['checked_tree_upper'] == basis.upper and
            receipt['pins']['inputs'] == basis.pins,
            'joint allocation uses different pinned observations')
    singletons = {site: len(observations)-1 for site, observations in basis.columns.items()}
    excess = {}
    for key, value in receipt['site_excess'].items():
        site = int(key)
        require(str(site) == key and site in singletons and type(value) is int and value > 0,
                'invalid sparse original-site excess')
        excess[site] = value
    score = sum(singletons.values()) + sum(excess.values())
    require(score == receipt['allocation_score'], 'joint allocation score changed')
    block_excess = [
        sum(singletons[site]+excess.get(site, 0) for site in group)-floor
        for group, floor in zip(model['coordinates'], model['floors'], strict=True)
    ]
    require(block_excess == receipt['block_excess'] and min(block_excess, default=0) >= 0,
            'joint allocation violates intrinsic block floors')
    require(all(block_excess[i]+block_excess[j] >= rank for i, j, rank in model['ranks']),
            'joint allocation violates an incidence inequality')
    require(all(any(block_excess[i] >= threshold for i, threshold in clause) for clause in model['clauses']),
            'joint allocation violates a coherent network or split clause')
    for term in weighted['portfolio']:
        sites = term['sites']
        require(sites and len(sites) == len(set(sites)) and set(sites) <= singletons.keys(),
                'invalid weighted term domain')
        require(sum(singletons[s]+excess.get(s, 0) for s in sites) >= term['lower'],
                'joint allocation violates a weighted group')
    return score


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('partition', type=Path)
    parser.add_argument('surplus', type=Path)
    parser.add_argument('network', type=Path)
    parser.add_argument('--connectors', type=Path)
    parser.add_argument('--work', type=int, default=100_000_000)
    parser.add_argument('--incidence-pairs', type=int, default=0, help='extend the model with a bounded pair scan')
    result = parser.add_mutually_exclusive_group(required=True)
    result.add_argument('--output', type=Path)
    result.add_argument('--verify', type=Path, help='check the structural content of a frozen model')
    parser.add_argument('--weighted', type=Path, help='weighted portfolio for a joint allocation')
    parser.add_argument('--allocation', type=Path, help='verify a feasible original-site integer proposal')
    args = parser.parse_args()
    if args.work <= 0 or args.incidence_pairs < 0:
        parser.error('invalid work or pair allowance')
    if bool(args.weighted) != bool(args.allocation):
        parser.error('supply both --weighted and --allocation')
    archive = load_archive(args.partition, args.surplus, args.connectors)
    expected = read(args.verify) if args.verify else None
    incidence_pairs = expected.get('incidence_pairs', 0) if expected is not None else args.incidence_pairs
    if args.verify and args.incidence_pairs and args.incidence_pairs != incidence_pairs:
        parser.error('the incidence allowance must match the saved model')
    model = freeze(archive, read(args.network), Work(args.work), incidence_pairs)
    if incidence_pairs:
        model['incidence_pairs'] = incidence_pairs
    model['pins']['structural_panel'] = pin(args.network)
    candidate = json.loads(json.dumps(model))
    if args.verify:
        require(all(expected[k] == v for k, v in candidate.items() if k not in ('incoming', 'pins')) and
                all(expected['pins'][k] == v for k, v in candidate['pins'].items()),
                'frozen model differs from checked structural claims')
    else:
        args.output.write_text(json.dumps(candidate, indent=2, sort_keys=True)+'\n')
    result = dict(verified=True, blocks=len(model['floors']), ranks=len(model['ranks']),
                  clauses=len(model['clauses']), archived_baseline=model['archived_baseline'])
    if args.allocation:
        allocation = read(args.allocation)
        require(allocation['pins']['weighted'] == pin(args.weighted) and
                (args.verify is None or allocation['pins']['integer'] == pin(args.verify)),
                'joint allocation uses a different frozen portfolio')
        result['modeled_allocation_score'] = check_site_allocation(archive.basis, model, read(args.weighted), allocation)
    print(json.dumps(result))


if __name__ == '__main__':
    main()
