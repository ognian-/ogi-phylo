"""Check the exact-floor spanning-tree filter against named topology controls."""

from itertools import combinations

from check_refinement import Fixture, binary_trees, displayed, site_cost
from laminar_span_trees import spanning_tree_cuts
from replay import Work
from signature_case_proof import Network


def cube():
    fixture = Fixture('square with reference tip', b'CAA', (b'AAA', b'AAC', b'ACA', b'ACC'))
    projected = {}
    for tip, row in enumerate((*fixture.terminals, fixture.reference)):
        packed = sum(b'ACGT'.index(base) << (2 * site) for site, base in enumerate(row))
        projected[packed] = 1 << tip
    return fixture, projected, (1 << (len(fixture.terminals) + 1)) - 1


def solve(projected, universe, required=(), forbidden=(), **limits):
    work = Work(limits.pop('work_limit', 50_000))
    return spanning_tree_cuts(projected, (), limits.pop('width', 3), universe,
                             required, forbidden, work, checked_floor=len(projected) - 1, **limits)


def standalone_controls():
    _, projected, universe = cube()
    graph = Network(projected, (), 3, universe)
    first, second = 0b0011, 0b1011
    assert graph.cut_possible(first) and graph.cut_possible(second)
    assert solve(projected, universe, (first,)).witness is not None
    assert solve(projected, universe, (second,)).witness is not None
    assert solve(projected, universe, (first, second), trial_limit=5).excluded
    census = solve(projected, universe, (first, second))
    assert census.complete and census.excluded and census.edge_subsets == 5
    assert census.spanning_trees == census.rejected_required == 4
    for limit in range(census.edge_subsets):
        capped = solve(projected, universe, (first, second), trial_limit=limit)
        assert not capped.complete and not capped.excluded and capped.status == 'trial_cap'
    for limit in range(census.work):
        capped = solve(projected, universe, (first, second), work_limit=limit)
        assert not capped.complete and not capped.excluded and capped.status == 'work_cap'
        assert capped.work <= limit
    assert solve(projected, universe, (first, second), work_limit=census.work).excluded
    limited = solve(projected, universe, (first, second), vertex_limit=3)
    assert limited.status == 'vertex_cap' and not limited.excluded

    # These required clades admit nested zero edges at the same vertex.
    all_equal = solve({0: universe}, universe, (0b0011, 0b0111))
    assert all_equal.witness is not None
    assert all_equal.witness.zero_junctions == ((0b0011, 0), (0b0111, 0))
    assert solve({0: universe}, universe, (0b0011, 0b0101)).status == 'inconsistent_scope'
    assert solve({0: universe}, universe, (0b0011,), (0b0011,)).excluded

    # The forbidden 0011 cut in the line is carried by a positive edge.
    line = {0: 0b0011, 1: 0b0100, 5: 0b1000}
    assert solve(line, 0b1111, forbidden=(0b0011,)).rejected_forbidden == 1
    assert solve(line, 0b1111, forbidden=(0b0101,)).witness is not None


def exhaustive_named_trees():
    fixture, projected, universe = cube()
    topologies = [(displayed(tree), sum(site_cost(tree, observed, reference)
                                         for observed, reference in fixture.observations))
                  for tree in binary_trees(fixture.full)]
    assert len(topologies) == 15
    assert min(cost for _, cost in topologies) == len(projected) - 1 == 4
    cuts = tuple(mask for mask in range(1, fixture.full) if mask.bit_count() >= 2)
    excluded = 0
    for required in [(mask,) for mask in cuts] + list(combinations(cuts, 2)):
        for forbidden in [(), *((mask,) for mask in cuts if mask not in required)]:
            answer = solve(projected, universe, required, forbidden)
            possible = any(cost == 4 and set(required) <= displayed_cuts and not set(forbidden) & displayed_cuts
                           for displayed_cuts, cost in topologies)
            assert not answer.excluded or not possible, (required, forbidden, answer)
            excluded += answer.excluded
            if not forbidden:
                assert possible == (answer.witness is not None), (required, forbidden, answer)
    assert excluded > 100


if __name__ == '__main__':
    standalone_controls()
    exhaustive_named_trees()
    print('laminar spanning-tree cutoff controls passed')
