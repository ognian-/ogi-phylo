"""Frozen incumbent-margin forecasts with two clocks on the same three paid arms."""

import numpy as np
from frontier_actions import require
from preserve_fit import predict
from preserve_race_model import CAPS, CASES, MODELS, priority, requests
from survive_predict import read_rows

SEED = 7719323
ARMS = ("shared", "compensation", "none")
CLOCKS = ("repeat", "deadline")
METHODS = (
    "single",
    "leader",
    "price",
    *(f"{m}-{k}" for m in ("price", *MODELS) for k in CLOCKS),
)


def timing_rows(root, files):
    """Deduplicate earlier reserve runs by founder and arm. Retain partially measured routes."""
    calls = {}
    for policy in ("fixed", "price", "linear", "residual", "shuffle"):
        folder = root / ("reserve-" + policy)
        files.extend([folder / "checked.tsv", folder / "lock.json"])
        for c in CASES:
            p = folder / c / "calls.tsv"
            files.append(p)
            for x in read_rows(p):
                if x["arm"] not in ARMS:
                    continue
                key = c, x["arm"], x["step"]
                v = {
                    k: int(x[k])
                    for k in (
                        "work",
                        "verify_work",
                        "producer_work",
                        "coordinate",
                        "score",
                    )
                }
                require(
                    key not in calls
                    or (
                        calls[key]["score"] == v["score"]
                        and abs(calls[key]["work"] - v["work"]) <= 100
                    ),
                    "inconsistent previous charges",
                )
                calls.setdefault(key, v)
    result = []
    for (c, a, s), r in sorted(calls.items()):
        if s != "step0" or (c, a, "step2") not in calls:
            continue
        first = calls[c, a, "step2"]
        tail = calls.get((c, a, "tail4"))
        result.append(
            {
                "case": c,
                "arm": a,
                **r,
                "first": first["work"],
                "tail": tail["work"] if tail else 0,
            }
        )
    return result


def estimate(bank, a, r):
    """Weighted local median of measured route adjustments to one repeated-prefix cost."""
    x = r["work"]

    def distance(b):
        return (
            abs(b["verify_work"] - r["verify_work"]) / 1e6
            + abs((b["work"] - b["coordinate"]) - (x - r["coordinate"])) / 2e6
            + abs(b["score"] - r["score"]) / 100
            + 2 * (a != b["arm"])
        )

    result = {}
    for col in ("first", "tail"):
        rows = sorted((b for b in bank if b[col]), key=distance)[:16]
        require(rows, "missing calibration")
        w = np.exp(-np.arange(len(rows)) / 6)
        delta = np.array([b[col] - b["work"] + b["coordinate"] for b in rows])
        order = np.argsort(delta)
        j = order[np.searchsorted(np.cumsum(w[order]), w.sum() / 2)]
        result[col] = max(1, x - r["coordinate"] + int(delta[j]))
    return {
        "repeat_first": x,
        "repeat_tail": 2 * x,
        "deadline_first": result["first"],
        "deadline_tail": result["tail"],
    }


def forecast(models, bank, c, paid, bootstrap):
    first, *others = priority(paid)
    timing = {a: estimate(bank, a, r) for a, r in paid.items()}
    cost = bootstrap + sum(a["work"] for a in paid.values())
    expenses = [
        {"case": c, "arm": a, "leader": first, "bill": cost, **v}
        for a, v in timing.items()
    ]
    labels = []
    decisions = []
    for cap in CAPS:
        room = cap * 10**6 - cost
        items = [
            r for r in requests(c, paid, bootstrap, cap) if r["action"] == "retain"
        ]
        quot = {(r["method"], r["arm"]): r["gain"] for r in predict(models, items)}
        for a in others:
            values = {
                "case": c,
                "leader": first,
                "parent": a,
                "cap": cap,
                "room": room,
                "gap": paid[a]["score"] - paid[first]["score"],
            }
            for m in MODELS:
                values[m] = quot[m, a] if room >= 0 else ""
            for k in CLOCKS:
                q = f"{k}_first"
                values[q] = timing[a][q] + timing[first][q]
                values[k + "_full"] = values[q] + sum(
                    timing[j][k + "_tail"] for j in (first, a)
                )
            labels.append(values)
        for method in METHODS:
            leader, parent = first, ""
            if method == "single":
                leader = ARMS[0]
            elif method == "price":
                parent = others[0]
            elif "-" in method:
                m, k = method.split("-")
                eligible = [
                    a
                    for a in others
                    if timing[first][k + "_first"] + timing[a][k + "_first"] <= room
                ]
                if eligible:
                    if m == "price":
                        parent = eligible[0]
                    else:
                        best = max(eligible, key=lambda a, m=m, quot=quot: quot[m, a])
                        if quot[m, best] > 0:
                            parent = best
            decisions.append(
                {
                    "case": c,
                    "method": method,
                    "prefix": ",".join(ARMS if method != "single" else ARMS[:1]),
                    "continuation": ",".join([leader, parent] if parent else [leader]),
                    "incumbent": leader,
                    "parent": parent,
                    "cap": cap,
                }
            )
    return expenses, labels, decisions
