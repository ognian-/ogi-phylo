#!/usr/bin/env python3
"""Verify hierarchy pricing and coverage of the adaptive topology partitions.

Run python3 -B tests/topology_family/adaptive.py R21_ARCHIVE A6_RUN A7_RUN
with --case d7 etc. Use --case control-d10 to compare the 1,024-pair
control to A6. For the all-pairs target first run pairs.py R21_ARCHIVE
A5_RUN A7_RUN --case d10. A separately checked copy of those pair
artifacts can also be supplied with --exhaustive-prior PATH. Omit
--case to check all cases together. The score receipt, previous fixed-point
plan and pair exclusions are premises. Projection prices and the ranking
of proposed splits have separate checks.
"""

import argparse
import csv
from collections import Counter, defaultdict
from functools import lru_cache
from hashlib import sha256
from itertools import combinations, product
from pathlib import Path

from grammar import PUBLICATION
from independent import dataset, hierarchy
from joint import Pricing, binary, binary_table, propagate, read
from optimal import check
from pairs import PRICE_FIELDS, conditioned, crosses, residual
from profiles import cheapest, compare, masks, project
from target import number


NODE_FIELDS = ("node leaf parent site branch required forbidden mass arity types max_cells "
               "active constant lp_rejected projection_rejected split status score trees").split()


@lru_cache(maxsize=32768)
def local(states, bans):
    """Minimize a single site on legal binary refinements of this region.

    A subtree transmits its cost and the set of minimizing incoming
    bases. Every other incoming base costs exactly one more. Equal-cost
    alternatives therefore combine by set union. With more than six
    children, relax all local bans and use a minimum hitting palette.
    """
    if len(states) > 6:
        width, possible = cheapest(frozenset(states))
        return width - 1, possible
    full = (1 << len(states)) - 1
    table = {1 << i: (0, state) for i, state in enumerate(states)}
    for mask in range(1, full + 1):
        if mask in table or mask in bans:
            continue
        best, possible = len(states), 0
        left = (mask - 1) & mask
        while left > (right := mask ^ left):
            if left in table and right in table:
                a, x = table[left]
                b, y = table[right]
                hit = x & y
                cost = a + b + (not hit)
                if cost < best:
                    best, possible = cost, 0
                if cost == best:
                    possible |= hit or (x | y)
            left = (left - 1) & mask
        if possible:
            table[mask] = best, possible
    check(full in table, "infeasible local hierarchy")
    return table[full]


def hierarchy_floors(columns, sites, parts, forbidden):
    """Recompute every informative excess, including the reference edge."""
    local_bans = project(parts, forbidden)
    steps = [(mask, children, frozenset(local_bans[mask])) for mask, children in parts.items()]
    full = max(parts)
    floors = {}
    for site in sites:
        col = columns[site - 1]
        lower = {1 << i: state for i, state in enumerate(col[1:])}
        cost = 0
        for mask, children, bans in steps:
            delta, lower[mask] = local(tuple(lower[c] for c in children), bans)
            cost += delta
        floors[site] = cost + (not lower[full] & col[0]) - (len(set(col)) - 1)
    return floors


def joint_excess(x, y, parts, bans):
    """Sankoff recursion on two columns, minimizing over legal binary splits.

    The vector at a subtree includes its incoming edge, so child vectors
    add at a parent of fixed state. Only the two observed alphabets are
    needed: mapping an absent letter to an observed one never adds cost.
    """
    states = list(product(sorted(set(x)), sorted(set(y))))
    distance = [[(i != k) + (j != l) for k, l in states] for i, j in states]
    vectors = {1 << i: distance[states.index(pair)]
               for i, pair in enumerate(zip(x[1:], y[1:]))}
    for region, children in parts.items():
        check(len(children) <= 6, "hierarchy pair exceeds exact arity")
        table = {1 << i: vectors[c] for i, c in enumerate(children)}
        full = (1 << len(children)) - 1
        for mask in range(1, full + 1):
            if mask in table or mask in bans[region]:
                continue
            alternatives = []
            left = (mask - 1) & mask
            while left > (right := mask ^ left):
                if left in table and right in table:
                    alternatives.append([a + b for a, b in zip(table[left], table[right])])
                left = (left - 1) & mask
            if alternatives:
                root = list(map(min, zip(*alternatives)))
                table[mask] = [min(a + b for a, b in zip(root, row)) for row in distance]
        vectors[region] = table[full]
    cost = vectors[max(parts)][states.index((x[0], y[0]))]
    return cost - len(set(x)) - len(set(y)) + 2


class HierarchyPricing(Pricing):
    parts = None

    def condition(self, columns, parts, banned):
        if self.parts is None:
            self.original = self.initial
        self.columns, self.parts = columns, parts
        self.bans = project(parts, banned)
        self.singletons = hierarchy_floors(columns, self.groups, parts, banned)
        self.initial = {s: max(v, self.singletons[s]) for s, v in self.original.items()}
        self.pairs = {}

    def decision(self, row, perfect, positive, merged=None):
        if self.parts is not None:
            conflicts = {f"!{s}+{s}" for s in perfect | self.fixed if self.singletons[s]}
            if conflicts and not perfect & positive and not any(
                    self.single(a, b) for a, b in combinations(perfect, 2)):
                check(row["packing"] in conflicts and all(row[k] == 0 for k in PRICE_FIELDS[4:9]),
                      "wrong conditional perfect conflict")
                return True
        return super().decision(row, perfect, positive, merged)

    def hierarchy_row(self, sites):
        check(self.parts is not None and len(sites) in (2, 3) and self.groups.keys() >= set(sites),
              "unknown hierarchy term")
        for a, b in combinations(sites, 2):
            if (a, b) not in self.pairs:
                self.pairs[a, b] = joint_excess(self.columns[a - 1], self.columns[b - 1],
                                                self.parts, self.bans)
            bound = self.pairs[a, b]
            if len(sites) == 2:
                return bound
            check(bound > self.singletons[a] + self.singletons[b], "false triangle edge")
        # At most one of three pairwise conflicting minima can be attained.
        return sum(self.singletons[s] for s in sites) + 2


def premises(archive, prior, current, case, exhaustive, pricing_type=HierarchyPricing):
    panel = "public" if case == "d10" else "validation"
    witness = archive / "candidate/panels" / panel / "cold" / case / "solution/witness.pb"
    folder = "target-d10" if case == "d10" else f"plan-{case}"
    pins = {}
    for line in (PUBLICATION / "benchmark-a6-b6.sha256").read_text().splitlines():
        digest, name = line.split()
        pins[name] = digest
    fixed = ("RESULT.json", "hierarchy.tsv", "binary.tsv", "joint.tsv")
    for name in (*fixed, "masses.tsv", "pairs.tsv", "closure.tsv", "prices.tsv", "partitions.tsv"):
        data = (prior / name).read_bytes()
        if name in fixed or not exhaustive:
            check(sha256(data).hexdigest() == pins[f"{folder}/{name}"], f"foreign A6 {name}")
        if name != "partitions.tsv":
            check(data == (current / name).read_bytes(), f"changed prior {name}")
    report = read(prior / "RESULT.json")
    names, columns, required, _, _ = dataset(witness, prior)
    pricing = pricing_type(report, witness, columns, hierarchy(len(names), required))
    with (prior / "joint.tsv").open() as stream:
        order = [number(row["site"]) for row in csv.DictReader(stream, delimiter="\t")
                 if row["round"] == "1" and row["record"] == "perfect"]
    _, _, perfect, positive, rejected = propagate(pricing, prior / "joint.tsv", order)
    check(not rejected and binary_table(pricing.patterns, perfect, positive)
          == (prior / "binary.tsv").read_bytes(), "invalid prior commitments")
    candidates = {s: binary(pricing.patterns[s]) for s in pricing.active - perfect - positive
                  if len(pricing.patterns[s]) == 2}
    old = read(prior / "frontier.json")
    compare(read(current / "frontier.json"), {k: old[k] for k in (
        "pair_count", "pair_budget", "pair_cases_rejected", "paired_residual",
        "closure_required", "closure_forbidden")}, "pair premise")
    if exhaustive:
        size = len(candidates)
        check(case == "d10" and old["pair_count"] == size * (size - 1) // 2, "incomplete pair census")
    return report, columns, pricing, perfect, positive, candidates


def box(row, n):
    required = masks(row["required"], n) | {(1 << n) - 1}
    banned = masks(row["forbidden"], n)
    check(required.isdisjoint(banned), "simultaneously required and forbidden")
    mass = residual(n, required, banned)
    check(mass > 0 and row["mass"] == str(mass), "incorrect partition mass")
    return number(row["leaf"]), required, banned, mass


def price(rows, pricing, perfect, positive, candidates, required, banned):
    zero = {s for s, m in candidates.items() if m in required}
    paid = {s for s, m in candidates.items()
            if m in banned or any(crosses(m, x) for x in required)}
    return conditioned(rows, pricing, perfect, positive, zero, paid)


def roots(prior, current, n, pricing, perfect, positive, candidates):
    """Match the prior boxes and recover all surviving roots in order."""
    with (prior / "partitions.tsv").open() as stream:
        original = list(csv.DictReader(stream, delimiter="\t"))
    with (current / "partitions.tsv").open() as stream:
        partitions = list(csv.DictReader(stream, delimiter="\t"))
    all_boxes, kept = [], []
    with (current / "prices.tsv").open() as stream:
        rows = csv.reader(stream, delimiter="\t", quoting=csv.QUOTE_NONE)
        check(next(rows) == PRICE_FIELDS, "wrong partition price header")
        for i, (a, b) in enumerate(zip(original, partitions, strict=True), 1):
            compare(b, {k: a[k] for k in ("leaf", "required", "forbidden", "mass")}, "prior leaf")
            leaf, required, banned, mass = box(b, n)
            check(i == leaf, "wrong partition order")
            for _, r, f, _ in all_boxes:
                check(required & f or banned & r or
                      any(crosses(x, y) for x in required - r for y in r - required) or
                      not residual(n, required | r, banned | f), "overlapping prior partitions")
            all_boxes.append((leaf, required, banned, mass))
            if not price(rows, pricing, perfect, positive, candidates, required, banned):
                kept.append(all_boxes[-1])
        check(next(rows, None) is None, "extra partition prices")
    expected = dict(partition_count=len(all_boxes), partitions_rejected=len(all_boxes) - len(kept),
                    closed_residual=str(sum(b[-1] for b in all_boxes)),
                    priced_residual=str(sum(b[-1] for b in kept)))
    for path in (prior, current):
        compare(read(path / "frontier.json"), expected, "initial partitions")
    return kept


def audit(archive, prior, current, case, exhaustive=False):
    report, columns, pricing, perfect, positive, candidates = premises(
        archive, prior, current, case, exhaustive)
    n = report["leaves"]
    initial = roots(prior, current, n, pricing, perfect, positive, candidates)
    nodes, splits, children = {}, {}, defaultdict(dict)
    counts, totals = Counter(), Counter()
    pricing_work = 0
    with (current / "adaptive.tsv").open() as stream, (current / "bounds.tsv").open() as bounds:
        records = csv.DictReader(stream, delimiter="\t", quoting=csv.QUOTE_NONE)
        check(records.fieldnames == NODE_FIELDS, "wrong adaptive header")
        rows = csv.reader(bounds, delimiter="\t", quoting=csv.QUOTE_NONE)
        check(next(rows) == PRICE_FIELDS, "wrong hierarchy price header")
        for i, row in enumerate(records, 1):
            check(None not in row and None not in row.values() and row["node"] == str(i),
                  "invalid adaptive record")
            leaf, required, banned, mass = nodes[i] = box(row, n)
            parent, site, split = (number(row[k]) for k in ("parent", "site", "split"))
            branch = row["branch"]
            if i <= len(initial):
                check(nodes[i] == initial[i - 1] and not parent and not site and branch == "root",
                      "missing, changed or reordered adaptive root")
            else:
                check(parent in splits and site == splits[parent] and leaf == nodes[parent][0],
                      "child of wrong partition or split")
                check(branch in ("perfect", "positive") and branch not in children[parent],
                      "invalid or repeated branch")
                # A binary question is exactly membership of one named mask.
                # The two complementary extensions are therefore disjoint.
                _, r, f, _ = nodes[parent]
                mask = {candidates[site]}
                check((required, banned) == ((r | mask, f) if branch == "perfect" else (r, f | mask)),
                      "child differs by more than its question")
                children[parent][branch] = mass

            parts = hierarchy(n, sorted(required))
            pricing.condition(columns, parts, banned)
            raw = next(rows, [])
            rejected = price(iter([raw]), pricing, perfect, positive, candidates, required, banned)
            # The meter is printed immediately before the final field, which
            # then charges one more unit for each encoded sparse term.
            pricing_work += number(raw[-2]) + raw[-1].count("=")
            projection = number(row["projection_rejected"])
            check(projection in (0, 1) and row["lp_rejected"] == str(int(rejected)),
                  "wrong adaptive rejection")
            counts["lp"] += rejected
            counts["projection"] += projection
            status = "rejected" if rejected or projection else "split" if split else "open"
            check(row["status"] == status, "wrong adaptive status")
            if split:
                check(status == "split" and split in candidates and
                      candidates[split] not in required | banned, "invalid split site")
                splits[i] = split
            totals[status] += mass
            counts[status] += 1
        check(next(rows, None) is None, "extra hierarchy price")
    check(len(nodes) >= len(initial), "missing roots")
    for parent in splits:
        check(len(children[parent]) == 2 and sum(children[parent].values()) == nodes[parent][-1],
              "split has missing children or wrong mass")
    check(totals["rejected"] + totals["open"] == sum(b[-1] for b in initial),
          "terminal boxes fail to cover the prior residual")
    summary = read(current / "adaptive.json")
    budget = summary["split_budget"]
    check(type(budget) is int and len(splits) <= budget < (1 << 64) - 1 and budget > 0,
          "wrong split budget")
    compare(read(current / "frontier.json"), dict(adaptive_budget=budget), "frontier")
    compare(summary, dict(schema="larch3.adaptive.v1", source_sha256=report["source_sha256"],
                          ceiling=pricing.target, conditional=case == "d10", splits=len(splits),
                          roots=len(initial), nodes=len(nodes), open=counts["open"], pricing_work=pricing_work,
                          rejected=counts["rejected"], lp_rejected=counts["lp"],
                          projection_rejected=counts["projection"], residual=str(totals["open"])),
            "adaptive")
    print(f"{case} {len(initial)} roots, {len(splits)} splits, {len(nodes)} bounds, "
          f"{counts['lp']} LP rejections, {counts['open']} open, {totals['open']} refinements")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("prior", type=Path)
    parser.add_argument("current", type=Path)
    cases = ("d2", "d5", "d6", "d7", "d8", "d10")
    parser.add_argument("--case", choices=cases + ("control-d10",))
    parser.add_argument("--exhaustive-prior", type=Path,
                        help="independently checked pair plan for the all-pairs d10 target")
    parser.add_argument("--standalone", action="store_true",
                        help="read a single d10 plan directly from each supplied plan directory")
    args = parser.parse_args()
    if args.standalone:
        if args.case and args.case != "d10":
            parser.error("--standalone is for the exhaustive d10 run")
        audit(args.archive, args.prior, args.current, "d10", exhaustive=True)
    else:
        if (args.current / "control-d10").is_dir():
            cases += ("control-d10",)
        for case in (args.case,) if args.case else cases:
            if case == "control-d10":
                print("1,024-pair control")
                audit(args.archive, args.prior / "target-d10", args.current / case, "d10")
            elif case == "d10" and (args.exhaustive_prior or (args.current / "control-d10").is_dir()):
                target = args.current / "target-d10"
                audit(args.archive, args.exhaustive_prior or target, target, case, exhaustive=True)
            else:
                folder = "target-d10" if case == "d10" else f"plan-{case}"
                audit(args.archive, args.prior / folder, args.current / folder, case)


if __name__ == "__main__":
    main()
