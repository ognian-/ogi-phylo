#!/usr/bin/env python3
"""Replay ranked pairs of unresolved binary characters without an optimizer.

Run python3 -B tests/topology_family/pairs.py R21_ARCHIVE A5_RUN A6_RUN
[--case d10]. Use --counts-only with A6_RUN omitted to compute the ranking
from A5 alone. The R21 score proof and the A5 compulsory hierarchy are
premises. Reconstruct the A5 propagation and the four fresh decisions on
every selected pair, with each pair starting at the same A5 fixed point.
Check the combined counts, logical consequences and partition prices.
"""

import argparse
import csv
from collections import Counter, defaultdict
from functools import cache
from itertools import combinations
from math import prod
from pathlib import Path

from branches import optimum_boxes
from independent import dataset, hierarchy, replay
from joint import Pricing, allowed, binary, binary_table, propagate, read
from optimal import check
from target import number


def crosses(x, y):
    return x & y and x & ~y and y & ~x


@cache
def at_junction(arity, forbidden):
    return allowed(arity, forbidden)


def residual(n, required, forbidden):
    """Count all binary refinements with these positive and negative clades."""
    regions = hierarchy(n, sorted(required))
    banned = defaultdict(set)
    for mask in forbidden:
        parent = min(x for x in regions if x & mask == mask)
        children = regions[parent]
        if all(not crosses(mask, child) for child in children):
            units = sum(1 << i for i, child in enumerate(children) if child & mask)
            banned[parent].add(units)
    return prod(at_junction(len(parts), frozenset(banned[m])) for m, parts in regions.items())


def case_data(solution, prior):
    plan = read(prior / "RESULT.json")
    check(plan["joint"] is True and plan["target"] is True, "missing joint premises")
    witness = solution / "witness.pb"
    names, columns, masks, _, _ = dataset(witness, prior)
    pricing = Pricing(plan, witness, columns, hierarchy(len(names), masks))
    with (prior / "target.tsv").open() as stream:
        order = [number(row["site"]) for row in csv.DictReader(stream, delimiter="\t")
                 if row["record"] == "perfect"]
    _, _, perfect, positive, rejected = propagate(pricing, prior / "joint.tsv", order)
    check(not rejected, "A5 already rejected the whole target")
    check(binary_table(pricing.patterns, perfect, positive) == (prior / "binary.tsv").read_bytes(),
          "wrong A5 binary decisions")
    supports = {s: binary(pricing.patterns[s]) for s in pricing.active if len(pricing.patterns[s]) == 2}
    required = set(masks) | {supports[s] for s in perfect if s in supports}
    forbidden = {supports[s] for s in positive if s in supports}
    candidates = {s: supports[s] for s in order if s in supports and s not in perfect | positive}
    return plan, pricing, perfect, positive, required, forbidden, candidates


def ranking(plan, required, forbidden, candidates):
    """Count possession of one or both clades, then recover the disjoint boxes."""
    n = plan["leaves"]
    total = residual(n, required, forbidden)
    check(total > 0 and str(total) == plan["residual_refinements"], "wrong prior residual count")
    one = {s: 0 if any(crosses(m, x) for x in required)
           else residual(n, required | {m}, forbidden) for s, m in candidates.items()}
    ranked = []
    for a, b in combinations(sorted(candidates), 2):
        x, y = candidates[a], candidates[b]
        both = 0
        if one[a] and one[b] and not crosses(x, y):
            both = residual(n, required | {x, y}, forbidden)
        counts = (both, one[a] - both, one[b] - both, total - one[a] - one[b] + both)
        check(min(counts) >= 0 and sum(counts) == total, "invalid branch sizes")
        ranked.append((a, b, counts))
    ranked.sort(key=lambda t: (max(t[2]), -min(t[2]), t[0], t[1]))
    return total, ranked


def paired(n, required, forbidden, candidates, clauses):
    """Count the complement of the union of rejected boxes.

    A literal s means the clade at site s is present, -s that it is absent.
    A clause must have at least one true literal. Split on a frequent site,
    propagating any singleton clauses first. The resulting disjoint boxes
    contain all trees obeying every clause, without a multiplicity factor
    for sites left unconstrained at a leaf.
    """
    def visit(todo, need, ban):
        if not todo:
            return residual(n, need, ban)
        singles = {next(iter(c)) for c in todo if len(c) == 1}
        if singles:
            if any(-s in singles for s in singles):
                return 0
            branches = [singles]
        else:
            degree = Counter(abs(s) for c in todo for s in c)
            pivot = max(degree, key=lambda s: (degree[s], -s))
            branches = [{pivot}, {-pivot}]
        total = 0
        for assigned in branches:
            clades = {candidates[s] for s in assigned if s > 0}
            if any(crosses(m, x) for m in clades for x in need | clades):
                continue
            opposite = {-s for s in assigned}
            left = {c - opposite for c in todo if not c & assigned}
            if frozenset() not in left:
                banned = {candidates[-s] for s in assigned if s < 0}
                total += visit(left, need | clades, ban | banned)
        return total

    return visit(clauses, required, forbidden)


def controls(case, plan, required, forbidden, candidates, witness):
    """Tabulate answers on a solved family, or on its R21 witness."""
    if "conditional_upper" in plan:
        return None, None
    bits = {s: 1 << i for i, s in enumerate(candidates)}
    if case in ("d7", "d8"):
        publication = Path(__file__).resolve().parents[2] / "publication/A3-B3"
        dag = read(publication / f"{case}-dag.json")
        check(dag["complete"] is True and dag["minimum_changes"] == plan["upper"], "wrong optimum")
        for key in ("source_sha256", "observations_sha256", "reference_sha256", "mask_order"):
            check(plan[key] == dag[key], f"foreign optimum DAG {key}")
        probes = [*candidates.values(), *sorted(forbidden)]
        answers = optimum_boxes(dag, probes, required)
        check(not any(mask >> len(bits) for mask in answers), "forbidden support in an optimum")
        print(f"{case} checked all {sum(answers.values())} named optimal trees")
    else:
        graph = replay.native(witness)
        observations, children, _, _, _ = replay.parse_tree(graph, literal=True)
        tips = {name: 1 << i for i, name in enumerate(sorted(observations))}
        spans = {}
        for node, parts in reversed(children.items()):
            spans[node] = sum(spans[x] for x in parts) if parts else tips[graph.names[node]]
        clades = set(spans.values())
        check(required <= clades and not forbidden & clades, "witness violates A5")
        answers = {sum(bits[s] for s, m in candidates.items() if m in clades): 1}
        print(f"{case} checked the optimal R21 witness")

    def winners(a, b=None):
        counts = [0] * (4 if b else 2)
        for mask, count in answers.items():
            branch = 0 if mask & bits[a] else 1
            if b:
                branch = 2 * branch + (0 if mask & bits[b] else 1)
            counts[branch] += count
        return counts

    def in_leaf(zero, paid):
        must = sum(bits[s] for s in zero)
        never = sum(bits[s] for s in paid)
        return sum(count for mask, count in answers.items() if mask & must == must and not mask & never)

    return winners, in_leaf


MASS_FIELDS = "rank first second pp px xp xx rejected removed".split()
PROBE_FIELDS = ("record ordinal first second branch target base direct_n direct_d packed_n "
                "packed_d rejected work packing").split()
CLOSURE_FIELDS = ("record site target perfect positive base direct_n direct_d packed_n "
                  "packed_d rejected work packing").split()
PRICE_FIELDS = [k for k in CLOSURE_FIELDS if k != "site"]


def probes(stream):
    rows = csv.reader(stream, delimiter="\t", quoting=csv.QUOTE_NONE)
    check(next(rows, None) == PROBE_FIELDS, "wrong pair proof header")
    for row in rows:
        check(len(row) == len(PROBE_FIELDS) and row[0] == "pair", "invalid pair record")
        yield dict(zip(PROBE_FIELDS, [row[0], *map(number, row[1:-1]), row[-1]]))


def decide(pricing, row, perfect, positive, ordinal, a, b, branch):
    check(row is not None, "missing pair proof")
    check((row["ordinal"], row["first"], row["second"], row["branch"]) == (ordinal, a, b, branch),
          "wrong pair position, sites or answer")
    check(row["target"] == pricing.target and row["work"] > 0, "wrong target or work counter")
    paid = {s for s, bit in ((a, 2), (b, 1)) if branch & bit}
    zero = {a, b} - paid
    merged = None
    if not branch:
        # Compatible distinct perfect binary characters have three joint
        # classes. They change on at most two edges, so their joint character
        # must itself achieve its distinct-state floor.
        pattern = tuple(sorted(x & y for x in pricing.patterns[a] for y in pricing.patterns[b] if x & y))
        check(len(pattern) in (3, 4), "non-distinct binary questions")
        if len(pattern) == 3:
            merged = pattern
    rejected = pricing.decision(row, perfect | zero, positive | paid, merged)
    check(row["rejected"] == rejected, f"invalid decision for pair {a},{b} branch {branch}")
    return rejected


def implications(candidates, clauses):
    """Build the implication graph once, with no feedback from later probes."""
    graph = defaultdict(set)
    for x, y in clauses:
        graph[-x].add(y)
        graph[-y].add(x)
    for a, b in combinations(candidates, 2):
        if crosses(candidates[a], candidates[b]):
            graph[a].add(-b)
            graph[b].add(-a)
    for site in candidates:
        for seed in (site, -site):
            reached = {seed}
            stack = [seed]
            while stack:
                for other in graph[stack.pop()]:
                    if other not in reached:
                        reached.add(other)
                        stack.append(other)
            yield seed, {s for s in reached if s > 0}, {-s for s in reached if s < 0}


def conditioned(rows, pricing, perfect, positive, zero, paid, seed=None):
    """Reprice a closure or a leaf from its independently inferred sites."""
    def encode(sites):
        return ",".join(map(str, sorted(sites))) or "-"

    fields = CLOSURE_FIELDS if seed else PRICE_FIELDS
    head = ["perfect" if seed > 0 else "positive", str(abs(seed))] if seed else ["partition"]
    head.extend((str(pricing.target), encode(zero), encode(paid)))
    raw = next(rows, [])
    check(len(raw) == len(fields) and raw[:len(head)] == head, "wrong or missing conditional record")
    row = dict(zip(fields, [*head, *map(number, raw[len(head):-1]), raw[-1]]))
    check(row["work"] > 0, "missing conditional work")
    conflict = zero & paid
    if seed and (conflict or len(zero | paid) == 1):
        expected = f"!{min(conflict)}+{min(conflict)}" if conflict else "-"
        check(row["packing"] == expected and all(row[k] == 0 for k in CLOSURE_FIELDS[5:10]),
              "wrong conflict or singleton marker")
        rejected = bool(conflict)
    else:
        rejected = pricing.decision(row, perfect | zero, positive | paid)
    check(row["rejected"] == rejected, "invalid conditional decision")
    return rejected


def verify_closure(path, pricing, perfect, positive, candidates, clauses, winners):
    failed = set()
    with (path / "closure.tsv").open() as stream:
        rows = csv.reader(stream, delimiter="\t", quoting=csv.QUOTE_NONE)
        check(next(rows, None) == CLOSURE_FIELDS, "wrong closure header")
        for seed, zero, paid in implications(candidates, clauses):
            if conditioned(rows, pricing, perfect, positive, zero, paid, seed):
                check(not winners or not winners(abs(seed))[int(seed < 0)], "excluded a named optimum")
                failed.add(seed)
        check(next(rows, None) is None, "extra closure rows")
    return failed


def verify_partitions(path, summary, required, forbidden, candidates, clauses, failed,
                      pricing, perfect, positive, in_leaf):
    """Every emitted leaf must satisfy all original, pair and closure decisions."""
    full = max(required)

    def parse(text):
        labels = [] if text == "-" else text.split(",")
        masks = {int(s, 16) for s in labels}
        check(len(masks) == len(labels) and all(0 < m < full and m.bit_count() > 1 for m in masks),
              "invalid partition masks")
        return masks

    # A clause forbidding two crossing clades together is automatic on
    # every tree, even when neither clade has a fixed individual answer.
    constraints = []
    for pair in clauses:
        x, y = pair
        if x < 0 and y < 0 and crosses(candidates[-x], candidates[-y]):
            continue
        constraints.append(pair)
    count = rejected = total = retained = 0
    with (path / "partitions.tsv").open() as stream, (path / "prices.tsv").open() as prices:
        rows = csv.reader(prices, delimiter="\t", quoting=csv.QUOTE_NONE)
        check(next(rows, None) == PRICE_FIELDS, "wrong partition price header")
        partitions = csv.DictReader(stream, delimiter="\t")
        check(partitions.fieldnames and partitions.fieldnames[:4] == ["leaf", "required", "forbidden", "mass"],
              "wrong partition header")
        for count, row in enumerate(partitions, 1):
            check(row["leaf"] == str(count), "wrong partition number")
            need = parse(row["required"]) | {full}
            ban = parse(row["forbidden"])
            check(required <= need and not ban & need, "missing or conflicting partition clades")

            def absent(mask):
                return mask in ban or any(crosses(mask, x) for x in need)

            check(all(absent(m) for m in forbidden), "lost a forbidden A5 clade")
            zero = {s for s, m in candidates.items() if m in need}
            paid = {s for s, m in candidates.items() if absent(m)}
            certain = zero | {-s for s in paid}
            check(all(pair & certain for pair in constraints), "leaf admits a rejected pair")
            check(all(-seed in certain for seed in failed), "leaf misses a closure deduction")
            size = residual(full.bit_count(), need, ban)
            check(size > 0 and str(size) == row["mass"], "incorrect partition mass")
            total += size
            if conditioned(rows, pricing, perfect, positive, zero, paid):
                check(not in_leaf or not in_leaf(zero, paid), "price excluded a named optimum")
                rejected += 1
            else:
                retained += size
        check(next(rows, None) is None, "extra partition prices")
    check(type(summary["partition_count"]) is int and count == summary["partition_count"],
          "wrong number of partitions")
    check(type(summary["partitions_rejected"]) is int and rejected == summary["partitions_rejected"],
          "wrong number of rejected partitions")
    check(summary["closed_residual"] == str(total) and summary["priced_residual"] == str(retained),
          "wrong partition totals")
    check(retained or summary["conditional"], "prices contradict a known witness")
    print(f"Repricing rejects {rejected} of {count} partitions and leaves {retained} refinements")


def verify_frontier(path, summary, pricing, perfect, positive, candidates, total, ranked, winners):
    for key in ("candidates", "pair_count", "pair_budget", "pair_cases_rejected",
                "closure_required", "closure_forbidden"):
        check(type(summary[key]) is int and 0 <= summary[key] < 1 << 64, f"invalid {key}")
    check(summary["candidates"] == len(candidates), "wrong number of binary candidates")
    k = summary["pair_budget"]
    count = min(k, len(ranked))
    check(k > 0 and summary["pair_count"] == count, "incorrect pair budget or coverage")

    rejected = nonempty = 0
    best, maximum = None, 0
    clauses, effective = set(), set()
    with (path / "masses.tsv").open() as sizes, (path / "pairs.tsv").open() as stream:
        masses = csv.reader(sizes, delimiter="\t", quoting=csv.QUOTE_NONE)
        check(next(masses, None) == MASS_FIELDS, "wrong mass table header")
        proof = probes(stream)
        for i, (a, b, counts) in enumerate(ranked[:count]):
            histogram = winners(a, b) if winners else None
            flags = removed = 0
            for branch, size in enumerate(counts):
                failed = decide(pricing, next(proof, None), perfect, positive, i, a, b, branch)
                if histogram is not None:
                    check(histogram[branch] <= size, "more winners than refinements")
                    check(not failed or not histogram[branch], "excluded a named optimum")
                if failed:
                    rejected += 1
                    nonempty += size > 0
                    flags |= 1 << branch
                    removed += size
                    clause = frozenset((a if branch & 2 else -a, b if branch & 1 else -b))
                    clauses.add(clause)
                    if size:
                        effective.add(clause)
            expected = [i + 1, a, b, *counts, flags, removed]
            check(next(masses, None) == list(map(str, expected)), f"wrong pair ranking or mass at {i + 1}")
            if removed > maximum:
                best, maximum = (a, b), removed
        check(next(masses, None) is None and next(proof, None) is None, "surplus pair output")

    check(summary["pair_cases_rejected"] == rejected, "wrong number of rejected cases")
    check(summary["removed_max"] == str(maximum), "wrong maximum excluded mass")
    print(f"Verified {count} pairs, {rejected} rejected branches including {nonempty} nonempty. "
          f"Smallest remaining fraction {(total - maximum) / total:.12g} at {best}")
    return clauses, effective


def audit(case, archive, prior, current):
    panel, prefix = ("public", "target") if case == "d10" else ("validation", "plan")
    solution = archive / "candidate/panels" / panel / "cold" / case / "solution"
    folder = f"{prefix}-{case}"
    before = prior / folder
    plan, pricing, perfect, positive, required, forbidden, candidates = case_data(solution, before)
    total, ranked = ranking(plan, required, forbidden, candidates)
    winners, in_leaf = controls(case, plan, required, forbidden, candidates, solution / "witness.pb")
    print(f"{case} at {pricing.target} with {len(candidates)} binary groups and {len(ranked)} pairs")
    if ranked:
        a, b, masses = ranked[0]
        print(f"First pair {a},{b} with largest branch {max(masses) / total:.12%}")
    if current is None:
        if winners:
            for a, b, counts in ranked:
                check(all(x <= y for x, y in zip(winners(a, b), counts)), "more winners than refinements")
        return
    after = current / folder
    for name in ("RESULT.json", "hierarchy.tsv", "joint.tsv", "binary.tsv"):
        check((before / name).read_bytes() == (after / name).read_bytes(), f"changed prior {name}")
    summary = read(after / "frontier.json")
    check(summary["schema"] == "larch3.frontier.v1" and summary["source_sha256"] == plan["source_sha256"]
          and summary["conditional"] is ("conditional_upper" in plan) and summary["ceiling"] == pricing.target,
          "wrong frontier identity or score")
    check(summary["required_clades"] == len(required) - 1 and summary["forbidden_clades"] == len(forbidden),
          "wrong initial binary counts")
    clauses, effective = verify_frontier(after, summary, pricing, perfect, positive, candidates,
                                        total, ranked, winners)
    left = paired(plan["leaves"], required, forbidden, candidates, effective)
    check(summary["paired_residual"] == str(left), "wrong combined residual")
    failed = verify_closure(after, pricing, perfect, positive, candidates, clauses, winners)
    check(summary["closure_required"] == sum(s < 0 for s in failed) and
          summary["closure_forbidden"] == sum(s > 0 for s in failed), "wrong closure decisions")
    narrowed = effective | {frozenset((-s,)) for s in failed}
    closed = paired(plan["leaves"], required, forbidden, candidates, narrowed)
    check(summary["closed_residual"] == str(closed), "wrong closure residual")
    check(0 <= closed <= left <= total - int(summary["removed_max"]), "inconsistent residuals")
    check(closed or pricing.target < plan["upper"], "empty residual contradicts witness")
    print(f"Combined pairs retain {left} refinements. After {len(failed)} rejected literals, "
          f"{closed} remain ({100 * closed / total:.12g}% of A5).")
    verify_partitions(after, summary, required, forbidden, candidates, clauses, failed,
                      pricing, perfect, positive, in_leaf)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("prior", type=Path)
    parser.add_argument("current", nargs="?", type=Path)
    parser.add_argument("--case", choices=("d10", "d7", "d8", "d2", "d6", "d5"))
    parser.add_argument("--counts-only", action="store_true")
    args = parser.parse_args()
    if args.counts_only != (args.current is None):
        parser.error("supply either A6_RUN or --counts-only")
    for case in ([args.case] if args.case else ("d2", "d5", "d6", "d7", "d8", "d10")):
        audit(case, args.archive, args.prior, args.current)


if __name__ == "__main__":
    main()
