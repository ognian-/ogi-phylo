"""Precommit paired predictions for held active and passive proposals."""

import argparse
from pathlib import Path

import geo_panel as ep
import numpy as np
from frontier_actions import digest, read, require
from resume_spectral_data import ACTIVE, ALL, MENU, SEED
from resume_spectral_geometry import GEOMETRY
from shift_utility import ridge

MODELS = ("acquisition", "price", *GEOMETRY)
PLAN = {
    "menu": MENU,
    "broader": "Keep active-wide outside nominations. Compare maximum attained gain of all six arms against the best restricted result and all model nominations. Ordinary is an external control.",
    "labels": "Signed change relative to passive after eight jobs, positive saving, positive extra work in millions, positive extra lower endpoint. Charge actual proposal work in the branch. Auxiliary utility is saving minus extra work divided by five million.",
    "learning": "Use only 7719314 matched window, shift and larger observations. Acquisition predicts per mode from pre-offer price and hold/wide bills, borrowing the five-arm fit on active modes. Price carries actual donor saving and proposal charge, predicting no further differences. Shared ridge 25 fits residual score, work and proof differences with the same acquisition, quote and geometry covariates on all offered modes.",
    "fallback": "If strict proposal skipped use zero score difference and known charge, except acquisition which is pre-offer. For nonbinary graph geometry fall back to price. Ties use declared menu order.",
}


def vector(r, m):
    if m == "acquisition":
        return r["context"]
    return [*r["context"], r["gain"], *r["diff"][m]]


def offset(r, m):
    return (
        np.array([0.0, 0.0, 0.0])
        if m == "acquisition"
        else np.array([r["gain"], r["proposal"], 0.0])
    )


def fit(rows):
    out = {}
    for m in ("acquisition", *GEOMETRY):
        modes = ("window", "shift", "larger") if m == "acquisition" else ("pooled",)
        out[m] = {}
        for mode in modes:
            subset = [
                r
                for r in rows
                if r["method"] != "neutral"
                and r["diff"] is not None
                and (mode == "pooled" or r["method"] == mode)
            ]
            columns = []
            for j in range(3):
                obs = [r for r in subset if r["response"][j] is not None]
                x = [vector(r, m) for r in obs]
                y = [[r["response"][j] - offset(r, m)[j]] for r in obs]
                columns.append(np.array(ridge(x, y)).ravel())
            out[m][mode] = np.array(columns).T.tolist()
    return out


def predict(rows, model):
    for r in rows:
        mode = r["method"]
        for m in MODELS:
            y = offset(r, m)
            if (
                mode != "neutral"
                and m != "price"
                and (m == "acquisition" or (r["diff"] is not None and r["gain"]))
            ):
                source = (
                    ("window" if mode in ACTIVE else mode)
                    if m == "acquisition"
                    else "pooled"
                )
                y += np.r_[1.0, vector(r, m)] @ np.array(model[m][source])
            yield {
                "case": r["case"],
                "method": mode,
                "model": m,
                "binary": int(r["diff"] is not None),
                "shape": r["shape"],
                "quote": r["gain"],
                "cost": r["proposal"],
                "gain": round(float(y[0]), 8),
                "work": round(float(y[1]), 8),
                "floor": round(float(y[2]), 8),
                "utility": round(float(y[0] - y[1] / 5), 8),
            }


def freeze(q, check):
    root = q / "spectral"
    launch = q / "panel/start.json"
    plan = root / "plan.json"
    require(read(launch)[str(plan)] == digest(plan), "plan mismatch")
    history = read(root / "history.json")
    fresh = read(root / "fresh.json")
    for d in (history, fresh):
        ep.require_pins(root, d["inputs"])
    model = fit(history["rows"])
    rows = list(predict(fresh["rows"], model))
    require(len(rows) == 64 * len(MODELS) * len(ALL), "coverage")
    pred = ep.tsv(rows)
    inputs = [
        launch,
        plan,
        root / "history.json",
        root / "fresh.json",
        root / "donors.tsv",
        q / "active-build/install/bin/larch3",
    ]
    meta = {
        "seed": SEED,
        "plan": PLAN,
        "model": model,
        "inputs": {str(p): digest(p) for p in inputs},
        "source": ep.pins(
            ep.SOURCE,
            [
                "resume_spectral.py",
                "resume_spectral_donors.py",
                "resume_spectral_data.py",
                "resume_spectral_geometry.py",
                "construct_spectral_graph.py",
                "shift_windows.py",
                "shift_utility.py",
                "phase_tie_repair.py",
                "frontier_trials.py",
                "response_intervene_bits.py",
                "next_paid_quartet.py",
            ],
        ),
        "files": {"predictions.tsv": ep.sha(pred)},
    }
    files = {"predictions.tsv": pred, "freeze.json": ep.encode(meta)}
    ep.publish(root, files, check)
    print("sealed", len(rows), ep.sha(files["freeze.json"]))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    freeze(args.archive.resolve(), args.check)
