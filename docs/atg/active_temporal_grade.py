"""Forecast errors, random-menu regrets and timing sensitivities on measured branches."""

import argparse
from collections import defaultdict
from pathlib import Path

import numpy as np
from active_temporal import CLOCKS, HORIZONS, MODELS, PRODUCERS, SENSITIVITIES, response
from frontier_actions import digest, read, require, table
from memory_panel_grade import checkpoint
from memory_temporal_grade import score_groups
from survive_predict import read_rows


def regret(rows, chosen, key):
    return int(chosen[key]) - min(int(x[key]) for x in rows)


def calibration(rows):
    observed = np.array([r["observed"] for r in rows])
    prob = np.array([r["probability"] for r in rows])
    weights = np.array([r["weight"] for r in rows])
    weights = weights / weights.sum()
    signed = np.array([r["expected"] - r["gain"] for r in rows])
    pred = lambda z: float(weights @ z)
    return {
        "rate": pred(observed),
        "forecast": pred(prob),
        "brier": pred((observed - prob) ** 2),
        "gain_bias": pred(signed),
        "gain_rmse": pred(signed**2) ** 0.5,
    }


def assess_access(root, paid, groups, pred, records, check):
    jobs = defaultdict(list)
    for r in read_rows(root.parent / "panel/jobs.tsv"):
        key = r["case"], r["parent"], r["schedule"]
        if key in paid:
            jobs[key].append(r)
    truth = {k: response(v) for k, v in jobs.items()}
    require(set(truth) == paid, "missing job records")
    for k, (_, gains) in truth.items():
        path = [int(records[k][f"search{j}"]) for j in range(5)]
        require(
            np.array_equal(-np.diff(path), gains.reshape(4, -1).sum(1)),
            "gains inconsistent with paid publication",
        )
    curves = defaultdict(list)
    forecast = defaultdict(dict)
    for r in read_rows(root / "access.tsv"):
        c, k, s, m = r["case"], r["parent"], r["schedule"], r["method"]
        producer = r["producer"]
        j = (int(r["pair"]) - 1) * len(PRODUCERS) + PRODUCERS.index(producer)
        v, g = truth[c, k, s]
        prob = float(r["probability"])
        cond = float(r["conditional"])
        estimated = float(r["expected"])
        bins = forecast[c, k, s, m]
        require(
            0 <= prob <= 1
            and cond >= 0
            and abs(prob * cond - estimated) < 1e-6
            and j not in bins,
            "inconsistent access forecast",
        )
        bins[j] = estimated
        row = {
            "observed": v[j],
            "gain": g[j],
            "expected": estimated,
            "probability": prob,
            "weight": 1 / len(groups[c]),
        }
        curves[s, m, producer, r["pair"]].append(row)
        curves[s, m, producer, "all"].append(row)
        curves["all", m, producer, "all"].append(row)
    require(len(forecast) == len(MODELS) * len(paid), "access coverage")
    for k, bins in forecast.items():
        p = pred[k]
        score = int(p["physical"])
        for i, label in enumerate(HORIZONS):
            score = max(0, score - sum(bins[3 * i + j] for j in range(3)))
            require(abs(score - float(p[label])) < 1e-6, "forecast conservation")
    data = [
        {
            "schedule": s,
            "method": m,
            "producer": producer,
            "pair": pair,
            **calibration(z),
        }
        for (s, m, producer, pair), z in sorted(curves.items())
    ]
    table(root / "calibration.tsv", data, check)


def assess_choices(root, records, pred, groups, check):
    actual = {
        (r["case"], r["method"], r["schedule"]): r["parent"]
        for r in read_rows(root / "decisions.tsv")
    }
    methods = (*MODELS, *SENSITIVITIES)
    result = []
    losses = []
    profiles = []
    for method in methods:
        common = {}
        metric = "arrival" if method == "price" else "search4"
        for c, ks in groups.items():
            prices = {
                k: sum(float(pred[c, k, s, method][metric]) for s in CLOCKS) for k in ks
            }
            common[c] = (
                min(prices, key=lambda k, prices=prices: (prices[k], k))
                if prices
                else "ordinary"
            )
        for s in CLOCKS:
            batch = []
            errors = []
            for c, ks in groups.items():
                sample = sorted(ks) or ["ordinary"]
                if ks:
                    estimates = {
                        k: float(pred[c, k, s, method][metric]) for k in sample
                    }
                    k = min(
                        estimates, key=lambda p, estimates=estimates: (estimates[p], p)
                    )
                    errors.append(
                        [(pred[c, p, s, method], records[c, p, s]) for p in sample]
                    )
                else:
                    k = "ordinary"
                if method in MODELS:
                    require(actual[c, method, s] == k, "choice changed")
                chosen = records[c, k, s]
                rows = [records[c, p, s] for p in sample]
                entry = {
                    "case": c,
                    "method": method,
                    "schedule": s,
                    "parent": k,
                    "choices": len(ks),
                    "work": int(chosen["work"]),
                    "common": common[c],
                    "changed": int(k != common[c]),
                }
                for key in ("arrival", *HORIZONS, "cap64"):
                    entry[key] = int(chosen[key])
                    entry["regret_" + key] = regret(rows, chosen, key)
                for key in ("search4", "cap64"):
                    for control in (
                        "direct",
                        "no-reply",
                        "price",
                        "ordinary",
                        "common",
                    ):
                        if control == "ordinary":
                            other = "ordinary"
                        elif control == "common":
                            other = common[c]
                        else:
                            other = actual[c, control, s]
                        entry[control + "_" + key] = int(
                            records[c, other, s][key]
                        ) - int(chosen[key])
                batch.append(entry)
            for key in (*HORIZONS, "work"):
                losses.append(
                    {
                        "schedule": s,
                        "method": method,
                        "horizon": key,
                        **score_groups(errors, key),
                    }
                )
            result.extend(batch)
            profiles.append(
                {
                    "schedule": s,
                    "method": method,
                    **{
                        k: sum(row[k] for row in batch)
                        for k in batch[0]
                        if k not in ("case", "schedule", "parent", "method", "common")
                    },
                    **{
                        f"{b}_{tag}": sum(
                            sign * row[b + "_search4"] > 0 for row in batch
                        )
                        for b in ("direct", "no-reply", "price", "ordinary", "common")
                        for tag, sign in [("wins", 1), ("losses", -1)]
                    },
                }
            )
    for file, rows in [("held", result), ("losses", losses), ("profiles", profiles)]:
        table(root / f"{file}.tsv", rows, check)


def schedule_opportunity(groups, records):
    """Value of independent per-clock choices versus one parent for all clocks."""
    for c, ks in groups.items():
        sample = sorted(ks) or ["ordinary"]
        for field in ("search4", "cap64"):
            values = {
                (p, s): int(records[c, p, s][field]) for p in sample for s in CLOCKS
            }
            fixed = min(sum(values[p, s] for s in CLOCKS) for p in sample)
            varied = sum(min(values[p, s] for p in sample) for s in CLOCKS)
            yield {
                "case": c,
                "horizon": field,
                "fixed": fixed,
                "varied": varied,
                "scope": fixed - varied,
            }


def grade(u, check):
    root = u / "temporal"
    for name in ("lock.json", "menu.json"):
        for file, pin in read(root / name).items():
            require(digest(Path(file)) == pin, "changed input")
    groups = {r["case"]: [] for r in read_rows(u / "policy/roster.tsv")}
    for r in read_rows(u / "panel/sample.tsv"):
        groups[r["case"]].append(r["parent"])
    records = {}
    paid = set()
    for r in read_rows(u / "panel/history.tsv"):
        c, p, s = r["case"], r["parent"], r["schedule"]
        require(p in groups[c] or p == "ordinary", "unplanned admission")
        r["cap64"] = checkpoint(r, 64_000_000)[0]
        if p != "ordinary":
            paid.add((c, p, s))
        records[c, p, s] = r
    require(len(records) == 4 * (64 + 125) and len(paid) == 500, "incomplete panel")
    pred = {}
    for file in ("predictions.tsv", "sensitivity.tsv"):
        for row in read_rows(root / file):
            c, p, s = row["case"], row["parent"], row["schedule"]
            require(
                row["physical"] == records[c, p, s]["arrival"], "wrong initial price"
            )
            pred[c, p, s, row["method"]] = row
    assess_choices(root, records, pred, groups, check)
    assess_access(root, paid, groups, pred, records, check)
    table(root / "scope.tsv", list(schedule_opportunity(groups, records)), check)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("u", type=Path)
    p.add_argument("--check", action="store_true")
    a = p.parse_args()
    grade(a.u.resolve(), a.check)
