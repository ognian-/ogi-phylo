"""Exploratory baselines using direct pre-admission quotes and one-step opportunity prices."""

import numpy as np
from frontier_actions import read, require
from futures_race_grade import (
    GROUPS,
    comparison,
    endpoint,
    key_indices,
    locked,
    market,
    run,
)
from futures_race_long import extension
from futures_race_metrics import auc, differences
from futures_race_model import SEED
from futures_race_profile import owner


def values(design, forecasts):
    # The 16 menu fields are followed by two profiles, their difference,
    # then the extra label profile and its difference from TBR.
    raw = design["direct"]
    rich = design["temporal"]
    require(len(raw) == 16 and len(rich) == 66, "wrong menu layout")
    quote = raw[10]
    best = quote + rich[43] - rich[25]
    require(best == rich[58], "wrong projected price")
    return {
        "quote": quote,
        "next": best,
        "rights": rich[41] - rich[23],
        "private": rich[59],
        "compensation": rich[-1],
        "direct": forecasts["direct_survive"],
        "temporal": forecasts["temporal_survive"],
        "quarter": forecasts["quarter_survive"],
        "incidence": forecasts["incidence_survive"],
    }


def bootstrap_delta(a, b, truth):
    s = np.asarray(a)
    t = np.asarray(b)
    y = np.asarray(truth)

    def pair(x):
        d = x[:, None] - x[None, :]
        return (d > 0) + 0.5 * (d == 0)

    n = len(y)
    weights = np.random.default_rng(SEED).multinomial(n, [1 / n] * n, size=5000)
    positives = weights * y
    negatives = weights * (1 - y)
    count = positives.sum(1) * negatives.sum(1)
    delta = ((positives @ (pair(s) - pair(t))) * negatives).sum(1)
    lo, hi = np.percentile(delta[count > 0] / count[count > 0], [2.5, 97.5])
    return {
        "auc_difference": auc(a, truth) - auc(b, truth),
        "low": float(lo),
        "high": float(hi),
    }


def assess(w):
    estimates, _ = locked(w)
    trials, fees = market(w)
    extension(w, trials)
    forecasts = {
        owner(d): values(d, estimates[owner(d), "menu"])
        for d in read(w / "race/design.json")
        if d["stage"] == "menu"
    }
    data = {i: differences(trials, i) for i in forecasts}
    rows = []
    for group in GROUPS:
        keys = key_indices(group)
        survivors = [data[i]["survive"] for i in keys]
        displaced = [i for i in keys if data[i]["displaced"]]
        for name in forecasts[keys[0]]:
            s = [forecasts[i][name] for i in keys]
            rank = np.argsort(-np.array(s), kind="stable")
            buy = {keys[i] for i in rank[: len(keys) // 4]}
            for ref in ("tbr8", "tbr24"):
                a = [
                    endpoint(trials, fees, i, "menu", "race" if i in buy else ref)
                    for i in keys
                ]
                b = [endpoint(trials, fees, i, "menu", ref) for i in keys]
                rows.append(
                    {
                        "group": group,
                        "method": name,
                        "control": ref,
                        "alive": sum(data[i]["survive"] for i in buy),
                        "auc": auc(s, survivors),
                        "displaced": auc(
                            [forecasts[i][name] for i in displaced],
                            [data[i]["survive"] for i in displaced],
                        ),
                        **bootstrap_delta(
                            s, [forecasts[i]["quote"] for i in keys], survivors
                        ),
                        "score": sum(r["score"] for r in a),
                        "lower": sum(r["lower"] for r in a),
                        "work": sum(r["work"] for r in a),
                        **comparison(a, b),
                    }
                )
    return {"simple": rows}


if __name__ == "__main__":
    run(assess)
