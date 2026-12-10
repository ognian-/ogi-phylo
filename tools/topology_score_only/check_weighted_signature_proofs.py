#!/usr/bin/env python3
"""Independent exhaustive controls for weighted columns and optimal graph families."""

import argparse
from collections import Counter
from dataclasses import replace
from fractions import Fraction
from itertools import combinations, product
from math import ceil

from check_near_cutoff_proof import exact_induced, hamming, leaf_cells, make_block, matrix, pack_row, score_table
from check_refinement import Fixture, binary_trees, displayed, require, site_cost


def expect_bad(action, why):
    try:
        action()
    except ValueError:
        return
    raise AssertionError(why)


def weighted_oracle(counts):
    from weighted_column_proof import WeightedTerm, weighted_floor

    base = matrix("overlapping-incompatible-pairs", 4, (0x03, 0x05, 0x09))
    fixture = Fixture(base.label, base.reference + b"A",
                      tuple(row + bytes((state,)) for row, state in zip(base.terminals, b"ACGT", strict=True)))
    original = {1: 1, 2: 1, 3: 1, 4: 3}
    columns = fixture.observations
    all_scores = [tuple(site_cost(tree, observed, ref) for observed, ref in columns) for tree in score_table(fixture)]
    group_menus = ((1, 2), (1, 3), (2, 3))
    floors = [min(sum(scores[site - 1] for site in group) for scores in all_scores) for group in group_menus]
    require(tuple(floors) == (3, 3, 3) and min(map(sum, all_scores)) == 8,
            "overlap fixture lost its known score", floors)
    terms = [WeightedTerm(sites=sites, lower=lower, coefficient=Fraction(1, 2))
             for sites, lower in zip(group_menus, floors, strict=True)]
    actual = weighted_floor(original, terms)
    require(isinstance(actual, Fraction) and actual == Fraction(15, 2) and ceil(actual) == 8,
            "weighted triangle failed to round the combined rational once", actual)
    require(actual == weighted_floor({site: value for site, value in original.items() if site != 4}, terms) + 3,
            "uncovered fixed-reference singleton counted incorrectly", actual)
    require(ceil(actual + 1) > min(map(sum, all_scores)),
            "fixture no longer detects adding an old bridge debit already paid by excess")
    counts["fractional_triangle_controls"] += 1
    counts["separate_singleton_residual_controls"] += 1
    for first, second, third in product(range(5), repeat=3):
        numerators = (first, second, third)
        if max(first + second, first + third, second + third) > 4:
            continue
        test_terms = [WeightedTerm(sites=sites, lower=lower, coefficient=Fraction(numerator, 4))
                      for sites, lower, numerator in zip(group_menus, floors, numerators, strict=True) if numerator]
        actual = weighted_floor(original, test_terms)
        expected = 6 + Fraction(sum(numerators), 4)
        require(actual == expected and all(ceil(actual) <= sum(scores) for scores in all_scores),
                "weighted certificate exceeds a full observed topology score", numerators, expected, actual)
        counts["feasible_rational_weight_allocations"] += 1

    denominator = 1 << 80
    epsilon = WeightedTerm((1, 2), 3, Fraction(1, denominator))
    tiny = weighted_floor(original, [epsilon])
    require(tiny == Fraction(6 * denominator + 1, denominator) and ceil(tiny) == 7 and float(tiny) == 6.0,
            "fractional rounding lost sub-float quantum", tiny)
    counts["integer_rounding_below_float_precision"] += 1

    invalid = ((WeightedTerm((1, 2), 3, Fraction(1, 2)),
                WeightedTerm((1, 3), 3, Fraction(denominator // 2 + 1, denominator))),
               (WeightedTerm((1, 2), 3, Fraction(-1, 6)),),
               (WeightedTerm((1, 1), 3, Fraction(1, 2)),),
               (WeightedTerm((1, 97), 3, Fraction(1, 2)),))
    for ledger in invalid:
        expect_bad(lambda: weighted_floor(original, ledger), "invalid fractional certificate was accepted")
        counts["invalid_rational_ledgers_refused"] += 1
    capped_weighted_search(fixture, counts)


def joint_column_controls(counts):
    from joint_column_proof import (ColumnInequality, Congruence, column_bound, replay_packing,
                                    replay_parity, surplus_sum_bound, threshold_disjunction_bound)

    singletons = {1: 1, 2: 1, 3: 1, 4: 0}
    rows = {index: column_bound(sites, 3, singletons)
            for index, sites in enumerate(((1, 2), (1, 3), (2, 3)))}
    rows[3] = ColumnInequality(((4, 1),), Fraction(1, 2))
    allocation = {0: Fraction(1, 2), 1: Fraction(1, 2), 2: Fraction(1, 2), 3: 1}
    dual = {site: Fraction(1, 2) for site in singletons}
    replay = replay_packing(singletons, rows, allocation, dual)
    require(replay.lower == replay.rational_lower == replay.rational_dual == 5 and replay.proves_optimum,
            'joint primal and dual did not agree exactly')
    seen = []
    parity = replay_parity(singletons, rows, [allocation, allocation], Congruence(2, {0: 1, 1: 1, 2: 1}),
                           verify_term=seen.append)
    require(parity.lower == 6 and parity.active_terms == 4 and parity.live_sites == 4 and seen == [0, 1, 2, 3],
            'tight integer triangle or positive-row replay changed')
    counts['joint_primal_dual_and_integer_triangle'] += 1

    # Unequal thresholds exercise rational site loads and clearing denominators.
    blocks = [column_bound((1,), 3, singletons), column_bound((2,), 4, singletons)]
    threshold = threshold_disjunction_bound(blocks, ((0, 2), (1, 3)))
    numeric_rank = surplus_sum_bound(blocks, (0, 1), 2)
    require(threshold.excess == 3 and threshold.coefficients == ((1, Fraction(1, 2)), (2, Fraction(1, 3)))
            and numeric_rank.excess == 7, 'unequal threshold or full rank normalized incorrectly')
    replay = replay_packing(singletons, {0: threshold}, {0: 2}, {1: 6})
    require(replay.rational_lower == 9 and replay.proves_optimum and replay.loads[2] == Fraction(2, 3),
            'unequal threshold did not charge exact coordinate capacity')
    independent = ColumnInequality(((3, 1),), 1)
    rational = ColumnInequality(((1, Fraction(1, 2)), (2, Fraction(1, 2))), Fraction(1, 2))
    # The first packing leaves sites 1 and 2 at zero. The second requires
    # their excesses to sum to one after clearing the row denominators.
    face = replay_parity(singletons, {0: independent, 1: rational}, [{0: 1}, {1: 2}],
                         Congruence(2, {1: 1}))
    require(face.lower == 5 and face.live_sites == 0,
            'rational equalities or intersection of spare capacity failed')
    counts['joint_rational_threshold_and_scaled_parity'] += 1

    for rejected in (
            lambda: replay_packing(singletons, rows, {0: Fraction((1 << 80) + 1, 1 << 80)}),
            lambda: replay_packing(singletons, rows, {0: 0.5}),
            lambda: replay_packing(singletons, rows, allocation, {1: 1, 2: 1}),
            lambda: replay_parity(singletons, rows, [allocation], Congruence(2, {0: 1})),
            lambda: replay_parity(singletons, rows, [{0: 1}], Congruence(2, {1: 1})),
            lambda: replay_parity(singletons, rows, [allocation, {0: 1}], Congruence(2, {0: 1})),
            lambda: surplus_sum_bound(blocks, (0, 0), 2)):
        expect_bad(rejected, 'invalid joint column certificate was accepted')
        counts['invalid_joint_column_certificates_refused'] += 1


def capped_weighted_search(fixture, counts):
    from forced_block_bounds import Work
    from near_cutoff import Block, NearCutoff
    from weighted_column_proof import replay_weighted_columns, search_weighted_columns

    observed = (*fixture.terminals, fixture.reference)
    columns = {pos + 1: tuple(sum(1 << rank for rank, row in enumerate(observed) if row[pos] == state)
                              for state in sorted({row[pos] for row in observed})) for pos in range(fixture.width)}
    blocks = [make_block(fixture, sites, index, Block) for index, sites in enumerate(((0, 1), (2,), (3,)))]
    basis = NearCutoff(blocks, columns, fixture.full + 1, (0x03, 0x05, 0x09), 8, {}, 7)
    capped = search_weighted_columns(basis, basis, Work(1))
    measured = replay_weighted_columns(basis, basis, capped, Work(1_000))
    require(not capped["screen_complete"] and capped["lower"] == measured["lower"] == 7
            and capped["rational_total"] == "7", "weighted cap lost the sealed partition or double-charged", capped, measured)
    counts["capped_weighted_search_replays_previous_floor"] += 1


def complete_networks(observed, minimum=None):
    """Enumerate all tied minimal unseen subsets in the observed-allele cube."""
    allowed = tuple(bytes(chars) for chars in product(*(sorted(set(column)) for column in zip(*observed, strict=True))))
    named = set(observed)
    candidates = set(allowed) - named
    neighbors = {row: {other for other in allowed if hamming(row, other) == 1} for row in allowed}
    sizes = range(len(candidates) + 1) if minimum is None else (minimum,)
    for count in sizes:
        witnesses = set()
        for chosen in combinations(sorted(candidates), count):
            targets = named | set(chosen)
            pending = [observed[0]]
            reached = {observed[0]}
            for row in pending:
                new = neighbors[row] & targets - reached
                reached.update(new)
                pending.extend(new)
            if targets == reached:
                witnesses.add(tuple(sorted(map(pack_row, chosen))))
        if witnesses:
            return count, witnesses
    return None, set()


def signature_fixtures():
    yield Fixture("observed-zero-cut-junction", b"AA", (b"CA", b"AC", b"AA"))
    yield Fixture("shared-leaf-genome-at-zero-cut", b"A", (b"C", b"C", b"C", b"A"))
    yield Fixture("two-observed-groups-cannot-straddle", b"A", (b"A", b"A", b"C", b"C"))
    yield Fixture("four-state-several-minimum-connectors", b"AA", (b"CC", b"GG", b"TT"))
    yield Fixture("binary-several-minimum-connectors", b"AAAA", (b"CCAA", b"CACA", b"ACCC"))
    yield Fixture("repeated-reference-and-alternative-tip", b"AAA", (b"ACC", b"CAC", b"CCA", b"ACC", b"AAA"))


def network_oracle(counts):
    from connector_signatures import floor_networks
    from forced_block_bounds import Work
    from near_cutoff import Block

    for fixture in signature_fixtures():
        observed = tuple(dict.fromkeys((fixture.reference, *fixture.terminals)))
        connectors, expected = complete_networks(observed)
        optimum = min(score_table(fixture).values())
        require(connectors is not None and optimum == len(observed) - 1 + connectors,
                "fixed-reference tree and graph optima disagree", fixture.label, connectors, optimum)
        block = make_block(fixture, tuple(range(fixture.width)), 0, Block)
        complete = floor_networks(block.projected, fixture.width, optimum, Work(500_000))
        require(complete.complete and set(complete.configurations) == expected
                and len(set(complete.configurations)) == len(complete.configurations),
                "complete minimum-connector family differs from exhaustive vertex subsets", fixture.label, complete, expected)
        require(sum(tips.bit_count() for tips in block.projected.values()) == len(fixture.terminals) + 1,
                "genotype projection lost repeated named tips or the fixed reference", fixture.label)
        counts["exact_minimum_connector_families"] += 1
        counts["exhaustively_verified_optimum_networks"] += len(expected)
        if fixture.label == "four-state-several-minimum-connectors":
            for name, options, allowed in (("work_cap", {}, 0), ("vertex_cap", {"vertex_limit": 1}, 500_000),
                                           ("prefix_cap", {"prefix_limit": 1}, 500_000),
                                           ("network_cap", {"network_limit": 1}, 500_000)):
                partial = floor_networks(block.projected, fixture.width, optimum, Work(allowed), **options)
                require(not partial.complete and partial.reason == name and set(partial.configurations) <= expected,
                        "capped network family claimed completeness or a false witness", name, partial)
                counts["open_floor_network_families"] += 1

    cut_oracle(counts)
    joint_signature_oracle(counts)


def cut_oracle(counts):
    from connector_signatures import floor_networks
    from forced_block_bounds import Work
    from near_cutoff import Block
    from signature_case_proof import network_cut_possible

    for fixture in signature_fixtures():
        scores = score_table(fixture)
        floor = min(scores.values())
        present = set().union(*(displayed(tree) for tree, score in scores.items() if score == floor))
        block = make_block(fixture, tuple(range(fixture.width)), 0, Block)
        universe = (fixture.full << 1) | 1
        networks = floor_networks(block.projected, fixture.width, floor, Work(500_000))
        for split in range(1, fixture.full):
            if split.bit_count() < 2:
                continue
            possible = any(network_cut_possible(block.projected, unseen, fixture.width, split, universe)
                           for unseen in networks.configurations)
            require(possible == (split in present), "cut family differs from exhaustive exact projected trees",
                    fixture.label, hex(split), possible, split in present)
            counts["independent_network_cut_comparisons"] += 1
            if fixture.label == "observed-zero-cut-junction" and split == 3:
                require(possible, "an observed zero-edge junction with labels on only one side was rejected")
                counts["observed_unlabelled_side_junction_controls"] += 1
            if fixture.label == "two-observed-groups-cannot-straddle" and split == 5:
                require(not possible, "two observed genotypes appeared to share one zero edge")
                counts["unrealizable_double_junction_controls"] += 1


def joint_signature_oracle(counts):
    from connector_signatures import floor_networks
    from forced_block_bounds import Work
    from near_cutoff import Block, NearCutoff
    from signature_case_proof import binary_arm_cover, compare_scope

    arms = (0x03, 0x05, 0x06)
    fixture = matrix("proper-three-arm-exact-signature-conflict", 4,
                     (arms[0], arms[1], arms[1], arms[2], arms[0], arms[2]), (0x07,))
    blocks = [make_block(fixture, (2 * index, 2 * index + 1), index, Block) for index in range(3)]
    scores = score_table(fixture)
    basis = NearCutoff(blocks, {}, fixture.full + 1, arms, max(scores.values()), {}, 9)
    networks = {index: floor_networks(block.projected, 2, 3, Work(50_000)) for index, block in enumerate(blocks)}
    report = compare_scope(basis, (tuple(fixture.forced), ()), networks, Work(50_000), arms)
    require(not report["excluded"] and len(report["paired_bridges"]) == 3
            and all(row["excluded"] is False for row in report["paired_bridges"]),
            "pair comparison manufactured a triple exclusion", report)
    expected = [set() for _ in blocks]
    for tree, total in scores.items():
        covers = displayed(tree)
        if not fixture.forced <= covers:
            continue
        (arm,) = set(arms) & covers
        require(total == 10, "scope no longer has a strict triple-only surplus", tree, total)
        costs = [site_cost(tree, observed, ref) for observed, ref in fixture.observations]
        for index in range(3):
            if sum(costs[2 * index:2 * index + 2]) == 3:
                expected[index].add(arm)
    banned = [{int(mask, 16) for mask in report["families"][str(index)]["always_banned"]} for index in range(3)]
    require(banned == [set(arms) - family for family in expected] and not binary_arm_cover(arms, banned),
            "complete family arm cover misses actual triple incompatibility", expected, banned, report)
    for family in combinations(range(3), 2):
        require(len(binary_arm_cover(arms, [banned[index] for index in family])) == 1,
                "some pair should retain a feasible resolution", family, banned)
        counts["compatible_signature_pairs"] += 1
    counts["incompatible_complete_signature_triples"] += 1

    networks[2] = floor_networks(blocks[2].projected, 2, 3, Work(50_000), network_limit=0)
    partial = compare_scope(basis, (tuple(fixture.forced), ()), networks, Work(50_000), arms)
    require(not partial["families"]["2"]["complete"] and partial["families"]["2"]["always_banned"] is None
            and not partial["excluded"] and len(binary_arm_cover(arms, [banned[0], banned[1], None])) == 1,
            "incomplete family sealed the third branch", partial)
    counts["incomplete_signature_triple_stays_open"] += 1


def repeated_genome_oracle(counts):
    from genome_repeat_bound import RepeatedGenomeFloors
    from near_cutoff import Block

    cases = ((Fixture("three-genotypes-share-one-cut", b"A", (b"A", b"C", b"G", b"C", b"G"),
                      frozenset((0x07,))), 4, 4),
             (Fixture("two-independent-repeated-groups", b"A", (b"A", b"C", b"G", b"T", b"C", b"G", b"T"),
                      frozenset((0x03, 0x0C))), 5, 5),
             (Fixture("two-genotypes-in-three-separated-cells", b"A", (b"A", b"C", b"A", b"C", b"C"),
                      frozenset((0x03, 0x0C))), 3, 3),
             (Fixture("extra-occurrence-above-a-connector-floor", b"AA", (b"AA", b"CC", b"CC"),
                      frozenset((0x03,))), 3, 4),
             (Fixture("zero-cut-through-nonshared-observed-reference", b"AA", (b"CA", b"AC", b"AA"),
                      frozenset((0x03,))), 2, 2))
    for fixture, want_floor, want_optimum in cases:
        intrinsic = exact_induced(tuple(dict.fromkeys((*fixture.terminals, fixture.reference))))
        block = replace(make_block(fixture, tuple(range(fixture.width)), 0, Block), lower=intrinsic)
        required = tuple(sorted(fixture.forced))
        cells = tuple(sorted(leaf_cells((fixture.full << 1) | 1, required)))
        retained = [tree for tree in binary_trees(fixture.full) if fixture.forced <= displayed(tree)]
        scores = [sum(site_cost(tree, observed, ref) for observed, ref in fixture.observations) for tree in retained]
        exact = RepeatedGenomeFloors((block,))(block, required, (), cells)
        capped = RepeatedGenomeFloors((block,), cover_cap=0)(block, required, (), cells)
        require(intrinsic <= capped <= exact == want_floor and min(scores) == want_optimum
                and all(exact <= score for score in scores),
                "duplicate-occurrence debit exceeds real constrained score", fixture.label, intrinsic, exact, capped, min(scores))
        counts["repeated_genome_explicit_scopes"] += 1
        counts["topologies_checked_against_repeat_debits"] += len(scores)
        counts["capped_repeat_covers_preserve_sound_floor"] += 1


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--weighted", action="store_true", help="check the rational column proof")
    parser.add_argument("--networks", action="store_true", help="check exhaustive minimum connector networks")
    parser.add_argument("--repeats", action="store_true", help="check duplicate-genome occurrence floors")
    args = parser.parse_args()
    counts = Counter()
    all_checks = not (args.weighted or args.networks or args.repeats)
    if args.weighted or all_checks:
        weighted_oracle(counts)
        joint_column_controls(counts)
    if args.networks or all_checks:
        network_oracle(counts)
    if args.repeats or all_checks:
        repeated_genome_oracle(counts)
    for field, value in sorted(counts.items()):
        print(f"{field}={value}")


if __name__ == "__main__":
    main()
