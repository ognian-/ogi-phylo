"""A bounded binary topology language for unit connector networks.

Each fixed spanning tree supplies positive child ports. At a junction, a
binary zero-cost grammar refines those indivisible ports and the named leaves
at the vertex. All branches inherit the constraints of the same spanning
tree. Root union preserves correlations between its children. The language
can have overlapping alternatives and is suitable for existence and minimum
score, without interpreting derivation counts as unique topology counts.

Covering binary trees suffices for a score cutoff if the required and forbidden
cuts are consequences of that cutoff. Every feasible tree has a binary
refinement without increased score, and the same cutoff facts apply to it.
"""

from dataclasses import dataclass
from itertools import combinations, product

from exact_connectors import hamming
from laminar_span_trees import _tree_ports, _validate_cuts
from replay import ReplayLimit
from signature_case_proof import Network, bits


class PortLimit(ReplayLimit):
    def __init__(self, reason):
        super().__init__(reason)
        self.reason = reason


@dataclass
class PortMetrics:
    graphs: int = 0
    factors: int = 0
    largest_factor_vertices: int = 0
    edge_subsets: int = 0
    factor_trees: int = 0
    factor_rejected_positive: int = 0
    factor_rejected_required: int = 0
    factor_rejected_unnamed: int = 0
    spanning_trees: int = 0
    rejected_unnamed: int = 0
    rejected_required: int = 0
    rejected_zero: int = 0
    accepted_trees: int = 0
    compiled_roots: int = 0
    root_alternatives: int = 0
    junctions: int = 0
    maximum_arity: int = 0
    required_clades_factored: int = 0
    states: int = 0
    feasibility_rows: int = 0
    branch_probes: int = 0
    branches_yielded: int = 0
    preparation_work: int = 0


@dataclass(frozen=True)
class _Node:
    cover: int
    junction: int = -1
    subset: int = 0
    alternatives: tuple[int, ...] = ()


@dataclass(frozen=True)
class _Junction:
    atoms: tuple[int, ...]
    forbidden: frozenset[int]


def _cross(a, b):
    return a & b not in (0, a, b)


class PortGrammar:
    """Named binary partitions from interned, lazily expanded state handles."""

    def __init__(self, *, state_limit, atom_limit, branch_limit):
        self.root = None
        self.complete = False
        self.exact = False
        self.reason = 'preparation'
        self.metrics = PortMetrics()
        self._nodes = []
        self._node_ids = {}
        self._junctions = []
        self._junction_ids = {}
        self._feasibility = {}
        self._states = state_limit
        self._atoms = atom_limit
        self._branches = branch_limit
        self._universe = None

    def cover(self, state):
        return self._nodes[state].cover

    def _capacity(self):
        if len(self._nodes) + len(self._junctions) + len(self._feasibility) >= self._states:
            raise PortLimit('state_cap')

    def _node(self, node):
        found = self._node_ids.get(node)
        if found is not None:
            return found
        self._capacity()
        index = len(self._nodes)
        self._node_ids[node] = index
        self._nodes.append(node)
        self.metrics.states += 1
        return index

    def _junction(self, atoms, forbidden):
        if len(atoms) > self._atoms:
            raise PortLimit('atom_cap')
        key = _Junction(atoms, forbidden)
        found = self._junction_ids.get(key)
        if found is not None:
            return found
        self._capacity()
        index = len(self._junctions)
        self._junction_ids[key] = index
        self._junctions.append(key)
        self.metrics.junctions += 1
        self.metrics.maximum_arity = max(self.metrics.maximum_arity, len(atoms))
        return index

    def _probe(self, work):
        work.take()
        if self.metrics.branch_probes == self._branches:
            raise PortLimit('branch_cap')
        self.metrics.branch_probes += 1

    def _splits(self, subset, work):
        anchor = subset & -subset
        arity = subset.bit_count()
        if arity == 2:
            self._probe(work)
            yield anchor, subset ^ anchor
            return
        # Peeling a single atom often witnesses feasibility without visiting
        # an exponentially long prefix of unrelated wide split candidates.
        for at in bits(subset):
            self._probe(work)
            single = 1 << at
            yield (single, subset ^ single) if single == anchor else (subset ^ single, single)
        if arity == 3:
            return
        left = (subset - 1) & subset
        while left:
            self._probe(work)
            right = subset ^ left
            if left & anchor and left.bit_count() > 1 and right.bit_count() > 1:
                yield left, right
            left = (left - 1) & subset

    def _feasible(self, junction, subset, work):
        if subset.bit_count() == 1:
            return True
        key = junction, subset
        if key in self._feasibility:
            work.take()
            return self._feasibility[key]
        scope = self._junctions[junction]
        work.take(1 + len(scope.forbidden))
        if subset in scope.forbidden:
            fits = False
        elif not any(subset & cut == cut for cut in scope.forbidden):
            fits = True
        else:
            fits = False
            for left, right in self._splits(subset, work):
                if self._feasible(junction, left, work) and self._feasible(junction, right, work):
                    fits = True
                    break
        self._capacity()
        self._feasibility[key] = fits
        self.metrics.feasibility_rows += 1
        return fits

    def _state(self, junction, subset, work):
        scope = self._junctions[junction]
        work.take(subset.bit_count())
        if subset.bit_count() == 1:
            return scope.atoms[subset.bit_length() - 1]
        cover = sum(self.cover(scope.atoms[position]) for position in bits(subset))
        return self._node(_Node(cover, junction, subset))

    def _union_pairs(self, alternatives, work, left_cover=None):
        # Distinct spanning trees can admit the same rooted production.
        # Only literal child-state duplicates are safe to fold here.
        seen = set()
        for alternative in alternatives:
            work.take()
            pairs = (self.branches(alternative, work) if left_cover is None else
                     self.branches_for(alternative, left_cover, work))
            for pair in pairs:
                if pair in seen:
                    continue
                if len(seen) == self._states:
                    raise PortLimit('union_cap')
                seen.add(pair)
                yield pair

    def branches(self, state, work):
        """Yield coherent binary child pairs, raising PortLimit on lazy caps."""
        row = self._nodes[state]
        if row.alternatives:
            yield from self._union_pairs(row.alternatives, work)
        elif row.junction >= 0:
            for left, right in self._splits(row.subset, work):
                if self._feasible(row.junction, left, work) and self._feasible(row.junction, right, work):
                    children = self._state(row.junction, left, work), self._state(row.junction, right, work)
                    self.metrics.branches_yielded += 1
                    yield children

    def branches_for(self, state, left_cover, work):
        """Yield all productions with precisely this oriented left leaf set."""
        row = self._nodes[state]
        if not left_cover or left_cover & row.cover != left_cover or left_cover == row.cover:
            return
        if row.alternatives:
            yield from self._union_pairs(row.alternatives, work, left_cover)
        elif row.junction >= 0:
            self._probe(work)
            local = self._junctions[row.junction]
            left = 0
            for at in bits(row.subset):
                work.take()
                port = self.cover(local.atoms[at])
                shared = port & left_cover
                if shared == port:
                    left |= 1 << at
                elif shared:
                    return
            right = row.subset ^ left
            if self._feasible(row.junction, left, work) and self._feasible(row.junction, right, work):
                children = self._state(row.junction, left, work), self._state(row.junction, right, work)
                self.metrics.branches_yielded += 1
                yield children

    def branch_partitions(self, state, work):
        """Yield the indivisible named port partition of each root alternative."""
        row = self._nodes[state]
        if row.alternatives:
            for alternative in row.alternatives:
                work.take()
                yield from self.branch_partitions(alternative, work)
        elif row.junction >= 0:
            work.take(row.subset.bit_count())
            local = self._junctions[row.junction]
            yield tuple(self.cover(local.atoms[at]) for at in bits(row.subset))


def _subset_of_ports(cut, covers, work):
    mask = 0
    for at, cover in enumerate(covers):
        work.take()
        shared = cover & cut
        if shared != 0:
            if shared != cover:
                return None
            mask |= 1 << at
    return mask


def _zero_language(grammar, atoms, required, forbidden, work):
    # Each required cluster becomes one indivisible port at its nearest
    # required ancestor. Their disjoint cell grammars compose freely.
    full = (1 << len(atoms)) - 1
    clusters = sorted(required, key=lambda mask: (mask.bit_count(), mask)) + [full]
    children = {cluster: [] for cluster in clusters}
    for at, cluster in enumerate(clusters[:-1]):
        for parent in clusters[at + 1:]:
            work.take()
            if parent & cluster == cluster:
                children[parent].append(cluster)
                break
    grammar.metrics.required_clades_factored += len(required)
    states = {}
    for cluster in clusters:
        work.take(1 + cluster.bit_count())
        if cluster in forbidden:
            return None
        components = children[cluster]
        bare = cluster ^ sum(components)
        pieces = [(1 << at, atoms[at]) for at in bits(bare)]
        pieces.extend((child, states[child]) for child in components)
        pieces.sort(key=lambda entry: grammar.cover(entry[1]))
        masks = tuple(mask for mask, _ in pieces)
        banned = set()
        for cut in forbidden:
            work.take()
            if cut & cluster != cut:
                continue
            mask = _subset_of_ports(cut, masks, work)
            if mask is not None:
                if mask.bit_count() == 1:
                    return None
                banned.add(mask)
        state = grammar._junction(tuple(node for _, node in pieces), frozenset(banned))
        subset = (1 << len(pieces)) - 1
        if not grammar._feasible(state, subset, work):
            return None
        states[cluster] = grammar._state(state, subset, work)
    return states[full]


def _tree_language(grammar, graph, selected, root, required, forbidden, work):
    tree = _tree_ports(selected, graph.groups, root, work)
    if tree is None:
        raise ValueError('factor product did not realize a spanning tree')
    adjacent, parents, covers = tree
    work.take(len(covers))
    if any(not names and len(ports) <= 1 for names, ports in zip(graph.groups, adjacent, strict=True)):
        # A true projected named tree has no unused positive pendant edge.
        # Its pruning is handled by the smaller score's occurrence cases.
        grammar.metrics.rejected_unnamed += 1
        return None
    work.take(len(covers))
    positive = {cover for index, cover in enumerate(covers) if index != root}
    remaining = set(required) - positive
    order = [root]
    for node in order:
        order.extend(child for child in adjacent[node] if parents[child] == node)
    states = {}
    for vertex in reversed(order):
        work.take(1 + len(adjacent[vertex]))
        if covers[vertex] & ~graph.reference_bit == 0:
            continue
        atoms = [states[child] for child in adjacent[vertex] if parents[child] == vertex and child in states]
        names = graph.groups[vertex] & ~graph.reference_bit
        work.take(names.bit_count())
        atoms.extend(grammar._node(_Node(1 << tip)) for tip in bits(names))
        if len(atoms) == 1:
            states[vertex] = atoms[0]
            continue
        if not atoms:
            raise ValueError('nonempty rooted connector vertex has no named descendants')
        work.take(len(atoms) * len(atoms).bit_length())
        atoms.sort(key=grammar.cover)
        port_covers = tuple(map(grammar.cover, atoms))
        whole = covers[vertex] & ~graph.reference_bit
        if sum(port_covers) != whole:
            raise ValueError('connector ports do not have disjoint named coverage')
        local_required, local_forbidden = [], []
        for cut in sorted(remaining):
            work.take()
            if cut & whole != cut or cut == whole:
                continue
            mask = _subset_of_ports(cut, port_covers, work)
            if mask is not None:
                local_required.append(mask)
                remaining.remove(cut)
        for cut in sorted(forbidden):
            work.take()
            if cut & whole != cut or cut == whole:
                continue
            mask = _subset_of_ports(cut, port_covers, work)
            if mask is not None:
                local_forbidden.append(mask)
        state = _zero_language(grammar, atoms, local_required, local_forbidden, work)
        if state is None:
            grammar.metrics.rejected_zero += 1
            return None
        states[vertex] = state
    if remaining:
        grammar.metrics.rejected_required += 1
        return None
    return states[root]


def _check_network(graph, work, vertex_limit):
    count = len(graph.genomes)
    if count > vertex_limit:
        raise PortLimit('vertex_cap')
    if not count or len(graph.groups) != count or len(graph.edges) != count:
        raise ValueError('inconsistent connector occurrence inventory')
    reference = 1 << (graph.universe.bit_length() - 1)
    if graph.reference_bit != reference:
        raise ValueError('connector reference identity differs')
    allowed = (1 << count) - 1
    observed = 0
    for first, (genome, names, neighbors) in enumerate(zip(graph.genomes, graph.groups, graph.edges, strict=True)):
        work.take()
        if (type(genome) is not int or not 0 <= genome < 1 << 64 or type(names) is not int or names < 0
                or names & observed or type(neighbors) is not int or neighbors < 0
                or neighbors & ~allowed or neighbors & (1 << first)):
            raise ValueError('invalid named connector occurrence')
        observed |= names
        for second in range(first):
            work.take()
            edge = hamming(genome, graph.genomes[second]) == 1
            if (bool(neighbors & (1 << second)) != edge or
                    bool(graph.edges[second] & (1 << first)) != edge):
                raise ValueError('connector graph must preserve all unit edges between occurrences')
    if observed != graph.universe:
        raise ValueError('connector graph changed named observation coverage')
    return next(i for i, group in enumerate(graph.groups) if group & reference)


def _biconnected(edges, root, work):
    """Undirected graph factors share articulation points, never edges."""
    first = [-1] * len(edges)
    next_index = 0
    stack, blocks = [], []

    def visit(vertex, parent):
        nonlocal next_index
        first[vertex] = low = next_index
        next_index += 1
        for peer in bits(edges[vertex]):
            work.take()
            if peer == parent:
                continue
            edge = (min(vertex, peer), max(vertex, peer))
            if first[peer] == -1:
                stack.append(edge)
                child_low = visit(peer, vertex)
                low = min(low, child_low)
                if child_low >= first[vertex]:
                    block = [stack.pop()]
                    while block[-1] != edge:
                        work.take()
                        block.append(stack.pop())
                    blocks.append(tuple(sorted(block)))
            elif first[peer] < first[vertex]:
                low = min(low, first[peer])
                stack.append(edge)
        return low

    work.take(len(edges))
    visit(root, -1)
    if next_index != len(edges) or stack:
        raise ValueError('connector graph is disconnected')
    return tuple(sorted(blocks))


def _factor_boundary(graph, edges, vertices, work):
    # Removing a biconnected factor's edges leaves one external component
    # attached to each factor vertex. Its named cover is the same in every
    # spanning tree chosen for those other factors.
    blocked = [0] * len(graph.edges)
    for a, b in edges:
        work.take()
        blocked[a] |= 1 << b
        blocked[b] |= 1 << a
    groups, visited = [], 0
    for vertex in vertices:
        wave = 1 << vertex
        if wave & visited:
            raise ValueError('biconnected factor ports share an external component')
        names = 0
        while wave:
            visited |= wave
            ready = 0
            for at in bits(wave):
                work.take()
                names |= graph.groups[at]
                ready |= graph.edges[at] & ~blocked[at]
            wave = ready & ~visited
        groups.append(names)
    if visited != (1 << len(graph.edges)) - 1:
        raise ValueError('biconnected factor ports do not cover the graph')
    root = next(index for index, names in enumerate(groups) if names & graph.reference_bit)
    return tuple(groups), root


def _iter_factor_trees(graph, edges, grammar, required, forbidden, work, trial_limit, internal=()):
    vertices = sorted({vertex for edge in edges for vertex in edge})
    local_ids = {vertex: at for at, vertex in enumerate(vertices)}
    needed = len(vertices) - 1
    grammar.metrics.largest_factor_vertices = max(grammar.metrics.largest_factor_vertices, len(vertices))
    fixed = set()
    for vertex in internal:
        work.take(len(edges))
        incident = tuple(edge for edge in edges if vertex in edge)
        if len(incident) < 2:
            return
        if len(incident) == 2:
            fixed.update(incident)
    if len(fixed) > needed:
        return
    other = tuple(edge for edge in edges if edge not in fixed)
    groups, root = _factor_boundary(graph, edges, vertices, work)
    for free in combinations(other, needed - len(fixed)):
        if grammar.metrics.edge_subsets == trial_limit:
            raise PortLimit('trial_cap')
        work.take(1 + needed)
        grammar.metrics.edge_subsets += 1
        chosen = tuple(sorted((*fixed, *free))) if fixed else free
        if internal:
            work.take(len(chosen) + len(internal))
            degree = dict.fromkeys(internal, 0)
            for first, second in chosen:
                if first in degree:
                    degree[first] += 1
                if second in degree:
                    degree[second] += 1
            if min(degree.values()) < 2:
                grammar.metrics.factor_rejected_unnamed += 1
                continue
        parent = {vertex: vertex for vertex in vertices}

        def find(vertex):
            while parent[vertex] != vertex:
                work.take()
                vertex = parent[vertex]
            return vertex

        for first, second in chosen:
            a, b = find(first), find(second)
            if a == b:
                break
            parent[a] = b
        else:
            grammar.metrics.factor_trees += 1
            if required or forbidden:
                local_edges = tuple((local_ids[a], local_ids[b]) for a, b in chosen)
                _, _, covers = _tree_ports(local_edges, groups, root, work)
                sides = {cover for index, cover in enumerate(covers) if index != root}
                work.take(len(sides) * (1 + len(required)))
                if sides & forbidden:
                    grammar.metrics.factor_rejected_positive += 1
                    continue
                if any(_cross(cut, side) for cut in required for side in sides):
                    grammar.metrics.factor_rejected_required += 1
                    continue
            yield chosen


def compile_network_languages(graphs, required, forbidden, work, *, trial_limit=25_000,
                              tree_limit=25_000, vertex_limit=192, state_limit=100_000,
                              atom_limit=512, branch_limit=500_000, catalog_complete=True):
    """Compile the union of a stream of positive graph cases and zero refinements.

    Caller owns completeness of the graph and named-attachment catalogue.
    A cap returns only the alternatives already checked. The empty incomplete
    language is open. Occurrences with equal genome words use distinct IDs,
    and must have explicit named attachments in each supplied graph case.
    """
    if any(type(n) is not int or n < 0 for n in (trial_limit, tree_limit, state_limit, branch_limit)):
        raise ValueError('invalid connector language allowance')
    if not 1 <= vertex_limit <= 512 or not 1 <= atom_limit <= 512:
        raise ValueError('invalid connector recursion allowance')
    required = frozenset(required)
    forbidden = frozenset(forbidden)
    grammar = PortGrammar(state_limit=state_limit, atom_limit=atom_limit, branch_limit=branch_limit)
    roots = set()
    start = work.left
    try:
        for graph in graphs:
            work.take()
            if grammar._universe is None:
                if graph.universe < 3:
                    raise ValueError('connector topology requires a named leaf and the reference')
                _validate_cuts(graph.universe, required, forbidden)
                grammar._universe = graph.universe
                required = tuple(sorted(required))
                work.take(len(required) * (len(required) + 1) // 2 + len(forbidden))
                if any(cut in forbidden for cut in required) or any(
                        _cross(first, second) for first, second in combinations(required, 2)):
                    grammar.complete = grammar.exact = True
                    grammar.reason = 'inconsistent_scope'
                    return grammar
            elif graph.universe != grammar._universe:
                raise ValueError('connector language cases have different named domains')
            root = _check_network(graph, work, vertex_limit)
            grammar.metrics.graphs += 1
            factors = _biconnected(graph.edges, root, work)
            grammar.metrics.factors += len(factors)
            span = []
            for edges in sorted(factors, key=lambda edges: (len(edges), edges)):
                choices = tuple(_iter_factor_trees(graph, edges, grammar, required, forbidden, work, trial_limit))
                span.append(choices)
                if not choices:
                    break
            for record in product(*span):
                if grammar.metrics.spanning_trees == tree_limit:
                    raise PortLimit('spanning_cap')
                work.take(len(graph.genomes))
                selected = tuple(edge for tree in record for edge in tree)
                grammar.metrics.spanning_trees += 1
                state = _tree_language(grammar, graph, selected, root, required, forbidden, work)
                if state is not None:
                    grammar.metrics.accepted_trees += 1
                    roots.add(state)
        grammar.complete = grammar.exact = bool(catalog_complete)
        grammar.reason = 'complete' if grammar.complete else 'catalog_open'
    except ReplayLimit as exc:
        grammar.reason = exc.reason if isinstance(exc, PortLimit) else 'work_cap'
    finally:
        if len(roots) == 1:
            grammar.root = next(iter(roots))
        elif roots:
            try:
                cover = grammar._universe ^ (1 << (grammar._universe.bit_length() - 1))
                grammar.root = grammar._node(_Node(cover, alternatives=tuple(sorted(roots))))
            except PortLimit as exc:
                grammar.reason = exc.reason
                grammar.complete = grammar.exact = False
                grammar.root = min(roots)
        grammar.metrics.compiled_roots = len(roots)
        if grammar.root is not None:
            grammar.metrics.root_alternatives = len(grammar._nodes[grammar.root].alternatives) or 1
        grammar.metrics.preparation_work = start - work.left
    return grammar


def compile_network_grammar(graph, required, forbidden, work, **limits):
    """Compile one complete unit-edge graph on occurrence IDs."""
    return compile_network_languages((graph,), required, forbidden, work, **limits)


def compile_port_grammar(projected, connectors, width, universe, required, forbidden, work, *,
                         checked_floor=None, **limits):
    """Compile the ordinary full Hamming graph on distinct projected words."""
    vertices = len(projected) + len(connectors)
    if type(width) is not int or not 1 <= width <= 32:
        raise ValueError('invalid connector language width')
    if checked_floor is not None and (type(checked_floor) is not int or checked_floor != vertices - 1):
        raise ValueError('spanning graph extent differs from the checked exact floor')
    start = work.left

    def graph_case():
        if vertices > limits.get('vertex_limit', 192):
            raise PortLimit('vertex_cap')
        work.take(vertices * (1 + 3 * width))
        yield Network(projected, connectors, width, universe)

    grammar = compile_network_languages(graph_case(), required, forbidden, work, **limits)
    grammar.metrics.preparation_work = start - work.left
    return grammar
