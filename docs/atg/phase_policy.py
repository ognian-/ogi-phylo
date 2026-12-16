"""Freeze joint steering models before any held continuations run."""

import argparse
from pathlib import Path
from unittest.mock import patch

import numpy as np

import next_policy as prior
import next_policy_prefix as prefix
from frontier_actions import digest, read, require, write
from next_policy import ALL, CASES
from phase_policy_fit import ARCHIVE, SEED, design, historical_inputs, history, predict

TAGS = (
    "quartet",
    "depth",
    "proof",
    "probability",
    "coverage",
    "risk",
    "direct",
    "raw",
    "shuffle",
    "spectral",
)
STRATEGIES = ("greedy1", "greedy2", "bellman2", "bellman3i")
PRIMARY = (
    "Number of additional founders earning at least one independently replayed lower bound, "
    "comparing spectral vs depth with Bellman and two calls including slot observations. "
    "Report score difference, work, earned lower improvement above the singleton floor "
    "and 95% paired bootstrap intervals from 5000 whole-founder draws, seed 27093. "
    "All other comparisons are descriptive."
)


def model(price, w, costs, files, slots, utility=None, risk=None):
    raw = prior.model(price, w, costs, files, slots).decode("ascii").splitlines()
    require(raw[0] == "portfolio1 12 50 5 3", "wrong menu dimensions")
    raw[0] = "portfolio1 12 50 5 5"
    if utility is not None:
        raw[0] = "portfolio2 12 50 5 5"
        end = 2 + len(ALL)
        raw[end:] = [
            f"{row} {p} {r}"
            for row, p, r in zip(raw[end:], utility.ravel(), risk.ravel(), strict=True)
        ]
    return ("\n".join(raw) + "\n").encode("ascii")


def predictors(q, items):
    with (
        np.load(q / "temporal/prices.npz", allow_pickle=False) as t,
        np.load(q / "spectral/uncertainty.npz", allow_pickle=False) as risk,
    ):
        paths = {}
        for tag in ("quartet", "depth"):
            x = t[tag + "_path"]
            require(
                x.shape == (64, 50, 12, 5)
                and np.array_equal(x[..., :3], t["pure"][..., [0, 2, 4]])
                and np.array_equal(x, np.rint(x))
                and x.min() > 0,
                "invalid response",
            )
            paths[tag] = x.astype(np.int64)
        weights = t["weights"] * 120
        require(
            np.allclose(weights, np.rint(weights))
            and np.allclose(weights.sum(axis=1), 120),
            "invalid weights",
        )
        risks = {}
        for tag in ("direct", "raw", "shuffle", "spectral"):
            x = risk[tag]
            require(
                x.shape == (64, 50, 12)
                and x.min() >= 0
                and np.array_equal(x, x.astype(np.uint64)),
                "invalid risk",
            )
            risks[tag] = x.astype(np.uint64)
    x, y = history(q.parent / ARCHIVE)
    fresh = design(q, SEED, items, paths["depth"])
    prob, gain, rate = predict(x, y, fresh)
    estimated = np.rint(gain * 1000).astype(np.uint64)
    z = np.zeros_like(estimated)
    forecasts = {
        "quartet": (paths["quartet"], None, None),
        "depth": (paths["depth"], None, None),
        "proof": (paths["depth"], estimated, z),
        "probability": (paths["depth"], np.rint(prob * 100000).astype(np.uint64), z),
        "coverage": (paths["depth"], np.rint(rate * 100000).astype(np.uint64), z),
        "risk": (paths["depth"], z, risks["spectral"]),
        **{tag: (paths["depth"], estimated, r) for tag, r in risks.items()},
    }
    return np.rint(weights).astype(np.int64), forecasts


def freeze(q, check):
    root = q / "policy"
    meta = root / "prefix.json"
    if check or not meta.exists():
        with patch.object(prefix, "SEED", SEED):
            prefix.build(q, check)
    record = read(meta)
    for k, v in record["inputs"].items():
        require(digest(Path(k)) == v, "changed training inputs")
    items = record["rows"]
    hist = q.parent / prior.HISTORY
    cost = prior.history(hist)
    pins = (
        meta,
        hist,
        q / "fresh/actions/held/PLAN.json",
        q / "temporal/freeze.json",
        q / "temporal/prices.npz",
        q / "spectral/freeze.json",
        q / "spectral/uncertainty.npz",
        *historical_inputs(q.parent / ARCHIVE),
    )
    lock = {
        "inputs": {str(p): digest(p) for p in pins},
        "source": {
            k: digest(Path(__file__).with_name(k + ".py"))
            for k in (
                "phase_policy",
                "phase_policy_fit",
                "next_policy",
                "next_slots",
                "next_policy_prefix",
                "frontier_trials",
            )
        },
        "primary": PRIMARY,
        "forecast": list(TAGS),
        "cases": CASES,
        "actions": ALL,
        "seed": SEED,
        "strategies": [*STRATEGIES, "hold", "single", "fixed_pair"],
        "models": {},
    }
    weights, forecasts = predictors(q, items)
    require(set(forecasts) == set(TAGS), "missing forecasts")
    for i, (case, item) in enumerate(zip(CASES, items, strict=True)):
        require(
            case == item["case"]
            and [r["mass"] for r in item["rows"]] == weights[i].tolist(),
            "donors",
        )
        with patch.object(prior, "SEED", SEED):
            slots = prior.fingerprints(item)
        for tag, (price, utility, risk) in forecasts.items():
            payload = model(
                price[i],
                weights[i],
                cost,
                item["paths"],
                slots,
                None if utility is None else utility[i],
                None if risk is None else risk[i],
            )
            file = root / tag / (case + ".model")
            if not check and not file.exists():
                file.parent.mkdir(exist_ok=True)
                with file.open("xb") as f:
                    f.write(payload)
            require(file.read_bytes() == payload, "changed model")
            lock["models"][str(file.relative_to(root))] = digest(file)
    seal = root / "freeze.json"
    if not check:
        require(not seal.exists(), "preserve lock")
        write(seal, lock)
    require(read(seal) == lock, "changed lock")
    print("lock", digest(seal))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    freeze(args.archive.resolve(), args.check)
