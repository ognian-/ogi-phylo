"""Independent tiny Steiner-vertex sets and phylogeny scope controls."""

from collections import Counter, defaultdict
from itertools import combinations, product
from random import Random
from types import SimpleNamespace

from check_refinement import Fixture, binary_trees, displayed, site_cost
from exact_connectors import hamming
from near_floor_signatures import ExactFloorChecker, check_plus_one, distinct_candidates, enumerate_distinct
from replay import Work


def pack(row):
    return sum(b'ACGT'.index(base) << (2 * index) for index, base in enumerate(row))


def connected(rows):
    pending = set(rows)
    reached = [pending.pop()]
    for row in reached:
        neighbors = {peer for peer in pending if hamming(row, peer) == 1}
        pending -= neighbors
        reached.extend(neighbors)
    return not pending


def compare_graphs(block, checker, names, tally):
    width = len(block.coordinates)
    terminals = set(block.projected)
    budget = checker.catalog.unseen + 1
    variants = {pack(bytes(row)) for row in product(*(sorted(set(col)) for col in zip(*names)))}
    expected = {choice for choice in combinations(sorted(variants - terminals), budget)
                if connected(terminals | set(choice))}
    meter = Work(2_000_000)
    rows, graph, components = distinct_candidates(terminals, checker.catalog.configurations, width, budget, meter, 2000)
    actual = []
    enumerate_distinct(rows, graph, components, budget, meter, actual.append, Counter())
    assert len(actual) == len(set(actual)) and set(actual) == expected, (names, actual, expected)
    tally['exhaustive_vertex_sets'] += len(actual)


def compare_scopes(block, checker, table, count, universe, rng, tally):
    masks = {mask for tree in table for mask in displayed(tree) if 1 < mask.bit_count() < count}
    for offset in range(4):
        witness = rng.choice(tuple(table))
        required = set(displayed(witness)) & masks
        if required and offset % 2 == 0:
            required = {min(required)}
        optional = masks - set(displayed(witness))
        banned = set(rng.sample(sorted(optional), min(len(optional), offset)))
        actual = min(cost for tree, cost in table.items() if required <= displayed(tree) and not banned & displayed(tree))
        result = check_plus_one(block, universe, checker, required, banned, Work(2_000_000))
        assert result['lower'] <= actual, (required, banned, actual, result)
        tally[result['status']] += 1
        if result['status'] == 'excluded':
            capped = check_plus_one(block, universe, checker, required, banned, Work(2_000_000), vertex_limit=0)
            if capped['status'] == 'vertex_cap':
                assert capped['lower'] == block.lower + 1 and capped['stage'] == 'distinct'
                tally['distinct_catalog_caps'] += 1
    capped = check_plus_one(block, universe, checker, required, banned, Work(0))
    assert capped['lower'] == block.lower and capped['status'] == 'exact_family_open'
    tally['zero_work_controls'] += 1


def trials():
    rng = Random(12794)
    width = 4
    cube = tuple(bytes(chars) for chars in product(b'AC', repeat=width))
    tally = Counter()
    for index in range(72):
        count = 4 + index % 2
        names = list(rng.sample(cube, count + 1))
        if index % 4 == 0:
            names[-2] = names[0]
        fixture = Fixture(f'plus-one-{index}', names[-1], tuple(names[:-1]))
        observed = defaultdict(int)
        for rank, row in enumerate(names):
            observed[pack(row)] |= 1 << rank
        table = {tree: sum(site_cost(tree, seen, reference) for seen, reference in fixture.observations)
                 for tree in binary_trees(fixture.full)}
        block = SimpleNamespace(projected=dict(observed), coordinates=tuple(range(1, width + 1)), lower=min(table.values()))
        universe = (fixture.full << 1) | 1
        checker = ExactFloorChecker(block, universe)
        assert checker.complete and checker.catalog.configurations
        compare_graphs(block, checker, names, tally)
        compare_scopes(block, checker, table, count, universe, rng, tally)
    assert all(tally[key] > 0 for key in ('excluded', 'repeat_family_open', 'distinct_family_open', 'distinct_catalog_caps'))
    print(dict(tally))


def ownership_controls():
    block = SimpleNamespace(projected={0: 0b0011, 5: 0b1100}, coordinates=(125, 741), lower=2)
    checker = ExactFloorChecker(block, 0b1111)
    for changed in (dict(coordinates=block.coordinates[::-1]), dict(projected={0: 0b1100, 5: 0b0011})):
        foreign = SimpleNamespace(**(vars(block) | changed))
        try:
            check_plus_one(foreign, 0b1111, checker, (), (), Work(1000))
        except ValueError as error:
            assert 'another projection' in str(error)
        else:
            raise AssertionError('foreign projection accepted as a checked connector family')
    try:
        checker.certificate((0b1001,), ())
    except ValueError as error:
        assert 'invalid named split' in str(error)
    else:
        raise AssertionError('split containing fixed-reference rank entered connector scope')
    print('checked coordinates, named attachments and fixed-reference split orientation')


if __name__ == '__main__':
    trials()
    ownership_controls()
