"""Boolean cutoff feasibility on complete, occurrence-indexed connector cases.

Scope attachment representatives are valid for existence under the supplied
named cuts. They cannot stand in for all named topologies in a score chart.
A negative decision requires complete numeric and placement coverage. A
positive decision checks one common spanning tree and every zero junction.
"""

from dataclasses import dataclass

from connector_signatures import SearchLimit
from laminar_near_floor import OccurrenceNetwork, scope_attachment_cells
from laminar_port_grammar import PortGrammar, PortLimit, _biconnected, _check_network, _cross, _iter_factor_trees
from laminar_span_trees import _tree_ports, _validate_cuts
from replay import ReplayLimit
from signature_case_proof import bits


@dataclass
class FeasibilityMetrics:
    families: int = 0
    families_required_veto: int = 0
    placements: int = 0
    placements_required_veto: int = 0
    placements_unnamed_veto: int = 0
    factors: int = 0
    edge_subsets: int = 0
    factor_trees: int = 0
    factor_rejected_positive: int = 0
    factor_rejected_required: int = 0
    factor_rejected_unnamed: int = 0
    retained_factor_rows: int = 0
    spanning_trees: int = 0
    rejected_unnamed: int = 0
    rejected_required: int = 0
    rejected_zero: int = 0
    necessary_survivors: int = 0
    zero_regions: int = 0
    zero_rotations: int = 0
    zero_searches: int = 0
    zero_max_arity: int = 0
    zero_memo_rows: int = 0
    zero_branches: int = 0
    work: int = 0


@dataclass(frozen=True)
class FeasibilityWitness:
    network: OccurrenceNetwork
    positive_edges: tuple[tuple[int, int], ...]


@dataclass(frozen=True)
class FeasibilityResult:
    status: str
    complete: bool
    excluded: bool
    witness: FeasibilityWitness | None
    reason: str
    metrics: FeasibilityMetrics

    @property
    def necessary_survivors(self):
        return self.metrics.necessary_survivors


def _partition_names(network, required, work):
    # A tree cut either lies on a positive edge or inside one connected
    # zero region. Two distinct occurrences cannot both straddle it.
    for cut in required:
        work.take(len(network.groups))
        occupied = 0
        for names in network.groups:
            occupied += bool(names & cut and names & ~cut)
            if occupied > 1:
                return False
    return True


def _family_has_placement(family, required, work):
    # When a genotype with only one occurrence straddles a required cut,
    # every other genotype must keep its occurrences on one side at that
    # cut. Joint side signatures consequently need distinct occurrences.
    occupied = []
    for cut in required:
        work.take(len(family.attachments))
        crosses = [names for names, ids in family.attachments
                   if len(ids) == 1 and names & cut and names & ~cut]
        if len(crosses) > 1:
            return False
        if crosses:
            occupied.append(cut)
    for names, ids in family.attachments:
        work.take()
        if len(ids) < 2 or not names:
            continue
        remaining = [names]
        for cut in occupied:
            work.take(len(remaining))
            remaining = [part for mask in remaining for part in (mask & cut, mask & ~cut) if part]
            if len(remaining) > len(ids):
                return False
    return True


def _cut_vertex(cut, children, covers, root, work):
    """Find the unique zero junction whose outgoing ports can realize cut."""
    at = root
    while True:
        work.take(1 + len(children[at]))
        inside = next((child for child in children[at] if covers[child] & cut == cut), None)
        if inside is None:
            break
        at = inside
    if any(covers[child] & cut not in (0, covers[child]) for child in children[at]):
        return None
    return at


def _zero_regions(covers, names, ports, required, forbidden, solver, metrics, work):
    # Mandatory zero clades delimit disjoint local refinement problems.
    regions = sorted(required, key=lambda group: (group.bit_count(), group)) + [covers]
    children = {region: [] for region in regions}
    for rank, region in enumerate(regions[:-1]):
        for parent in regions[rank + 1:]:
            work.take()
            if parent & region == region:
                children[parent].append(region)
                break
    bans = {region: set() for region in regions}
    for cut in forbidden:
        work.take(len(regions))
        if any(_cross(cut, region) for region in required):
            continue
        region = next(region for region in regions if cut & region == cut)
        bans[region].add(cut)
    for region in regions:
        work.take(1 + len(ports) + len(children[region]))
        banned = bans[region]
        if region in banned:
            return False
        bare = region ^ sum(children[region])
        singletons = names & bare
        compounds = (*children[region], *(port for port in ports if port & bare == port))
        if sum(compounds) | singletons != region:
            raise ValueError('zero refinement roles do not cover the junction')
        arity = len(compounds) + singletons.bit_count()
        metrics.zero_regions += 1
        metrics.zero_max_arity = max(metrics.zero_max_arity, arity)
        if arity <= 1:
            continue
        if len(banned) < arity:
            # m cyclic rotations of a fixed atom order give m caterpillars.
            # A proper nontrivial clade is a prefix of at most one rotation.
            # Fewer than m distinct bans therefore leave a concrete binary
            # refinement, without consulting the individual singleton atoms.
            metrics.zero_rotations += 1
            continue

        metrics.zero_searches += 1
        if arity > solver._atoms:
            raise PortLimit('atom_cap')
        work.take(arity * (1 + len(banned)))
        atoms = (*compounds, *(1 << tip for tip in bits(singletons)))
        masks = frozenset(sum(1 << index for index, port in enumerate(atoms) if port & cut == port)
                          for cut in banned)
        junction = solver._junction(tuple(range(arity)), masks)
        if not solver._feasible(junction, (1 << arity) - 1, work):
            return False
    return True


def _spanning_passes(graph, selected, root, required, forbidden, solver, metrics, work):
    tree = _tree_ports(selected, graph.groups, root, work)
    if tree is None:
        raise ValueError('factored positive choices are disconnected')
    adjacent, parents, covers = tree
    work.take(len(covers))
    if any(not names and len(ports) <= 1 for names, ports in zip(graph.groups, adjacent, strict=True)):
        metrics.rejected_unnamed += 1
        return False

    children = tuple(tuple(child for child in row if parents[child] == at)
                     for at, row in enumerate(adjacent))
    positive = {cover for at, cover in enumerate(covers) if at != root}
    demands, bans = {}, {}
    for cut in required:
        work.take()
        if cut not in positive:
            junction = _cut_vertex(cut, children, covers, root, work)
            if junction is None:
                metrics.rejected_required += 1
                return False
            demands.setdefault(junction, []).append(cut)
    for cut in forbidden:
        work.take()
        if cut in positive:
            raise ValueError('forbidden positive cut survived a checked factor')
        junction = _cut_vertex(cut, children, covers, root, work)
        if junction is not None:
            bans.setdefault(junction, []).append(cut)

    metrics.necessary_survivors += 1
    # With no forbidden clades at a junction, a laminar required family
    # always refines to a binary tree. Examine only constrained junctions.
    for at, blocked in bans.items():
        ordinary = covers[at] & ~graph.reference_bit
        names = graph.groups[at] & ~graph.reference_bit
        port_covers = tuple(covers[vertex] for vertex in children[at])
        if not _zero_regions(ordinary, names, port_covers, demands.get(at, ()), blocked, solver, metrics, work):
            metrics.rejected_zero += 1
            return False
    return True


def _spanning_products(nodes, metrics, work, row_limit):
    # Traverse the product lazily. Visited rows may be replayed for another
    # parent choice, without exhaustively building a factor that already
    # supplied the first full Boolean witness.
    sources = tuple(nodes)
    cache = [[] for _ in sources]
    choice = [0] * len(sources)
    depth, retained = 0, 0
    while depth >= 0:
        work.take()
        if depth == len(sources):
            yield tuple(edge for index, rows in zip(choice, cache, strict=True) for edge in rows[index])
        else:
            rows = cache[depth]
            if choice[depth] == len(rows):
                row = next(sources[depth], None)
                if row is not None:
                    if retained == row_limit:
                        raise PortLimit('factor_row_cap')
                    rows.append(row)
                    retained += 1
                    metrics.retained_factor_rows = max(metrics.retained_factor_rows, retained)
            if choice[depth] < len(rows):
                depth += 1
                continue
            choice[depth] = 0
        depth -= 1
        if depth >= 0:
            choice[depth] += 1


def _placement(graph, factors, root, required, forbidden, solver, metrics, work, limits):
    factor_rows = (_iter_factor_trees(
        graph, edges, solver, required, forbidden, work, limits['trial_limit'],
        tuple(vertex for vertex in owned if not graph.groups[vertex])) for edges, owned in factors)
    for selected in _spanning_products(factor_rows, metrics, work, limits['row_limit']):
        if metrics.spanning_trees == limits['tree_limit']:
            raise PortLimit('spanning_cap')
        metrics.spanning_trees += 1
        if _spanning_passes(graph, selected, root, required, forbidden, solver, metrics, work):
            return FeasibilityWitness(graph, selected)
    return None


def _owned_factors(graph, root, work):
    factors = sorted(_biconnected(graph.edges, root, work), key=lambda row: (len(row), row))
    memberships = [0] * len(graph.edges)
    vertices = []
    for edges in factors:
        work.take(len(edges))
        nodes = sorted({point for edge in edges for point in edge})
        for node in nodes:
            memberships[node] += 1
        vertices.append(nodes)
    return tuple((edges, tuple(node for node in nodes if memberships[node] == 1))
                 for edges, nodes in zip(factors, vertices, strict=True))


def connector_feasibility(case, required, forbidden, work, *, trial_limit=100_000, tree_limit=25_000,
                          placement_limit=20_000, row_limit=20_000, vertex_limit=192,
                          atom_limit=512, branch_limit=500_000):
    """Decide whether a projected-score catalogue contains a scoped topology.

    The caller owns numeric completeness of the projected score's catalogue.
    A verified witness is existence at the projected score ceiling, including
    under an incomplete catalogue. Only an exhausted, complete catalogue
    supplies exclusion. The companion full port grammar remains necessary
    for intersections of named languages and original-column score replay.
    """
    limits = dict(trial_limit=trial_limit, tree_limit=tree_limit, row_limit=row_limit)
    if any(type(n) is not int or n < 0 for n in (*limits.values(), placement_limit, branch_limit)):
        raise ValueError('invalid Boolean connector allowance')
    if not 1 <= vertex_limit <= 512 or not 1 <= atom_limit <= 512:
        raise ValueError('invalid Boolean connector extent')
    required = frozenset(required)
    forbidden = frozenset(forbidden)
    solver = PortGrammar(state_limit=row_limit, atom_limit=atom_limit, branch_limit=branch_limit)
    metrics = FeasibilityMetrics()
    start = work.left

    def decide(status, reason, witness=None):
        sources = solver.metrics
        for attribute in ('edge_subsets', 'factor_trees', 'factor_rejected_positive', 'factor_rejected_required',
                          'factor_rejected_unnamed'):
            setattr(metrics, attribute, getattr(sources, attribute))
        metrics.zero_memo_rows = sources.feasibility_rows
        metrics.zero_branches = sources.branch_probes
        metrics.work = start - work.left
        return FeasibilityResult(status, status != 'open', status == 'excluded', witness, reason, metrics)

    try:
        # A partial numeric catalogue still may supply a feasible witness.
        candidates = case.families or case.networks
        if not candidates:
            return decide('excluded' if case.complete else 'open', case.reason)
        universe = candidates[0].universe
        _validate_cuts(universe, required, forbidden)
        work.take(len(forbidden) + len(required) * (1 + len(required)) // 2)
        ordered_required = tuple(sorted(required))
        if required & forbidden or any(_cross(a, b) for at, a in enumerate(ordered_required)
                                      for b in ordered_required[:at]):
            return decide('excluded', 'inconsistent_scope')
        cells = None
        for candidate in candidates:
            work.take()
            if candidate.universe != universe or candidate.score != case.score:
                raise ValueError('connector catalogue changed scope or budget')
            factors = None
            if case.families:
                family = candidate
                metrics.families += 1
                if not _family_has_placement(family, ordered_required, work):
                    metrics.families_required_veto += 1
                    continue
                if cells is None:
                    cells = scope_attachment_cells(universe, required, forbidden, work)
                graphs = family.scope_networks(cells, work, placement_limit=placement_limit - metrics.placements)
            else:
                if not case.explicit_placements:
                    raise ValueError('expected checked explicit occurrence placements')
                graphs = (candidate,)

            for graph in graphs:
                if metrics.placements == placement_limit:
                    raise PortLimit('placement_cap')
                metrics.placements += 1
                if not _partition_names(graph, ordered_required, work):
                    metrics.placements_required_veto += 1
                    continue
                work.take(len(graph.edges))
                if any(not names and edges.bit_count() < 2 for names, edges in zip(graph.groups, graph.edges, strict=True)):
                    metrics.placements_unnamed_veto += 1
                    continue
                if factors is None:
                    root = _check_network(graph, work, vertex_limit)
                    factors = _owned_factors(graph, root, work)
                    metrics.factors += len(factors)
                elif not graph.groups[root] & graph.reference_bit:
                    # AttachmentFamily preserves the numeric graph and
                    # pins the reference to the same occurrence.
                    raise ValueError('scope placement moved the fixed reference occurrence')
                witness = _placement(graph, factors, root, ordered_required, forbidden, solver, metrics, work, limits)
                if witness is not None:
                    return decide('surviving', 'checked_spanning_and_zero', witness)
        if case.complete:
            return decide('excluded', 'complete_case_exclusion')
        return decide('open', case.reason)
    except ReplayLimit as stop:
        return decide('open', stop.reason if isinstance(stop, PortLimit) else 'work_cap')
    except SearchLimit as stop:
        return decide('open', str(stop))
