"""Simulate stage-aware enrichment on a frozen wide-admission roster."""

import argparse
from collections import defaultdict
from pathlib import Path

import geo_panel as ep
import numpy as np
from frontier_actions import digest, read, require
from shift_spectral_data import MENU
from shift_spectral_graph import MODELS

ARMS = {"advance": 0, "ordinary": 5, "delay": 7, "omit": None}
PLAN = {
    "training": "Separate producer ridge fits, centered and standardized, penalty 25. Predict probability of strict change, unconditional gain, and producer work conditional on remaining jobs and pre-decision features. Clip to observed ranges. Fresh suffixes never used.",
    "rollout": "Propagate distribution over cursor and prior paths calls for eight jobs. Reset cursor on strict gain. Unsupported regional and repair2 jobs zero gain and mean repair1 work. Paid2 uses paid1. Subsequent paths extrapolated with hazard and gain divided by 1+previous path calls. Keep producer work unchanged. Forecast proof endpoint shift zero on matched owners.",
    "evaluation": "At 2,4,6,8 jobs report founder mean squared errors and score regret. Primary endpoint eight jobs. Also score best retained vs admission and independent terminal vs admission verified floors, measured producer work and coverage. Comparisons among untrained clocks extrapolative.",
}


def vector(r, m, i):
    return [8 - i, *r["features"][m]]


def fit(history, m):
    groups = defaultdict(list)
    for r in history:
        for i, (job, g, w) in enumerate(r["jobs"]):
            groups[job].append((vector(r, m, i), [int(g > 0), g, w]))
    output = {}
    for job, rows in groups.items():
        x, y = (np.array(a, float) for a in zip(*rows, strict=True))
        mu = x.mean(0)
        sigma = x.std(0)
        sigma[sigma < 1e-8] = 1
        z = (x - mu) / sigma
        b = np.linalg.solve(z.T @ z + 25 * np.eye(z.shape[1]), z.T @ (y - y.mean(0)))
        output[job] = (mu, sigma, y.mean(0), b, y.min(0), y.max(0))
    return output


def project(model, r, m, i, job, calls):
    source = {"regional0": "repair1", "repair2": "repair1", "paid2": "paid1"}.get(
        job, job
    )
    mu, sigma, offset, b, lo, hi = model[source]
    p, g, w = np.clip(offset + (vector(r, m, i) - mu) / sigma @ b, lo, hi)
    if job == "paths3":
        p /= 1 + calls
        g /= 1 + calls
    return float(p), float(g), float(w)


def forecast(model, r, m, arm):
    menu = MENU.copy()
    place = ARMS[arm]
    if place is not None:
        menu.insert(place, "paths3")
    states = {(0, 0): 1.0}
    gain = work = paths = novel = 0.0
    out = {
        "case": r["case"],
        "candidate_id": r["candidate_id"],
        "method": arm,
        "model": m,
        "admission": r["score"],
        "proof": 0,
    }
    for i in range(8):
        new = defaultdict(float)
        for (cursor, count), mass in states.items():
            if mass == 0:
                continue
            job = menu[cursor]
            hit = job == "paths3"
            p, g, w = project(model, r, m, i, job, count)
            gain += mass * g
            work += mass * w
            paths += mass * hit
            novel += mass * (job not in model or (hit and (cursor != 5 or count > 0)))
            new[0, count + hit] += mass * p
            new[cursor + 1, count + hit] += mass * (1 - p)
        require(abs(sum(new.values()) - 1) < 1e-8, "probability leak")
        states = new
        if i % 2:
            for name, v in {
                "gain": gain,
                "producer": work,
                "paths": paths,
                "unsupported": novel,
            }.items():
                out[f"{name}{i // 2 + 1}"] = round(v, 8)
    return out


def freeze(q, check):
    root = q / "spectral"
    launch = q / "panel/start.json"
    plan = root / "plan.json"
    require(read(launch)[str(plan)] == digest(plan), "plan mismatch")
    data = read(root / "features.json")
    ep.require_pins(q, data["inputs"])
    require(
        {r["proof"] for r in data["history"]} == {0, None}, "historical proof support"
    )
    rows = []
    for m in MODELS:
        model = fit(data["history"], m)
        rows.extend(forecast(model, r, m, a) for r in data["held"] for a in ARMS)
    files = {
        "predictions.tsv": ep.tsv(rows),
        "scans.tsv": ep.tsv(
            [
                {"seed": r["seed"], "case": r["case"], **r["audit"]}
                for r in data["history"] + data["held"]
            ]
        ),
    }
    meta = {
        "plan": PLAN,
        "arms": ARMS,
        "inputs": {
            str(p): digest(p)
            for p in (
                launch,
                plan,
                root / "features.json",
                q / "policy/roster.tsv",
                q / "policy/plan.json",
            )
        },
        "source": ep.pins(
            ep.SOURCE,
            [
                "shift_spectral.py",
                "shift_spectral_data.py",
                "shift_spectral_prepare.py",
                "shift_spectral_graph.py",
                "construct_spectral_graph.py",
                "frontier_trials.py",
                "phase_tie_repair.py",
                "response_intervene_bits.py",
                "next_paid_quartet.py",
            ],
        ),
        "files": {k: ep.sha(v) for k, v in files.items()},
    }
    files["freeze.json"] = ep.encode(meta)
    ep.publish(root, files, check)
    print(len(rows), ep.sha(files["freeze.json"]))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    freeze(args.archive.resolve(), args.check)
