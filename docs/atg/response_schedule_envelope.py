"""Exploratory sequential allocation from locked terminal previews.

This readout was designed after dispatch started. Decisions use a frozen
forecast, the historical action charges and earlier spending in each queue.
The evaluation uses measured costs from the completed twelve-action panels.
"""

import argparse
from fractions import Fraction
from pathlib import Path
from time import process_time_ns

import numpy as np

from frontier_actions import digest, read, require, table
from response_schedule import PANELS
from response_schedule_grade import bill, contrast, summary, total
from response_schedule_lock import ALL, BUDGET, read_rows, tariff

EXTRA = ("mean", "marginal", "per_work", "shuffle", "cover")


def cover(labels, scores, cost):
    """Minimum forecast work among all portfolios attaining every row optimum.

    One bit per possible donor. For each mask keep the cheapest subset of
    processed actions with exactly that mask. No action may pay twice.
    """
    require(all(cost[k] > 0 for k in labels), "positive costs")
    target = scores.min(axis=1)
    states = {0: (0, ())}
    for k in labels:
        matches = sum(1 << int(i) for i in np.flatnonzero(scores[:, k] == target))
        for mask, (spent, chosen) in list(states.items()):
            key = mask | matches
            trial = spent + cost[k], chosen + (k,)
            if key not in states or trial < states[key]:
                states[key] = trial
    best = states[(1 << len(scores)) - 1][1]
    require(np.array_equal(scores[:, best].min(1), target), "incomplete cover")
    return best


def order(labels, weights, scores, cost, strategy):
    """Stop when no action improves the forecast envelope on any donor."""
    w = np.rint(weights * 120).astype(int)
    require(
        np.allclose(w, 120 * weights) and w.sum() == 120 and min(w) > 0, "donor law"
    )
    if strategy == "cover":
        labels = cover(labels, scores, cost)
    values = scores.copy()
    if strategy == "shuffle":
        rng = np.random.default_rng(92173)
        for k in labels:
            for level in sorted(set(w)):
                take = np.flatnonzero(w == level)
                values[take, k] = values[rng.permutation(take), k]
        require(np.array_equal(w @ values, w @ scores), "marginal change")
    expected = w @ values
    actions = sorted(labels, key=expected.__getitem__)
    if strategy == "mean":
        return actions
    chosen = actions[:1]
    envelope = values[:, chosen[0]]
    while True:
        delta = w @ np.maximum(0, envelope[:, None] - values)

        def benefit(k, delta=delta):
            return Fraction(int(delta[k]), cost[k] if strategy == "per_work" else 1)

        best = max(actions, key=benefit)
        if delta[best] == 0:
            break
        chosen.append(best)
        envelope = np.minimum(envelope, values[:, best])
    require(np.array_equal(envelope, values[:, labels].min(1)), "unsaturated forecast")
    return chosen


def forecast(q, check):
    root = q / "schedule"
    source = q / "intervene"
    require(
        digest(source / "preview.npz")
        == read(source / "freeze.json")["files"]["preview.npz"],
        "changed preview",
    )
    pred = read(root / "forecast.json")
    costs = read(root / "freeze.json")["cost_totals"]
    path = root / "envelope.tsv"
    past = read_rows(path) if check else None
    schedules = []
    with np.load(source / "preview.npz") as preview:
        w, c, v = (preview[k] for k in ("weights", "codes", "scores"))
    for i, f in enumerate(pred):
        labels = [ALL.index(a) for a in f["queue"]["response"]]
        for j, a in enumerate(ALL):
            require(
                list(c[i, :, j]) == f["codes"]["response"][a], "wrong preview order"
            )
        for p in EXTRA:
            candidates = (
                [ALL.index(a) for a in f["queue"]["full"]] if p == "cover" else labels
            )
            start = process_time_ns()
            selected = order(
                candidates, w[i], v[i, :, :, -1], [costs[a] for a in ALL], p
            )
            ns = process_time_ns() - start
            schedules.append(
                {
                    "case": f["case"],
                    "policy": p,
                    "actions": ",".join(ALL[j] for j in selected),
                    "decision_ns": past[len(schedules)]["decision_ns"] if check else ns,
                    "gain_vs_oracle": round(
                        float(
                            w[i]
                            @ (v[i, :, :, -1].min(1) - v[i, :, selected, -1].min(0))
                        ),
                        5,
                    ),
                }
            )
    table(path, schedules, check=check)


def grade(q, panel, check):
    root = q / "schedule"
    source = q / "intervene"
    folder = root / panel
    require(
        digest(source / "timing.tsv")
        == read(source / "timing.json")["files"]["timing.tsv"],
        "changed timing",
    )
    timing = {r["case"]: int(r["packed"]) for r in read_rows(source / "timing.tsv")}
    archive = read_rows(folder / "actions/held.tsv")
    trials = {(r["case"], r["candidate_id"]): r for r in archive}
    cases = {r["case"] for r in archive}
    forecasts = {r["case"]: r for r in read(root / "forecast.json")}
    rows = []
    for r in read_rows(root / "envelope.tsv"):
        case, p = r["case"], r["policy"]
        if case not in cases:
            continue
        f = forecasts[case]
        ns = f["forecast_ns"]["response"] + timing[case] + int(r["decision_ns"])
        f["forecast_ns"][p] = ns
        slate = {a: trials[case, a] for a in ALL}
        for mode, (ceiling, gate) in {**BUDGET, "uncapped": (10**12, 0)}.items():
            admitted = []
            spend = tariff(ns)
            for a in r["actions"].split(","):
                if spend + gate > ceiling:
                    break
                spend += bill(slate[a], mode)
                admitted.append(a)
            # Measure every diagnostic violation, including any external
            # replay that exceeded its reservation. Those rows are ineligible
            # for a common-budget comparison. No measured branch is dropped.
            rows.append(
                {
                    **summary(panel, f, slate, mode, p, admitted),
                    "overrun": int(spend > ceiling),
                }
            )
    baselines = read_rows(folder / "costs.tsv")
    tables = []
    for mode in (*BUDGET, "uncapped"):
        for p in EXTRA:
            results = [x for x in rows if x["budget"] == mode and x["policy"] == p]
            line = {
                "budget": mode,
                "policy": p,
                **total(results),
                "overruns": sum(r["overrun"] for r in results),
            }
            for baseline in ("full", "response"):
                control = [
                    dict(x, score=int(x["score"]))
                    for x in baselines
                    if x["budget"] == mode and x["policy"] == baseline
                ]
                line.update(
                    {
                        baseline + "_" + k: v if not line["overruns"] else ""
                        for k, v in contrast(results, control).items()
                    }
                )
            tables.append(line)
    table(folder / "envelope_costs.tsv", rows, check=check)
    table(folder / "envelope_summary.tsv", tables, check=check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--panels", choices=PANELS, nargs="+", default=PANELS)
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--forecast", action="store_true")
    args = cli.parse_args()
    base = args.archive.resolve()
    if args.forecast:
        forecast(base, args.check)
    else:
        for p in args.panels:
            grade(base, p, args.check)
