"""Small independent exhaustive controls for the projected realization cover."""

from collections import defaultdict
from fractions import Fraction
from itertools import combinations_with_replacement, product
from types import SimpleNamespace

from cutoff_hybrid_proof import Ledger, Term
from connector_signatures import SearchLimit
from laminar_near_floor import (connector_realizations, iter_connector_realizations,
                                 scope_attachment_cells, weighted_slack_caps)
from laminar_port_grammar import compile_network_languages
from replay import Work
from split_proof import bits


def distance(a, b, width):
    return sum((a >> (2 * p)) & 3 != (b >> (2 * p)) & 3 for p in range(width))


def oracle_edges(genomes, width):
    return tuple(sum(1 << j for j, b in enumerate(genomes) if distance(a, b, width) == 1)
                 for a in genomes)


def connected(edges):
    pending = [0]
    seen = {0}
    for node in pending:
        for j in bits(edges[node]):
            if j not in seen:
                pending.append(j)
                seen.add(j)
    return len(seen) == len(edges)


def independent_graphs(projected, width, score):
    for spare in combinations_with_replacement(range(4 ** width), score + 1 - len(projected)):
        genomes = tuple(sorted((*projected, *spare)))
        edges = oracle_edges(genomes, width)
        if connected(edges):
            yield genomes


def signature(genomes, groups):
    family = defaultdict(list)
    for value, names in zip(genomes, groups, strict=True):
        family[value].append(names)
    return tuple((value, tuple(sorted(family[value]))) for value in sorted(family))


def independent_attachments(projected, genomes):
    names = [(1 << i, tuple(j for j, g in enumerate(genomes) if g == base))
             for base, mask in projected.items() for i in bits(mask)]
    for receivers in product(*(allowed for _, allowed in names)):
        assigned = [0] * len(genomes)
        for (one, _), index in zip(names, receivers, strict=True):
            assigned[index] |= one
        yield signature(genomes, assigned)


def check(projected, width, universe, max_extra):
    first = len(projected) - 1
    while not any(independent_graphs(projected, width, first)):
        first += 1
    maximum = first + max_extra
    results = connector_realizations(projected, width, universe, first, maximum, Work(5_000_000))
    assert tuple(r.score for r in results) == tuple(range(first, maximum + 1))
    for row in results:
        assert row.complete and row.explicit_placements, row.reason
        expected = set(independent_graphs(projected, width, row.score))
        got = {tuple(sorted(f.genomes)) for f in row.families}
        assert got == expected, (projected, row.score, expected - got, got - expected)
        assignments = {s for graph in expected for s in independent_attachments(projected, graph)}
        seen = set()
        for graph in row.networks:
            assert graph.score + 1 == len(graph.genomes)
            assert graph.edges == oracle_edges(graph.genomes, width)
            assert graph.repeated <= row.score - first
            assert connected(graph.edges)
            assert sum(graph.groups) == universe
            assert sum(bool(group & graph.reference_bit) for group in graph.groups) == 1
            key = signature(graph.genomes, graph.groups)
            assert key not in seen
            seen.add(key)
        assert assignments == seen, (projected, row.score, assignments - seen, seen - assignments)
    return results


def check_limits():
    observed = {0: 0b1001, 1: 0b0110}
    for kwargs, expected, score in (
        ({'vertex_limit': 0}, 'vertex_cap', 2),
        ({'prefix_limit': 0}, 'prefix_cap', 2),
        ({'network_limit': 0}, 'network_cap', 1),
        ({'placement_limit': 0}, 'placement_cap', 1),
        ({'repeat_limit': 0}, 'repeat_cap', 2),
        ({'unseen_limit': 0}, 'unseen_cap', 2),
    ):
        result = connector_realizations(observed, 1, 15, 1, 2, Work(100_000), **kwargs)[score - 1]
        assert not result.complete and result.reason == expected, (kwargs, result)
    result = connector_realizations(observed, 1, 15, 1, 2, Work(0))
    assert all(not row.complete and row.reason == 'work_cap' for row in result)
    symbolic = connector_realizations(observed, 1, 15, 1, 2, Work(100_000),
                                      placement_limit=0, expand_placements=False)
    assert all(row.complete and row.families and not row.networks and not row.explicit_placements
               for row in symbolic)
    for row in symbolic:
        assert all(list(family.networks(Work(1000))) for family in row.families)


def scope_signature(graph, cells):
    profiles = defaultdict(list)
    for genome, names in zip(graph.genomes, graph.groups, strict=True):
        row = tuple((names & cell).bit_count() for cell in cells)
        profiles[genome].append((bool(names & graph.reference_bit), row))
    return tuple((g, tuple(sorted(profiles[g]))) for g in sorted(profiles))


def check_scope_placements():
    observed = {0: 0b110101, 1: 0b001010}
    universe = 63
    families = connector_realizations(observed, 1, universe, 1, 3, Work(500_000),
                                     expand_placements=False)
    grades = (
        ((), ()),
        ((0b10101,), (0b01010,)),
        ((0b00011, 0b01111), (0b10100,)),
        ((0b00011,), (0b00101,)),
    )
    compared = 0
    for required, forbidden in grades:
        cells = scope_attachment_cells(universe, required, forbidden, Work(5000))
        assert not any(a & b for i, a in enumerate(cells) for b in cells[:i])
        assert sum(cells) == universe ^ 32
        assert all(not cell & cut or cell & cut == cell for cell in cells for cut in (*required, *forbidden))
        for row in families:
            full = tuple(g for f in row.families for g in f.networks(Work(100000)))
            scoped = tuple(g for f in row.families for g in f.scope_networks(cells, Work(100000)))
            assert {scope_signature(g, cells) for g in full} == {scope_signature(g, cells) for g in scoped}
            first = compile_network_languages(full, required, forbidden, Work(3_000_000))
            second = compile_network_languages(scoped, required, forbidden, Work(3_000_000))
            assert first.complete and second.complete
            assert (first.root is None) == (second.root is None)
            compared += 1

    # A large genotype group exceeds explicit name placement while the
    # cut signs leave only a linear number of two-clone occupancies.
    reference = 1 << 19
    large = {0: (1 << 19) - 1, 1: reference}
    full = connector_realizations(large, 1, (reference << 1) - 1, 1, 2, Work(1_000_000),
                                  placement_limit=50)
    assert not full[-1].complete and full[-1].reason == 'placement_cap'
    compact = connector_realizations(large, 1, (reference << 1) - 1, 1, 2, Work(1_000_000),
                                     expand_placements=False)
    repeated = next(f for f in compact[-1].families if f.genomes == (0, 0, 1))
    cells = scope_attachment_cells(repeated.universe, (), (), Work(1000))
    placements = list(repeated.scope_networks(cells, Work(100000), placement_limit=50))
    assert len(placements) == 19
    try:
        list(repeated.scope_networks(cells, Work(10000), placement_limit=1))
    except SearchLimit as stop:
        assert str(stop) == 'scope_placement_cap'
    else:
        raise AssertionError('missing scope placement cap')

    meter = Work(1_000_000)
    stream = iter_connector_realizations(large, 1, (reference << 1) - 1, 1, 2, meter)
    first = next(stream)
    assert first.complete and first.score == 1
    assert next(stream).score == 2
    assert compared == 12


def check_slack():
    floors = {1: 1, 2: 2, 3: 1, 4: 2}
    half = Fraction(1, 2)
    terms = (
        Term('bound 1', ((1, 1), (2, 1)), 5, half, 'block', ((0, 1),)),
        Term('bound 2', ((2, half), (3, 1)), 3, half, 'block', ()),
    )
    ledger = Ledger('control', terms, floors)
    blocks = [SimpleNamespace(coordinates=coords, lower=sum(floors[p] for p in coords))
              for coords in ((1, 2), (2,), (3,), (4,), (1, 3))]
    assert ledger.exact == Fraction(15, 2)
    caps = weighted_slack_caps(ledger, 9, blocks, Work(1000), floors=floors)
    assert caps == {0: 8, 1: 7, 2: 4, 3: 3, 4: 5}
    assert weighted_slack_caps(ledger, 9, blocks, Work(1000)) == {0: 8}
    assert weighted_slack_caps(ledger, 7, blocks, Work(1000)) == {
        i: block.lower - 1 for i, block in enumerate(blocks)}
    feasible = 0
    for raw in product(*(range(v, 10) for v in floors.values())):
        cells = dict(zip(floors, raw, strict=True))
        if sum(raw) > 9 or any(sum(c * cells[p] for p, c in term.support) < term.absolute for term in terms):
            continue
        feasible += 1
        assert all(sum(cells[p] for p in blocks[i].coordinates) <= cap for i, cap in caps.items())
    assert feasible


def main():
    suites = [
        ({0: 3}, 1, 3, 3),
        ({0: 9, 1: 6}, 1, 15, 3),
        ({0: 1, 1: 2, 2: 12}, 1, 15, 2),
        ({0: 9, 1: 6}, 2, 15, 2),
        ({0: 9, 5: 6}, 2, 15, 2),
        ({0: 1, 5: 2, 10: 12}, 2, 15, 1),
    ]
    tested = tuple(row for args in suites for row in check(*args))
    normal = connector_realizations({0: 9, 5: 6}, 2, 15, 2, 4, Work(500_000), normalize_floor=True)
    literal = check({0: 9, 5: 6}, 2, 15, 2)
    assert all(a.complete and a.families == b.families for a, b in zip(normal, literal, strict=True))
    check_limits()
    check_scope_placements()
    check_slack()
    print(f'near-floor controls passed for {len(tested)} scores and '
          f'{sum(len(row.networks) for row in tested)} explicit cases')


if __name__ == '__main__':
    main()
