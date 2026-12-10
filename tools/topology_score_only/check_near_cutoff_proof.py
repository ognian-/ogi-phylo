#!/usr/bin/env python3
"""Exhaustive small-score oracles for conditional topology lower bounds."""

import argparse
from collections import Counter, defaultdict
from functools import cache
from itertools import combinations, product
from random import Random

from check_refinement import ALPHABET, Fixture, binary_trees, bits, cover_of, displayed, require, site_cost


def matrix(label, tips, column_splits, required=()):
    leaves = tuple(bytes(67 if split >> rank & 1 else 65 for split in column_splits) for rank in range(tips))
    return Fixture(label, b"A" * len(column_splits), leaves, frozenset(required))


def score_table(fixture):
    observations = fixture.observations
    return {tree: sum(site_cost(tree, observed, reference) for observed, reference in observations)
            for tree in binary_trees(fixture.full)}


def states(fixture):
    return (*fixture.terminals, fixture.reference)


def terminals_in_cell(fixture, cell, coordinates):
    return tuple(bytes(states(fixture)[rank][p] for p in coordinates) for rank in bits(cell))


@cache
def exact_induced(rows):
    """Minimize on a free cell using one of its observed tips as the fixed anchor."""
    if len(rows) < 2:
        return 0
    reference = rows[-1]
    observed = tuple(tuple(ALPHABET.index(row[site]) for row in rows[:-1]) for site in range(len(reference)))
    fixed = tuple(ALPHABET.index(state) for state in reference)
    return min(sum(site_cost(tree, column, ref) for column, ref in zip(observed, fixed, strict=True))
               for tree in binary_trees((1 << (len(rows) - 1)) - 1))


def leaf_cells(universe, required):
    cells = {universe}
    for split in required:
        cells = {part for cell in cells for part in (cell & split, cell & ~split) if part}
    return frozenset(cells)


def cut_components(tree, tip_count, required):
    """Remove the designated real tree edges and enumerate connected leaf cells."""
    edges = [set() for _ in range(tip_count + 1)]
    reference = tip_count
    cuts = set()

    def connect(child, parent):
        if isinstance(child, int):
            node = child
        else:
            node = len(edges)
            edges.append(set())
            for kid in child:
                connect(kid, node)
        if cover_of(child) in required:
            cuts.add(cover_of(child))
        else:
            edges[node].add(parent)
            edges[parent].add(node)

    connect(tree, reference)
    require(cuts == set(required), "requested edge absent from brute tree")
    unvisited = set(range(len(edges)))
    cells = set()
    while unvisited:
        pending = [unvisited.pop()]
        cell = 0
        for node in pending:
            if node <= reference:
                cell |= 1 << node
            children = edges[node] & unvisited
            unvisited -= children
            pending.extend(children)
        if cell:
            cells.add(cell)
    return frozenset(cells)


def conflicts_cover(edges, pending):
    edges = [(a, b) for a, b in edges if a in pending and b in pending]
    for size in range(len(pending) + 1):
        for chosen in combinations(pending, size):
            if all(a in chosen or b in chosen for a, b in edges):
                return size
    raise AssertionError("finite cover did not terminate")


def test_cut_cells(cases, counts):
    for fixture, score_rows, conditions in cases:
        universe = (fixture.full << 1) | 1
        for required in conditions:
            atoms = leaf_cells(universe, required)
            compatible = [tree for tree in score_rows if set(required) <= displayed(tree)]
            require(compatible, "condition has no refinements", fixture.label, required)
            for tree in compatible:
                require(cut_components(tree, len(fixture.terminals), required) == atoms,
                        "leaf cell arithmetic differs from cutting real tree edges", fixture.label, required, tree)
                counts["checked_physical_edge_cuts"] += 1
            floor = sum(exact_induced(terminals_in_cell(fixture, atom, range(fixture.width))) for atom in atoms)
            optimum = min(score_rows[tree] for tree in compatible)
            require(floor <= optimum, "correctly induced cell floor overshoots", fixture.label, required, floor, optimum)
            counts["checked_induced_cell_sums"] += 1

    # Two distinct C-only components may share one mutation above both.
    # Appending ancestral A to both would charge the same mutation twice.
    fixed, fixed_scores, _ = cases[0]
    universe = (fixed.full << 1) | 1
    atoms = leaf_cells(universe, fixed.forced)
    original_ref = 1 << len(fixed.terminals)
    real_floor = sum(exact_induced(terminals_in_cell(fixed, cell, (0,))) for cell in atoms)
    false_floor = sum(exact_induced(terminals_in_cell(fixed, cell | original_ref, (0,))) for cell in atoms)
    optimum = min(score for tree, score in fixed_scores.items() if fixed.forced <= displayed(tree))
    require((real_floor, optimum, false_floor) == (0, 1, 2),
            "counterexample to copying original reference changed", real_floor, optimum, false_floor)
    counts["wrong_reference_counterexamples"] += 1

    nested, nested_scores, _ = cases[1]
    universe = (nested.full << 1) | 1
    atoms = leaf_cells(universe, nested.forced)
    floor = sum(exact_induced(terminals_in_cell(nested, cell, (0, 1))) for cell in atoms)
    optimum = min(score for tree, score in nested_scores.items() if nested.forced <= displayed(tree))
    require(len(atoms) == 3 and floor == optimum == 4,
            "nested repeated rows must be paid once per connected real component", atoms, floor, optimum)
    counts["nested_disconnected_witness_controls"] += 1


def test_independent_conflict_arithmetic(counts):
    # Two separate conflict edges on disjoint original columns leave one
    # edge after a certified payment in the first pair.
    fixture = matrix("independent-residual-conflicts", 6, (0x03, 0x05, 0x18, 0x28), (0x03,))
    optimum = min(score for tree, score in score_table(fixture).items() if fixture.forced <= displayed(tree))
    edges = {(0, 1), (2, 3)}
    full_cover = conflicts_cover(edges, {0, 1, 2, 3})
    residual_cover = conflicts_cover(edges, {0, 2, 3})
    paid = 1
    adjusted = 4 + paid + residual_cover
    require((full_cover, residual_cover, adjusted, optimum) == (2, 1, 6, 6),
            "replayed residual conflict certificate changed", full_cover, residual_cover, adjusted, optimum)
    require(4 + paid + full_cover > optimum, "uncut conflict cover must exhibit the false double charge")
    counts["residual_cover_double_charge_controls"] += 1

    # The original block already accounts for the two columns' overlap.
    # If one split is forbidden, drop that column before adding its debit.
    fixture = matrix("project-before-debit", 4, (0x03, 0x05))
    scores = score_table(fixture)
    optimum = min(score for tree, score in scores.items() if 0x05 not in displayed(tree))
    original = exact_induced(states(fixture))
    residual = exact_induced(terminals_in_cell(fixture, (fixture.full << 1) | 1, (0,)))
    require((original, residual, optimum) == (3, 1, 3) and original + 1 > optimum and residual + 2 == optimum,
            "homoplastic coordinate debit must replace its prior use", original, residual, optimum)
    counts["coordinate_replacement_double_charge_controls"] += 1


def cases_for_oracle():
    fixed = matrix("reference-stays-outside", 5, (0x0F,), (0x03, 0x0C))
    nested = Fixture("repeated-genotypes-in-separate-cells", b"AA", (b"AA", b"CC", b"AA", b"CC", b"AA"),
                     frozenset((0x03, 0x0C, 0x0F)))
    cases = [(fixture, score_table(fixture), [(), tuple(sorted(fixture.forced))]) for fixture in (fixed, nested)]
    rng = Random(829009)
    for count in (4, 5, 6):
        for trial in range(3):
            width = trial + 2
            genomes = tuple(bytes(rng.choice(ALPHABET) for _ in range(width)) for _ in range(count + 1))
            fixture = Fixture(f"bounded-{count}-{trial}", genomes[-1], genomes[:-1])
            rows = score_table(fixture)
            laminar = tuple(sorted(displayed(rng.choice(tuple(rows))) - {fixture.full}
                                    - {1 << rank for rank in range(count)}))
            conditions = [laminar[:end] for end in range(len(laminar) + 1)]
            cases.append((fixture, rows, conditions))
    return cases


def pack_row(row):
    return sum(ALPHABET.index(state) << (2 * index) for index, state in enumerate(row))


def packed(rows):
    return set(map(pack_row, rows))


def make_block(fixture, coordinates, index, Block):
    transformed = defaultdict(int)
    universe = (fixture.full << 1) | 1
    reference = fixture.full + 1
    for rank, row in enumerate(states(fixture)):
        genome = pack_row(bytes(row[site] for site in coordinates))
        transformed[genome] |= 1 << rank
    nodes = set(transformed)

    def distance_one(a, b):
        different = sum((a >> (2 * pos) & 3) != (b >> (2 * pos) & 3) for pos in range(len(coordinates)))
        return different == 1

    neighbors = {row: [other for other in nodes if distance_one(row, other)] for row in nodes}

    def travel(origin, omit=None):
        reached = {origin}
        pending = [origin]
        for row in pending:
            for other in neighbors[row]:
                if other not in reached and frozenset((row, other)) != omit:
                    reached.add(other)
                    pending.append(other)
        return reached

    bridges = set()
    if travel(min(nodes)) == nodes:
        for first, second in combinations(sorted(nodes), 2):
            if second not in neighbors[first]:
                continue
            side = travel(first, frozenset((first, second)))
            if second not in side:
                mask = sum(transformed[genome] for genome in side)
                mask = universe ^ mask if mask & reference else mask
                if 1 < mask.bit_count() < len(fixture.terminals):
                    bridges.add(mask)
    binary = []
    for offset, site in enumerate(coordinates):
        split = fixture.binary_site_split(site)
        if split is not None and 1 < split.bit_count() < len(fixture.terminals):
            binary.append((site + 1, split, 3 << (2 * offset)))
    fixed = next(genome for genome, tips in transformed.items() if tips & reference)
    return Block(index, tuple(site + 1 for site in coordinates), len(nodes) - 1,
                 dict(transformed), fixed, frozenset(bridges), tuple(binary))


def scoped_minimum(scores, required, forbidden):
    return min((score for tree, score in scores.items() if set(required) <= displayed(tree)
                and not displayed(tree).intersection(forbidden)), default=None)


def test_engines(cases, counts):
    from cut_distance import cell_tree, cut_distance_floor
    from forced_block_bounds import ReplayLimit, Work, cell_bound, strengthen_block
    from near_cutoff import Block, NearCutoff

    for fixture, score_rows, conditions in cases:
        columns = range(fixture.width)
        block = make_block(fixture, columns, 0, Block)
        reference = fixture.full + 1
        universe = (reference << 1) - 1
        basis = NearCutoff((block,), {}, reference, (), max(score_rows.values()), {}, block.lower)
        for required in conditions:
            atoms = tuple(sorted(leaf_cells(universe, required)))
            quotient, edges = cell_tree(tuple(sorted(required)), universe)
            require(set(quotient) - {0} == set(atoms) and sum(map(len, edges)) == len(required),
                    "matching quotient differs from observed cells or required cuts", fixture.label, required)
            work = Work(200_000)
            inferred = 0
            for atom in atoms:
                real_rows = terminals_in_cell(fixture, atom, columns)
                projected = packed(real_rows)
                bound = cell_bound(projected, fixture.width, work)
                optimum = exact_induced(real_rows)
                require(len(projected) == bound.distinct and len(projected) - 1 <= bound.lower <= optimum,
                        "induced connector overclaims the independently anchored cell", fixture.label, bound, optimum)
                if len(projected) <= 5:
                    require(bound.lower == optimum, "tiny exact cell differs from exhaustive Sankoff", fixture.label, bound)
                inferred += bound.lower
                counts["integrated_cell_bounds"] += 1
            actual = scoped_minimum(score_rows, required, ())
            matched = cut_distance_floor(block.projected, fixture.width, required, universe,
                                         cell_floor=lambda rows, width: cell_bound(rows, width, work).lower)
            require(inferred <= matched <= actual, "disjoint cut matching reused an incident component", fixture.label,
                    required, inferred, matched, actual)
            if fixture.label == "reference-stays-outside" and required:
                require(inferred == 0 and matched == actual == 1, "two incident cut debits double-count a mutation")
                counts["matching_refuses_shared_cut_debit"] += 1

            probes = {next((mask for _, mask, _ in block.binary), 0x05), 0x03}
            for forbidden in ((), *((mask,) for mask in sorted(probes))):
                true = scoped_minimum(score_rows, required, forbidden)
                if true is None:
                    continue
                sealed = basis.floor(required, forbidden, deep=True, detail=True)
                alternate = strengthen_block(block, required, forbidden, atoms, work)
                require(sealed["cells"] == len(atoms) and sealed["lower"] <= true and alternate["floor"] <= true,
                        "conditional certificate exceeds scoped exhaustive optimum", fixture.label,
                        required, forbidden, sealed, alternate, true)
                counts["integrated_conditioned_scope_bounds"] += 1

    fixture = matrix("residual-cover", 6, (0x03, 0x05, 0x18, 0x28), (0x03,))
    blocks = [make_block(fixture, (site,), site, Block) for site in range(fixture.width)]
    basis = NearCutoff(blocks, {}, fixture.full + 1, (), 10, {}, 4)
    residual = basis.floor(fixture.forced, deep=True, detail=True)
    require(residual["lower"] == 6 and residual["extra"] == 1 and residual["cover"] == 1 and residual["paid"] == 1,
            "charged block was retained in the conflict cover", residual)
    counts["integrated_residual_cover_controls"] += 1

    fixture = Fixture("closed-connector-cutoff", b"AAAAA", (b"CCAAA", b"CAACA", b"ACACC", b"AACCC", b"AACAA", b"CCCCC"))
    observed = packed(states(fixture))
    exact = exact_induced(states(fixture))
    full = cell_bound(observed, fixture.width, Work(100_000))
    short = cell_bound(observed, fixture.width, Work(100_000), cover_work=0, chart_work=0)
    require(full.method == "connector_cutoff" and full.lower == exact == 9 and short.lower <= exact,
            "closed projected connector differs from exhaustive Steiner score", full, short, exact)
    try:
        cell_bound(observed, fixture.width, Work(0))
    except ReplayLimit:
        counts["unsealed_cell_work_stops"] += 1
    else:
        raise AssertionError("zero-work cell published an unverified endpoint")
    counts["integrated_conditional_connector_chart_controls"] += 1


def test_iterative_thresholds(counts):
    from near_cutoff import Block, NearCutoff

    fixture = matrix("cutoff-forces-disjoint-pair", 6, (0x03, 0x03, 0x05, 0x18, 0x18, 0x28))
    scores = score_table(fixture)
    target = min(scores.values())
    require(target == 8, "the threshold fixture lost its tight optimum", target)
    optimal = {tree for tree, score in scores.items() if score <= target}
    blocks = [make_block(fixture, (site,), site, Block) for site in range(fixture.width)]
    candidates = (0x03, 0x05, 0x18, 0x28, 0x07, 0x09)
    basis = NearCutoff(blocks, {}, fixture.full + 1, candidates, target, {}, fixture.width)
    required, forbidden = set(), set()
    while True:
        additions = 0
        for mask in candidates:
            if mask in required or mask in forbidden:
                continue
            probe = basis.assess(mask, required, forbidden, deep=True)
            present = {tree for tree in optimal if mask in displayed(tree)}
            omitted = optimal - present
            if probe["present"]["lower"] > target:
                require(not present, "presence exclusion discarded a true cutoff witness", mask, probe)
                forbidden.add(mask)
                additions += 1
            if probe["omitted"]["lower"] > target:
                require(not omitted and mask not in forbidden, "omission exclusion discarded a true cutoff witness", mask, probe)
                required.add(mask)
                additions += 1
            surviving = {tree for tree, score in scores.items() if score <= target
                         and required <= displayed(tree) and forbidden.isdisjoint(displayed(tree))}
            require(surviving == optimal, "new required/forbidden choices did not conserve all feasible trees")
            counts["checked_threshold_branch_partitions"] += 1
        if not additions:
            break
    require({0x03, 0x18} <= required and {0x05, 0x28} <= forbidden and not required & forbidden,
            "iterative proof missed the tight weighted split conclusions", required, forbidden)
    require(basis.floor(required, forbidden, deep=True)["lower"] == target,
            "conditional deductions lost cutoff equality")
    counts["iterative_forced_splits"] += len(required)
    counts["iterative_forbidden_splits"] += len(forbidden)


def hamming(first, second):
    return sum(a != b for a, b in zip(first, second, strict=True))


def observed_components(observed):
    remaining = set(observed)
    groups = []
    while remaining:
        # Match the order of the packed genotypes while using an independent
        # pair census on unpacked concrete rows.
        seed = min(remaining, key=pack_row)
        remaining.remove(seed)
        group = [seed]
        for row in group:
            adjacent = {other for other in remaining if hamming(row, other) == 1}
            remaining -= adjacent
            group.extend(sorted(adjacent))
        groups.append(tuple(group))
    return groups


@cache
def hamming_domain(palettes):
    words = tuple(product(*palettes))
    return words, tuple(tuple(hamming(a, b) for b in words) for a in words)


def exhaustive_steiner(observed):
    """Independent exact subset DP over every possible hidden Hamming state."""
    # Unobserved alleles at any coordinate can be mapped to an observed one
    # without increasing any edge distance. This keeps small binary cubes
    # binary and still enumerates all four alleles where the observations use them.
    planes = tuple(tuple(sorted(set(col))) for col in zip(*observed, strict=True))
    vertices, distance = hamming_domain(planes)
    tables = {1 << rank: distance[vertices.index(tuple(row))] for rank, row in enumerate(observed)}
    complete = (1 << len(observed)) - 1
    for subset in range(1, complete + 1):
        if subset in tables:
            continue
        joined = [float("inf")] * len(vertices)
        anchor = subset & -subset
        left = (subset - 1) & subset
        while left:
            if left & anchor:
                a, b = tables[left], tables[subset ^ left]
                joined = [min(best, x + y) for best, x, y in zip(joined, a, b, strict=True)]
            left = (left - 1) & subset
        tables[subset] = tuple(min(value + step for value, step in zip(joined, ext, strict=True)) for ext in distance)
    return min(tables[complete])


def check_shells(report, observed, groups):
    width = len(observed[0])
    vertices = tuple(product(ALPHABET, repeat=width))
    occupied = set()
    for owner, radius in report["radii"]:
        require(radius > 0 and radius < min(hamming(a, b) for a in groups[owner]
                                            for other, bucket in enumerate(groups) if owner != other for b in bucket),
                "shell includes another observed component", observed, report)
        shell = {word for word in vertices if 0 < min(hamming(word, row) for row in groups[owner]) <= radius}
        require(shell and occupied.isdisjoint(shell), "charged radial shells share genotypes", observed, report)
        occupied.update(shell)
    require(report["lower"] == len(observed) - 1 + sum(radius for _, radius in report["radii"]),
            "shell ledger arithmetic differs", observed, report)


def test_projected_metrics(counts):
    from forced_block_bounds import Work, projected_metric_bound, strengthen_block
    from near_cutoff import Block

    unseen_median = (b"AACA", b"AACC", b"ACAA", b"CAAA", b"CACA", b"CACC", b"CCAC", b"CCCA")
    observed_multiple_ports = (b"AAACC", b"ACCAA", b"CACAA", b"CACAC", b"CACCC", b"CCCCA", b"CCCCC")
    menus = [(b"AA", b"AC", b"CA", b"CC", b"GA", b"TT"),
             (b"AA", b"AC", b"CA", b"CC", b"GG", b"TT"),
             (b"AAA", b"AAC", b"ACA", b"CCC", b"GGG", b"TTT"), unseen_median, observed_multiple_ports]
    rng = Random(82987)
    cube = tuple(bytes(chars) for chars in product(b"AC", repeat=4))
    sampled = Counter()
    for _ in range(200):
        observed = tuple(sorted(rng.sample(cube, rng.randint(6, 8))))
        components = len(observed_components(observed))
        class_key = min(components, 4)
        if components >= 2 and sampled[class_key] < 6 and observed not in menus:
            menus.append(observed)
            sampled[class_key] += 1
    require(all(sampled[n] == 6 for n in (2, 3, 4)), "fixture sampling missed a component count", sampled)
    for observed in menus:
        width = len(observed[0])
        groups = observed_components(observed)
        exact = exhaustive_steiner(observed)
        result = projected_metric_bound(packed(observed), width, Work(200_000))
        require(result["components"] == len(groups) and result["lower"] <= exact,
                "projected metric exceeds exhaustive Hamming Steiner optimum", observed, result, exact)
        if len(groups) in (2, 3):
            label = "two_component_exact" if len(groups) == 2 else "three_component_exact"
            require(result["method"] == label and result["lower"] == exact,
                    "two/three-component quotient is not exact", observed, result, exact)
            counts[label] += 1
            if observed in (unseen_median, observed_multiple_ports):
                rooted_at_observed_component = min(sum(min(hamming(a, b) for a in first for b in other)
                                                       for other in groups) for first in groups)
                single_center = min(sum(min(hamming(center, row) for row in group) for group in groups)
                                    for center in product(b"AC", repeat=width))
                needed = (4, 3) if observed == unseen_median else (4, 5)
                require((rooted_at_observed_component, single_center) == needed and result["lower"] == len(observed) - 3 + min(needed),
                        "distinct median regimes were not independently exercised", observed, needed, result)
                counts["distinct_exact_three_median_regimes"] += 1
            if len(groups) == 3:
                capped = projected_metric_bound(packed(observed), width, Work(200_000), triple_work=0)
                require(capped["method"] == "disjoint_shells" and capped["lower"] <= exact,
                        "triple cap published partial exact work", observed, capped, exact)
                check_shells(capped, observed, groups)
                counts["three_component_shell_fallback"] += 1
        else:
            require(result["method"] == "disjoint_shells", "large-component case did not exercise shells", result)
            check_shells(result, observed, groups)
            counts["many_component_shell_certificates"] += 1
        if any(len(set(col)) == 4 for col in zip(*observed, strict=True)):
            counts["quaternary_steiner_controls"] += 1
    require(counts["quaternary_steiner_controls"] == 3, "quaternary controls lost an allele")
    fixture = Fixture("residual-three-components", b"AAA", (b"ACC", b"CAC", b"CCA", b"GGA", b"TTA"))
    block = make_block(fixture, tuple(range(fixture.width)), 0, Block)
    cells = leaf_cells((fixture.full << 1) | 1, (0x05,))
    result = strengthen_block(block, (0x05,), (0x03,), cells, Work(500_000), metric=True)
    optimum = scoped_minimum(score_table(fixture), (0x05,), (0x03,))
    require(result["kind"] == "binary_residual_metric" and result["removed"] == [3] and result["separate"] == 2
            and result["metric"]["lower"] == 7 and result["floor"] == optimum == 9,
            "binary-stripped metric and separately charged coordinate do not match exact scope", result, optimum)
    counts["binary_residual_metric_controls"] += 1


def test_projected_case_charts(counts):
    from near_cutoff import Block
    from proof_case_chart import ProjectedCaseCharts

    fixture = Fixture("two-charged-local-ports", b"AAAA", (b"CCAA", b"CCCA", b"AAGA", b"AATA"), frozenset((0x03,)))
    block = make_block(fixture, tuple(range(fixture.width)), 0, Block)
    required = tuple(sorted(fixture.forced))
    universe = (fixture.full << 1) | 1
    atoms = leaf_cells(universe, required)
    actual = scoped_minimum(score_table(fixture), required, ())
    full = ProjectedCaseCharts(universe)
    require(full.strengthen(block, required, (), atoms) == actual == 5,
            "adjacent cell attachment price differs from exhaustive optimum", full.recent, actual)
    require(len(full.recent) == 1 and full.recent[0]["local_floor"] == 3 and full.recent[0]["matching_gain"] == 2,
            "projected chart did not certify the two-site cut price", full.recent)
    limited = ProjectedCaseCharts(universe, joins=1)
    require(limited.strengthen(block, required, (), atoms) == block.lower and limited.stats()["local_open"] == 1
            and limited.stats()["edge_exact"] == 0, "capped local chart implied a coherent edge score", limited.stats())
    counts["projected_case_exact_edge_controls"] += 1
    counts["projected_case_open_cell_controls"] += 1


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--oracle-only", action="store_true", help="run independent arithmetic controls only")
    args = parser.parse_args()
    counts = Counter()
    cases = cases_for_oracle()
    test_cut_cells(cases, counts)
    test_independent_conflict_arithmetic(counts)
    if not args.oracle_only:
        test_engines(cases, counts)
        test_iterative_thresholds(counts)
        test_projected_metrics(counts)
        test_projected_case_charts(counts)
    counts["independent_binary_refinements"] = sum(len(scores) for _, scores, _ in cases)
    for field, value in sorted(counts.items()):
        print(f"{field}={value}")


if __name__ == "__main__":
    main()
