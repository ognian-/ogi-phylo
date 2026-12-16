"""Prefix forecasts, workload priors and within-founder posterior decisions."""

import argparse
import json
from concurrent.futures import ProcessPoolExecutor
from fractions import Fraction
from pathlib import Path
from time import process_time_ns

import numpy as np
from adapt_fresh import CASES, HISTORY, MIXED, SEED
from frontier_actions import digest, read, require, write
from geo_panel import capture
from response_audit_predict import outcomes
from response_intervene_bits import predict
from response_portfolio import choose
from response_schedule_envelope import order
from response_schedule_lock import ALL, ORDER, classify, read_rows, tariff

CAP = 160_000_000
RESERVE = 116_000_000
MARGIN = 1_000_000
POLICIES = (
    "full",
    "current",
    "response",
    "single",
    "pair",
    "independent",
    "per_work",
    "adaptive",
    "insured",
)
SOURCES = (
    "adapt_fresh",
    "adapt_policy",
    "response_audit_predict",
    "response_audit_bank",
    "response_intervene_bits",
    "response_portfolio",
    "response_schedule_envelope",
    "response_schedule_lock",
    "diverge_labels_prefix",
    "diverge_donor",
    "geo_hull",
    "geo_panel",
    "frontier_trials",
    "realize_trials",
    "realize_geometry",
    "survive_predict",
)


def estimates(path):
    """Charge native work and replay. Rank insurance by prior proofs per unit."""
    costs, hits = dict.fromkeys(ALL, 0), dict.fromkeys(ALL, 0)
    rows = read_rows(path)
    require(len(rows) == 120 * len(ALL), "incomplete training")
    for r in rows:
        a = r["candidate_id"]
        costs[a] += int(r["work"]) + tariff(round(float(r["check_cpu"]) * 1e9))
        hits[a] += bool(r["floor"])
    proof = sorted(ORDER, key=lambda a: -Fraction(hits[a], costs[a]))
    return costs, proof


def representatives(quoted, groups):
    first = {}
    for a in quoted:
        first.setdefault(tuple(groups[a]), a)
    return list(first.values())


def forecast(packet):
    src, raw, cost, proof = packet
    t = process_time_ns()
    row = json.loads(raw)
    quote = {v["id"]: v["physical"]["after"] for v in row["candidates"]}
    quoted = sorted(ORDER, key=quote.__getitem__)
    queues = {"full": quoted}
    ns = {"full": process_time_ns() - t}
    record = capture((src, SEED, row))
    capture_time = process_time_ns() - t
    t = process_time_ns()
    queues["current"] = representatives(quoted, classify(record, "current"))
    ns["current"] = capture_time + process_time_ns() - t
    t = process_time_ns()
    w, codes = outcomes(record)
    groups = {a: codes[:, i] for i, a in enumerate(ALL)}
    reps = queues["response"] = representatives(quoted, groups)
    ns["response"] = capture_time + process_time_ns() - t
    scores = predict(record["data"], codes)
    terminal = scores[:, :, -1]
    labels = [ALL.index(a) for a in reps]
    pre = capture_time + process_time_ns() - t
    t = process_time_ns()
    selections, _ = choose(codes, terminal, w, [ALL.index(a) for a in quoted])
    pair_time = pre + process_time_ns() - t
    for p in ("single", "pair", "independent"):
        queues[p] = [ALL[i] for i in selections["joint" if p == "pair" else p]]
        ns[p] = pair_time
    t = process_time_ns()
    actions = order(labels, w, terminal, [cost[a] for a in ALL], "per_work")
    units = np.rint(w * 120).astype(int).tolist()
    paths = scores.tolist()
    for p in ("per_work", "adaptive", "insured"):
        queues[p] = [ALL[i] for i in actions]
        ns[p] = pre + process_time_ns() - t
    require(
        all(tariff(t) + RESERVE + MARGIN <= CAP for t in ns.values()),
        "prefix too expensive",
    )
    return {
        "case": row["case"],
        "forecast_ns": ns,
        "queue": queues,
        "weights": units,
        "scores": paths,
        "estimated_cost": cost,
        "proof_order": proof,
    }


def posterior(f, observed, mixed):
    """Match only jobs covered by the simulator. No donor ID or sibling score."""
    steps = (0, 2, 4) if mixed else range(5)
    keys = ("arrival", "search1", "search2", "search3", "search4")
    keep = []
    for i, paths in enumerate(f["scores"]):
        if all(
            int(result[keys[j]]) == paths[ALL.index(a)][k]
            for a, result in observed.items()
            for j, k in enumerate(steps)
        ):
            keep.append(i)
    return keep


def decide(f, policy, observed, mixed):
    """Use only the results purchased by this policy on this founder."""
    if policy not in ("adaptive", "insured") or not observed:
        return next((a for a in f["queue"][policy] if a not in observed), None)
    indices = posterior(f, observed, mixed)
    if indices:
        base = min(int(r["search2" if mixed else "search4"]) for r in observed.values())
        benefit = {}
        for a in f["queue"]["response"]:
            if a in observed:
                continue
            gain = sum(
                f["weights"][i] * max(0, base - f["scores"][i][ALL.index(a)][4])
                for i in indices
            )
            if gain:
                benefit[a] = Fraction(gain, f["estimated_cost"][a])
        if benefit:
            return max(benefit, key=benefit.get)
    else:
        fallback = next((a for a in f["queue"][policy] if a not in observed), None)
        if fallback:
            return fallback
    return None


def select(f, policy, observed, mixed):
    choice = decide(f, policy, observed, mixed)
    if (
        choice is None
        and policy == "insured"
        and not any(r["floor"] is not None for r in observed.values())
    ):
        # At most one extra call. It may target a member of an already scored class.
        return next((a for a in f["proof_order"] if a not in observed), None), True
    return choice, False


def lock(q, workers, check):
    src = q / "fresh/physical"
    manifest = src / "test.jsonl"
    training = q.parent / HISTORY / "schedule/oracle/actions/held.tsv"
    prior = estimates(training)
    with ProcessPoolExecutor(workers) as pool:
        forecasts = list(
            pool.map(
                forecast, [(src, s, *prior) for s in manifest.read_bytes().splitlines()]
            )
        )
    require([r["case"] for r in forecasts] == CASES, "roster")
    dest = q / "schedule"
    dest.mkdir(exist_ok=True)
    file = dest / "forecast.json"
    if check:
        for a, b in zip(read(file), forecasts, strict=True):
            del a["forecast_ns"], b["forecast_ns"]
            require(a == b, "forecast changed")
    else:
        require(not file.exists(), "preserve forecast")
        write(file, forecasts)
    pin = {
        "primary": "Current minus per_work verified score total over 96 pure founders, 95% paired bootstrap, 5000 whole-founder draws, seed 27091. Other comparisons descriptive.",
        "secondary": "Adaptive versus per_work regret and CPU. Insurance buys at most one further call if no lower bound. Transfer uses two jobs per round on first 48 founders.",
        "forecast": "First four jobs. Match all five prices on pure, and jobs 0,2,4 on mixed. No feedback from unpurchased actions. Shared external arrival.",
        "policies": list(POLICIES),
        "all": ALL,
        "mixed": MIXED,
        "budget": CAP,
        "reserve": RESERVE,
        "stop_reserve": MARGIN,
        "tariff": tariff(10**9),
        "inputs": {
            str(p): digest(p)
            for p in (manifest, training, file, q / "fresh/actions/held/PLAN.json")
        },
        "source": {k: digest(Path(__file__).with_name(k + ".py")) for k in SOURCES},
    }
    path = dest / "freeze.json"
    if not check:
        write(path, pin)
    require(read(path) == pin, "changed policy lock")
    print("portfolio lock", digest(path))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--workers", type=int, default=3)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    lock(args.archive.resolve(), args.workers, args.check)
