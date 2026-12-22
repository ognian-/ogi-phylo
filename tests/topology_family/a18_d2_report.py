#!/usr/bin/env python3
"""Compact native spectra and exact cross-campaign tree counts."""
import argparse
from pathlib import Path

from a15_d2_report import table
from grammar import PUBLICATION
from joint import read
from optimal import check
from projections import records


def summaries(path, out):
    covers = list(records(path/"spectrum-cover.tsv"))
    arms = ("pilot", "exact", "adaptive", "conditional")
    by_box = {(int(r["box"]), r["arm"]): r for r in covers}
    prior = {int(r["box"]): int(r["upper"]) for r in records(path/"coarsen-cover.tsv")}
    check(len(covers) == len(by_box) == 4*len(prior) == 388, "wrong panel")
    earlier = list(records(PUBLICATION/"A17-B17/d2-spectrum.tsv"))
    a17 = {**prior, **{int(r["box"]): int(r["combined"]) for r in earlier[:2]}}
    check(sum(v for i, v in a17.items() if i != 99) == int(earlier[-1]["combined"]), "wrong prior")
    rows = []
    for arm in arms:
        def total(box):
            r = by_box[box, arm]
            check(int(r["prior"]) == prior[box] and
                  int(r["low_limit"])+int(r["high_limit"]) == int(r["combined"]) <= prior[box],
                  "broken bound")
            return int(r["combined"])
        rows.append((arm,
                     sum(total(i) < prior[i] for i in prior),
                     sum(int(by_box[i, arm]["paid"]) for i in prior),
                     sum(total(i) for i in prior), sum(total(i) for i in prior if i != 99),
                     total(3), total(107)))
    check(all(int(by_box[i, "conditional"]["combined"]) ==
              min(int(by_box[i, arm]["combined"]) for arm in arms) for i in prior),
          "changed strongest arm")
    table(out/"d2-upper.tsv", "arm improved sites native with_A14_99 box3 box107", rows)
    table(out/"d2-cover.tsv", "box A17_native A17_supplemental "+" ".join(arms),
          [(i, p, a17[i], *(by_box[i, arm]["combined"] for arm in arms)) for i, p in prior.items()])
    sites = list(records(path/"spectrum-sites.tsv"))
    table(out/"d2-sites.tsv", " ".join(sites[0]),
          [r.values() for r in sorted(sites, key=lambda x: (int(x["box"]), int(x["stage"])))
           if r["box"] in ("3", "107") and r["arm"] == "conditional"])
    union = list(records(path/"spectrum-union.tsv"))
    check(len(union) == 3 and all(int(r["A16"])+int(r["A17"])-int(r["intersection"]) ==
                                int(r["union"]) for r in union), "wrong overlap")
    last = ["all", "all", "-", "-", "493",
            *(sum(int(r[k]) for r in union) for k in ("A16", "A17", "intersection", "union"))]
    table(out/"d2-union.tsv", " ".join(union[0]), [*(r.values() for r in union), last])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("run", type=Path)
    parser.add_argument("out", type=Path)
    args = parser.parse_args()
    args.out.mkdir(exist_ok=True, parents=True)
    summaries(args.run/"all", args.out)
    companion = args.run/"d2-compatible.tsv"
    (args.out/companion.name).write_bytes(companion.read_bytes())
    metrics = []
    for op in ("produce", "verify"):
        r = read(args.run/(op+".json"))
        check(r["complete"], "incomplete run")
        metrics.append((op, r["work"], r["peak_bytes"], r["elapsed_ns"]))
    table(args.out/"d2-work.tsv", "operation work peak_bytes elapsed_ns", metrics)


if __name__ == "__main__":
    main()
