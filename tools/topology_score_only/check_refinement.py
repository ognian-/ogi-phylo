#!/usr/bin/env python3
"""Check bounded score charts against exhaustive small binary trees."""

import argparse
from collections import Counter
from dataclasses import dataclass
from functools import cache
from itertools import product
from math import prod
from random import Random
from types import SimpleNamespace


ALPHABET = b"ACGT"
STUB = -1


def require(condition, *details):
    if not condition:
        raise AssertionError(details)


def bits(mask):
    while mask:
        value = mask & -mask
        yield value.bit_length() - 1
        mask ^= value


@cache
def binary_trees(cover):
    """Enumerate unordered rooted binary topologies over a named leaf mask."""
    if cover & (cover - 1) == 0:
        return (cover.bit_length() - 1,)
    anchor = cover & -cover
    part = (cover - 1) & cover
    trees = []
    while part:
        if part & anchor:
            for left, right in product(binary_trees(part), binary_trees(cover ^ part)):
                trees.append((left, right))
        part = (part - 1) & cover
    return tuple(trees)


@cache
def cover_of(tree):
    return 1 << tree if isinstance(tree, int) else cover_of(tree[0]) | cover_of(tree[1])


@cache
def displayed(tree):
    if isinstance(tree, int):
        return frozenset((1 << tree,))
    return displayed(tree[0]) | displayed(tree[1]) | {cover_of(tree)}


@cache
def compress_clade(tree, selected):
    if cover_of(tree) == selected:
        return STUB
    if isinstance(tree, int):
        return tree
    return tuple(compress_clade(child, selected) for child in tree)


def add_edge(child_costs, state):
    return min(cost + (allele != state) for allele, cost in enumerate(child_costs))


def site_cost(tree, observed, reference, stub=None):
    """Independent four-state Sankoff with a fixed reference across one UA edge."""
    def inside(node):
        if isinstance(node, int):
            known = observed[node] if node != STUB else stub
            return tuple(0 if allele == known else float("inf") for allele in range(4))
        left, right = (inside(child) for child in node)
        return tuple(add_edge(left, allele) + add_edge(right, allele) for allele in range(4))

    return add_edge(inside(tree), reference)


def planes(site_masks):
    return tuple(sum(1 << site for site, mask in enumerate(site_masks) if mask & allele)
                 for allele in (1, 2, 4, 8))


def decode(profile, width):
    return tuple(sum(1 << allele for allele, sites in enumerate(profile) if sites >> site & 1)
                 for site in range(width))


@dataclass(frozen=True)
class Fixture:
    label: str
    reference: bytes
    terminals: tuple
    forced: frozenset = frozenset()

    def __post_init__(self):
        require(len(self.reference) > 0 and all(len(leaf) == len(self.reference) for leaf in self.terminals),
                "inconsistent fixture", self.label)

    @property
    def full(self):
        return (1 << len(self.terminals)) - 1

    @property
    def width(self):
        return len(self.reference)

    @property
    def all_sites(self):
        return (1 << self.width) - 1

    @property
    def observations(self):
        return tuple((tuple(ALPHABET.index(leaf[pos]) for leaf in self.terminals),
                      ALPHABET.index(self.reference[pos]))
                     for pos in range(self.width))

    @property
    def profiles(self):
        return tuple(planes([1 << ALPHABET.index(state) for state in genome]) for genome in self.terminals)

    @property
    def ref_profile(self):
        return planes([1 << ALPHABET.index(state) for state in self.reference])

    def binary_site_split(self, site):
        observed, reference = self.observations[site]
        if len(set(observed) | {reference}) != 2:
            return None
        return sum(1 << leaf for leaf, state in enumerate(observed) if state != reference)


def fixtures():
    yield Fixture("fixed-reference-ua", b"AACCTT",
                  (b"CCCCTT", b"CCCCTT"))
    yield Fixture("conflicting-binary-sites", b"AACCTGTT",
                  (b"AACCTGTA", b"AAACTGTT", b"CCCCCGTT", b"CCACTATC"))
    yield Fixture("nested-scaffold", b"CCTCGATGC",
                  (b"TTGGATTGT", b"TTAGATTGT", b"TTCCGGTAC", b"CCTCACAGC", b"CCTCATCGC", b"CCTACATGT"),
                  frozenset((0b000011, 0b000111, 0b011000)))
    yield Fixture("free-five", b"AGTCATTA", (b"CATCACAA", b"CGTCAATA", b"ACTGATTT", b"GTACGCTA", b"CGTCAATG"))
    rng = Random(1349283)
    for count in (4, 5, 6):
        base_sites = 6
        columns = [[rng.randrange(4) for _ in range(count + 1)] for _ in range(base_sites)]
        # Repeated original coordinates retain their full weight.
        columns.extend((columns[0], columns[2], columns[2]))
        genomes = tuple(bytes(ALPHABET[alleles[index]] for alleles in columns) for index in range(count + 1))
        yield Fixture(f"deterministic-{count}-tips", genomes[-1], genomes[:-1])


def exact_scores(fixture):
    return {tree: sum(site_cost(tree, observed, reference) for observed, reference in fixture.observations)
            for tree in binary_trees(fixture.full) if fixture.forced <= displayed(tree)}


def immediate_children(required, owner):
    contained = [clade for clade in required if clade != owner and clade & owner == clade]
    direct = [clade for clade in contained if not any(clade != above and clade & above == clade for above in contained)]
    free = owner ^ sum(direct)
    return frozenset(direct + [1 << rank for rank in bits(free)])


def check_exterior(fixture, admissible, hierarchy, OutsideDemand, counts):
    children = hierarchy(set(fixture.forced), fixture.full)
    outside = OutsideDemand(fixture.profiles, fixture.ref_profile, fixture.all_sites, children)
    observations = fixture.observations
    for owner, child_covers in children.items():
        require(set(child_covers) == immediate_children(fixture.forced, owner),
                "scaffold children differ", fixture.label, owner, child_covers)
        region = outside.region(owner, child_covers)
        for subset in range(1, 1 << len(child_covers)):
            clade = sum(child_covers[index] for index in bits(subset))
            exteriors = {compress_clade(tree, clade) for tree in admissible if clade in displayed(tree)}
            require(exteriors, "legal region has no exterior refinement", fixture.label, owner, subset)
            exact = tuple(tuple(min(site_cost(tree, observed, reference, allele) for tree in exteriors)
                                for allele in range(4))
                          for observed, reference in observations)
            scalar, interface = region.message(subset)
            masks = decode(interface, fixture.width)
            require(scalar == sum(min(site) for site in exact),
                    "outside base differs", fixture.label, owner, subset, scalar, exact)
            for mask, costs in zip(masks, exact, strict=True):
                expected = sum(1 << allele for allele, cost in enumerate(costs) if cost == min(costs))
                require(mask == expected and all(cost == min(costs) + (not (mask >> allele & 1))
                                                 for allele, cost in enumerate(costs)),
                        "outside four-state mismatch", fixture.label, owner, subset, mask, costs)
            counts["outside_interfaces"] += 1
            counts["outside_state_scores"] += fixture.width * 4
            if len(exteriors) > 1:
                counts["outside_multi_topology_interfaces"] += 1


def profile_cost(first, cost_a, second, cost_b, exterior, width):
    site_a, site_b = decode(first, width), decode(second, width)
    outside_base, outside_masks = (0, (15,) * width) if exterior is None else (exterior[0], decode(exterior[1], width))
    score = cost_a + cost_b + outside_base
    for a, b, demand in zip(site_a, site_b, outside_masks, strict=True):
        join = a & b
        score += (not join) + (not ((join or (a | b)) & demand))
    return score


def check_pruner(PrejoinPruner, PruningCap, counts):
    rng = Random(922813)
    for width in (1, 7, 33, 65):
        for chunk in (1, 3, 32):
            def generate():
                return planes([rng.randint(1, 15) for _ in range(width)])

            first = {generate(): rng.randrange(9) for _ in range(8)}
            second = {generate(): rng.randrange(9) for _ in range(8)}
            for outside in (None, (5, generate())):
                costs = {(a, b): profile_cost(a, cost_a, b, cost_b, outside, width)
                         for (a, cost_a), (b, cost_b) in product(first.items(), second.items())}
                values = sorted(costs.values())
                pivot = values[len(values) // 2]
                for cutoff in (min(values) - 1, pivot - 1, pivot, max(values)):
                    pruner = PrejoinPruner((1 << width) - 1, cutoff, chunk_size=chunk)
                    actual = set()
                    for a, cost_a, b, cost_b in pruner.pairs(first, second, outside):
                        if len(first) > len(second):
                            a, cost_a, b, cost_b = b, cost_b, a, cost_a
                        require((a, b) not in actual and first[a] == cost_a and second[b] == cost_b,
                                "unrecognized or repeated yielded pair", width, chunk)
                        actual.add((a, b))
                    feasible = {pair for pair, total in costs.items() if total <= cutoff}
                    missed = feasible - actual
                    require(not missed, "cutoff pruned feasible pairs", width, chunk, outside, cutoff,
                            {pair: costs[pair] for pair in missed})
                    metrics = pruner.metrics()
                    require(metrics["pair_domain"] == len(costs) and metrics["pair_passed"] == len(actual)
                            and metrics["pair_unprocessed"] == 0, "completed pair ledger differs", metrics)
                    for key in ("pair_skipped_suffix", "pair_skipped_group", "pair_skipped_exact"):
                        counts[key] += metrics.get(key, 0)
                    counts["pair_cutoff_queries"] += 1
                    counts["scored_reference_pairs"] += len(costs)
                    counts["exact_equality_pairs"] += values.count(cutoff)
                    counts["pair_oracle_excluded"] += len(costs) - len(actual)
    pruner = PrejoinPruner(1, 10, probe_cap=0)
    first = {planes((1,)): 0}
    second = {planes((2,)): 0}
    try:
        list(pruner.pairs(first, second))
    except PruningCap:
        require(pruner.metrics()["pair_unprocessed"] == 1, "capped probe lost an unresolved pair")
        counts["interrupted_pair_queries"] += 1
    else:
        raise AssertionError("pruning probe cap did not interrupt")


def chart_query(fixture, ScoreChart, hierarchy, forced, forbidden, cutoff, algorithm,
                *, joins=200_000, rows=100_000):
    options = SimpleNamespace(join_cap=joins, row_cap=rows, dominance=6, cutoff=cutoff, forbidden=forbidden,
                              prune=algorithm if cutoff is not None else "none", chunk_size=3, probe_cap=None)
    children = hierarchy(set(forced), fixture.full)
    chart = ScoreChart(fixture.profiles, fixture.ref_profile, fixture.all_sites, children, options)
    roots = chart.eval(fixture.full)
    total = chart.price_root(roots)
    if cutoff is not None and total is not None and total > cutoff:
        require(algorithm in ("none", "cost"), "mask pruning left an above-cutoff root", fixture.label, algorithm)
        return None
    return total


def check_chart(fixture, scores, ScoreChart, ChartCap, hierarchy, counts):
    scope_minimum = min(scores.values())
    require(scope_minimum > 0, "positive cutoff fixture expected", fixture.label)
    if fixture.label == "fixed-reference-ua":
        require(scope_minimum == 2, "fixed-reference control lost its UA changes", scope_minimum)
    for algorithm in ("none", "cost", "demand", "group"):
        cutoffs = (None,) if algorithm == "none" else (scope_minimum - 1, scope_minimum, scope_minimum + 1)
        for cutoff in cutoffs:
            actual = chart_query(fixture, ScoreChart, hierarchy, fixture.forced, frozenset(), cutoff, algorithm)
            expected = scope_minimum if cutoff is None or cutoff >= scope_minimum else None
            require(actual == expected, "fixed-reference total differs", fixture.label, algorithm, cutoff, actual, expected)
            counts["chart_target_queries"] += 1
    try:
        chart_query(fixture, ScoreChart, hierarchy, fixture.forced, frozenset(), None, "none", joins=0)
    except ChartCap:
        counts["interrupted_chart_queries"] += 1
    else:
        raise AssertionError(("work cap did not interrupt", fixture.label))

    clades = {clade for site in range(fixture.width)
              if (clade := fixture.binary_site_split(site)) is not None and 1 < clade.bit_count() < len(fixture.terminals)}
    # Include active and absent nontrivial clades even when multistate fixtures
    # supply no binary site with that induced split.
    clades |= set(fixture.forced)
    if len(fixture.terminals) >= 3:
        clades.update((0b011, 0b101))
    for split in sorted(clades):
        present = {tree: score for tree, score in scores.items() if split in displayed(tree)}
        absent = {tree: score for tree, score in scores.items() if split not in displayed(tree)}
        require(len(present) + len(absent) == len(scores) and not present.keys() & absent.keys(),
                "split cases fail exhaustion", fixture.label, split)
        for included, domain in ((True, present), (False, absent)):
            if included and not present:
                # A nonlaminar requirement fails topology validation before
                # any score evaluation. Its exact support is empty.
                try:
                    hierarchy(set(fixture.forced) | {split}, fixture.full)
                except (AssertionError, ValueError):
                    counts["incompatible_present_cases"] += 1
                else:
                    raise AssertionError(("invalid scaffold accepted", fixture.label, split))
                continue
            expect = min(domain.values(), default=None)
            if expect is None:
                cutoffs = (None, scope_minimum, scope_minimum + 10)
            else:
                cutoffs = (None, expect - 1, expect, expect + 1)
            forced = fixture.forced | {split} if included else fixture.forced
            forbidden = frozenset() if included else frozenset((split,))
            for cutoff in cutoffs:
                value = chart_query(fixture, ScoreChart, hierarchy, forced, forbidden, cutoff, "group")
                allowed = expect if expect is not None and (cutoff is None or cutoff >= expect) else None
                require(value == allowed, "split branch disagrees with exhaustive support", fixture.label, split,
                        included, cutoff, value, allowed)
                counts["split_branch_queries"] += 1
        minima = [min(domain.values()) for domain in (present, absent) if domain]
        require(min(minima) == scope_minimum, "present/omit union changed optimum", fixture.label, split)
        if len(set(minima)) == 2:
            counts["unequal_branch_minima"] += 1
        counts["split_conservation_controls"] += 1


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--oracle-only", action="store_true", help="check the small exhaustive input basis only")
    args = parser.parse_args()
    counts = Counter()
    if not args.oracle_only:
        from outside import OutsideDemand
        from pruning import PrejoinPruner, PruningCap
        from refinement_chart import ChartCap, ScoreChart, hierarchy
        check_pruner(PrejoinPruner, PruningCap, counts)
    for fixture in fixtures():
        scores = exact_scores(fixture)
        count = len(fixture.terminals)
        total_binary = prod(range(1, 2 * count - 2, 2))
        require(len(binary_trees(fixture.full)) == total_binary and 0 < len(scores) <= total_binary,
                "incomplete binary enumeration", fixture.label)
        counts["fixtures"] += 1
        counts["exhaustive_binary_refinements"] += len(scores)
        if not args.oracle_only:
            check_exterior(fixture, scores, hierarchy, OutsideDemand, counts)
            check_chart(fixture, scores, ScoreChart, ChartCap, hierarchy, counts)
    if not args.oracle_only:
        for field in ("pair_skipped_group", "pair_oracle_excluded", "exact_equality_pairs", "outside_multi_topology_interfaces",
                      "split_conservation_controls", "unequal_branch_minima", "incompatible_present_cases"):
            require(counts[field] > 0, "oracle did not exercise expected case", field)
    for key, value in sorted(counts.items()):
        print(f"{key}={value}")


if __name__ == "__main__":
    main()
