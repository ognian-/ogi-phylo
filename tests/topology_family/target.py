#!/usr/bin/env python3
"""Replay conditional perfect-character exclusions without calling an optimizer.

Run python3 -B tests/topology_family/target.py R21_ARCHIVE PLANS [--case d10].
PLANS contains target-d10, plan-d7, plan-d8 or plan-d5. For a single solved
case, --dag DAG.json checks all exclusions against the supplied optima too.
The R21 proof and final compulsory hierarchy are premises. Check the latter
separately with residuals.py or repack_native.py.
"""

import argparse
import csv
import json
from collections import Counter, defaultdict
from fractions import Fraction
from functools import cache
from hashlib import sha256
from itertools import combinations
from math import prod
from pathlib import Path

from branches import optimum_boxes
from independent import dataset, hierarchy, replay
from optimal import check
from repack import unique
from residuals import reprice, soft_excess


def incompatible(left, right):
    """A cycle in the incidence graph forbids simultaneous perfection."""
    components = list(range(len(left) + len(right)))
    for i, x in enumerate(left):
        for j, y in enumerate(right, len(left)):
            if x & y:
                a, b = components[i], components[j]
                if a == b:
                    return True
                components = [a if label == b else label for label in components]
    return False


def excluded_refinements(masks, banned, total):
    """Count refinements displaying at least one forbidden binary clade."""
    def ways(extra):
        free = {1 << i for i in range(masks[-1].bit_count())}
        count = 1
        for mask in sorted([*masks, *extra], key=int.bit_count):
            children = {x for x in free if x & mask}
            if sum(children) != mask:
                return 0
            count *= prod(range(3, 2 * len(children) - 1, 2))
            free -= children
            free.add(mask)
        return count

    check(ways(()) == total, "wrong hierarchy refinement count")
    eliminated = sum((-1) ** (k + 1) * ways(extra) for k in range(1, len(banned) + 1)
                     for extra in combinations(banned, k))
    check(0 <= eliminated <= total, "impossible excluded count")
    print(f"Binary exclusions remove {eliminated} of {total} hierarchy refinements "
          f"({float(Fraction(eliminated, total)):.9%})")


def projection(left, right, perfect):
    # The lists are set partitions including the UA. A perfect conditioning
    # character pays exactly its distinct-state floor, even with 3 or 4 states.
    cells = [x & y for x in left for y in right if x & y]
    debit = len(left) + len(right) - 2
    if perfect:
        cells = [x & z for x in cells for z in perfect if x & z]
        debit += len(perfect) - 1
    return max(1, len(cells) - 1 - debit)


def number(s):
    check(s.isdecimal() and str(int(s)) == s and int(s) < 1 << 64, "invalid target integer")
    return int(s)


def repacked(row, selected, groups, candidates, fixed, floors, q):
    """Reconstruct each selected inequality in original coordinates."""
    text, scale = row["packing"], row["packed_d"]
    zero = fixed | set(groups.get(q, ()))

    def reduced(index):
        check(index < len(selected), "foreign row index")
        factors, rhs, _ = selected[index]
        return {s: c for s, c in factors.items() if s not in zero and c}, rhs

    if text.startswith("!"):
        factors, rhs = reduced(number(text[1:]))
        check(not factors and rhs > 0 and scale == row["packed_n"] == 0, "false empty-row conflict")
        return True

    check(scale > 0, "missing repacking denominator")
    value = row["base"] * scale
    spent, used = Counter(), set()
    for term in (text.split(",") if text else ()):
        name, raw = term.split("=")
        mass = number(raw)
        check(name not in used and 0 < mass <= scale, "duplicate term or invalid mass")
        used.add(name)
        if "+" in name:
            a, b = map(number, name.split("+"))
            check(a in candidates and b in candidates and a != q and b != q, "foreign tuple term")
            x, y = candidates[a], candidates[b]
            check(incompatible(x, y), "tuple row lacks an incidence cycle")
            factors = {a: 1, b: 1}
            rhs = projection(x, y, candidates.get(q))
        else:
            factors, rhs = reduced(number(name))
            check(factors, "empty selected row")
        for s, c in factors.items():
            spent[s] += mass * c
            check(spent[s] <= scale, f"overdrawn site {s}")
            rhs -= c * floors[s]
        check(rhs > 0, "nonpositive shifted row")
        value += mass * rhs
    check(value == row["packed_n"], "wrong repacked numerator")
    return value > scale * row["target"]


def check_optima(path, report, masks, columns, excluded, target):
    dag = json.loads(path.read_bytes(), object_pairs_hook=unique)
    check(dag["complete"] is True and dag["minimum_changes"] <= target, "inapplicable family")
    for key in ("observations_sha256", "reference_sha256", "mask_order"):
        check(report[key] == dag[key], f"foreign optimal DAG {key}")
    optimum_boxes(dag, [], set(masks))
    # Minimize each rejected site separately over all derivations, preserving
    # correlated child pairs and counting the edge from the reference.
    for site in excluded:
        col = columns[site - 1]
        costs = []
        for i, node in enumerate(dag["nodes"]):
            if "taxon" in node:
                costs.append([int(col[i + 1] != 1 << k) for k in range(4)])
            else:
                at = [min(costs[a][k] + costs[b][k] for a, b in node["choices"]) for k in range(4)]
                costs.append([min(x, 1 + min(at)) for x in at])
        score = costs[dag["root"]][col[0].bit_length() - 1]
        check(score >= len(set(col)), f"perfect site {site} survives in optimum DAG")
    print(f"Checked exclusions against {dag['represented_trees']} named trees")


def audit(case, solution, plan, dag):
    report = json.loads((plan / "RESULT.json").read_bytes(), object_pairs_hook=unique)
    check(report["target"] is True, "missing target mode")
    raw = (solution / "certificate/proof.txt").read_bytes()
    check(report["certificate"]["proof_sha256"] == sha256(raw).hexdigest(), "foreign certificate")
    header, rows = replay.receipt(raw.decode())
    names, columns, masks, upper, identity = dataset(solution / "witness.pb", plan)
    check(identity == (header["reference_sha256"], header["observations_sha256"]), "foreign basis")
    check(upper == header["upper_bound"], "foreign ceiling")
    target = report.get("conditional_upper", upper)
    check(header["lower_bound"] <= target <= upper and target >= upper - 1, "wrong target")
    basis = {k.removeprefix("topology_certify_"): v for k, v in rows.items()}
    numerator, denominator, prices, selected = reprice(basis, columns, header)
    parts = hierarchy(len(names), masks)
    distinct = sum(len(set(col)) - 1 for col in columns)
    initial = [0] * (len(columns) + 1)
    fixed, grouped = set(), defaultdict(list)
    for site, col in enumerate(columns, 1):
        if sum(v > 1 for v in Counter(col).values()) < 2:
            continue
        pattern = tuple(sorted(sum(1 << i for i, allele in enumerate(col) if allele == c)
                               for c in set(col)))
        grouped[pattern].append(site)
        initial[site] = soft_excess(col, parts)
        if len(pattern) == 2 and next(m for m in pattern if not m & 1) >> 1 in parts:
            fixed.add(site)
    groups = {sites[0]: sites for sites in grouped.values()}
    patterns = {sites[0]: x for x, sites in grouped.items()}
    candidates = {s: x for s, x in patterns.items() if not initial[s] and s not in fixed}
    check(len(candidates) == report["rounds"][-1]["active"], "different unresolved partitions")

    @cache
    def conditional(s, t):
        a, b = patterns[s], patterns[t]
        return projection(a, b, None) if incompatible(a, b) else 0

    seen, excluded = set(), set()
    with (plan / "target.tsv").open() as stream:
        reader = csv.DictReader(stream, delimiter="\t")
        fields = ("record site states weight target base direct_n direct_d packed_n packed_d "
                  "rejected tested excluded forbidden_clades work packing").split()
        check(reader.fieldnames == fields, "invalid target header")
        for i, record in enumerate(reader):
            check(i <= len(candidates) and None not in record, "surplus target entries")
            row = {k: number(record[k]) for k in fields[1:-1]}
            row["packing"] = record["packing"]
            q = row["site"]
            summary = i == len(candidates)
            check(record["record"] == ("summary" if summary else "perfect"), "wrong record type")
            check((q == 0 if summary else q in candidates and q not in seen), "invalid or repeated query")
            check(row["target"] == target and row["states"] == len(candidates.get(q, ())) and
                  row["weight"] == len(groups.get(q, ())) and row["work"] > 0, "wrong query metadata")
            seen.add(q)
            floors = initial.copy()
            for s, copies in groups.items():
                extra = int(s in excluded) if summary else conditional(min(s, q), max(s, q))
                for site in copies:
                    floors[site] = max(initial[site], extra)
            check(row["base"] == distinct + sum(floors), "wrong conditional floor")
            direct = numerator + sum(prices[s] * v for s, v in enumerate(floors) if v)
            for coeff, rhs, price in selected:
                direct += price * max(0, sum(floors[s] * c for s, c in coeff.items()) - rhs)
            check((direct, denominator) == (row["direct_n"], row["direct_d"]), "wrong direct price")
            rejected = direct > target * denominator
            if "repacking" in report:
                rejected |= repacked(row, selected, groups, candidates, fixed, floors, q)
            else:
                check(row["packed_n"] == row["packed_d"] == 0 and not row["packing"], "extra packing")
            check(row["rejected"] == rejected, "wrong decision")
            if rejected and not summary:
                excluded.add(q)
            forbidden = sorted(s for s in excluded if len(candidates[s]) == 2)
            check((row["tested"], row["excluded"], row["forbidden_clades"]) ==
                  (len(seen - {0}), len(excluded), len(forbidden)), "incorrect cumulative counts")
    check(seen == set(candidates) | {0}, "missing claim or summary")
    check(target < upper or not rejected, "upgraded bound contradicts witness")
    print(f"{case} rejected {len(excluded)}/{len(candidates)} perfect partitions at {target}, "
          f"forbidden binary sites {forbidden}, other sites {sorted(excluded - set(forbidden))}, "
          f"whole target rejected {rejected}")
    if len(forbidden) <= 12:  # Bound the independent inclusion-exclusion calculation.
        banned = [next(m for m in patterns[s] if not m & 1) >> 1 for s in forbidden]
        excluded_refinements(masks, banned, int(report["remaining_refinements"]))
    if dag:
        check_optima(dag, report, masks, columns, excluded, target)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("plans", type=Path)
    parser.add_argument("--case", choices=("d2", "d5", "d6", "d7", "d8", "d10"))
    parser.add_argument("--dag", type=Path)
    args = parser.parse_args()
    if args.dag and not args.case:
        parser.error("--dag requires --case")
    for case in ([args.case] if args.case else ("d10", "d7", "d8")):
        panel, prefix = ("public", "target") if case == "d10" else ("validation", "plan")
        solution = args.archive / "candidate/panels" / panel / "cold" / case / "solution"
        audit(case, solution, args.plans / f"{prefix}-{case}", args.dag)


if __name__ == "__main__":
    main()
