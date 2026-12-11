"""Check required named cuts in a single spanning tree of one unit graph.

At a checked intrinsic floor, unit subdivision and zero-edge contraction
cannot leave two vertices with the same genome. Identifying them would
produce a connected graph on fewer vertices and a tree below the floor.
This checker accepts one allowed set of distinct genomes at that floor.
A caller excluding a projected score must also cover every allowed genome
set with a complete catalogue and confirm ownership of the original sites.

A required cut either occurs on a positive edge or separates incident ports
at one vertex through a zero-cost refinement. Laminar named cuts assigned
to one vertex are laminar unions of its port and leaf atoms, so they can be
realized together. Forbidden cuts are tested only on positive edges, where
zero refinement cannot remove them. A retained spanning tree leaves the
full forbidden-cut scope open.
"""

from dataclasses import dataclass
from itertools import combinations

from forced_block_bounds import ReplayLimit
from signature_case_proof import Network, bits


@dataclass(frozen=True)
class SpanningWitness:
    edges: tuple[tuple[int, int], ...]
    zero_junctions: tuple[tuple[int, int], ...]


@dataclass(frozen=True)
class SpanningCutResult:
    complete: bool
    excluded: bool
    status: str
    edge_subsets: int
    spanning_trees: int
    rejected_required: int
    rejected_forbidden: int
    work: int
    witness: SpanningWitness | None = None


def _validate_cuts(universe, required, forbidden):
    if type(universe) is not int or universe < 1 or universe & (universe + 1):
        raise ValueError('invalid named reference universe')
    reference_bit = 1 << (universe.bit_length() - 1)
    for cut in (*required, *forbidden):
        if type(cut) is not int or cut.bit_count() < 2 or not 1 < cut < reference_bit - 1:
            raise ValueError('invalid proper reference-oriented cut')
    return reference_bit


def _tree_ports(edges, groups, root, work):
    work.take(1 + len(groups) + 2 * len(edges))
    adjacent = [[] for _ in groups]
    for first, second in edges:
        adjacent[first].append(second)
        adjacent[second].append(first)
    parents = [-2] * len(groups)
    parents[root] = -1
    order = [root]
    for vertex in order:
        for neighbor in adjacent[vertex]:
            if parents[neighbor] == -2:
                parents[neighbor] = vertex
                order.append(neighbor)
    if len(order) != len(groups):
        return None
    cover = list(groups)
    for vertex in reversed(order[1:]):
        cover[parents[vertex]] |= cover[vertex]
    return adjacent, parents, cover


def _zero_junction(cut, adjacent, parents, cover, universe, work):
    outside = universe ^ cut
    for vertex, neighbors in enumerate(adjacent):
        work.take(1 + len(neighbors))
        for neighbor in neighbors:
            port = cover[neighbor] if parents[neighbor] == vertex else universe ^ cover[vertex]
            if port & cut and port & outside:
                break
        else:
            return vertex
    return None


def spanning_tree_cuts(projected, connectors, width, universe, required, forbidden, work, *,
                       trial_limit=25_000, vertex_limit=192, checked_floor=None):
    """Decide this fixed graph under the required and forbidden-positive filter.

    On a cap, neither a partially enumerated edge list nor a partial test of
    one tree authorizes exclusion. A retained tree ends the search once an
    allowed realization of all required cuts has been checked.
    """
    required = tuple(sorted(set(required)))
    forbidden = frozenset(forbidden)
    reference = _validate_cuts(universe, required, forbidden)
    if type(trial_limit) is not int or trial_limit < 0 or type(vertex_limit) is not int or vertex_limit < 1:
        raise ValueError('invalid spanning connector allowance')
    if not 1 <= width <= 32:
        raise ValueError('invalid spanning connector width')

    start = work.left
    subsets = spanning = required_rejections = forbidden_rejections = 0

    def result(status, witness=None):
        complete = status in ('excluded', 'retained', 'inconsistent_scope')
        excluded = status in ('excluded', 'inconsistent_scope')
        return SpanningCutResult(complete, excluded, status, subsets, spanning, required_rejections,
                                 forbidden_rejections, start - work.left, witness)

    try:
        work.take(len(required) + len(forbidden))
        for index, first in enumerate(required):
            if first in forbidden:
                return result('inconsistent_scope')
            for second in required[:index]:
                work.take()
                if first & second not in (0, first, second):
                    return result('inconsistent_scope')

        vertices = len(projected) + len(connectors)
        if checked_floor is not None and (type(checked_floor) is not int or checked_floor != vertices - 1):
            raise ValueError('spanning graph extent differs from the checked exact floor')
        if vertices > vertex_limit:
            return result('vertex_cap')

        work.take(vertices * (1 + 3 * width))
        graph = Network(projected, connectors, width, universe)
        work.take(vertices + sum(row.bit_count() for row in graph.edges))
        edges = tuple((first, second) for first, adjacent in enumerate(graph.edges)
                      for second in bits(adjacent) if first < second)
        if not graph.connected((1 << vertices) - 1):
            raise ValueError('exact-floor connector candidate is disconnected')
        root = next(index for index, group in enumerate(graph.groups) if group & reference)

        for chosen in combinations(edges, vertices - 1):
            if subsets == trial_limit:
                return result('trial_cap')
            tree = _tree_ports(chosen, graph.groups, root, work)
            subsets += 1
            if tree is None:
                continue
            spanning += 1
            adjacent, parents, cover = tree
            work.take(vertices)
            positive = {side for vertex, side in enumerate(cover) if vertex != root}
            if positive & forbidden:
                forbidden_rejections += 1
                continue
            junctions = []
            for cut in required:
                work.take()
                if cut in positive:
                    continue
                vertex = _zero_junction(cut, adjacent, parents, cover, universe, work)
                if vertex is None:
                    required_rejections += 1
                    break
                junctions.append((cut, vertex))
            else:
                return result('retained', SpanningWitness(chosen, tuple(junctions)))
        return result('excluded')
    except ReplayLimit:
        return result('work_cap')
