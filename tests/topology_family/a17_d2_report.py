#!/usr/bin/env python3
"""Compact native ledger for the d2 coarsening experiment."""
import argparse
from collections import Counter
from pathlib import Path

from a15_d2_report import table
from grammar import PUBLICATION
from joint import read
from optimal import check
from projections import records


def summaries(path, out):
    cover = {int(r["box"]): r for r in records(path/"coarsen-cover.tsv")}
    before = {int(r["box"]): r for r in records(path/"interfaces.tsv") if r["branch"] == "root"}
    check(len(cover) == 97 and cover.keys() == before.keys(), "wrong panel")
    for box, r in cover.items():
        check(r["prior"] == before[box]["upper"] and
              min(int(r["estimate"]), int(r["prior"])) == int(r["upper"]), "wrong native cap")
    table(out/"d2-cover.tsv", " ".join(cover[107]), [r.values() for r in cover.values()])
    a16, = records(PUBLICATION/"A16-B16/d2-subdomain.tsv")
    prior = sum(int(r["prior"]) for k, r in cover.items() if k != 99)
    check(int(a16["A15"]) == prior, "wrong exclusion")
    bounds = []
    for arm, boxes, earlier in (("native", cover, sum(int(r["prior"]) for r in cover.values())),
                                ("with_A14_99", set(cover)-{99}, int(a16["combined"])),
                                ("focus", [107], int(cover[107]["prior"])-int(a16["excluded"]))):
        total = sum(int(cover[k]["upper"]) for k in boxes)
        tighter = sum(int(cover[k]["upper"]) < int(cover[k]["prior"]) for k in boxes)
        bounds.append((arm, len(boxes), tighter, earlier, total))
    table(out/"d2-upper.tsv", "scope boxes tightened previous A17", bounds)

    exteriors = list(records(path/"coarsen-exteriors.tsv"))
    table(out/"d2-exteriors.tsv", " ".join(exteriors[0]), [r.values() for r in exteriors])
    req = list(records(path/"coarsen-requirements.tsv"))
    table(out/"d2-requirements.tsv", " ".join(req[0]), [r.values() for r in req])
    moments = list(records(path/"coarsen-moments.tsv"))
    live = []
    counts, clades = {}, {}
    original = {tuple(r[k] for k in ("slot", "first", "second")):
                (int(r["first_only"]), int(r["second_only"]))
                for r in records(PUBLICATION/"A16-B16/d2-directions.tsv") if r["domain"] == "relaxed"}
    for domain in ("address", "loss", "meet", "banned"):
        charts = [r for r in exteriors if r["domain"] == domain]
        check({int(c["exterior"]) for c in charts} == {54, 133, 201}, "missing exterior")
        clades[domain] = {r["clade"] for r in req if r["domain"] == domain and int(r["kept"])}
        score = min(int(c["score"]) for c in charts)
        counts[domain] = sum(int(c["count"]) for c in charts if int(c["score"]) == score)
        status = Counter()
        changes = 0
        for r in moments:
            if r["domain"] != domain:
                continue
            j = tuple(r[k] for k in ("slot", "first", "second"))
            first, second = [int(bool(int(r["loss_to_"+v]))) for v in ("second", "first")]
            left, right = int(r["first_contexts"]), int(r["second_contexts"])
            changes += (first, second) != original[j]
            status["inactive" if not left and not right else
                   "equal_live" if not first and not second else
                   "incomparable" if first and second else
                   "strict_live" if left and right else "one_dead"] += 1
        check(sum(status.values()) == 101, "missing directed test")
        c = charts[0]
        live.append((domain, score, counts[domain], *(c[k] for k in
                     ("required", "banned", "arity", "cells", "states", "peak", "joins", "links", "contexts")),
                     *(status[k] for k in ("inactive", "equal_live", "one_dead", "strict_live", "incomparable")),
                     changes))
    check(clades["meet"] == clades["address"] | clades["loss"], "wrong intersection")
    check(all(int(c["score"]) == 493 for c in exteriors if c["domain"] != "banned"), "wrong optimum")
    check(counts["meet"] <= min(counts[k] for k in ("address", "loss")), "invalid intersection")
    table(out/"d2-charts.tsv", "domain score named required banned arity cells states peak joins links contexts "
          "inactive equal_live one_dead strict_live incomparable changed_directions", live)
    old, = records(PUBLICATION/"A16-B16/d2-count.tsv")
    union = counts["address"] + counts["loss"] - counts["meet"]
    table(out/"d2-lower.tsv", "score A16 address loss intersection union",
          [(493, old["A16_lower"], counts["address"], counts["loss"], counts["meet"], union)])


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
