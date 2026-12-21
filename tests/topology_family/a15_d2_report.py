#!/usr/bin/env python3
"""Build the A15 d2 comparison from the native ledger and A14's verified 99 exclusion."""
import argparse
import csv
from collections import Counter
from pathlib import Path

from grammar import PUBLICATION
from independent import dataset
from joint import read
from optimal import check
from projections import records
from signals import measurements


def table(path, fields, rows):
    with path.open("w") as stream:
        writer = csv.writer(stream, delimiter="\t", lineterminator="\n")
        writer.writerow(fields.split())
        writer.writerows(rows)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("data", type=Path)
    parser.add_argument("run", type=Path)
    parser.add_argument("out", type=Path)
    args = parser.parse_args()
    args.out.mkdir(exist_ok=True, parents=True)
    source = args.data/"larch3-r21.e5SIe8JE/candidate/panels/validation/cold/d2/solution/witness.pb"
    plan = args.data/"larch3-A13-B13.Qmik1IPg/run/plan-d2"
    names, cols, _, score, identity = dataset(source, plan)
    actual, _, shown, _ = measurements(source, {x.encode(): i for i, x in enumerate(names)},
                                       identity, cols)
    check(actual == score == 493, "changed witness")
    tags = {r["mask"]: r["site"]+"/"+r["states"] for r in records(plan/"common.tsv")}
    before = {int(r["box"]): r for r in records(PUBLICATION/"A14-B14/d2-sweep-closure.tsv")
              if r["arm"] == "all" and r["box"].isdigit() and int(r["after_joint"])}
    entries = list(records(args.run/"all/interfaces.tsv"))
    root = {int(r["box"]): r for r in entries if r["branch"] == "root"}
    check(root.keys() == before.keys(), "different A14 coverage")
    for box, r in root.items():
        check(r["prior"] == before[box]["after_joint"], "different A14 count")
        check(int(before[box]["after_99"]) == (0 if box == 99 else int(r["prior"])),
              "different signed exclusion")
    live = {k: v for k, v in root.items() if k != 99}
    rows = []
    for arm, panel in [("native", root), ("with_A14_99", live), ("focus", {107: root[107]})]:
        rows.append((arm, len(panel), *(sum(int(r[k]) for r in panel.values())
                                        for k in ("candidates", "prior", "children", "upper"))))
    table(args.out/"d2-bounds.tsv", "scope boxes candidates A14 child_filter A15", rows)
    focus = [r for r in entries if r["box"] == "107"]
    check(sum(int(r["inherited"]) for r in focus[1:]) == int(root[107]["upper"]), "wrong partition")
    table(args.out/"d2-interfaces.tsv", " ".join(focus[0]), [r.values() for r in focus])
    count = Counter(x for r in live.values() for x in r["forced"].split(",") if x != "-")
    global_must = {m for m in count if count[m] == len(live)}
    check(len(global_must) == 2 and all(int(m, 16) in shown for m in global_must), "witness conflict")
    table(args.out/"d2-implications.tsv", "mask tips question boxes all",
          [(m, int(m, 16).bit_count(), tags.get(m, "-"), freq, int(m in global_must))
           for m, freq in count.most_common()])
    cases = list(records(args.run/"all/interfaces-pairs.tsv"))
    aggregate = []
    for r in focus:
        sub = [v for v in cases if v["branch"] == r["branch"]]
        for slot in sorted({int(v["slot"]) for v in sub}):
            relevant = [v for v in sub if int(v["slot"]) == slot]
            c = Counter(v["status"] for v in relevant)
            aggregate.append((r["branch"], slot, len(relevant), c["equal"], c["separate"],
                              c["unresolved"]))
    table(args.out/"d2-pairs.tsv", "branch slot pairs equal separate unresolved", aggregate)
    metrics = []
    for op in ("produce", "verify"):
        path = args.run/(op+".json")
        if path.is_file() and path.stat().st_size:
            r = read(path)
            check(r["complete"], "incomplete run")
            metrics.append((op, r["work"], r["peak_bytes"], r["elapsed_ns"]))
    table(args.out/"d2-work.tsv", "operation work peak_bytes elapsed_ns", metrics)


if __name__ == "__main__":
    main()
