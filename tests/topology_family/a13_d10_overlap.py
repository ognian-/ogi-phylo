#!/usr/bin/env python3
"""Exploratory intersection of verified A13 d10 terminal languages.

Run python3 -B tests/topology_family/a13_d10_overlap.py A12_RUN A13_RUN OUTPUT.tsv
after verifying the plans. This is an offline count, with no new prices,
scoring or native continuation. Other audits verify the policy decisions.
"""

import argparse
import csv
from collections import defaultdict
from pathlib import Path

from boxes import constraints
from continued import V2, live, source
from joint import read
from optimal import check
from pair_residual import count
from profiles import compare
from resumed import terminals


ORDER = "broad narrow targeted full priority chain main pairs absence".split()
FOCUS = (28, 51, 56, 63)
FIELDS = ("add a12_box pieces policy_fraction cumulative_fraction step_fraction "
          "intersection_count").split()


def total(rows):
    return sum(m for _, _, m in rows)


def intersect(n, before, policy):
    """Cross products remain disjoint because each operand is disjoint."""
    for a, b, _ in before:
        for x, y, _ in policy:
            need, ban = a | x, b | y
            mass = count(n, need, ban)
            if mass:
                yield need, ban, mass


def ratio(n, d):
    check(0 <= n <= d, "mass increased")
    return f"{n / d:.12g}" if d else "-"


def audit(prior, run):
    base = source(prior, "d10", a13=True)
    pin, roots = live(base, a13=True)
    plan = read(base / "RESULT.json")
    n = plan["leaves"]
    initial = {i: int(r["mass"]) for i, r in roots.items()}
    start = sum(initial.values())
    current = {i: [(*constraints(r, n), initial[i])] for i, r in roots.items()}
    for name in ORDER:
        folder = (run if name == "main" else run / name) / "target-d10"
        report = read(folder / "disjoint.json")
        compare(report, dict(schema=V2, premise_sha256=pin, source_sha256=plan["source_sha256"],
                             conditional=True, ceiling=628, roots=len(roots), initial=str(start)),
                f"{name} d10 premise")
        child = defaultdict(list)
        for row in terminals(folder).values():
            i = int(row["seed"])
            a, b = constraints(row, n)
            x, y = constraints(roots[i], n)
            check(x <= a and y <= b, f"{name} child omits an inherited constraint at box {i}")
            child[i].append((a, b, int(row["mass"])))
        previous = sum(map(total, current.values()))
        for i in roots:
            size, before = total(child[i]), total(current[i])
            check(size <= initial[i], "policy exceeds original family")
            # A full-mass subset is identical. Skip needless subdivision.
            if size < initial[i]:
                current[i] = child[i] if before == initial[i] else list(intersect(n, current[i], child[i]))
            now = total(current[i])
            check(now <= min(size, before), f"inconsistent overlap for {name} at {i}")
            if i in FOCUS:
                yield (name, i, len(current[i]), ratio(size, initial[i]), ratio(now, initial[i]),
                       ratio(now, before), now)
        result = sum(map(total, current.values()))
        yield (name, "all", sum(map(len, current.values())), ratio(int(report["residual"]), start),
               ratio(result, start), ratio(result, previous), result)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for arg in ("prior", "run", "output"):
        parser.add_argument(arg, type=Path)
    args = parser.parse_args()
    rows = list(audit(args.prior, args.run))
    with args.output.open("w", newline="") as stream:
        writer = csv.writer(stream, delimiter="\t", lineterminator="\n")
        writer.writerow(FIELDS)
        writer.writerows(rows)


if __name__ == "__main__":
    main()
