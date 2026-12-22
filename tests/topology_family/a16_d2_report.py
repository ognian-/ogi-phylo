#!/usr/bin/env python3
"""Compact A16 d2 records from the native ledgers, after independent replay."""
import argparse
from collections import Counter
from pathlib import Path

from a15_d2_report import table
from grammar import PUBLICATION
from joint import read
from optimal import check
from projections import records


def summaries(path, out):
    log = read(path/"witnesses.json")
    baselines = list(records(path/"witness-baselines.tsv"))
    table(out/"d2-baselines.tsv", " ".join(baselines[0]), [r.values() for r in baselines])
    pairs = list(records(path/"witness-moments.tsv"))
    by_location = {}
    for p in pairs:
        if p["domain"] == "baseline":
            by_location.setdefault((p["branch"], int(p["slot"])), []).append(p)
    prices = {(r["branch"], int(r["slot"]), r["row"], str(r["baseline"])): int(r["score"])
              for r in records(path/"witness-scores.tsv")}
    sweeps = []
    for (branch, slot), rows in by_location.items():
        def price(row, j):
            return prices[branch, slot, row, str(j)]
        sets = [{i for i, p in enumerate(rows) if price(p["first"], j) != price(p["second"], j)}
                for j in (0, 1)]
        x, y = sets
        active = len(x | y)
        cancel = sum(not int(p["signed"]) and bool(int(p["square"])) for p in rows)
        keep = int(bool(active)) + int(bool(x-y) and bool(y-x))
        sweeps.append((branch, slot, len(rows), len(rows)-active, active, len(x), len(y), cancel, keep))
    table(out/"d2-sweeps.tsv", "branch slot pairs equal separated A B cancellations keep", sweeps)
    for title, index in (("equal", 3), ("separated", 4), ("cancellations", 7), ("retained", 8)):
        check(sum(v[index] for v in sweeps) == log[title], "wrong "+title)

    charts = list(records(path/"witness-exteriors.tsv"))
    table(out/"d2-exteriors.tsv", " ".join(charts[0]), [r.values() for r in charts])
    domain_summary = []
    moments = []
    lo = 0
    for name in ("source", "repair", "relaxed", "released"):
        exts = [r for r in charts if r["domain"] == name]
        check(len(exts) == 3, "missing exterior")
        optimum = min(int(r["score"]) for r in exts)
        ntrees = sum(int(r["count"]) for r in exts if int(r["score"]) == optimum)
        if optimum == log["ceiling"]:
            lo = max(lo, ntrees)
        count = Counter()
        for p in pairs:
            if p["domain"] != name:
                continue
            left, right = int(p["first_contexts"]), int(p["second_contexts"])
            a, b = int(p["loss_to_second"]), int(p["loss_to_first"])
            aa, bb = int(p["square_to_second"]), int(p["square_to_first"])
            check((0 <= a <= aa and 0 <= b <= bb and bool(a) == bool(aa) and bool(b) == bool(bb)),
                  "implausible directed moments")
            check((left and right) or (left == a == b == right == 0) or
                  (left and a and not right and not b) or (right and b and not left and not a),
                  "inconsistent losses")
            kind = ("inactive" if not left and not right else
                    "equal_live" if not a and not b else
                    "incomparable" if a and b else
                    "strict_live" if left and right else "one_dead")
            count[kind] += 1
            moments.append((name, p["slot"], p["first"], p["second"], kind, int(bool(a)), int(bool(b))))
        check(sum(count.values()) == 101, "missing directed test")
        domain_summary.append((name, optimum, ntrees, *[count[k] for k in
                               ("inactive", "equal_live", "one_dead", "strict_live", "incomparable")]))
    table(out/"d2-acceptance.tsv", "domain score trees inactive equal_live one_dead strict_live incomparable",
          domain_summary)
    table(out/"d2-directions.tsv", "domain slot first second relation first_only second_only", moments)
    witness, = (r for r in records(PUBLICATION/"A11-B11/witnesses.tsv") if r["case"] == "d2")
    upper, = (r for r in records(PUBLICATION/"A15-B15/d2-bounds.tsv") if r["scope"] == "with_A14_99")
    check(int(witness["refinements"]) <= lo <= int(upper["A15"]), "bad interval")
    table(out/"d2-count.tsv", "case score A11_refinements A16_lower A15_upper",
          [("d2", log["ceiling"], witness["refinements"], lo, upper["A15"])])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("run", type=Path)
    parser.add_argument("out", type=Path)
    args = parser.parse_args()
    args.out.mkdir(exist_ok=True, parents=True)
    summaries(args.run/"all", args.out)
    metrics = []
    for op in ("produce", "verify"):
        r = read(args.run/(op+".json"))
        check(r["complete"], "incomplete run")
        metrics.append((op, r["work"], r["peak_bytes"], r["elapsed_ns"]))
    table(args.out/"d2-work.tsv", "operation work peak_bytes elapsed_ns", metrics)


if __name__ == "__main__":
    main()
