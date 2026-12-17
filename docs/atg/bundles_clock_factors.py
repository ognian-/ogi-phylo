"""Exploratory old-data regressions on matched representations and held choices."""

import argparse
import json
from itertools import combinations
from pathlib import Path

import numpy as np
from bundles_clock import dmd, features, group
from foundry_time_factors import lift
from frontier_actions import read, require, table
from memory_shared import scores
from survive_predict import read_rows


def inputs(root):
    train = read(root / "prior.json")
    test = read_rows(root / "features.tsv")
    for x in test:
        for k, v in x.items():
            if k not in ("case", "arm"):
                x[k] = json.loads(v)
    n = len(train)
    groups = np.array([r["case"] for r in train])
    data = train + test
    raw = np.array([features(x) for x in data])
    blocks = np.array([x["blocks"] for x in data])
    events = np.array([[x["j1"] + x["j2"], x["paths"], x["paid"]] for x in data], float)
    past = np.array([r["labels"]["history"] for r in train], float)
    dyn = np.hstack([events, dmd(past, events)])
    targets = np.array([r["labels"]["gain"][-1] for r in train], float)
    cap = float(np.quantile(targets, 0.99))
    geometry = {
        "without_swaps": np.delete(raw, [3, 4, 5], axis=1),
        "raw": raw,
        "blocks": np.hstack([raw, blocks]),
        "motion": np.hstack([raw, dyn]),
        "all": np.hstack([raw, dyn, blocks]),
    }
    forecasts = {}
    for tag, q in geometry.items():
        direct = scores(q[:n], targets, q, mode="direct", groups=groups)
        normalized = scores(q[:n], targets, q, mode="normalized", groups=groups)
        kernel = lift(q, groups)
        errors = targets - direct[:n]
        shuffle = errors.copy()
        rng = np.random.default_rng(7719321)
        for key in sorted(set(groups)):
            idx = np.flatnonzero(groups == key)
            shuffle[idx] = errors[rng.permutation(idx)]
        for label, est in (
            ("direct", direct),
            ("probes", scores(q[:n], targets, q, mode="spectral", groups=groups)),
            ("normalized", normalized),
            ("pairs", kernel(targets)),
            ("residual", direct + kernel(errors)),
            ("shuffle", direct + kernel(shuffle)),
        ):
            forecasts[tag, label] = np.clip(est[n:], 0, cap)
    sealed = read_rows(root / "predictions.tsv")
    require(
        [(r["case"], r["arm"]) for r in test]
        == [(r["case"], r["arm"]) for r in sealed],
        "order drift",
    )
    require(
        np.allclose(
            forecasts["all", "pairs"],
            [float(r["spectral"]) for r in sealed],
            atol=1e-10,
            rtol=0,
        ),
        "spectral drift",
    )
    require(
        np.allclose(
            forecasts["raw", "probes"],
            np.minimum(cap, [float(r["structural"]) for r in sealed]),
            atol=1e-10,
            rtol=0,
        ),
        "direct drift",
    )
    return test, forecasts


def assess(root):
    fresh, forecasts = inputs(root)
    measured = {
        (r["case"], r["arm"]): float(r["gain8"])
        for r in read_rows(root / "observed.tsv")
    }
    pay = {
        (r["case"], r["parent"], r["cap"]): int(r["net"])
        for r in read_rows(root / "races.tsv")
    }
    actual = np.array([measured[r["case"], r["arm"]] for r in fresh])
    previous = np.array([r["score"] for r in fresh])
    truth = previous - actual
    for (tag, model), pred in forecasts.items():
        scores = previous - pred
        err = pred - actual
        skill = []
        remaining = 0
        payoff = {"256": 0, "full": 0}
        for c, idx in group(fresh).items():
            options = idx[1:]
            votes = []
            for a, b in combinations(options, 2):
                if truth[a] != truth[b]:
                    votes.append(
                        0.5
                        + 0.5 * np.sign((scores[a] - scores[b]) * (truth[a] - truth[b]))
                    )
            if votes:
                skill.append(float(np.mean(votes)))
            j = min(
                options,
                key=lambda k, scores=scores: (scores[k], previous[k], fresh[k]["arm"]),
            )
            remaining += truth[j] - min(truth[options])
            for cap in payoff:
                payoff[cap] += pay[c, fresh[j]["arm"], cap]
        yield {
            "basis": tag,
            "method": model,
            "rmse": float(np.mean(err**2) ** 0.5),
            "agreement": float(np.mean(skill)),
            "regret": int(remaining),
            "value256": payoff["256"],
            "value": payoff["full"],
        }


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("r", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    root = args.r.resolve() / "clock"
    table(root / "factors.tsv", list(assess(root)), args.check)
