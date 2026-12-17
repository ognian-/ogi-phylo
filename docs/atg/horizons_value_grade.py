"""Reconcile blind horizon forecasts with verified stop and continuation outcomes."""

import argparse
from collections import defaultdict
from pathlib import Path

import numpy as np
from alternatives_rights import read_rows, verify_pins
from construct_panel_donors import seal
from frontier_actions import require
from futures_race_metrics import auc
from horizons_value_fit import SCALE, SEED
from reversals_panel_grade import endpoint, frontier, interval, key
from stitches_rights import owner, save

COMPARE = (
    "price_fixed",
    "greedy4_fixed",
    "local_fixed",
    "tbr",
    "native_fixed",
    "native_review",
    "stop_probe",
    "native_short",
    "directed_fixed",
)


def point(seq, origin, budget):
    """Last published price before the additional search work, irrespective of later calls."""
    require(seq and int(seq[0]["used"]) <= origin + budget, "unaffordable history")
    return next(
        int(t["price"]) for t in reversed(seq) if int(t["used"]) <= origin + budget
    )


def labels(scores, marks, accounts):
    for r in scores:
        g, c, p = r["group"], r["case"], r["prefix"]
        j = int(r["jobs"])
        policy = p + r["cursor"] * (j // 2)
        start = marks[g, c, p][-1]
        seq = marks[g, c, policy]
        before = int(start["price"])
        paid = accounts[g, c, policy]
        cost = int(seq[-1]["used"]) - int(start["used"])
        budget = r["model"]
        limited = budget.startswith("w")
        price = (
            point(seq, int(start["used"]), int(budget[1:]) * 10**6)
            if limited
            else int(paid["score"])
        )
        require(
            before >= price >= int(paid["score"]) and cost >= 0, "nonmonotone response"
        )
        yield {
            **r,
            "stage": "initial" if p == "01" else "review",
            "policy": policy,
            "work": cost,
            "billed_delta": int(paid["total"]) - int(accounts[g, c, p]["total"]),
            "censored": int(paid["full"] == "0"),
            "gain": before - price,
        }


def calibration(rows):
    by = defaultdict(list)
    for r in rows:
        by[r["group"], r["stage"], r["jobs"], r["model"]].append(r)
    metrics = []
    reliability = []
    for (g, stage, h, model), sample in sorted(by.items()):
        meta = {"group": g, "stage": stage, "jobs": h, "model": model}
        a = np.array([r["gain"] for r in sample])
        y = a > 0
        pred, p, size = (
            np.array([int(r[k]) / SCALE for r in sample])
            for k in ("return", "probability", "size")
        )
        require(
            all(p >= 0) and all(p <= 1) and all(size >= 0) and all(pred >= 0),
            "invalid forecast",
        )
        opportunities = 0
        correct = 0
        best_return = 0
        taken = 0
        distinct = 0
        paired = defaultdict(dict)
        for r, v in zip(sample, pred, strict=True):
            paired[r["case"], r["prefix"]][int(r["cursor"])] = (v, r["gain"])
        for arms in paired.values():
            (x, a0), (z, a1) = arms[0], arms[1]
            # Count a return tie as half for this forecast diagnostic only.
            best_return += max(a0, a1)
            opportunities += int(a0 != a1)
            distinct += int(x != z)
            correct += float((x - z) * (a0 - a1) > 0) + 0.5 * int(x == z and a0 != a1)
            taken += a0 if x > z else a1 if z > x else (a0 + a1) * 0.5
        metrics.append(
            {
                **meta,
                "n": len(sample),
                "censored": sum(r["censored"] for r in sample),
                "positive": int(y.sum()),
                "actual_rate": float(y.mean()),
                "predicted_rate": float(p.mean()),
                "brier": float(np.mean((y - p) ** 2)),
                "auc": auc(p, y),
                "actual_gain": float(a.mean()),
                "predicted_gain": float(pred.mean()),
                "gain_mae": float(np.abs(a - pred).mean()),
                "gain_rmse": float(np.sqrt(np.mean((a - pred) ** 2))),
                "positive_mae": float(np.abs(size[y] - a[y]).mean()) if y.any() else "",
                "actual_positive": float(a[y].mean()) if y.any() else "",
                "predicted_positive": float(size[y].mean()) if y.any() else "",
                "opportunities": opportunities,
                "correct": correct,
                "decisive": distinct,
                "best": best_return,
                "return": taken,
                "regret": best_return - taken,
                "work_mae": np.mean(
                    [abs(int(r["work_pred"]) - r["work"]) for r in sample]
                ),
            }
        )
        for i in range(5):
            ix = np.minimum(4, np.floor(p * 5)) == i
            if ix.any():
                reliability.append(
                    {
                        **meta,
                        "bin": i,
                        "n": int(ix.sum()),
                        "actual": float(y[ix].mean()),
                        "predicted": float(p[ix].mean()),
                    }
                )
    return metrics, reliability


def matched(a, b):
    # A and B have both been paid to completion. Diagnose their common prefix prices.
    ceiling = min(a[-1][0], b[-1][0])
    x, y = endpoint(a, ceiling), endpoint(b, ceiling)
    return ceiling, x, y


def contrasts(book, paths):
    by = defaultdict(dict)
    for r in book:
        by[r["group"], r["method"]][r["case"]] = r
    result = []
    totals = []
    for (group, method), data in sorted(by.items()):
        n = len(data)
        require(n == (64 if group == "base" else 16), "complete method")
        draws = np.random.default_rng(SEED).integers(0, n, (5000, n))
        fields = (
            "score",
            "floor",
            "total",
            "gap",
            "jobs",
            "producer",
            "proof_work",
            "verify",
            "planning",
            "change",
            "halt",
            "regret",
        )
        totals.append(
            {
                "group": group,
                "method": method,
                "n": n,
                **{name: sum(int(r[name]) for r in data.values()) for name in fields},
                "max_planning": max(r["planning"] for r in data.values()),
                "max_total": max(int(r["total"]) for r in data.values()),
            }
        )
        for baseline in COMPARE:
            if baseline == method:
                continue
            ref = by[group, baseline]
            prices = []
            post = []
            costs = []
            floors = []
            bills = []
            covered = []
            for c, a in sorted(data.items()):
                b = ref[c]
                cap, x, y = matched(paths[key(a)], paths[key(b)])
                prices.append(int(b["score"]) - int(a["score"]))
                post.append(y[1] - x[1])
                costs.append(int(b["total"]) - int(a["total"]))
                floors.append(int(a["floor"]) - int(b["floor"]))
                covered.append(x[2] - y[2])
                bills.append((cap, x[0], y[0]))
            gain = interval(prices, draws)
            aligned = interval(post, draws)
            result.append(
                {
                    "group": group,
                    "method": method,
                    "comparator": baseline,
                    **gain,
                    "lower_gain": sum(floors),
                    "work_saved": sum(costs),
                    **{"matched_" + k: v for k, v in aligned.items()},
                    "matched_lower_gain": sum(covered),
                    "matched_cap": sum(b[0] for b in bills),
                    "matched_work": sum(b[1] for b in bills),
                    "comparator_work": sum(b[2] for b in bills),
                }
            )
    return totals, result


def book(root, q, period, accounts):
    records = read_rows(q / "choices.tsv")
    votes = {(*owner(r), r["prefix"]): r for r in read_rows(q / "votes.tsv")}
    timings = {
        (*owner(r), r["prefix"]): int(r["work"]) for r in read_rows(q / "timing.tsv")
    }
    setup = int(read_rows(q / "setup.tsv")[0]["work"])
    directed = {
        (r["group"], r["case"]): int(r["work"])
        for r in read_rows(root / "race/cost.tsv")
        if int(r["period"]) == period
    }
    for r in read_rows(root / "race/votes.tsv"):
        if int(r["period"]) == period:
            records.append(
                {
                    **r,
                    "method": "directed_fixed",
                    "policy": "01" + r["first"] * (2 * period),
                    "consult": "",
                }
            )
    paid = []
    for r in records:
        g, c = owner(r)
        p, m = r["policy"], r["method"]
        if m == "tbr":
            bill = 0
        elif m == "directed_fixed":
            bill = directed[g, c]
        else:
            # Conservative. Even a single consumer covers the full load here.
            bill = setup + timings[g, c, "01"]
            if r["consult"]:
                bill += timings[g, c, r["consult"]]
        a = accounts[g, c, p]
        require(
            bill <= int(a["reserve"]) and int(a["total"]) <= int(a["allowance"]),
            "controller reserve",
        )
        best = min(
            int(accounts[g, c, "01" + i * period + j * period]["score"])
            for i in "01"
            for j in "01"
        )
        if m.startswith("native"):
            initial = votes[g, c, "01"]
            if m in ("native_stop", "native_fixed", "native_review") and p != "01":
                require(p[2] == initial["cursor"], "first choice")
        paid.append(
            {
                "method": m,
                **a,
                "planning": bill,
                "change": int(
                    p.startswith("01") and len(p) == 2 + period * 2 and p[2] != p[-1]
                ),
                "halt": int(p.startswith("01") and len(p) < 2 + period * 2),
                "gap": int(a["score"]) - int(a["floor"]),
                "regret": int(a["score"]) - best,
            }
        )
    return paid


def run(root, period, check):
    tag = "short" if period == 1 else "long"
    q = root / "value" / tag
    panel = root / "panel" if period == 1 else root / "panel/long"
    manifests = [
        q / "choices.json",
        q.parent / "lock.json",
        panel / "audit.json",
        panel / "paid.json",
        root / "race/lock.json",
    ]
    for p in manifests:
        verify_pins(p)
    schedule = {key(r): r for r in read_rows(panel / "schedule.tsv")}
    accounts = {key(r): r for r in read_rows(panel / "accounts.tsv")}
    trials = {key(r): r for r in read_rows(panel / "live-all.tsv")}
    history = {r["alignment"] for r in read_rows(q.parent / "training.tsv")}
    fresh = {r["alignment"] for r in trials.values()}
    require(
        len(fresh) == 80
        and not fresh & history
        and len(accounts) == len(trials) == len(schedule) == 640,
        "fresh subjects",
    )
    marks = defaultdict(list)
    for r in read_rows(panel / "marks.tsv"):
        marks[key(r)].append(r)
    paths = {k: frontier(schedule[k], trials[k], accounts[k]) for k in trials}
    outcomes = list(labels(read_rows(q / "scores.tsv"), marks, accounts))
    scores, reliability = calibration(outcomes)
    routes = book(root, q, period, accounts)
    totals, pairs = contrasts(routes, paths)
    for name, rows in [
        ("outcomes", outcomes),
        ("scores_by_stage", scores),
        ("reliability", reliability),
        ("routes", routes),
        ("totals", totals),
        ("pairs", pairs),
    ]:
        path = q / f"{name}.tsv"
        save(path, rows, check)
        manifests.append(path)
    seal(q / "results.json", [Path(__file__).resolve(), *manifests], check)
    for r in pairs:
        if r["comparator"] == "price_fixed" and r["method"] in (
            "native_review",
            "native_stop",
            "kernel_review",
        ):
            print(
                tag,
                r["group"],
                r["method"],
                r["saved"],
                r["low"],
                r["high"],
                r["matched_saved"],
                r["work_saved"],
            )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--long", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), 3 if args.long else 1, args.check)
