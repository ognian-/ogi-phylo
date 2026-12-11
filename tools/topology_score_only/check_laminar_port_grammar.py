"""Exact tiny binary topology, cap, and graph factor controls for connector TLF."""

from functools import cache
from itertools import combinations
from types import SimpleNamespace

from check_laminar_span_trees import cube
from check_refinement import Fixture, binary_trees, cover_of, displayed, site_cost
from laminar_port_grammar import PortLimit, compile_network_grammar, compile_network_languages, compile_port_grammar
from replay import Work
from signature_case_proof import Network


def topology_set(grammar):
    work = Work(2_000_000)

    @cache
    def expand(state):
        cover = grammar.cover(state)
        if cover.bit_count() == 1:
            return frozenset((cover.bit_length() - 1,))
        shapes = set()
        for first, second in grammar.branches(state, work):
            a, b = grammar.cover(first), grammar.cover(second)
            assert not a & b and a | b == cover
            assert (first, second) in set(grammar.branches_for(state, a, work))
            assert (second, first) in set(grammar.branches_for(state, b, work))
            for left in expand(first):
                for right in expand(second):
                    if cover_of(left) & (cover & -cover):
                        shapes.add((left, right))
                    else:
                        shapes.add((right, left))
        return frozenset(shapes)

    return set() if grammar.root is None else set(expand(grammar.root))


def exhaustive_tiny():
    fixture, projected, universe = cube()
    topology_scores = {tree: sum(site_cost(tree, observed, reference)
                                 for observed, reference in fixture.observations)
                       for tree in binary_trees(fixture.full)}
    floor = min(topology_scores.values())
    assert floor == len(projected) - 1 == 4
    at_floor = {tree for tree, score in topology_scores.items() if score == floor}
    graph = Network(projected, (), fixture.width, universe)
    scopes = [(), *((m,) for m in range(1, fixture.full) if m.bit_count() > 1)]
    scopes += list(combinations([scope[0] for scope in scopes[1:]], 2))
    for required in scopes:
        for forbidden in scopes[:8]:
            answer = compile_network_grammar(graph, required, forbidden, Work(2_000_000))
            expected = {tree for tree in at_floor if set(required) <= displayed(tree)
                        and not set(forbidden) & displayed(tree)}
            actual = topology_set(answer)
            assert answer.complete and answer.exact and actual == expected, (required, forbidden, actual, expected)


def zero_edges_and_caps():
    universe = 0b11111
    exact = compile_port_grammar({0: universe}, (), 1, universe, (0b0011, 0b0111), (), Work(50_000), checked_floor=0)
    assert exact.complete and len(topology_set(exact)) == 1
    zero_bans = (0b0011, 0b0101, 0b0110, 0b1001, 0b1010, 0b1100)
    excluded = compile_port_grammar({0: universe}, (), 1, universe, (), zero_bans, Work(50_000))
    assert excluded.complete and excluded.root is None
    ordinary = compile_port_grammar({0: universe}, (), 1, universe, (), (), Work(50_000))
    assert len(topology_set(ordinary)) == 15
    for limit in range(min(excluded.metrics.preparation_work, 100)):
        capped = compile_port_grammar({0: universe}, (), 1, universe, (), zero_bans, Work(limit))
        assert not capped.complete
    for name in ('branch_limit', 'state_limit', 'tree_limit'):
        capped = compile_port_grammar({0: universe}, (), 1, universe, (), zero_bans, Work(50_000), **{name: 0})
        assert not capped.complete and capped.root is None
    _, projected, universe = cube()
    fixed = Network(projected, (), 3, universe)
    prefix = compile_network_languages((fixed,), (), (), Work(50_000), catalog_complete=False)
    assert not prefix.complete and prefix.root is not None
    high_arity = (1 << 17) - 1
    lazy = compile_port_grammar({0: high_arity}, (), 1, high_arity, (), (), Work(50_000), branch_limit=200)
    assert lazy.complete and lazy.metrics.states <= 20
    assert tuple(lazy.branch_partitions(lazy.root, Work(100))) == (tuple(1 << tip for tip in range(16)),)
    ((left, right),) = lazy.branches_for(lazy.root, 0b11, Work(100))
    assert (lazy.cover(left), lazy.cover(right)) == (0b11, 0xFFFC)
    try:
        tuple(lazy.branches(lazy.root, Work(50_000)))
    except PortLimit as exc:
        assert exc.reason == 'branch_cap'
    else:
        raise AssertionError('wide branch generation should respect its explicit cap')


def factored_and_repeated():
    rows = (0, 1, 4, 5, 16, 64, 80)
    universe = (1 << len(rows)) - 1
    projection = {row: 1 << rank for rank, row in enumerate(rows)}
    answer = compile_port_grammar(projection, (), 4, universe, (), (), Work(500_000), checked_floor=6)
    assert answer.complete and answer.root is not None
    assert answer.metrics.factors == 2 and answer.metrics.largest_factor_vertices == 4
    assert answer.metrics.edge_subsets == 8 and answer.metrics.spanning_trees == 16
    words = tuple(bytes(b'ACGT'[row >> (2 * at) & 3] for at in range(4)) for row in rows)
    fixture = Fixture('two squares at one articulation', words[-1], words[:-1])
    floor = {tree for tree in binary_trees(fixture.full)
             if sum(site_cost(tree, observed, reference) for observed, reference in fixture.observations) == 6}
    assert topology_set(answer) == floor
    for required, forbidden in [((0b11,), (0b10001,)), ((0b111,), (0b110,)), ((), (0b110000,))]:
        scoped = compile_port_grammar(projection, (), 4, universe, required, forbidden, Work(500_000), checked_floor=6)
        expected = {tree for tree in floor if set(required) <= displayed(tree)
                    and not set(forbidden) & displayed(tree)}
        assert scoped.complete and topology_set(scoped) == expected

    # Occurrence IDs stay distinct even where the same projected word is repeated.
    graph = SimpleNamespace(genomes=(0, 0, 1, 4), groups=(0b1000, 0b0001, 0b0010, 0b0100),
                            edges=(0b1100, 0b1100, 0b0011, 0b0011), universe=0b1111, reference_bit=0b1000)
    repeat = compile_network_grammar(graph, (), (), Work(50_000))
    assert repeat.complete and repeat.metrics.spanning_trees == 4
    assert topology_set(repeat) == {((0, 1), 2), ((0, 2), 1)}

    # A priced latent pendant vertex cannot appear in a contracted named tree.
    strand = compile_port_grammar({0: 0b1111}, (1,), 1, 0b1111, (), (), Work(50_000))
    assert strand.complete and strand.root is None and strand.metrics.rejected_unnamed == 1


if __name__ == '__main__':
    exhaustive_tiny()
    zero_edges_and_caps()
    factored_and_repeated()
    print('laminar connector port grammar controls passed')
