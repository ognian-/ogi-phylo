#!/usr/bin/env python3
"""Compact native d2 compatibility, deletion and signed-count evidence."""
import argparse
from collections import Counter
import json
from pathlib import Path

from a15_d2_report import table
from grammar import PUBLICATION
from joint import read
from optimal import check
from projections import records


def supplemental(path, out, totals, stages):
    low = list(records(path/"d2-low.tsv"))
    adaptive = list(records(path/"d2-adaptive.tsv"))
    previous = {(int(r["box"]), int(r["stage"])): int(r["upper"]) for r in stages
                if int(r["site"]) and int(r["exact"])}
    check(len(previous)*3 == len(low) == 42 and len(adaptive) == 486, "missing supplemental rows")
    for r in totals.values():
        r["low"] = r["upper"]
    for (b, s), v in previous.items():
        subset = [r for r in low if int(r["box"]) == b and int(r["stage"]) == s]
        check([int(r["score"]) for r in subset] == [1, 2, 3] and
              sum(int(r["previous"]) for r in subset) == v, "wrong partition")
        new = sum(int(r["upper"]) for r in subset)
        check(0 <= new <= v, "wrong low bound")
        totals[b]["low"] += new - v
    for r in totals.values():
        r["adaptive"] = r["low"]
    choices = []
    for b in (3, 5):
        option = {r["high_thresholds"]: int(r["upper"]) for r in adaptive if int(r["box"]) == b}
        check(len(option) == 243 and all(len(h) == 5 and not set(h)-set("234") for h in option),
              "missing schedule")
        best = min(option, key=lambda h: (option[h], h))
        totals[b]["adaptive"] = min(totals[b]["low"], option[best])
        choices.append((b, len(option), option["44444"], best, option[best],
                        totals[b]["low"], totals[b]["adaptive"]))
    table(out/"d2-adaptive.tsv", "box plans fixed best_thresholds best previous selected", choices)
    (out/"d2-low.tsv").write_bytes((path/"d2-low.tsv").read_bytes())


def summaries(path, out):
    source = path/"all"
    raw = list(records(source/"compatible-cover.tsv"))
    totals = {int(r["box"]): {k: int(v) for k, v in r.items()} for r in raw}
    prior = list(records(PUBLICATION/"A18-B18/d2-compatible.tsv"))
    old = {int(r["box"]): int(r["supplemental"]) for r in prior[:-1]}
    check(len(totals) == len(raw) == 97 and set(old) == {3, 107}, "wrong coverage")
    counts = Counter()
    forced = Counter()
    candidates = []
    sensitivity = []
    stages = list(records(source/"compatible-stages.tsv"))
    tests = list(records(source/"compatible-search.tsv"))
    targets = {(int(r["box"]), int(r["stage"])): (int(r["target"]), int(r["maximum"])) for r in stages}
    for r in tests:
        b, s = int(r["box"]), int(r["stage"])
        t, maximum = targets[b, s]
        counts[b, s] += 1
        check(max(int(r["omitted"]), int(r["included"])) == maximum, "wrong maximum")
        if int(r["omitted"]) < t <= maximum:
            forced[b, s] += 1
            if b in (3, 4, 107):
                candidates.append([b, s, t, maximum, r["cut"], r["weight"], r["omitted"], r["included"]])
    for b in totals:
        totals[b]["A18_supplemental"] = old.get(b, totals[b]["A18"])
        totals[b]["feasible"] = 0
    for r in stages:
        b, s = int(r["box"]), int(r["stage"])
        check(int(r["forced"]) == forced[b, s], "wrong forced total")
        if not int(r["impossible"]):
            totals[b]["feasible"] += int(r["cover"])
    for b, r in totals.items():
        check(r["upper"] == min(r["A18"], r["projected"]) <= r["feasible"] <= r["compatible"],
              "invalid portfolio")
        subset = [q for q in stages if int(q["box"]) == b]
        named = json.loads((path/"oracle"/(str(b)+".json")).read_text())["stages"]
        sensitivity.append([b, len(subset), sum(counts[b, int(q["stage"])] for q in subset),
                            sum(int(q["forced"]) != 0 for q in subset),
                            *(sum(int(q[k]) for q in subset) for k in ("forced", "firm", "cuts")),
                            sum(len(q["extra"]) for q in named),
                            sum(int(q["maximum"]) < int(q["target"]) for q in subset),
                            sum(int(q["debit"]) > int(q["budget"]) for q in subset),
                            *(sum(int(q[k]) for q in subset) for k in ("impossible", "exact", "joins"))])
    supplemental(path, out, totals, stages)
    fields = ("A18", "A18_supplemental", "compatible", "feasible", "upper", "low", "adaptive")
    table(out/"d2-cover.tsv", "box "+" ".join(fields)+" work",
          [[b, *(r[k] for k in fields), r["work"]] for b, r in totals.items()])
    upper = [[k, sum(r[k] < r["A18"] for r in totals.values()),
              sum(r[k] < r["A18_supplemental"] for r in totals.values()),
              sum(r[k] for r in totals.values()), sum(r[k] for b, r in totals.items() if b != 99),
              totals[3][k], totals[107][k], totals[4][k], totals[5][k]] for k in fields]
    check(upper[1][3] == int(prior[-1]["supplemental"]), "changed prior")
    table(out/"d2-upper.tsv", "arm improved_A18 improved_supplemental all97 with_A14_99 box3 box107 box4 box5", upper)
    table(out/"d2-stages.tsv", " ".join(stages[0]), [r.values() for r in stages if r["box"] in ("3", "4", "107")])
    table(out/"d2-compulsory.tsv", "box stage target maximum cut weight omitted included", candidates)
    table(out/"d2-sensitivity.tsv",
          "box stages tests forced_stages forced firm cuts projected insufficient overbudget impossible exact joins",
          [*sensitivity, ["all", *[sum(col) for col in list(zip(*sensitivity))[1:]]]])


def measurements(path, out):
    extra = sum(int(t["work"]) for t in records(path/"all/compatible-cover.tsv"))
    metrics = []
    for op in ("produce", "verify"):
        r = read(path/(op+".json"))
        check(r["complete"], "incomplete run")
        metrics.append((op, r["work"], extra, r["peak_bytes"], r["elapsed_ns"]))
    table(out/"d2-work.tsv", "operation work compatible_work peak_bytes elapsed_ns", metrics)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("run", type=Path)
    parser.add_argument("out", type=Path)
    args = parser.parse_args()
    args.out.mkdir(exist_ok=True, parents=True)
    summaries(args.run, args.out)
    measurements(args.run, args.out)
