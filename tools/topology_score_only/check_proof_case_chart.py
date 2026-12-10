#!/usr/bin/env python3
"""Check projected-case bounds against exhaustive small Sankoff controls."""

from collections import Counter, defaultdict
from itertools import product
from random import Random

from check_refinement import binary_trees, displayed, site_cost
from near_cutoff import Block
from proof_case_chart import ProjectedCaseCharts


def views(genomes, width):
    return tuple(tuple((genome >> (2 * site)) & 3 for genome in genomes) for site in range(width))


def free_score(tree, columns):
    return sum(min(site_cost(tree, states, root) for root in range(4)) for states in columns)


def check_local(rng, counts):
    for _ in range(45):
        width = rng.randrange(2, 5)
        genomes = tuple(rng.sample(range(4 ** width), rng.randrange(2, 6)))
        universe = (1 << len(genomes)) - 1
        chart = ProjectedCaseCharts(universe)
        local = chart.local(genomes, width)
        scores = [free_score(tree, views(genomes, width)) for tree in binary_trees(universe)]
        assert local.status == 'exact' and local.floor == min(scores)
        counts['local_exact_minima'] += 1
        counts['local_oracle_topologies'] += len(scores)
        for limit in (dict(width=1), dict(joins=1), dict(rows=1), dict(productions=1)):
            stopped = ProjectedCaseCharts(universe, **limit)
            retained = stopped.local(genomes, width)
            assert retained.floor <= local.floor
            if retained.rows is None:
                assert retained.floor == len(genomes) - 1
                counts['sealed_floors_under_caps'] += 1
            stats = stopped.stats()
            assert stats['numeric_joins'] <= stopped.join_limit
            assert stats['structural_visits'] <= stopped.production_limit
            assert stats['peak_profile_rows'] <= stopped.row_limit


def check_edges(rng, counts):
    for _ in range(45):
        width = rng.randrange(2, 5)
        # Generate the two sides separately, including shared genomes.
        left, right = tuple(rng.sample(range(4 ** width), rng.randrange(2, 5)) for _ in range(2))
        mask_a = (1 << len(left)) - 1
        mask_b = ((1 << len(right)) - 1) << len(left)
        chart = ProjectedCaseCharts(mask_a | mask_b)
        a = chart.local(left, width)
        b = chart.local(right, width)
        price = chart.price_edge(a, b, width)
        columns = views(left + right, width)
        expected = min(free_score((first, second), columns)
                       for first, second in product(binary_trees(mask_a), binary_trees(mask_b)))
        assert price == expected, (left, right, price, expected)
        counts['connector_exact_pair_prices'] += 1
        if len(a.rows) * len(b.rows) > 1:
            stopped = ProjectedCaseCharts(mask_a | mask_b, pairs=1)
            assert stopped.price_edge(a, b, width) is None and stopped.pairs == 1
            counts['unsealed_interrupted_edge_prices'] += 1


def check_cutoffs(rng, counts):
    leaves = 5
    all_names = (1 << leaves) - 1
    reference = 1 << leaves
    universe = all_names | reference
    options = binary_trees(all_names)
    proper = lambda tree: {mask for mask in displayed(tree) if 1 < mask.bit_count() < leaves}
    clades = [proper(tree) for tree in options]
    for serial in range(75):
        width = rng.randrange(2, 5)
        genomes = tuple(rng.randrange(4 ** width) for _ in range(leaves + 1))
        projected = defaultdict(int)
        for leaf, genome in enumerate(genomes):
            projected[genome] |= 1 << leaf
        columns = views(genomes, width)
        binary = []
        for i, words in enumerate(columns):
            if len(set(words)) == 2:
                side = sum(1 << taxon for taxon, color in enumerate(words) if color != words[-1])
                if 1 < side.bit_count() < leaves:
                    binary.append((i + 1, side, 3 << (2 * i)))
        base = len(projected) - 1
        block = Block(serial, tuple(range(1, width + 1)), base, projected, genomes[-1], frozenset(), tuple(binary))
        before = sorted(rng.choice(clades))
        required = tuple(rng.sample(before, rng.randrange(min(3, len(before) + 1))))
        pivot = rng.choice(sorted(set().union(*clades) - set(required)))
        for needed, banned in ((required + (pivot,), ()), (required, (pivot,))):
            admissible = [tree for tree, present in zip(options, clades, strict=True)
                          if set(needed) <= present and not set(banned) & present]
            if not admissible:
                continue
            exact = min(sum(site_cost(tree, words, words[-1]) for words in columns) for tree in admissible)
            for limits in ({}, dict(joins=1, rows=2, productions=1, pairs=1)):
                chart = ProjectedCaseCharts(universe, **limits)
                result = chart.strengthen(block, needed, banned, ())
                assert base <= result <= exact, (genomes, needed, banned, result, exact)
                counts['full_conditional_oracle_bounds'] += 1


def main():
    rng = Random(10741)
    counts = Counter()
    check_local(rng, counts)
    check_edges(rng, counts)
    check_cutoffs(rng, counts)
    for key, value in sorted(counts.items()):
        print(f'{key}={value}')


if __name__ == '__main__':
    main()
