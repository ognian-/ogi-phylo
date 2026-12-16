"""Freeze terminal downside for one common donor law, before outcome dispatch."""

import argparse
import json
from pathlib import Path

import numpy as np

import flow_predict
import geo_panel as ep
from directed_geometry import check
from survive_predict import ALL

SCALE = 1000000
METHODS = ("direct", "raw", "spectral", "shuffle")
PLAN = {
    "scope": "64 founders seed 7719312. Each forecast uses 50 possible shared donors and all 12 feasible actions. Fixed filter, no fitted coefficients.",
    "target": "Terminal action regret against best feasible action minus that action's prior expected depth-model regret. Keep positive part in score units.",
    "risk": "Per scenario and action in millionths. Higher predicts larger downside. Use donor law for prior or prefix-restricted expectation.",
    "primary": "Founder MSE of prior expected downside versus realized downside. Spectral compared with raw, shuffle and direct. Include all actions and founders.",
    "secondary": "MSE after conditioning on hold arrival plus pure prefix, and downside captured by top three actions before arrival. Stable ties. Two archived 64-founder panels use original quartet as depth-zero model.",
    "intervals": "5000 paired bootstrap whole founders seed 7719321. Two-sided 98 1/3 percent intervals for three prospective prior MSE contrasts. Positive favors spectral.",
    "filter": "Mix 1/2 identity and 1/2 donor Gram response on centered signed regret. Raw lambda, spectral 2 lambda/(1+lambda), largest eigenvalue scaled to one. Shuffle whole action trajectories within donor masses for Gram only.",
}


def gram(w, x):
    # Compare donors at the same actions, removing common drift across actions.
    # Each block contributes one unit of trace if it has nonzero variation.
    root = np.sqrt(w[:, None])
    k = np.zeros((len(w), len(w)))
    for field in x:
        a = field - field.mean(axis=1, keepdims=True)
        a = a.reshape(len(w), -1)
        z = root * (a - w @ a)
        energy = (z*z).sum()
        if energy > 1e-12:
            k += (z @ z.T) / energy
    e, u = np.linalg.eigh(k)
    e = np.maximum(0, e) / max(e[-1], 1e-12)
    return (u*e) @ u.T, (u*(2*e/(1+e))) @ u.T


def model(w, path, alt, seed):
    check(np.all(w > 0) and np.isclose(w.sum(), 1), "invalid donor law")
    path = path.astype(float)
    tie = np.stack([alt[..., 1]-alt[..., 0], np.log1p(alt[..., 3])], axis=-1)
    blocks = [path, np.diff(path, axis=-1), tie]
    raw, spectral = gram(w, blocks)
    perm = np.broadcast_to(np.arange(len(w))[:, None], path.shape[:2]).copy()
    rng = np.random.default_rng(seed)
    for a in range(path.shape[1]):
        for mass in np.unique(w):
            ids = np.flatnonzero(w == mass)
            perm[ids, a] = rng.permutation(ids)
    columns = np.arange(path.shape[1])
    _, shuffled = gram(w, [x[perm, columns] for x in blocks])
    g = path[..., -1] - path[..., -1].min(axis=1, keepdims=True)
    mu = np.round(w @ g, 9)
    r = g - mu
    root = np.sqrt(w[:, None])
    out = {"center": mu, "direct": r}
    for key, op in (("raw", raw), ("spectral", spectral), ("shuffle", shuffled)):
        out[key] = (r + op @ (root*r) / root) / 2
    for key in METHODS:
        risk = np.maximum(out[key], 0)
        check(np.isfinite(risk).all() and risk.max() < 1e6, "risk overflow")
        out[key] = np.rint(SCALE*risk).astype(np.uint64)
    return out


def predict(data, key):
    rows = [model(w, p, a, 7719320+i)
            for i, (w, p, a) in enumerate(zip(data["weights"], data[key],
                                               data["alternatives"], strict=True))]
    return {k: np.stack([r[k] for r in rows]) for k in rows[0]}


def run(q, verify):
    folder = q / "temporal"
    lock = json.loads((folder / "freeze.json").read_bytes())
    check(lock["seed"] == 7719312 and list(lock["actions"]) == list(ALL), "wrong panel")
    ep.require_pins(folder, lock["files"])
    with np.load(folder / "prices.npz", allow_pickle=False) as data:
        out = predict(data, "depth_path")
    for key in METHODS:
        check(out[key].shape == (64, 50, 12), "wrong shape")
    files = {"uncertainty.npz": flow_predict.binary(**out)}
    meta = {
        "actions": ALL, "methods": METHODS, "plan": PLAN, "scale": SCALE,
        "inputs": ep.pins(folder, ["freeze.json", "prices.npz"]),
        "sources": ep.pins(ep.SOURCE, ["phase_spectral.py", "flow_predict.py", "geo_panel.py"]),
        "files": {k: ep.sha(v) for k, v in files.items()},
    }
    files["freeze.json"] = ep.encode(meta)
    ep.publish(q / "spectral", files, verify)
    print(ep.sha(files["freeze.json"]))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.check)
