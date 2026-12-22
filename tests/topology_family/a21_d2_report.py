#!/usr/bin/env python3
"""Compare A21 native credit accounting and prefix exclusion on the frozen A20 orders."""
import argparse
from collections import defaultdict
from fractions import Fraction
from itertools import combinations
import json
from pathlib import Path

from a15_d2_report import table
from a20_d2 import check, ledger, records
from a21_d2 import ARMS, BINS, KEYS
from grammar import PUBLICATION
from joint import read


def summarize(run, out, prior):
    source = run/"all"
    cover = ledger(source/"single-credit-cover.tsv", ["box"])
    old = {r["arm"]: r for r in records(PUBLICATION/"A20-B20/d2-ablations.tsv")}
    check(len(cover) == 97 and set(old) == set(ARMS), "wrong panel")
    policies = {(r["arm"], int(r["box"])): r for r in records(source/"single-credit-policies.tsv")}
    paths = {(r["arm"], *(int(r[k]) for k in KEYS)): r for r in records(source/"single-credit-paths.tsv")}
    check(len(policies) == 8 and len(paths) == 312, "incomplete policy table")
    totals, traces = [], []
    for arm, field in zip(ARMS, ("A20", *ARMS[1:])):
        values = {b: int(row[field]) for (b,), row in cover.items()}
        reference = old[arm]
        total = sum(values.values())
        check(total == int(reference["all97"]), "changed total")
        a20 = int(old["native"]["all97"])
        totals.append((arm,
                       sum(v < int(cover[b,]["A20"]) for b, v in values.items()),
                       total, sum(v for i, v in values.items() if i != 99),
                       values[3], values[5], a20-total, total-int(old["once"]["all97"])))
        for b in (3, 5):
            best = policies[arm, b]
            check(values[b] == int(reference[f"box{b}"]) == int(best["upper"]) and
                  best["high_thresholds"] == reference[f"high{b}"], "changed policy")
            labels = json.loads((prior/"oracle"/(str(b)+".json")).read_text())["stages"]
            prefix = mass = 0
            t = labels[0]["row"][3]
            for j, h in zip(map(int, best["order"]), map(int, best["high_thresholds"])):
                r = paths[arm, b, prefix, j, t]
                marks = labels[j-1]["remove"]
                bins = [int(r[k]) for k in BINS[1:]]
                accepted = sum(bins[:h-1])
                traces.append([arm, b, prefix, j, ",".join(map(str, marks)), t, h, *bins, accepted])
                t += len(marks)*(h-2)
                prefix |= 1 << (j-1)
                mass += accepted
            tail = int(paths[arm, b, prefix, 0, t]["tail"])
            traces.append([arm, b, prefix, 0, "-", t, 0, 0, 0, 0, tail])
            check(mass+tail == values[b], "inconsistent prefix sum")
    check(all(r["upper"] == r["once"] for r in cover.values()), "different portfolio")
    table(out/"d2-upper.tsv", "arm improved_A20_native all97 with_A14_99 box3 box5 "
          "removed_A20_native excess_A20_supplemental", totals)
    table(out/"d2-traces.tsv", "arm box prefix stage sites target high one two three accepted", traces)
    for name in ("cover", "policies", "junctions"):
        (out/("d2-"+name+".tsv")).write_bytes((source/("single-credit-"+name+".tsv")).read_bytes())


def measure(run, out):
    counts = []
    for name in ("thresholds", "single-credit"):
        cover = list(records(run/("all/"+name+"-cover.tsv")))
        counts.extend(sum(int(t[k]) for t in cover) for k in ("work", "joins"))
    metrics = []
    for op in ("produce", "verify"):
        r = read(run/(op+".json"))
        check(r["complete"], "incomplete run")
        metrics.append((op, r["work"], *counts, r["peak_bytes"], r["elapsed_ns"]))
    table(out/"d2-work.tsv", "operation work thresholds_work thresholds_joins extra_work extra_joins "
          "peak_bytes elapsed_ns", metrics)


def compare(run, out):
    """Compare every threshold assignment on the same prefixes before and after each change."""
    data = defaultdict(dict)
    for r in records(run/"d2-plans.tsv"):
        data[int(r["box"]), r["arm"]][r["high_thresholds"]] = int(r["upper"])
    rows = []
    for b in (3, 5):
        for old, new in (("native", "sites"), ("native", "absent"),
                         ("sites", "once"), ("native", "once")):
            a, z = data[b, old], data[b, new]
            check(a.keys() == z.keys() and len(a) == len(set(a.values())) == len(set(z.values())) == 243,
                  "missing or tied policy")
            improvements = [Fraction(a[h]-z[h], a[h]) for h in a]
            check(min(improvements) >= 0, "weaker same-policy bound")
            first, second = sorted(a, key=a.get), sorted(z, key=z.get)
            inversions = sum(z[x] > z[y] for x, y in combinations(first, 2))
            overlap = len(set(first[:10]).intersection(second[:10]))
            rows.append((b, old, new, len(a), sum(g > 0 for g in improvements),
                         f"{float(min(improvements)):.12g}", f"{float(max(improvements)):.12g}",
                         inversions, overlap, first[0], second[0]))
    table(out/"d2-comparison.tsv", "box before after policies improved min_fraction max_fraction "
          "inversions top10_overlap before_high after_high", rows)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("run", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("data", type=Path, nargs="?", default=PUBLICATION.parent.parent/"ogi-phylo-results")
    args = parser.parse_args()
    args.out.mkdir(exist_ok=True, parents=True)
    summarize(args.run, args.out, args.data/"larch3-A19-B19.eMcgLgLA/d2")
    compare(args.run, args.out)
    measure(args.run, args.out)
