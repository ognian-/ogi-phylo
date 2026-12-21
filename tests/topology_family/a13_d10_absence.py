#!/usr/bin/env python3
"""Replay d10 and d2 joint absences and optional first-present partitions.

Run python3 -B tests/topology_family/a13_d10_absence.py R21_ARCHIVE A7_RUN
A12_RUN A13_POLICY_DIR OUTPUT.tsv [--case d2] alongside continued.py and resumed_prices.py.
The winning packing has an independent arithmetic check. Other modes supply
scalar comparisons only. For long diagnostic prefixes keep the rigorous
interval from the exact clade marginals and avoid subset enumeration.
"""

import argparse
import csv
from collections import defaultdict
from pathlib import Path

from best import Audit, MODES, VARIANTS
from boxes import BOXES, Box, constraints, ranked
from continued import V2, live, source
from joint import read
from optimal import check
from pair_residual import count
from profiles import compare
from projections import Panel, records
from propagate import selection
from questions import menu
from resumed import ordered, priorities
from wide import price_rows


FIELDS = "box questions prefix last_site last_states minimum maximum rejected".split() + VARIANTS[1:]
OUTPUT = ("box seed questions prefix site states mass minimum maximum exact menu_minimum "
          "mode numerator denominator rejected first_rejection types max_cells work").split()


def prefixes(n):
    k = 1
    while k < n:
        yield k
        k *= 2
    if n:
        yield n


def partition(panel, root, choices, children):
    """Reconstruct first-present or all-absent, discarding empty children."""
    need, ban = root.need, root.ban.copy()
    expected = []
    for q, _ in choices:
        amount = count(panel.n, need | {q.mask}, ban)
        if amount:
            expected.append((need | {q.mask}, ban.copy(), amount))
        ban.add(q.mask)
    absent = count(panel.n, need, ban)
    if absent:
        expected.append((need, ban, absent))
        check(children and children[-1]["rejected"] == "1", "unrejected all-absent branch")
    check(sum(v for _, _, v in expected) == root.mass, "incomplete partition")
    for (a, b, amount), child in zip(expected, children, strict=True):
        check(constraints(child, panel.n) == (a, b) and child["mass"] == str(amount),
              f"incorrect first-present child at box {root.index}")


def audit(archive, ancestor, prior, current, case):
    base = source(prior, case, a13=True)
    folder, original = current / base.name, ancestor / base.name
    pin, roots = live(base, a13=True)
    proof = Audit(archive, original, folder, case)
    panel = Panel(proof.columns)
    report = read(folder / "disjoint.json")
    compare(report, dict(schema=V2, premise_sha256=pin, source_sha256=proof.plan["source_sha256"],
                         conditional="conditional_upper" in proof.plan, roots=len(roots), pair_focus="",
                         ceiling=proof.plan.get("conditional_upper", proof.plan["upper"]),
                         initial=str(sum(int(r["mass"]) for r in roots.values()))), f"{case} premise")
    limit = report["absence_prefix"]
    chain = bool(report["split_focus"])
    check(type(limit) is int and 0 < limit <= (32 if chain else 4096), "invalid absence prefix")
    scope = selection(report["split_focus"], roots.keys())
    singles = selection(report["focus"], roots.keys()) | selection(report["limited_focus"], roots.keys())
    check(chain != bool(singles), "expected diagnostic or first-present scope")
    scope |= singles
    priority = priorities(report["priority"], len(panel.columns))
    questions = menu(original, panel)
    children = defaultdict(list)
    if chain:
        for row in records(folder / "boxes.tsv", BOXES):
            if row["parent"] != "0":
                children[int(row["seed"])].append(row)

    proof.rows = price_rows(folder / "absence-best.tsv")
    rows = records(folder / "absence.tsv", FIELDS)
    for i in sorted(scope):
        old = roots[i]
        a, b = constraints(old, panel.n)
        mass = int(old["mass"])
        check(count(panel.n, a, b) == mass, f"incorrect mass at box {i}")
        root = Box(i, a, b, mass, int(old["max_cells"]), False)
        ranked_menu = ranked(panel.n, questions, root)
        choices = [q for q, _ in ordered(ranked_menu, "single", priority)]
        floor = max(0, mass - sum(y for _, y in choices))
        hit = 0
        for k in prefixes(min(len(choices), limit)):
            row = next(rows, None)
            check(row is not None, f"missing absence at box {i}, prefix {k}")
            q = choices[k - 1][0]
            added = choices[:k]
            ban = b | {p.mask for p, _ in added}
            low = max(0, mass - sum(y for _, y in added))
            high = mass - max(y for _, y in added)
            compare(row, dict(box=str(i), questions=str(len(choices)), prefix=str(k),
                              last_site=str(q.site), last_states=str(q.states),
                              minimum=str(low), maximum=str(high)), "absence prefix")
            exact = "-"
            if k <= 32:
                exact = count(panel.n, a, ban)
                check(low <= exact <= high, "incorrect joint absence interval")
            profile = panel.profile(a, ban)
            check(profile.types >= int(old["types"]) and profile.max_cells >= root.cells,
                  "adding a ban reduced the fixed-hierarchy chart")
            index = str(proof.total.proofs + 1)
            proof.variants = iter([dict(row, proof=index)])
            (num, den), rejected = proof.verify("round", a | {panel.full}, ban, index, None)
            check(row["rejected"] == str(int(rejected)), "wrong rejection flag")
            first = rejected and not hit
            yield (i, old["seed"], len(choices), k, q.site, q.states, mass, low, high, exact, floor,
                   MODES[int(row["winner"])], num, den, int(rejected), int(first),
                   profile.types, profile.max_cells, row["work"])
            if first:
                hit = k
                if chain:
                    partition(panel, root, choices[:k], children.pop(i, []))
                    break
    check(not children and next(rows, None) is None and next(proof.rows, None) is None,
          "unreferenced first-present children or receipts")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for arg in ("archive", "ancestor", "prior", "current", "output"):
        parser.add_argument(arg, type=Path)
    parser.add_argument("--case", choices=("d10", "d2"), default="d10")
    args = parser.parse_args()
    rows = list(audit(args.archive, args.ancestor, args.prior, args.current, args.case))
    with args.output.open("w", newline="") as stream:
        writer = csv.writer(stream, delimiter="\t", lineterminator="\n")
        writer.writerow(OUTPUT)
        writer.writerows(rows)


if __name__ == "__main__":
    main()
