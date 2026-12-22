"""Freeze pair choices before any held third scans. All fresh inputs are paid."""

import argparse
import json
from collections import Counter
from multiprocessing import Pool
from pathlib import Path
from time import process_time_ns

from a15_founder import check, parse, table
from a15_founder_native import digest
from a15_temporal import dot
from t16_founder_fit import EXTRA, FEATURE_STATS, PILOT, TRAIN, feature_rows, inputs

COSTS = ("legal_AB", "passed_quote_gate", "active_AB_clade_reconstructions", "candidate_C",
         "C_legality_checks", "estimates")
SEALED = ("starts.tsv", "precommit.txt", "weights.json", "paid/actions.tsv", "paid/orders.tsv",
          "paid/cost.tsv", "decisions.tsv", "scores.tsv", "projection.tsv", "persistence.tsv")


def extrapolate(start, acts, pairs, floor, guard):
    """Fixed XXXII pilot. Compare the same metrics and tie-breaking exactly.

    Represent a regraft by named cut and destination. Recover legality from
    the clades paid for in the prefix. Never consult the third scan ledger.
    """
    s = int(start["score"])
    clades = parse(start["clades"]) | {1 << i for i in range(297)}
    active = {int(r["id"]): (int(r["value"]), int(r["cut"], 16), int(r["graft"], 16))
              for r in acts if r["value"]}
    check(len(active) == 18 and all(x & y == 0 for _, x, y in active.values()), "invalid active contacts")
    best = None
    meter = Counter()
    for (a, b), r in pairs.items():
        meter["legal_AB"] += 1
        ab = int(r["after_ab"])
        if guard and ab > floor + 1:
            continue
        meter["passed_quote_gate"] += 1
        if a not in active or b not in active:
            continue
        current = (clades - parse(r["removed"])) | parse(r["added"])
        check(len(current) == 592, "incomplete AB tree")
        meter["active_AB_clade_reconstructions"] += 1
        for c, (z, cut, graft) in active.items():
            if c in (a, b):
                continue
            meter["candidate_C"] += 1
            if (a, c) not in pairs or (b, c) not in pairs:
                continue
            meter["C_legality_checks"] += 1
            if cut not in current or graft not in current or (cut | graft) in current:
                continue
            meter["estimates"] += 1
            ac, bc = int(pairs[a, c]["after_ab"]), int(pairs[b, c]["after_ab"])
            est = s + ab + ac + bc - active[a][0] - active[b][0] - z
            item = est, ab, (a, b, c)
            if best is None or item < best:
                best = item
    return best, [meter[c] for c in COSTS]


def pilot_regression(root):
    pilot = json.loads((root / PILOT).with_suffix(".json").read_bytes())
    original = {d["start"]: d for d in pilot["per_start"]}
    for name, start, acts, pairs, _ in inputs(root / TRAIN, True):
        sample = original[name]
        for mode in ("unguarded", "guarded"):
            best, _ = extrapolate(start, acts, pairs, sample["floor"], mode == "guarded")
            f = sample["forecasts"][mode]
            check(best == (f["estimate"], f["quote"], (*f["prefix"], f["predicted_C"])),
                  "pilot extrapolation regression")


def score_case(case, weights):
    name, start, acts, pairs, _ = case
    _, rows, floor, _, work = feature_rows(case)
    scores = []
    geometry = []
    estimates = {}
    begin = process_time_ns()
    for k, r in rows.items():
        value = dot(r["direct"], weights["direct"])
        values = {m: value + dot(r[m], weights[m]) for m in EXTRA}
        estimates[k] = {"price": -r["quote"], "direct": value, **values}
        scores.append([name, *k, r["quote"], *[round(v, 8) for v in estimates[k].values()]])
        if any(r["cycles"]):
            geometry.append([name, *k, ",".join(map(str, r["cycles"]))])
    choices = {m: min(rows, key=lambda k: (-round(estimates[k][m], 8), rows[k]["quote"], k))
               for m in ("price", "direct", *EXTRA)}
    cycles_ns = process_time_ns() - begin
    projection = []
    timing = [name, cycles_ns]
    for mode in ("unguarded", "guarded"):
        begin = process_time_ns()
        item, cost = extrapolate(start, acts, pairs, floor, mode == "guarded")
        timing.append(process_time_ns() - begin)
        # No proposal is a recorded abstention. Use direct in both arms
        # rather than silently dropping a start with an empty feasible set.
        if item is None:
            prefix = choices["direct"]
            c, est, quote, strict = None, None, None, False
        else:
            est, quote, (a, b, c) = item
            prefix, strict = (a, b), est < floor
        choices[mode] = prefix
        choices[mode + "_hybrid"] = prefix if strict else choices["direct"]
        projection.append([name, mode, *prefix, c, quote, est, int(strict), *cost])
    decisions = [[name, start["lineage"], start["radius"], floor, method, *k, rows[k]["quote"],
                  pairs[k]["key"]] for method, k in choices.items()]
    return decisions, scores, projection, geometry, work, timing


def score_job(job):
    return score_case(*job)


def main(root, out, jobs):
    check(not (out / "orders.tsv").exists(), "labels already present, use a fresh archive")
    pilot_regression(root)
    weights = json.loads((out / "weights.json").read_bytes())
    with Pool(jobs) as pool:
        panels = pool.map(score_job, [(case, weights) for case in inputs(out)])
    for i, (file, heading) in enumerate((
        ("decisions", "start lineage radius floor policy a b quote key"),
        ("scores", "start a b quote price direct " + " ".join(EXTRA)),
        ("projection", "start policy a b c quote estimate override " + " ".join(COSTS)),
        ("persistence", "start a b vector"),
    )):
        table(out / (file + ".tsv"), heading, [row for panel in panels for row in panel[i]])
    table(out / "prediction-features.tsv", FEATURE_STATS, [panel[4] for panel in panels])
    table(out / "prediction-time.tsv", "start all_models_ns unguarded_ns guarded_ns",
          [panel[5] for panel in panels])
    (out / "forecast.sha256").write_text("".join(f"{digest(out / rel)}  {rel}\n" for rel in SEALED))


def check_lock(out):
    check((out / "forecast.sha256").read_text() ==
          "".join(f"{digest(out / rel)}  {rel}\n" for rel in SEALED), "forecasts or inputs changed")


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("source", type=Path)
    p.add_argument("out", type=Path)
    p.add_argument("--jobs", default=3, type=int)
    args = p.parse_args()
    main(args.source, args.out, args.jobs)
