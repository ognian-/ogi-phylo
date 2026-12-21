#!/usr/bin/env python3
"""Independent d6 verification of disjoint local substitution factors.

python3 -B tests/topology_family/strassen_regions_check.py R21_ARCHIVE A13_RUN/all TEST.tsv [--events EVENTS.tsv]

Use the verified A13 all-box ledger as a premise. Compute minimum costs
and exact tie counts on each original named region using byte vectors.
Independently enumerate small trees and score them by four-state Sankoff.
The cut_kept column bounds optimal topologies. The original feasible-tree
count remains unchanged.
"""

import argparse
from collections import Counter
from functools import cache, lru_cache, reduce
from itertools import combinations
from math import prod
from operator import or_
from pathlib import Path

from a6_report import ratio
from a13_response import OPTIMAL
from a13_weighted import resolve_banned
from boxes import constraints
from independent import dataset
from joint import read
from optimal import check, clades, trees
from pair_residual import count
from projections import records
from resumed import terminals


FIELDS = "box regions trees kept cut_trees cut_kept".split()
DNA = (1, 2, 4, 8)
SITES = (166, 735, 891, 1170, 1692)
EVENTS = ["box", *map(str, SITES), "H"]
ACCEPT = {735: {1}, 891: {5}, 1170: {1, 9}, 1692: {1, 5}}
K = 0x34108000000


def bits(mask):
    while mask:
        yield mask & -mask
        mask &= mask - 1


def maximal(masks):
    masks = tuple(masks)
    return sorted(m for m in masks if not any(m != other and m & other == m for other in masks))


def units(scope, need):
    """Immediate child clades and the remaining singletons partition a scope."""
    children = maximal(m for m in need if m != scope and m & scope == m)
    used = reduce(or_, children, 0)
    check(sum(children) == used, "overlapping required clades")
    return children + list(bits(scope ^ used))


def select(cut, need):
    sizes = {m: len(units(m, need)) for m in need if m != cut and 3 <= m.bit_count() <= 16}
    eligible = [r for r in sizes if all(arity <= 10 for m, arity in sizes.items() if m & r == m)]
    return maximal(eligible)


def offer(table, key, cost, ways):
    old = table.get(key)
    if old is None or cost < old[0]:
        table[key] = cost, ways
    elif cost == old[0]:
        table[key] = cost, ways + old[1]


def chart(region, need, ban, leaves):
    """Split an actual named scope at the root and retain every raw response."""
    @lru_cache(maxsize=16384)
    def join(x, y):
        merged = bytearray()
        cost = 0
        for a, b in zip(x, y, strict=True):
            common = a & b
            cost += not common
            merged.append(common or (a | b))
        return bytes(merged), cost

    @cache
    def resolve(scope):
        if scope in ban:
            return 0, {}
        if scope in leaves:
            return 1, {leaves[scope]: (0, 1)}
        children = units(scope, need)
        check(2 <= len(children) <= 10, "wrong local arity")
        total, result = 0, {}
        # The first named child stays on the left, so every unordered
        # binary tree belongs to exactly one summand.
        for size in range(1, len(children)):
            for right in combinations(children[1:], size):
                r = sum(right)
                nl, left_rows = resolve(scope ^ r)
                nr, right_rows = resolve(r)
                total += nl * nr
                for x, (a, f) in left_rows.items():
                    for y, (b, g) in right_rows.items():
                        key, extra = join(x, y)
                        offer(result, key, a + b + extra, f * g)
        return total, result

    output = resolve(region)
    resolve.cache_clear()
    join.cache_clear()
    return output


def literal(region, need, ban, leaves):
    """Independent enumeration by insertion, scoring on the four concrete states."""
    tips = list(bits(region))

    def local(m):
        return sum(1 << i for i, t in enumerate(tips) if m & t)

    required, banned = ({local(m) for m in values} for values in (need, ban))

    @cache
    def sankoff(tree):
        if isinstance(tree, int):
            return [tuple(0 if base & mask else len(tips) + 1 for base in DNA)
                    for mask in leaves[tips[tree]]]
        result = []
        for left, right in zip(sankoff(tree[0]), sankoff(tree[1]), strict=True):
            result.append(tuple(min(c + (s != parent) for s, c in enumerate(left)) +
                                min(c + (s != parent) for s, c in enumerate(right)) for parent in range(4)))
        return result

    total, rows = 0, {}
    for tree in trees(len(tips)):
        present = set(clades(tree)[1])
        if required <= present and not banned & present:
            scores = sankoff(tree)
            best = [min(costs) for costs in scores]
            profile = bytes(sum(b for b, value in zip(DNA, costs) if value == optimum)
                            for costs, optimum in zip(scores, best))
            offer(rows, profile, sum(best), 1)
            total += 1
    sankoff.cache_clear()
    return total, rows


def survivors(response, alphabet, constant):
    """Normalize on the exterior palette, counting whole trees once across root ties."""
    normalized, lookup = {}, {}
    for key, (cost, ways) in response.items():
        shifted = cost + constant
        masks = bytearray()
        for state, available in zip(key, alphabet, strict=True):
            shared = state & available
            shifted += not shared
            masks.append(shared or available)
        offer(normalized, bytes(masks), shifted, ways)
        lookup[key] = bytes(masks), shifted

    # Against every actual tree on the exterior, the per-site advantage
    # is bounded by the largest advantage at a concrete exterior base.
    # Both normalized preferences are nonempty subsets of that palette.
    kept = set()
    for target, (cost, _) in normalized.items():
        for rival, (other, _) in normalized.items():
            if other < cost:
                advantage = sum(bool(a & ~b) for a, b in zip(target, rival, strict=True))
                if cost - other > advantage:
                    break
        else:
            kept.add((target, cost))
    # A normalized key determines which trees survive the test. For a
    # subsequent Fitch join retain their *raw* preference at every site.
    return {key: ways for key, (_, ways) in response.items() if lookup[key] in kept}


def local_count(columns, region, need, ban):
    tips = list(bits(region))
    outside = [i for i in range(len(columns[0])) if i == 0 or not region & (1 << (i - 1))]
    active, index, alphabet, constant = [], {}, [], 0
    for site, col in enumerate(columns, 1):
        observed = {col[t.bit_length()] for t in tips}
        available = reduce(or_, (col[i] for i in outside))
        if len(observed) == 1:
            # At invariant sites all raw profiles have the same mask.
            constant += not (observed.pop() & available)
        else:
            index[site] = len(active)
            active.append(col)
            alphabet.append(available)
    leaves = {tip: bytes(col[tip.bit_length()] for col in active) for tip in tips}
    total, rows = chart(region, need, ban, leaves)
    if len(tips) <= 7:
        check((total, rows) == literal(region, need, ban, leaves), "literal local count mismatch")
    live = survivors(rows, alphabet, constant)
    kept = sum(live.values())
    check(0 < kept <= sum(v for _, v in rows.values()) <= total, "invalid response count")
    frequencies = {}
    for site in SITES:
        counts = Counter()
        if site in index:
            for key, ways in live.items():
                counts[key[index[site]]] += ways
        else:
            counts[columns[site - 1][tips[0].bit_length()]] = kept
        frequencies[site] = counts
    return total, kept, frequencies


def contracted(cut, need, ban, regions):
    """Replace the disjoint roots by single leaves and recount the legal skeletons."""
    occupied = reduce(or_, regions, 0)
    check(sum(regions) == occupied and occupied & cut == occupied, "invalid disjoint subregions")
    leaves = regions + list(bits(cut ^ occupied))

    def project(values, required):
        for m in values:
            if any(m & r == m for r in regions):
                continue  # enforced by the local count
            if any(m & r not in (0, r) for r in regions):
                check(not required, "required clade crosses a region")
                continue  # impossible crossing ban
            yield sum(1 << i for i, child in enumerate(leaves) if child & m)

    return count(len(leaves), set(project(need, True)), set(project(ban, False)))


def event_counts(columns, cut, need, ban, marginals, ways, total, placement):
    """Reinsert survivors as weighted leaves and count the five root events."""
    events = []
    for site in SITES if placement else SITES[:1]:
        values = {tip: {columns[site - 1][tip.bit_length()]: 1} for tip in bits(cut)}
        for node in sorted(need, key=int.bit_count):
            if node in marginals:
                values[node] = marginals[node][site]
            elif not any(node & region == node for region in marginals):
                children = units(node, need)
                # Only a union of whole immediate children can be excluded
                # at this node. Proper descendant bans are already charged.
                local = frozenset(m for m in ban if m & node == m and
                                  all(m & child in (0, child) for child in children))
                values[node] = resolve_banned(children, values, local)
        check(sum(values[cut].values()) == total, f"wrong event mass at {site}")
        kept = sum(value for m, value in values[cut].items() if (m & 2 if site == 166 else m in ACCEPT[site]))
        events.append(str(kept))
    if placement:
        check(K in marginals and K in need, "absent required K")
        # A top split at K also requires the complementary clade.
        h = contracted(cut, need | {cut ^ K}, ban, list(marginals)) * ways
        check(0 <= h <= total, "invalid placement count")
        events.append(str(h))
    return events + ["-"] * (len(EVENTS) - len(events) - 1)


def derive(archive, folder, with_events=False):
    names, columns, *_ = dataset(archive / "candidate/panels/validation/cold/d6/solution/witness.pb", folder)
    plan = read(folder / "RESULT.json")
    report = read(folder / "disjoint.json")
    check(plan["certificate"]["lower"] == plan["upper"] == report["ceiling"] and
          not report["conditional"] and report["responses"], "uncertified d6 optimum")
    roots = {int(row["seed"]): row for row in terminals(folder).values()}
    optimal = list(records(folder / "optimal.tsv", OPTIMAL))
    check(len(roots) == len(optimal) == 216 and [int(r["box"]) for r in optimal] == sorted(roots),
          "expected unsplit d6 census")
    cache_local, cache_events = {}, {}
    combined = 0
    for row in optimal:
        box, cut = int(row["box"]), int(row["cut"], 16)
        need, ban = (frozenset(m for m in group if m & cut == m)
                     for group in constraints(roots[box], len(names)))
        check(cut.bit_count() == 95 and cut in need and cut not in ban, "foreign exterior cut")
        regions = select(cut, need)
        counts, retained, marginals = [], [], {}
        for w in regions:
            key = (w, *(frozenset(m for m in group if m & w == m) for group in (need, ban)))
            if key not in cache_local:
                cache_local[key] = local_count(columns, *key)
            total, kept, marginals[w] = cache_local[key]
            counts.append(total)
            retained.append(kept)
        outside = contracted(cut, need, ban, regions)
        all_trees, possible = outside * prod(counts), outside * prod(retained)
        check(str(all_trees) == row["cut_trees"] and 0 < possible <= all_trees, "wrong cut factorization")
        combined += possible * int(row["joint_kept"])
        details = [str(box), ",".join(format(w, "x") for w in regions), ",".join(map(str, counts)),
                   ",".join(map(str, retained)), str(all_trees), str(possible)]
        events = []
        if with_events:
            placement = box in (4, 7)
            key = cut, need, ban, placement
            if key not in cache_events:
                cache_events[key] = event_counts(columns, cut, need, ban, marginals,
                                                  prod(retained), possible, placement)
            events = [str(box), *cache_events[key]]
        yield details, events
    fraction = ratio(combined, int(report["residual"]))
    print(f"The disjoint restrictions leave at most {combined} trees ({fraction} of residual)")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("current", type=Path)
    parser.add_argument("test", type=Path)
    parser.add_argument("--events", type=Path, help="also check the conditional root and placement event counts")
    args = parser.parse_args()
    checked = 0
    events = records(args.events, EVENTS) if args.events else iter(())
    results = derive(args.archive, args.current / "plan-d6", bool(args.events))
    for row, (expected, counts) in zip(records(args.test, FIELDS), results, strict=True):
        for field, value in zip(FIELDS, expected, strict=True):
            check(row[field] == value, f"box {expected[0]} {field}: expected {value}, got {row[field]}")
        if args.events:
            event = next(events, None)
            check(event is not None, "missing event row")
            for field, value in zip(EVENTS, counts, strict=True):
                check(event[field] == value,
                      f"box {expected[0]} event {field}: expected {value}, got {event[field]}")
        checked += 1
    check(next(events, None) is None, "extra event row")
    print(f"Verified disjoint substitution factors in {checked} d6 boxes")


if __name__ == "__main__":
    main()
