#!/usr/bin/env python3
"""Check coherent exterior profiles against complete small topology refinements."""

import argparse
from collections import Counter
from itertools import product
from random import Random
from types import SimpleNamespace

from check_refinement import (Fixture, binary_trees, bits, compress_clade, decode, displayed,
                              fixtures, immediate_children, planes, require, site_cost)


def case_fixtures():
    yield Fixture("coherent-crossing-columns", b"AA", (b"AA", b"AA", b"CC", b"CA", b"AC"),
                  frozenset((0b00011,)))
    for fixture in fixtures():
        if fixture.label in ("fixed-reference-ua", "nested-scaffold", "free-five"):
            yield fixture
    repeat = 19
    yield Fixture("cross-word-original-columns", b"ACGT" * repeat,
                  tuple(genome * repeat for genome in (b"CCGT", b"ACGT", b"AGGA", b"AAGT")),
                  frozenset((0b0011,)))


def scopes(fixture, child_graph):
    require(set(child_graph) == fixture.forced | {fixture.full}, "missing scaffold regions", fixture.label)
    trees = [tree for tree in binary_trees(fixture.full) if fixture.forced <= displayed(tree)]
    scope_rows = [(tree, displayed(tree)) for tree in trees]
    for owner, child_covers in child_graph.items():
        require(set(child_covers) == immediate_children(fixture.forced, owner), "wrong child partition", fixture.label)
        for subset in range(1, 1 << len(child_covers)):
            clade = sum(child_covers[index] for index in bits(subset))
            exteriors = {compress_clade(tree, clade) for tree, clades in scope_rows if clade in clades}
            require(exteriors, "valid cut has no exterior refinement", fixture.label, owner, subset)
            yield owner, subset, clade, exteriors


def exact_profiles(fixture, exteriors):
    """Enumerate closed costs at each conditioned cut state without Fitch folds."""
    exact = set()
    observations = fixture.observations
    for topology in exteriors:
        minimum_sum = 0
        masks = []
        for observed, reference in observations:
            costs = tuple(site_cost(topology, observed, reference, stub=state) for state in range(4))
            minimum = min(costs)
            require(all(cost in (minimum, minimum + 1) for cost in costs),
                    "outside unit-edge query does not have a closed profile", costs)
            minimum_sum += minimum
            masks.append(sum(1 << state for state, cost in enumerate(costs) if cost == minimum))
        exact.add((minimum_sum, planes(masks)))
    return exact


def cheapest_by_mask(profiles):
    prices = {}
    for baseline, masks in profiles:
        prices[masks] = min(baseline, prices.get(masks, baseline))
    return {(baseline, masks) for masks, baseline in prices.items()}


def quote(profile, allowed, width):
    baseline, mask_planes = profile
    return baseline + sum(not (demand & supplied) for demand, supplied in zip(decode(mask_planes, width), allowed, strict=True))


def dominates(first, second, width):
    base_a, masks_a = first
    base_b, masks_b = second
    extra = sum(bool(mask_b & ~mask_a)
                for mask_a, mask_b in zip(decode(masks_a, width), decode(masks_b, width), strict=True))
    return base_a + extra <= base_b


def query_masks(width, rng):
    if width == 2:
        yield from product(range(1, 16), repeat=2)
        return
    for allele in (1, 2, 4, 8, 15):
        yield (allele,) * width
    for _ in range(5):
        yield tuple(rng.randint(1, 15) for _ in range(width))


def check_frontier(fixture, exact, raw, compact, rng, counts):
    require(raw is not None and compact is not None, "small independent exterior was capped", fixture.label)
    require(set(raw) == cheapest_by_mask(exact) and len(raw) == len(set(raw)),
            "complete exterior masks or baselines differ", fixture.label, len(raw), len(exact))
    require(compact and set(compact) <= exact and len(compact) == len(set(compact)),
            "compacted exterior contains an unsupported profile", fixture.label)
    require([base for base, _ in compact] == sorted(base for base, _ in compact),
            "exterior cannot be safely scanned by ascending scalar price", fixture.label)
    for profile in raw:
        require(any(dominates(retained, profile, fixture.width) for retained in compact),
                "compaction lost a pointwise exterior response", fixture.label, profile)
    for masks in query_masks(fixture.width, rng):
        expected = min(quote(row, masks, fixture.width) for row in exact)
        actual = min(quote(row, masks, fixture.width) for row in compact)
        require(actual == expected, "coherent mixed-state price differs", fixture.label, masks, actual, expected)
        counts["checked_attachment_queries"] += 1
    counts["raw_profile_rows"] += len(raw)
    counts["dominated_profile_rows"] += len(raw) - len(compact)


def check_gate(fixture, exact, bank, CoherentGate, counts):
    left = (1,) * fixture.width
    right = (2,) * fixture.width
    inside_cost = 4
    joins = tuple((a & b) or (a | b) for a, b in zip(left, right, strict=True))
    score = inside_cost + fixture.width + min(quote(row, joins, fixture.width) for row in exact)
    for cutoff, expected in ((score - 1, False), (score, True)):
        gate = CoherentGate(fixture.all_sites, cutoff)
        scored = gate.accepts(planes(left), planes(right), inside_cost, bank)
        require(scored == expected, "outside gate mispriced a whole join", fixture.label, score, cutoff, scored)
        counts["checked_coherent_gate_queries"] += 1


def check_full_frontiers(fixture, hierarchy, CoherentOutside, OutsideDemand, CoherentGate, counts):
    child_graph = hierarchy(set(fixture.forced), fixture.full)
    raw = CoherentOutside(fixture.profiles, fixture.ref_profile, fixture.all_sites, child_graph,
                          join_cap=100_000, row_cap=100_000, dominance_limit=0)
    compact = CoherentOutside(fixture.profiles, fixture.ref_profile, fixture.all_sites, child_graph,
                              join_cap=100_000, row_cap=100_000, dominance_limit=16)
    rng = Random(83913)
    for owner, subset, clade, exteriors in scopes(fixture, child_graph):
        allowed = child_graph[owner]
        expected = exact_profiles(fixture, exteriors)
        raw_frontier = raw.region(owner, allowed).message(subset)
        compact_frontier = compact.region(owner, allowed).message(subset)
        check_frontier(fixture, expected, raw_frontier, compact_frontier, rng, counts)
        check_gate(fixture, expected, compact_frontier, CoherentGate, counts)
        counts["checked_directional_cuts"] += 1
        counts["unique_exterior_topologies"] += len(exteriors)
        if clade == fixture.full:
            require(set(raw_frontier) == {(0, fixture.ref_profile)}, "root exterior lost the fixed UA",
                    fixture.label, raw_frontier)
            counts["fixed_reference_root_cuts"] += 1
        if fixture.label == "coherent-crossing-columns" and clade == 0b00011 and owner == fixture.full:
            relaxed = OutsideDemand(fixture.profiles, fixture.ref_profile, fixture.all_sites, child_graph)
            lower = quote(relaxed.region(owner, allowed).message(subset), (1, 1), fixture.width)
            actual = min(quote(row, (1, 1), fixture.width) for row in compact_frontier)
            require(lower == 2 and actual == 3, "cross-site coherence did not tighten the bound", lower, actual)
            a = planes((1, 1))
            gate = CoherentGate(fixture.all_sites, 2)
            require(not gate.accepts(a, a, 0, compact_frontier), "coherence did not reject the spurious relaxed gain")
            require(gate.accepts(a, a, 0, None) and gate.metrics()["coherent_unavailable_fallback"] == 1,
                    "unavailable bank was treated as complete")
            g = planes((4, 4))
            gate = CoherentGate(fixture.all_sites, 3)
            require(not gate.accepts(g, g, 0, compact_frontier), "price threshold failed at finite row cost")
            limited = CoherentGate(fixture.all_sites, 3, probe_cap=0)
            require(limited.accepts(g, g, 0, compact_frontier) and limited.metrics()["coherent_cap_fallback"] == 1,
                    "probe cap closed an unresolved coherent query")
            counts["strict_coherence_controls"] += 1


def check_preparation_caps(fixture, hierarchy, CoherentOutside, counts):
    child_graph = hierarchy(set(fixture.forced), fixture.full)
    children = child_graph[fixture.full]
    full = (1 << len(children)) - 1
    easy = full ^ (1 << children.index(1 << (len(fixture.terminals) - 1)))
    hard = 1 << children.index(0b00011)

    def solver(joins, rows):
        return CoherentOutside(fixture.profiles, fixture.ref_profile, fixture.all_sites, child_graph,
                               join_cap=joins, row_cap=rows, dominance_limit=0)

    reference = ((0, fixture.ref_profile),)
    unbounded = solver(10_000, 10_000)
    expected = unbounded.region(fixture.full, children).message(hard)
    work = unbounded.stats()
    exact = solver(work["joins"], work["created_rows"])
    require(expected and exact.region(fixture.full, children).message(hard) == expected,
            "exact preparation allowance lost an exterior")
    for joins, rows, stopped in ((0, 100, "join_cap"), (100, 0, "row_cap"),
                                 (1, 100, "join_cap"), (100, 1, "row_cap")):
        bounded = solver(joins, rows)
        region = bounded.region(fixture.full, children)
        require(region.message(full) == reference, "the fixed reference consumed preparation allowance")
        previous = region.message(easy) if joins and rows else None
        if joins and rows:
            require(previous, "one bounded preparation step should complete")
        require(region.message(hard) is None, "unfinished bank was published", joins, rows)
        stats = bounded.stats()
        require(stats["stop"] == stopped and stats["joins"] <= joins and stats["created_rows"] <= rows,
                "preparation stop differs from its allowance", stats, joins, rows)
        require(region.message(full) == reference and region.message(hard) is None,
                "capped query lost fixed reference or exposed a partial bank")
        if previous is not None:
            require(region.message(easy) == previous, "budget stop discarded the earlier complete exterior")
        after = bounded.stats()
        require(after["joins"] == stats["joins"] and after["created_rows"] == stats["created_rows"],
                "further capped queries consumed preparation allowance")
        counts["checked_preparation_cap_stops"] += 1


def chart_query(fixture, forced, forbidden, cutoff, owner, scores, ScoreChart, hierarchy,
                coherent_joins=10_000, coherent_rows=10_000, coherent_probes=10_000):
    children = hierarchy(set(forced), fixture.full)
    options = SimpleNamespace(join_cap=200_000, row_cap=100_000, dominance=6, cutoff=cutoff,
                              forbidden=forbidden, prune="group", chunk_size=3, probe_cap=None,
                              coherent_owner=owner, coherent_join_cap=coherent_joins,
                              coherent_row_cap=coherent_rows, coherent_probe_cap=coherent_probes,
                              coherent_complement=4)
    chart = ScoreChart(fixture.profiles, fixture.ref_profile, fixture.all_sites, children, options)
    total = chart.price_root(chart.eval(fixture.full))
    expected = min((score for score in scores if score <= cutoff), default=None)
    require(total == expected, "coherent chart changes exact target status", fixture.label, cutoff, total, expected)
    return chart


def score_domain(fixture):
    return {displayed(tree): sum(site_cost(tree, observed, reference) for observed, reference in fixture.observations)
            for tree in binary_trees(fixture.full)}


def check_integrated_correlation(fixture, hierarchy, ScoreChart, counts):
    scores = [score for clades, score in score_domain(fixture).items() if fixture.forced <= clades]
    require(min(scores) == 3, "whole crossing-column control differs")
    owner = 0b00011
    bounded = chart_query(fixture, fixture.forced, (), 2, owner, scores, ScoreChart, hierarchy)
    require(bounded.coherent_gate.metrics()["coherent_pair_rejected"] > 0, "integrated coherent pricing did not reject a join")
    accepted = chart_query(fixture, fixture.forced, (), 3, owner, scores, ScoreChart, hierarchy)
    require(accepted.coherent_gate.metrics()["coherent_pair_matched"] > 0, "coherent gate lost equality")
    for joins, rows, expected in ((0, 10_000, "join_cap"), (10_000, 0, "row_cap")):
        fallback = chart_query(fixture, fixture.forced, (), 2, owner, scores, ScoreChart, hierarchy,
                               coherent_joins=joins, coherent_rows=rows)
        require(fallback.coherent.stats()["stop"] == expected and not fallback.coherent_gate.metrics()["coherent_pair_rejected"],
                "chart used a partial exterior as a proof", expected)
        counts["integrated_preparation_fallbacks"] += 1
    probe_limited = chart_query(fixture, fixture.forced, (), 3, owner, scores, ScoreChart, hierarchy, coherent_probes=0)
    require(probe_limited.coherent_gate.metrics()["coherent_cap_fallback"] > 0, "chart did not retain an unresolved probe")
    counts["integrated_probe_fallbacks"] += 1


def check_release(fixture, hierarchy, ScoreChart, count_allowed_refinements, counts):
    scores = score_domain(fixture)
    base = {clades for clades in scores if fixture.forced <= clades}
    for released in sorted(fixture.forced):
        kept = fixture.forced - {released}
        opened = {clades for clades in scores if kept <= clades}
        omitted = {clades for clades in opened if released not in clades}
        require(opened == base | omitted and not base & omitted and omitted,
                "release fails exhaustive present/omit partition", fixture.label, released)
        for forbidden, domain in ((frozenset(), opened), (frozenset((released,)), omitted)):
            require(count_allowed_refinements(kept, forbidden, fixture.full) == len(domain),
                    "chart release combinatorics differ from full enumeration", fixture.label, released)
            totals = [scores[tree] for tree in domain]
            for cutoff in (min(totals) - 1, min(totals)):
                chart_query(fixture, kept, forbidden, cutoff, fixture.full, totals, ScoreChart, hierarchy)
                counts["integrated_release_queries"] += 1


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--oracle-only", action="store_true", help="check enumeration and independent exterior rows")
    args = parser.parse_args()
    counts = Counter()
    if not args.oracle_only:
        from coherent_gate import CoherentGate
        from coherent_outside import CoherentOutside
        from outside import OutsideDemand
        from refinement_chart import ScoreChart, count_allowed_refinements, hierarchy
    for fixture in case_fixtures():
        if args.oracle_only:
            child_graph = {owner: sorted(immediate_children(fixture.forced, owner))
                           for owner in fixture.forced | {fixture.full}}
            for _, _, _, exteriors in scopes(fixture, child_graph):
                require(exact_profiles(fixture, exteriors), "empty exterior basis", fixture.label)
                counts["unique_exterior_topologies"] += len(exteriors)
            continue
        check_full_frontiers(fixture, hierarchy, CoherentOutside, OutsideDemand, CoherentGate, counts)
        if fixture.label == "coherent-crossing-columns":
            check_preparation_caps(fixture, hierarchy, CoherentOutside, counts)
            check_integrated_correlation(fixture, hierarchy, ScoreChart, counts)
        if fixture.label == "nested-scaffold":
            check_release(fixture, hierarchy, ScoreChart, count_allowed_refinements, counts)
    if not args.oracle_only:
        require(counts["strict_coherence_controls"] == 1 and counts["dominated_profile_rows"] > 0,
                "oracle did not exercise coherent coupling and compaction")
    for key, value in sorted(counts.items()):
        print(f"{key}={value}")


if __name__ == "__main__":
    main()
