"""Measure forecasting errors, delayed option value and reprice purchased checkpoints."""

import argparse
import json
import time
from itertools import permutations
from pathlib import Path

import numpy as np
from frontier_actions import digest, read, require, table
from preserve_race_model import (
    ARMS,
    CAPS,
    CASES,
    METHODS,
    MODELS,
    calendar,
    histories,
    label,
    priority,
    settlement,
)
from survive_predict import read_rows


def inputs(t):
    root = t / "race"
    for lock in (root / "opening.json", root / "lock.json", t / "panel/audit.json"):
        for path, sha in read(lock).items():
            require(digest(Path(path)) == sha, "changed lock")
    features = {
        (r["case"], r["arm"]): {
            k: json.loads(v) for k, v in r.items() if k not in ("case", "arm")
        }
        for r in read_rows(root / "features.tsv")
    }
    hist = histories(t)
    require(len(features) == 256 and len(hist) == 768, "history coverage")
    for (c, a), row in features.items():
        require(
            hist[c, a, "step0"][-1] == (row["work"], row["score"]),
            "paid prefix discrepancy",
        )
    return features, hist


def schedules(features, h, c, cap):
    # Check every legal stopping time and survivor choice on the measured paths.
    values = []
    initial = features[c, ARMS[0]]
    room = cap * 10**6 - initial["bootstrap"]
    for k in range(1, len(ARMS) + 1):
        chosen = ARMS[:k]
        order = [("step0", a) for a in chosen]
        ranked = priority({a: features[c, a] for a in chosen})
        best = {}
        for launch in (*permutations(chosen, 1), *permutations(chosen, 2)):
            best[launch] = settlement(
                h, c, room, initial["start"], order + calendar(*launch)
            )
        level = min(v for a, v in best.items() if a[0] == ranked[0])
        values.append(
            {
                "case": c,
                "cap": cap,
                "depth": k,
                "leader": ranked[0],
                "alone": best[(ranked[0],)],
                "lead": level,
                "free": min(best.values()),
                "room": room - sum(features[c, t]["work"] for t in chosen),
            }
        )
    for k, r in enumerate(values):
        r["one"] = r["lead"] - values[k + 1]["lead"] if k + 1 < len(values) else 0
        r["later"] = r["lead"] - min(v["lead"] for v in values[k:])
        r["delayed"] = int(r["one"] <= 0 and r["later"] > 0)
    return values


def premiums(h, features, forecasts, plans, envelopes):
    records = []
    for r in forecasts:
        c, m = r["case"], r["method"]
        cap = int(r["cap"])
        depth = int(r["depth"])
        d = plans[c, m, cap]
        k = len(d["prefix"].split(","))
        opening = r["action"] == "open"
        reached = depth <= k if opening else depth == k
        selected = depth < k if opening else reached and r["arm"] == d["parent"]
        gain, work, afford, pre, post = label(
            h, c, features, {**r, "room": int(r["room"]), "depth": depth}
        )
        baseline = envelopes[c, cap][depth - 1]
        require(
            pre == baseline["lead" if opening else "alone"]
            and int(r["room"]) == baseline["room"],
            "reprice",
        )
        if opening:
            require(gain == baseline["one"], "purchase identity")
        require(not selected or int(r["buy"]) == 1, "selected unpurchasable")
        quote = (
            np.mean([features[c, a]["work"] for a in ARMS[:depth]])
            if opening
            else sum(features[c, a]["work"] for a in (r["leader"], r["arm"]))
        )
        records.append(
            {
                **r,
                "actual": gain,
                "actual_work": work,
                "actual_p": afford,
                "repeat_work": float(quote),
                "before": pre,
                "after": post,
                "reached": int(reached),
                "selected": int(selected),
                "later": baseline["later"] if opening else "",
                "delayed": baseline["delayed"] if opening else "",
            }
        )
    return records


def stats(records):
    out = []
    for cap in CAPS:
        for action in ("open", "retain"):
            for m in MODELS:
                rows = [
                    r
                    for r in records
                    if r["method"] == m
                    and int(r["cap"]) == cap
                    and r["action"] == action
                ]
                for scope in ("all", "reached", "selected"):
                    batch = rows if scope == "all" else [r for r in rows if r[scope]]
                    if not batch:
                        continue
                    get = lambda k, batch=batch: np.array([float(r[k]) for r in batch])
                    pred, truth, cost, timing, q, able, gate = map(
                        get,
                        (
                            "gain",
                            "actual",
                            "work",
                            "actual_work",
                            "p",
                            "actual_p",
                            "buy",
                        ),
                    )
                    out.append(
                        {
                            "cap": cap,
                            "method": m,
                            "action": action,
                            "scope": scope,
                            "n": len(batch),
                            "gain": float(truth.mean()),
                            "forecast": float(pred.mean()),
                            "rmse": float(np.mean((truth - pred) ** 2) ** 0.5),
                            "mae": float(np.mean(abs(truth - pred))),
                            "positive": int(sum(truth > 0)),
                            "negative": int(sum(truth < 0)),
                            "gain_total": int(truth.sum()),
                            "opportunity": int(truth.clip(0).sum()),
                            "gate_total": int(gate @ truth),
                            "work_m": float(timing.mean() / 1e6),
                            "forecast_m": float(cost.mean() / 1e6),
                            "work_mae_m": float(np.mean(abs(timing - cost)) / 1e6),
                            "repeat_mae_m": float(
                                np.mean(abs(timing - get("repeat_work"))) / 1e6
                            ),
                            "fundable": float(able.mean()),
                            "estimate": float(q.mean()),
                            "brier": float(np.mean((able - q) ** 2)),
                            "missed_publications": int(sum(1 - able)),
                        }
                    )
    return out


def assess(root):
    features, h = inputs(root)
    plans = {
        (x["case"], x["method"], int(x["cap"])): x
        for x in read_rows(root / "race/decisions.tsv")
    }
    require(len(plans) == 1280, "missing schedules")
    envelopes = {
        (c, cap): schedules(features, h, c, cap) for c in CASES for cap in CAPS
    }
    forecasts = read_rows(root / "race/forecasts.tsv")
    prices = premiums(h, features, forecasts, plans, envelopes)
    portfolio = []
    for (c, m, cap), d in plans.items():
        prefix = d["prefix"].split(",")
        k = len(prefix)
        second = d["parent"]
        levels = envelopes[c, cap]
        best = min(v["free"] for v in levels)
        lead = min(v["lead"] for v in levels)
        current = levels[k - 1]
        initial = features[c, ARMS[0]]
        order = [("step0", a) for a in prefix] + calendar(d["incumbent"], second)
        score = settlement(
            h, c, cap * 10**6 - initial["bootstrap"], initial["start"], order
        )
        restricted = m != "fixed"
        target = current["lead" if restricted else "free"]
        goal = lead if restricted else best
        require(score >= target >= goal >= best, "regret identity")
        portfolio.append(
            {
                "case": c,
                "method": m,
                "cap": cap,
                "depth": k,
                "two": int(bool(second)),
                "score": score,
                "same_depth": target,
                "oracle": goal,
                "free_oracle": best,
                "acquisition": target - goal,
                "survivors": score - target,
                "regret": score - goal,
                "leader_restriction": goal - best,
                "late_stop_loss": current["later"]
                if restricted and current["delayed"]
                else 0,
                "delayed": current["delayed"] if restricted else 0,
                "failed_purchase": int(current["room"] < 0),
                "versus_shared": levels[0]["alone"] - score,
            }
        )
    totals = []
    for cap in CAPS:
        for m in METHODS:
            paid = [r for r in portfolio if r["cap"] == cap and r["method"] == m]
            require(len(paid) == 64, "incomplete cases")
            totals.append(
                {
                    "cap": cap,
                    "method": m,
                    **{
                        k: sum(r[k] for r in paid)
                        for k in paid[0]
                        if k not in ("case", "method", "cap")
                    },
                    **{
                        f"stop_{k}": sum(r["depth"] == k for r in paid)
                        for k in range(1, 5)
                    },
                }
            )
    return {
        "margins": prices,
        "forecast_errors": stats(prices),
        "envelopes": [v for seq in envelopes.values() for v in seq],
        "regret": portfolio,
        "totals": totals,
    }


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("t", type=Path)
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--watch", action="store_true")
    args = cli.parse_args()
    t = args.t.resolve()
    start = time.monotonic()
    while args.watch and not (t / "panel/audit.json").exists():
        require(time.monotonic() - start < 1800, "audit not available")
        time.sleep(2)
    for k, batch in assess(t).items():
        path = t / "race" / f"{k}.tsv"
        table(path, batch, check=args.check or path.exists())
        print(k, len(batch), flush=True)
