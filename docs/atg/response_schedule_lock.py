"""Freeze prefix-only rollout schedules before any new native outcomes."""

import argparse
import json
import random
import time
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
from unittest.mock import patch

import diverge_exact
import diverge_labels_prefix
import geo_actions
import geo_panel
import realize_trials
from frontier_actions import digest, read, require, write
from response_fresh import CASES, PRIOR, SEED
from survive_predict import ALL, read_rows

COST_RATE = 12_500_000  # native units per CPU second, historical solve throughput
GATE = 16_000_000
# Fixed branch admission reserves, not estimates of actual cost. Abort the
# experiment if the measured total spent by any policy exceeds its budget.
BUDGET = {
    "joint": (120_000_000, GATE + 4 * COST_RATE),
    "native": (44_000_000, GATE),
    "short": (32_000_000, GATE),
    "long": (64_000_000, GATE),
}
CONTROLS = [
    "hold",
    "greedy",
    "full",
    "current",
    "sample",
    "response",
    "cheap",
    "reserve",
]
ORDER = ["hold", *ALL[:-1]]
EXTRA = CASES[:32]
SOURCES = (
    "response_fresh.py",
    "response_schedule_lock.py",
    "diverge_exact.py",
    "diverge_donor.py",
    "diverge_labels_prefix.py",
    "geo_hull.py",
    "geo_panel.py",
    "realize_trials.py",
    "realize_geometry.py",
    "survive_predict.py",
    "frontier_trials.py",
    "geometry_forecast.py",
)


def tariff(ns):
    return (ns * COST_RATE + 999_999_999) // 1_000_000_000


def costs(history):
    """Estimate per-action work from previous founders under the new proof cap."""
    totals = {a: 0 for a in ALL}
    for r in history:
        excess = max(0, int(r["verify_work"]) - 7_000_000)
        totals[r["candidate_id"]] += int(r["work"]) - excess
    return totals


def sampled(prefix, bank):
    """Price ten common scenarios only. The same draw serves every action."""
    scenarios = diverge_exact_scenarios(prefix, bank)
    picks = random.Random(396133).sample(scenarios, 10)
    return [(*p[:-1], 0.1) for p in picks]


diverge_exact_scenarios = diverge_exact.scenarios


def classify(rec, strategy):
    if strategy == "current":
        q = diverge_labels_prefix.forecast(rec)
        return {a: (int(q[a]["code"]),) for a in ALL}
    with patch.object(
        diverge_exact,
        "scenarios",
        sampled if strategy == "sample" else diverge_exact_scenarios,
    ):
        _, words = diverge_exact.outcomes(rec)
    return {a: tuple(map(int, words[:, i])) for i, a in enumerate(ALL)}


def queue(order, groups, price, budgeted=False, reserve=False):
    """Visit classes by their best current quote, then one fallback per class."""
    seen = {}
    for a in order:
        seen.setdefault(groups[a], []).append(a)
    for members in seen.values():
        if budgeted:
            members.sort(key=price.__getitem__)
    reps = [v[0] for v in seen.values()]
    if reserve:
        reps.extend(v[1] for v in seen.values() if len(v) > 1)
    return reps


def predict(job):
    source, raw, price = job
    start = time.process_time_ns()
    row = json.loads(raw)
    quotes = {c["id"]: c["physical"]["after"] for c in row["candidates"]}
    order = sorted(ORDER, key=quotes.__getitem__)
    direct = {"full": order, "greedy": order[:1], "hold": ["hold"]}
    base_ns = time.process_time_ns() - start
    charges = dict.fromkeys(direct, base_ns)
    start = time.process_time_ns()
    record = geo_panel.capture((source, SEED, row))
    capture_ns = time.process_time_ns() - start
    groups = {}
    for policy in CONTROLS[3:]:
        start = time.process_time_ns()
        groups[policy] = classify(record, policy)
        direct[policy] = queue(
            order,
            groups[policy],
            price,
            budgeted=policy in ("cheap", "reserve"),
            reserve=policy == "reserve",
        )
        charges[policy] = base_ns + capture_ns + time.process_time_ns() - start
    for a in ALL:
        require(
            groups["sample"][a]
            == tuple(
                groups["response"][a][i]
                for i in random.Random(396133).sample(range(50), 10)
            ),
            "sample order",
        )
    for p in ("cheap", "reserve"):
        require(groups[p] == groups["response"], "changing classes")
    return {
        "case": row["case"],
        "forecast_ns": charges,
        "queue": direct,
        "codes": {p: groups[p] for p in ("current", "sample", "response")},
        "prefix": record["prefix_key"],
    }


def triple(job):
    """Keep the original menu, root and top law, flip three exposed slots."""
    realize_trials.SEED = SEED
    original = realize_trials.rng

    def rng(case, role):
        r = original(case, role)
        if role == "continuation":
            pick = r.sample
            r.sample = lambda population, n: pick(population, 3)
        return r

    with patch.object(realize_trials, "rng", rng):
        return realize_trials.make(job)


def setup(root, workers, check):
    first = root / "fresh/actions/held/PLAN.json"
    previous = root.parent / PRIOR[-1] / "actions/held.tsv"
    dest = root / "schedule"
    source = root / "fresh/physical"
    manifest = source / "test.jsonl"
    prices = costs(read_rows(previous))
    inputs = manifest.read_bytes().splitlines()
    if not check:
        dest.mkdir()
        with (
            patch.object(geo_actions, "CASES", EXTRA),
            patch.object(geo_actions, "make", triple),
        ):
            geo_actions.generate(dest / "triple", workers)
    alternate = dest / "triple/physical"
    require(
        (alternate / "test.jsonl").read_bytes().splitlines() == inputs[: len(EXTRA)],
        "changed prefix",
    )
    with ProcessPoolExecutor(workers) as pool:
        forecasts = list(pool.map(predict, [(source, line, prices) for line in inputs]))
    require([x["case"] for x in forecasts] == CASES, "wrong panel")
    path = dest / "forecast.json"
    if check:
        for a, b in zip(forecasts, read(path), strict=True):
            del a["forecast_ns"], b["forecast_ns"]
            require(json.loads(json.dumps(a)) == b, "forecast mismatch")
    else:
        write(path, forecasts)
    spec = {
        "primary": "Response vs full, total final score at equal joint budget on all 120 founders. Positive saving favors response. Paired 95% percentile bootstrap over founders, seed 839196, 5000 draws. Other contrasts descriptive.",
        "controls": CONTROLS,
        "secondary": EXTRA,
        "ceilings": BUDGET,
        "rate": COST_RATE,
        "settings": "Proof production 1250000, verification 7000000, default four one-job rounds. Sensitivities change one factor each, three exposed slots or two jobs per round.",
        "cost_totals": prices,
        "source": {k: digest(Path(__file__).with_name(k)) for k in SOURCES},
        "pins": {
            str(p): digest(p)
            for p in [
                first,
                manifest,
                path,
                previous,
                *[alternate / "inputs" / case / "4.pb" for case in EXTRA],
            ]
        },
    }
    lock = dest / "freeze.json"
    if check:
        require(read(lock) == json.loads(json.dumps(spec)), "changed design")
    else:
        write(lock, spec)
    print("locked", digest(lock))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--workers", type=int, default=5)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    setup(args.archive.resolve(), args.workers, args.check)
