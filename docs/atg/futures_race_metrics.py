"""Measure survival and gain at fixed uptake, with exact finite-cohort uniform references."""

from collections import Counter
from math import comb

import numpy as np
from frontier_actions import require
from futures_race_grade import GROUPS, key_indices, locked, market, run
from futures_race_model import METHODS, STAGES

FORECASTS = (
    "direct",
    "temporal",
    "spectral",
    "quarter",
    "shuffle",
    "incidence",
    "interaction",
)


def auc(score, label):
    x = np.asarray(score)
    y = np.asarray(label, bool)
    if not y.any() or y.all():
        return ""
    delta = x[y, None] - x[~y]
    return float((delta > 0).mean() + 0.5 * (delta == 0).mean())


def uniform(values, k):
    """Count all size-k draws without replacement by their integer total."""
    bins = [Counter() for _ in range(k + 1)]
    bins[0][0] = 1
    for v in values:
        for i in range(k, 0, -1):
            for old, n in bins[i - 1].items():
                bins[i][old + int(v)] += n
    require(sum(bins[k].values()) == comb(len(values), k), "quota count")
    return bins[k]


def chance(dist, observed):
    return sum(count for t, count in dist.items() if t >= observed) / sum(dist.values())


def differences(trials, key):
    current = trials[key, "tbr8"]
    challenger = trials[key, "race"]
    merged = trials[key, "both"]
    order = challenger["order"]
    require(set(order) <= set("lt") and len(order) <= 4, "invalid switch")
    complete = len(order) >= 3
    return {
        "displaced": int(int(challenger["challenger"]) >= int(challenger["current"])),
        "initial_gap": int(challenger["challenger"]) - int(challenger["current"]),
        "order": order,
        "survive": int(order[2] == "l") if complete else "",
        "end_label": int(order[3] == "l") if len(order) == 4 else "",
        "probe_gap": int(challenger["label_probe"]) - int(challenger["current_probe"])
        if len(order) >= 2
        else "",
        **{
            "gain" + str(h): int(current["job" + str(h)])
            - int(challenger["job" + str(h)])
            for h in (2, 4, 6, 8)
        },
        "gain": int(current["price"]) - int(challenger["price"]),
        "control": int(merged["price"]) - int(challenger["price"]),
        "work": (int(challenger["total"]) - int(current["total"])) / 1e6,
        "floor": int(challenger["floor"]) - int(current["floor"]),
    }


def calibration(rows, model, top):
    survivors = [r for r in rows if r["survive"] != ""]
    s = np.array([r[model + "_survive"] for r in survivors])
    z = np.array([r["survive"] for r in survivors])
    gain = np.array([r["gain"] for r in rows])
    pred = np.array([r[model + "_gain"] for r in rows])
    idx = np.argsort(-s, kind="stable")[:top]
    rank = np.argsort(-pred, kind="stable")[:top]
    return {
        "model": model,
        "n": len(rows),
        "observed": len(z),
        "alive": int(z.sum()),
        "survival_auc": auc(s, z),
        "brier": float(np.mean((np.clip(s, 0, 1) - z) ** 2)) if len(z) else "",
        "survive_top": int(z[idx].sum()),
        "survive_gain": int(sum(survivors[i]["gain"] for i in idx)),
        "improve_auc": auc(pred, gain > 0),
        "gain_top": int(gain[rank].sum()),
        "hits": int(sum(gain[rank] > 0)),
        **{
            "mae_" + k: float(np.mean([abs(r[model + "_" + k] - r[k]) for r in rows]))
            for k in ("gain", "gain4", "gain6", "work", "floor")
        },
    }


def residual(rows, m, k):
    support = [r for r in rows if r[k] != ""]
    baseline = np.array([r["temporal_" + k] for r in support])
    truth = np.array([r[k] for r in support])
    shift = np.array([r[m + "_" + k] for r in support]) - baseline
    effect = 2 * (truth - baseline) * shift - shift**2
    i = int(np.argmax(np.abs(effect)))
    return {
        "model": m,
        "target": k,
        "support": len(support),
        "dot": float((truth - baseline) @ shift),
        "norm": float(shift @ shift),
        "reduction": float(effect.sum()),
        "most": support[i]["case"],
        "without": float(effect.sum() - effect[i]),
    }


def assess(f):
    profiles, policies = locked(f)
    trials, _ = market(f)
    all_rows = []
    estimates = []
    tests = []
    shifts = []
    for group in GROUPS:
        keys = key_indices(group)
        top = len(keys) // 4
        truth = {i: differences(trials, i) for i in keys}
        pool = uniform([q["gain"] for q in truth.values()], top)
        for stage in STAGES:
            header = {"stage": stage, "group": group}
            rows = [{**profiles[i, stage], **truth[i]} for i in keys]
            all_rows.extend(rows)
            for m in METHODS:
                if m in ("always", "never", "positive"):
                    continue
                chosen = [truth[i] for i in keys if policies[i, stage, m]]
                total = sum(x["gain"] for x in chosen)
                tests.append(
                    {
                        **header,
                        "method": m,
                        "n": len(chosen),
                        "gain": total,
                        "cursor": sum(r["control"] for r in chosen),
                        "merge": sum(r["gain"] - r["control"] for r in chosen),
                        "alive": sum(r["survive"] == 1 for r in chosen),
                        "uniform_mean": sum(t * n for t, n in pool.items())
                        / sum(pool.values()),
                        "tail": chance(pool, total),
                        "best": max(pool),
                        "worst": min(pool),
                    }
                )
            for name, batch in (
                ("all", rows),
                ("displaced", [x for x in rows if x["displaced"]]),
            ):
                for m in FORECASTS:
                    estimates.append(
                        {**header, "scope": name, **calibration(batch, m, top)}
                    )
            for model in FORECASTS[2:]:
                for k in ("survive", "gain", "gain4", "gain6"):
                    shifts.append({**header, **residual(rows, model, k)})
    return {
        "observed": all_rows,
        "calibration": estimates,
        "quota": tests,
        "residual": shifts,
    }


if __name__ == "__main__":
    run(assess)
