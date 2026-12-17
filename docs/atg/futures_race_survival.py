"""Exploratory use of all frozen survival forecasts, including same-founder stress differences."""

import numpy as np
from frontier_actions import require
from futures_race_grade import (
    GROUPS,
    comparison,
    endpoint,
    key_indices,
    locked,
    market,
    run,
)
from futures_race_metrics import FORECASTS, differences
from futures_race_model import STAGES


def targeted(estimate, truth, bills, selected, groups):
    for group in groups:
        keys = key_indices(group)
        n = len(keys) // 4
        for stage in STAGES:
            for model in FORECASTS:

                def rank(kind, model=model, stage=stage, keys=keys, n=n):
                    return set(
                        sorted(
                            keys,
                            key=lambda idx: (
                                -estimate[idx, stage][model + "_" + kind],
                                idx,
                            ),
                        )[:n]
                    )

                buy = rank("survive")
                normal = rank("gain")
                if model == "temporal":
                    require(
                        buy == {i for i in keys if selected[i, stage, "survival"]},
                        "survival choice",
                    )
                if model not in ("incidence", "interaction"):
                    require(
                        normal == {i for i in keys if selected[i, stage, model]},
                        "gain choice",
                    )
                rows = [bills[i, stage, int(i in buy)] for i in keys]
                ordinary = [bills[i, stage, int(i in normal)] for i in keys]
                yield {
                    "group": group,
                    "stage": stage,
                    "model": model,
                    "overlap": len(buy & normal),
                    "survivors": sum(truth[i]["survive"] == 1 for i in buy),
                    "new_survivors": sum(
                        truth[i]["survive"] == 1 and truth[i]["displaced"] for i in buy
                    ),
                    "score": sum(r["score"] for r in rows),
                    "lower": sum(r["lower"] for r in rows),
                    "work": sum(r["work"] for r in rows),
                    **{
                        k: sum(truth[i][k] for i in buy)
                        for k in (
                            "gain2",
                            "gain4",
                            "gain6",
                            "gain8",
                            "control",
                            "floor",
                        )
                    },
                    **comparison(rows, ordinary),
                }


def paired(estimate, truth):
    for stage in STAGES:
        for model in FORECASTS:
            for target in ("survive", "gain", "gain4", "gain6", "floor"):
                actual = []
                pred = []
                for multi in key_indices("multi"):
                    base = ("base", multi[1])
                    if any(truth[i][target] == "" for i in (multi, base)):
                        continue
                    actual.append(truth[multi][target] - truth[base][target])
                    field = model + "_" + target
                    pred.append(
                        estimate[multi, stage][field] - estimate[base, stage][field]
                    )
                y = np.asarray(actual)
                p = np.asarray(pred)
                yield {
                    "stage": stage,
                    "model": model,
                    "target": target,
                    "pairs": len(y),
                    "changed": int(sum(y != 0)),
                    "correct": int(sum(y * p > 0)),
                    "actual": int(y.sum()),
                    "estimate": float(p.sum()),
                    "mae": float(np.abs(y - p).mean()),
                    "null_mae": float(np.abs(y).mean()),
                    "sse_gain": float(y @ y - (y - p) @ (y - p)),
                }


def assess(w):
    estimates, sel = locked(w)
    trials, fees = market(w)
    truth = {k: differences(trials, k) for k in fees}
    bills = {
        (i, s, k): endpoint(trials, fees, i, s, m)
        for i in fees
        for s in STAGES
        for k, m in enumerate(("tbr8", "race"))
    }
    return {
        "target": targeted(estimates, truth, bills, sel, GROUPS),
        "paired": paired(estimates, truth),
    }


if __name__ == "__main__":
    run(assess)
