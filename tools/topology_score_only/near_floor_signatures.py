"""Bound a projected block using named cuts and low-cost genotype graphs.

Each family keeps the same projected graph across the required-cut checks.
Those checks may choose different spanning trees or named attachments for
different cuts. A retained graph leaves the case open. Only a complete
exclusion raises the scoped floor.
"""

from collections import Counter
from itertools import product

from block_surplus import bridge_signature
from connector_signatures import contact_requirements, floor_networks
from exact_connectors import (ConnectorTrial, VertexLimit, axes_for, contracted_graph,
                              cutoff_catalog, neighbors, observed_components)
from replay import ReplayLimit, Work
from signature_case_proof import Network
from split_proof import bits, conflict


class ExactFloorChecker:
    """Prepare one complete exact-floor family from a checked original block."""

    def __init__(self, block, universe, *, catalog_work=2_000_000, floor=None):
        self.coordinates = tuple(block.coordinates)
        self.projected = dict(block.projected)
        self.universe = universe
        width = len(self.coordinates)
        floor = block.lower if floor is None else floor
        if (not 1 <= width <= 32 or len(set(self.coordinates)) != width or
                any(type(site) is not int or site <= 0 for site in self.coordinates)):
            raise ValueError('invalid original-coordinate ownership')
        if type(floor) is not int or floor < block.lower or catalog_work < 0:
            raise ValueError('invalid certified floor or catalogue allowance')
        named = 0
        for tips in self.projected.values():
            if tips <= 0 or tips & named:
                raise ValueError('repeated or invalid projected observations')
            named |= tips
        if named != universe or not universe or universe & (universe + 1):
            raise ValueError('projection does not cover the fixed-reference named domain')
        meter = Work(catalog_work)
        self.catalog = floor_networks(self.projected, width, floor, meter)
        self.floor = floor
        self.networks = []
        self.complete = self.catalog.complete
        self.sealed = []
        try:
            if self.complete:
                for connectors in self.catalog.configurations:
                    meter.take((len(self.projected) + len(connectors)) * width)
                    graph = Network(self.projected, connectors, width, universe)
                    bridges = graph.bridges(meter)
                    if bridges is None:
                        raise ValueError('disconnected exact floor signature')
                    self.networks.append((graph, bridges))
        except ReplayLimit:
            self.complete = False
        self.work = catalog_work - meter.left
        self.cut_cache = {}

    def check_block(self, block, universe):
        if (tuple(block.coordinates) != self.coordinates or block.projected != self.projected or
                universe != self.universe or block.lower > self.floor):
            raise ValueError('connector family cannot be reused on another projection')

    def _checked_scope(self, required, forbidden):
        required, forbidden = frozenset(required), frozenset(forbidden)
        reference = 1 << (self.universe.bit_length() - 1)
        if any(type(mask) is not int or not 1 < mask < reference - 1 or mask.bit_count() < 2
               for mask in required | forbidden):
            raise ValueError('invalid named split in connector scope')
        return required, forbidden

    def certificate(self, required, forbidden, work=None):
        required, forbidden = self._checked_scope(required, forbidden)
        meter = Work(2_000_000) if work is None else work
        start = meter.left
        detail = []
        if not self.complete:
            return dict(complete=False, excluded=False, floor=self.floor, cases=[], work=0)
        try:
            retained = []
            ordered_required = tuple(sorted(required))
            for i, (network, bridges) in enumerate(self.networks):
                meter.take(1 + len(bridges) * (1 + len(ordered_required)))
                absent = sorted(bridges & forbidden)
                crossing = next(((a, b) for a in sorted(bridges) for b in ordered_required if conflict(a, b)), None)
                if absent:
                    detail.append(dict(index=i, reason='forbidden_bridge', witness=hex(absent[0])))
                elif crossing:
                    detail.append(dict(index=i, reason='crossing_bridge', witness=list(map(hex,crossing))))
                else:
                    excluded = None
                    for split in ordered_required:
                        key = i, split
                        allowed = self.cut_cache.get(key)
                        if allowed is None:
                            allowed = network.cut_possible(split, meter)
                            if len(self.cut_cache) < 20_000:
                                self.cut_cache[key] = allowed
                        if not allowed:
                            excluded = split
                            break
                    if excluded:
                        detail.append(dict(index=i, reason='required_cut_unavailable', witness=hex(excluded)))
                    else:
                        retained.append(i)
            if not retained and len(self.sealed) < 256:
                self.sealed.append((required, forbidden))
            return dict(complete=True, excluded=not retained, floor=self.floor + int(not retained),
                        cases=detail, retained=retained, work=start - meter.left)
        except ReplayLimit:
            return dict(complete=False, excluded=False, floor=self.floor, cases=detail, work=start - meter.left)

    def price(self, required, forbidden, work=None):
        required, forbidden = self._checked_scope(required, forbidden)
        if any(must <= required and ban <= forbidden for must, ban in self.sealed):
            return self.floor + 1
        return self.certificate(required, forbidden, work)['floor']
class _RepeatedNetwork(Network):
    def __init__(self, network, repeated):
        self.genomes = (*network.genomes, network.genomes[repeated])
        self.groups = (*network.groups, 0)
        self.universe = network.universe
        self.reference_bit = network.reference_bit
        self.repeated = repeated
        self.twin = len(network.genomes)
        self.copies = (1 << self.repeated) | (1 << self.twin)
        self.unknown = network.unknown | (1 << self.twin)
        attached = network.edges[repeated]
        self.edges = (*(edge | ((attached >> i & 1) << self.twin) for i, edge in enumerate(network.edges)), attached)

    def bridges(self, work):
        return bridge_signature(self.edges, self.groups, self.reference_bit, work, self.copies)

    def cut_possible(self, split, work):
        # Either occurrence can host the named tips of one side. Moving
        # names among occurrences already on the same side cannot change
        # the cut. In particular both sides may use the same zero junction.
        names = self.groups[self.repeated]
        if not names:
            return super().cut_possible(split, work)
        left, right = names & split, names & ~split
        left_choices = (self.repeated, self.twin) if left else (None,)
        right_choices = (self.repeated, self.twin) if right else (None,)
        original_groups, original_unknown = self.groups, self.unknown
        try:
            for left_at, right_at in product(left_choices, right_choices):
                groups = list(original_groups)
                groups[self.repeated] = groups[self.twin] = 0
                if left_at is not None:
                    groups[left_at] |= left
                if right_at is not None:
                    groups[right_at] |= right
                unlabelled = sum(1 << node for node in (self.repeated, self.twin) if not groups[node])
                self.groups = tuple(groups)
                self.unknown = (original_unknown & ~self.copies) | unlabelled
                if super().cut_possible(split, work):
                    return True
            return False
        finally:
            self.groups, self.unknown = original_groups, original_unknown


def _rejection(graph, bridges, required, forbidden, work):
    work.take(1 + len(bridges) * (1 + len(required)))
    if bridges & forbidden:
        return 'forbidden_bridge'
    if any(conflict(a, b) for a in bridges for b in required):
        return 'crossing_bridge'
    for split in required:
        if not graph.cut_possible(split, work):
            return f'missing_cut:{split:#x}'
    return None


def distinct_candidates(observed, archives, width, budget, work, vertex_limit):
    axes = axes_for(observed, width, work)
    groups, owner = observed_components(observed, axes, work)
    trial = ConnectorTrial(budget)
    rows = set(cutoff_catalog(observed, groups, axes, vertex_limit, trial, work))
    # Equal-cost forest exchange can make a latent leaf at floor+1. If so
    # exactly one leaf can be pruned, leaving a floor graph. Add its possible
    # neighbours so this proof also preserves the pruned genotype label.
    support = set(observed)
    for choice in archives:
        work.take(len(choice))
        support.update(choice)
    for row in sorted(support):
        for peer in neighbors(row, axes, work):
            if peer not in observed:
                rows.add(peer)
                if len(rows) > vertex_limit:
                    raise VertexLimit
    rows = tuple(sorted(rows))
    graph = contracted_graph(owner, rows, axes, len(groups), trial, work)
    return rows, graph, len(groups)


def enumerate_distinct(rows, graph, components, budget, work, check, counts):
    ports, links, contacts, masks, minimum = contact_requirements(rows, graph, components, work)
    all_components = (1 << components) - 1
    root = min(range(components), key=lambda i: (ports[i].bit_count(), i))
    words = (len(rows) + 63) // 64
    memo = {}

    def visit(selected, selected_bits, reached, frontier, omitted):
        work.take(1 + words)
        counts['prefixes'] += 1
        remaining = budget - len(selected)
        missing = all_components ^ reached
        if not remaining:
            if not missing:
                return check(tuple(sorted(rows[i] for i in selected)))
            return None
        # A feasible floor-level prefix may connect all terminals early.
        # Continue growing it to represent a possible near-floor graph.
        if minimum[missing] > remaining:
            return None
        key = missing, remaining
        if key not in memo:
            work.take(len(masks) * (1 + words))
            memo[key] = sum(choices for contact, choices in masks.items()
                            if minimum[missing & ~contact] < remaining)
        for index in bits(frontier & memo[key]):
            work.take(1 + words)
            bit = 1 << index
            touched = contacts[index]
            expanded = links[index]
            for terminal in bits(touched & missing):
                expanded |= ports[terminal]
            new_selected = selected_bits | bit
            frontier ^= bit
            outcome = visit((*selected, index), new_selected, reached | touched,
                            (expanded | frontier) & ~(new_selected | omitted), omitted)
            if outcome is not None:
                return outcome
            omitted |= bit
        return None

    return visit((), 0, 1 << root, ports[root], 0)


def check_plus_one(block, universe, checker, required, forbidden, work, *, vertex_limit=30000):
    """Test the checked intrinsic floor and one further projected change.

    After unit subdivision and zero-edge contraction, spend the one extra
    unit on either a repeated occurrence or an additional distinct genome.
    Identifying the single repeat gives an intrinsic-floor graph. With no
    repeat the enlarged distinct catalogue covers every graph. The bounds
    apply to this block and to the supplied named split assumptions.
    """
    checker.check_block(block, universe)
    if vertex_limit < 0:
        raise ValueError('negative near-floor vertex allowance')
    required = tuple(sorted(set(required), key=lambda mask: (-mask.bit_count(), mask)))
    forbidden = frozenset(forbidden)
    start = work.left
    counts = Counter()
    proof = checker.certificate(required, forbidden, work)
    if not proof['complete'] or not proof['excluded']:
        return dict(lower=proof['floor'], status='exact_family_open', floor_case=proof, work=start - work.left)

    archives = checker.catalog.configurations
    stage = 'repeat'
    try:
        for index, (network, _) in enumerate(checker.networks):
            for repeated, genome in enumerate(network.genomes):
                work.take(len(network.genomes))
                graph = _RepeatedNetwork(network, repeated)
                bridges = graph.bridges(work)
                if bridges is None:
                    counts['repeat_disconnected'] += 1
                    continue
                reason = _rejection(graph, bridges, required, forbidden, work)
                counts['repeat_tests'] += 1
                if reason is None:
                    return dict(lower=proof['floor'], status='repeat_family_open', floor_case=proof,
                                support=dict(exact_choice=index, rows=archives[index], duplicate=genome),
                                counts=counts, work=start - work.left)
                counts['repeat:' + reason] += 1
        stage = 'distinct'
        width = len(checker.coordinates)
        budget = checker.catalog.unseen + 1
        rows, graph, components = distinct_candidates(set(checker.projected), archives, width,
                                                      budget, work, vertex_limit)
        counts['catalog'] = len(rows)

        def check(choice):
            work.take((len(checker.projected) + len(choice)) * width)
            candidate = Network(checker.projected, choice, width, universe)
            bridges = candidate.bridges(work)
            if bridges is None:
                raise ValueError('connected contracted set has disconnected original graph')
            reason = _rejection(candidate, bridges, required, forbidden, work)
            counts['distinct_tests'] += 1
            if reason is not None:
                counts['distinct:' + reason] += 1
                return None
            return choice

        surviving = enumerate_distinct(rows, graph, components, budget, work, check, counts)
        if surviving is not None:
            return dict(lower=proof['floor'], status='distinct_family_open', floor_case=proof,
                        support=dict(rows=surviving), counts=counts, work=start - work.left)
    except (VertexLimit, ReplayLimit) as error:
        cap = 'vertex_cap' if isinstance(error, VertexLimit) else 'work_cap'
        return dict(lower=proof['floor'], status=cap, stage=stage, floor_case=proof,
                    counts=counts, work=start - work.left)
    return dict(lower=proof['floor'] + 1, status='excluded', floor_case=proof,
                counts=counts, work=start - work.left)
