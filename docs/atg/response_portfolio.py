"""Freeze complementary choices using one common future donor per pair.

This is a new, disjoint slate. Only the chosen branches are run. No outcome
from another slate enters the policy. See response_portfolio.md.
"""

import argparse
import json
import time
from concurrent.futures import ProcessPoolExecutor
from itertools import combinations
from pathlib import Path
from unittest.mock import patch

import diverge_actions
import diverge_exact
import geo_actions
import geo_panel
import numpy as np
import response_fresh
import response_intervene_pure
from frontier_actions import digest, read, require, write
from response_schedule_lock import ALL, ORDER, tariff

SEED, SIZE = 7719308, 96
CASES = [f"test-{n:03d}" for n in range(SIZE)]
CAP = 150_000_000
RESERVE = 66_000_000
RULE = {
    "primary": "Joint vs independent pairing, paired gain in verified final score on 96 founders. Bootstrap whole founders, 5000 draws, seed 13912, descriptive 95% interval.",
    "controls": "One greedy action, first two by direct quote, first two response classes by quote, best single expected score, two by marginal expectations.",
    "tie": "One representative per class, ordered by current quote, hold first on ties then menu order. Among equal minima prefer fewer launches then earlier representatives.",
    "budget": "At most two launches per policy, 150M overall. Reserve 16M plus four CPU seconds per launch. Same CPU tariff for forecasting and external replay as main schedule.",
}
SOURCES = (
    "response_portfolio",
    "response_fresh",
    "response_work",
    "response_schedule_lock",
    "diverge_exact",
    "diverge_donor",
    "diverge_labels_prefix",
    "geo_panel",
    "geo_hull",
    "response_intervene_pure",
    "realize_trials",
    "frontier_trials",
    "survive_predict",
)


def make(job):
    geo_actions.gen.SEED = SEED
    return geo_actions.gen.make(job)


def prepare(root, workers):
    base = root / "portfolio"
    prior = [root.parent / p for p in response_fresh.PRIOR] + [root / "fresh"]
    with patch.multiple(geo_actions, CASES=CASES, make=make):
        geo_actions.generate(base, workers)
    folder = base / "actions/held"
    folder.mkdir(parents=True)
    with patch.multiple(
        diverge_actions,
        CASES=CASES,
        SEED=SEED,
        PRIOR=(*diverge_actions.PRIOR, 240, 120),
        BRANCHES=12 * SIZE,
    ):
        write(folder / "founders.json", diverge_actions.roster(base, prior))
        plan = diverge_actions.design(base, prior, prior[1] / "final/install")
    write(folder / "PLAN.json", plan)


def choose(codes, prices, weights, order):
    """Marginal laws and outcome matrix stay fixed. Only the coupling changes."""
    require(
        weights.ndim == 1 and np.isclose(weights.sum(), 1) and np.all(weights >= 0),
        "invalid weights",
    )
    require(codes.shape == prices.shape == (len(weights), len(order)), "invalid menu")
    reps = {}
    for i in order:
        reps.setdefault(tuple(codes[:, i]), i)
    labels = list(reps.values())
    mean = np.round(weights @ prices, 10)
    shortlist = sorted(labels, key=mean.__getitem__)
    joint, independent = {}, {}
    for i in labels:
        joint[i,] = independent[i,] = mean[i]
    for i, j in combinations(labels, 2):
        joint[i, j] = round(float(weights @ np.minimum(prices[:, i], prices[:, j])), 10)
        independent[i, j] = round(
            float(weights @ np.minimum(prices[:, i, None], prices[:, j]) @ weights), 10
        )
    shared = min(joint, key=joint.get)
    separate = min(independent, key=independent.get)
    return {
        "single": [shortlist[0]],
        "marginal": shortlist[:2],
        "joint": list(shared),
        "independent": list(separate),
    }, float(joint[separate] - joint[shared])


def forecast(job):
    folder, raw = job
    start = time.process_time_ns()
    row = json.loads(raw)
    quote = {v["id"]: v["physical"]["after"] for v in row["candidates"]}
    order = [ALL.index(a) for a in sorted(ORDER, key=quote.__getitem__)]
    policy = {"greedy": order[:1], "direct": order[:2]}
    cost = time.process_time_ns() - start
    record = geo_panel.capture((folder, SEED, row))
    weights, codes = diverge_exact.outcomes(record)
    unique = {}
    for i in order:
        unique.setdefault(tuple(codes[:, i]), i)
    policy["response"] = list(unique.values())[:2]
    base = time.process_time_ns() - start
    x = record["data"]
    scores = response_intervene_pure.predict(x, codes, np.ravel(geo_panel.ft.scores(x)))
    picks, gap = choose(codes, scores[:, :, -1], weights, order)
    policy.update(picks)
    full = time.process_time_ns() - start
    charges = {
        p: (cost if p in ("greedy", "direct") else base if p == "response" else full)
        for p in policy
    }
    require(
        all(tariff(t) + RESERVE * len(policy[p]) <= CAP for p, t in charges.items()),
        "unaffordable pair",
    )
    return {
        "case": row["case"],
        "policy": {k: [ALL[i] for i in v] for k, v in policy.items()},
        "cpu_ns": charges,
        "classes": len(unique),
        "expected_gap": round(gap, 10),
    }


def lock(root, workers, check=False):
    base = root / "portfolio"
    src = base / "physical"
    manifest = src / "test.jsonl"
    with ProcessPoolExecutor(workers) as pool:
        rows = list(
            pool.map(
                forecast, [(src, line) for line in manifest.read_bytes().splitlines()]
            )
        )
    require([r["case"] for r in rows] == CASES, "menu order")
    path = base / "choices.json"
    if check:
        for before, after in zip(read(path), rows, strict=True):
            del before["cpu_ns"], after["cpu_ns"]
            require(before == after, "changed selection")
    else:
        write(path, rows)
    pin = {
        "rule": RULE,
        "seed": SEED,
        "n": SIZE,
        "source": {k: digest(Path(__file__).with_name(k + ".py")) for k in SOURCES},
        "inputs": {
            str(p.relative_to(base)): digest(p)
            for p in [manifest, base / "actions/held/PLAN.json", path]
        },
    }
    out = base / "freeze.json"
    if check:
        require(pin == read(out), "changed portfolio")
    else:
        write(out, pin)
    print("portfolio lock", digest(out))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--workers", type=int, default=3)
    cli.add_argument("stage", choices=["prepare", "lock", "check"])
    args = cli.parse_args()
    if args.stage == "prepare":
        prepare(args.archive.resolve(), args.workers)
    else:
        lock(args.archive.resolve(), args.workers, args.stage == "check")
