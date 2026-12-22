#!/usr/bin/env python3
"""Compact native d2 counts, selected transitions, independent controls and resource costs."""
import argparse
import json
from pathlib import Path

from a15_d2_report import table
from a20_d2 import check, ledger, records
from grammar import PUBLICATION
from joint import read


def summarize(run, out, prior):
    source = run/"all"
    cover = ledger(source/"thresholds-cover.tsv", ["box"])
    paths = ledger(source/"thresholds-paths.tsv", ["box", "prefix", "stage", "target"])
    winners = ledger(source/"thresholds-schedules.tsv", ["box", "reorder"])
    comparison = ledger(PUBLICATION/"A19-B19/d2-cover.tsv", ["box"])
    check(len(cover) == 97 and cover.keys() == comparison.keys(), "wrong panel")
    totals = []
    fields = ("A19", "low", "fixed", "upper")
    for field in fields:
        values = {b: int(row[field]) for (b,), row in cover.items()}
        totals.append((field,
                       sum(v < int(comparison[b,]["upper"]) for b, v in values.items()),
                       sum(v < int(comparison[b,]["adaptive"]) for b, v in values.items()),
                       sum(values.values()), sum(v for i, v in values.items() if i != 99),
                       values[3], values[5], values[107], values[4]))
    if (run/"d2-once-winners.tsv").exists():
        selected = ledger(run/"d2-once-winners.tsv", ["box"])
        check(set(selected) == {(3,), (5,)}, "missing one-credit control")
        for (b,), answer in selected.items():
            check(answer["order"] == winners[b, 1]["order"] and
                  int(answer["upper"]) <= int(winners[b, 1]["upper"]), "inconsistent one-credit result")
            values[b] = min(values[b], int(answer["upper"]))
        totals.append(("once",
                       sum(v < int(comparison[b,]["upper"]) for b, v in values.items()),
                       sum(v < int(comparison[b,]["adaptive"]) for b, v in values.items()),
                       sum(values.values()), sum(v for i, v in values.items() if i != 99),
                       values[3], values[5], values[107], values[4]))
        (out/"d2-once-winners.tsv").write_bytes((run/"d2-once-winners.tsv").read_bytes())
    if all((run/("d2-"+mode+"-winners.tsv")).exists() for mode in ("once", "sites", "absent")):
        variants = ("sites", "absent", "once")
        labels = ["box", "prefix", "stage", "target"]
        profiles = {mode: ledger(run/("d2-"+mode+".tsv"), labels) for mode in variants}
        for mode, data in profiles.items():
            check(data.keys() == profiles["once"].keys() and len(data) == 78, "missing ablation")
            for key, row in data.items():
                for k in ("tail", "one", "two", "three"):
                    check(0 <= int(profiles["once"][key][k]) <= int(row[k]) <= int(paths[key][k]),
                          "broken subset relation")
        panels = []
        for mode in ("native", *variants):
            active = {b: int(r["upper"]) for (b,), r in cover.items()}
            choice = {b: winners[b, 1] for b in (3, 5)}
            if mode != "native":
                view = ledger(run/("d2-"+mode+"-winners.tsv"), ["box"])
                choice = {b: view[b,] for b in (3, 5)}
            for b, row in choice.items():
                check(row["order"] == winners[b, 1]["order"], "changed ablation order")
                active[b] = min(active[b], int(row["upper"]))
            panels.append((mode, sum(active.values()), choice[3]["high_thresholds"], active[3],
                           choice[5]["high_thresholds"], active[5]))
        table(out/"d2-ablations.tsv", "arm all97 high3 box3 high5 box5", panels)
    table(out/"d2-upper.tsv", "arm improved_A19_native improved_supplemental all97 with_A14_99 box3 box5 box107 box4", totals)
    for name in ("cover", "schedules", "low"):
        (out/("d2-"+name+".tsv")).write_bytes((source/("thresholds-"+name+".tsv")).read_bytes())
    choices = list(records(run/"d2-orders.tsv"))
    check(len(choices) == 240, "missing order comparison")
    ranks, traces = [], []
    for b in (3, 5):
        subset = [r for r in choices if int(r["box"]) == b]
        fixed = int(winners[b, 0]["upper"])
        first = next(j+1 for j, r in enumerate(subset) if r["order"] == "12345")
        indices = sorted(set([0, 1, 2, 3, 4, first-1, 59, 119]))
        ranks.extend([b, j+1, subset[j]["order"], subset[j]["high_thresholds"], subset[j]["upper"],
                      int(int(subset[j]["upper"]) < fixed)] for j in indices)
        oracle = json.loads((prior/"oracle"/(str(b)+".json")).read_text())["stages"]
        for code in (0, 1):
            row = winners[b, code]
            t = oracle[0]["row"][3]
            mask = total = 0
            for j, h in zip(map(int, row["order"]), map(int, row["high_thresholds"])):
                source_row = paths[b, mask, j, t]
                marks = oracle[j-1]["remove"]
                bins = [int(source_row[k]) for k in ("one", "two", "three")]
                mass = sum(bins[:h-1])
                traces.append([b, code, mask, j, ",".join(map(str, marks)), t, h, *bins, mass])
                total += mass
                mask |= 1 << (j-1)
                t += len(marks)*(h-2)
            tail = int(paths[b, mask, 0, t]["tail"])
            traces.append([b, code, mask, 0, "-", t, 0, 0, 0, 0, tail])
            check(total+tail == int(row["upper"]), "mismatched suffix")
    table(out/"d2-ranks.tsv", "box rank order high_thresholds upper beats_fixed", ranks)
    table(out/"d2-traces.tsv", "box reorder prefix stage sites target high one two three accepted", traces)


def measure(run, out):
    cover = list(records(run/"all/thresholds-cover.tsv"))
    extra = sum(int(t["work"]) for t in cover)
    joins = sum(int(t["joins"]) for t in cover)
    data = []
    for op in ("produce", "verify"):
        r = read(run/(op+".json"))
        check(r["complete"], "incomplete run")
        data.append((op, r["work"], extra, joins, r["peak_bytes"], r["elapsed_ns"]))
    table(out/"d2-work.tsv", "operation work thresholds_work joins peak_bytes elapsed_ns", data)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("run", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("data", type=Path, nargs="?", default=PUBLICATION.parent.parent/"ogi-phylo-results")
    args = parser.parse_args()
    args.out.mkdir(exist_ok=True, parents=True)
    summarize(args.run, args.out, args.data/"larch3-A19-B19.eMcgLgLA/d2")
    measure(args.run, args.out)
