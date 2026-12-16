"""Frozen paid-response forecasts. No fresh native outcome or suffix inputs."""

import argparse
import json
from pathlib import Path

import numpy as np

import adapt_spectrum as base
import adapt_spectrum_word as word
import flow_predict
import geo_panel as ep
import next_paid_menu as data
import survive_predict as sp
from directed_geometry import check

I, J = np.triu_indices(12, 1)
METHODS = ("law", "release", "trajectory", "direct", "raw", "spectral", "shuffle")
PLAN = {
    "scope": "Fit 80 historical mixed founders. Grade all 64 fresh founders with aligned pure job4 and mixed job8 prices.",
    "target": "Paired mixed (two paid moves) minus pure increment in gain, relative to hold. Forecast strict order reversal on 66 unordered pairs and forecast the mixed pair price.",
    "primary": [
        "Action increment MSE across 11 interventions",
        "Strict reversal Brier across 66 pairs, ties at either endpoint excluded from positives",
        "Verified sum after buying two distinct branches",
    ],
    "contrast": "Direct physical release model vs trajectory-only. A second family tests spectral vs raw. Six endpoints use 5000 whole founder paired bootstrap draws seed 491635 with 99 1/6 percent intervals. Positive savings favor challenger.",
    "secondary": "Single price, pair gain prediction, raw geometry, matched shuffle, calibration, conditional forecasts after observing donor and pure witness, work. Retain all misses.",
    "policy": "Least expected terminal cost. Hold when tied for first, otherwise first best by action order. Two distinct branches minimize expected minimum price under common donor, stable first ties.",
}
SOURCES = [
    "next_paid.py",
    "next_paid_menu.py",
    "adapt_spectrum.py",
    "adapt_spectrum_word.py",
    "flow_predict.py",
]


def read(q):
    tables = []
    ids = []
    for group in ("history", "held"):
        d = q / "paid" / group
        m = json.loads((d / "manifest.json").read_bytes())
        ep.require_pins(d, m["files"])
        ep.require_pins(ep.SOURCE, m["source"])
        for k, v in m["inputs"].items():
            ep.require_pins(q.parent / k, v)
        tables.append(base.read(d / "features.npz"))
        ids.extend(sp.read_rows(d / "cases.tsv"))
    check(
        all(
            len({r[k] for r in ids}) == len(ids) == 144
            for k in ("uid", "obs", "prefix_key")
        ),
        "non-disjoint",
    )
    return tables


def rows(w, c, x):
    """Matrices indexed by distinct topology. Keep a single response per word."""
    keys, first, inv = np.unique(c, return_index=True, return_inverse=True)
    ids = inv.reshape(c.shape)
    p = x.reshape(-1, x.shape[-1])[first]
    check(np.array_equal(p[ids], x), "price alias")
    _, perm = base.shuffled(w, x, c)
    path = p[:, :5]
    raw, spec = word.operators(path, w, ids)
    _, null = word.operators(path, w, np.searchsorted(keys, perm))
    delta = np.diff(path, axis=1)
    trajectory = np.column_stack(
        [path, delta, path[:, 4] - path[:, 4].min(), delta[:, 3] == 0]
    )
    physical = np.column_stack([p[:, 9:], p[:, 4] - p[:, 9], p[:, 4] - p[:, 16]])
    # Read the release proxy through both co-occurrence operators as well.
    probe = p[:, [9, 11, 13, 16, 19]]
    raw2, spec2 = word.operators(probe, w, ids)
    _, null2 = word.operators(probe, w, np.searchsorted(keys, perm))
    return ids, [
        trajectory,
        physical,
        np.column_stack([raw, raw2]),
        np.column_stack([spec, spec2]),
        np.column_stack([null, null2]),
    ]


def design(z, cols):
    def pack(a):
        return np.round(
            np.column_stack([a[k] / np.sqrt(a[k].shape[1]) for k in cols]), 9
        )

    return [pack(a) for _, a in z]


def fit(x, y, w, ridge, intercept=False):
    """One unit of training weight per contributing founder."""
    w = np.array(w)
    w = w / w.sum()
    center = w @ x if intercept else np.zeros(x.shape[1])
    target = w @ y if intercept else np.zeros(y.shape[1])
    s = np.sqrt(w @ ((x - center) ** 2))
    norm = np.divide(1, s, out=np.zeros_like(s), where=s > 1e-8)
    z = (x - center) * norm
    coef = np.linalg.solve(
        (z.T * w) @ z + ridge * np.eye(z.shape[1]), (z.T * w) @ (y - target)
    )

    def predict(a):
        return ((a - center) * norm) @ coef + target

    return predict


def reversal_features(x, d):
    # Orientation invariant, including a tie at the pure endpoint.
    return np.column_stack(
        [np.log1p(abs(d)), d == 0, np.abs(x), np.sign(d)[:, None] * x]
    )


def train(bank, x, past):
    single = []
    y = []
    weights = []
    pair = []
    delta = []
    pw = []
    flip = []
    fy = []
    for i, scenario in enumerate(past["ix"]):
        idx = bank[i][0][scenario]
        ids, first = np.unique(idx, return_index=True)
        a, b = np.triu_indices(len(ids), 1)
        prices = past["y"][i, first]
        votes = prices[:, [2]] - prices[:, 3:]
        design = x[i][ids]
        single.extend(design)
        y.extend(votes)
        weights.extend([1 / len(ids)] * len(ids))
        if not len(a):
            continue
        diff = design[a] - design[b]
        initial = prices[a, 2] - prices[b, 2]
        final = prices[a, 4] - prices[b, 4]
        pair.extend(diff)
        delta.extend(votes[a] - votes[b])
        flip.extend(reversal_features(diff, initial))
        fy.extend((initial * final < 0)[:, None])
        pw.extend([1 / len(a)] * len(a))
    common = fit(np.array(single), np.array(y), weights, 1, True)
    move = fit(np.array(pair), np.array(delta), pw, 1)
    reversal = fit(np.array(flip), np.array(fy), pw, 2, True)
    return common, move, reversal


def evaluate(bank, held, past):
    x = held["path"]
    w = held["weights"]
    pure = x[:, :, :, :5].astype(int)
    out = {"weights": w, "codes": held["codes"], "pure": pure}
    h = x[:, :, :, [0, 2, 4, 6, 8]]
    out["law_path"] = h
    peak = h.copy()
    peak[:, :, :, 3:] = np.minimum(
        peak[:, :, :, 3:], peak[:, :, :, 2, None] - x[:, :, :, 16, None]
    )
    out["release_path"] = peak
    groups = {
        "trajectory": [0],
        "direct": [0, 1],
        "raw": [0, 1, 2],
        "spectral": [0, 1, 2, 3],
        "shuffle": [0, 1, 2, 4],
    }
    for method, cols in groups.items():
        z = design(bank, cols)
        common, move, reversal = train(bank, z, past)
        path = h.copy()
        probs = []
        for i, k in enumerate(range(data.TRAIN, len(z))):
            a = z[k]
            ids = bank[k][0]
            # Global drift estimates the mean across words, and within-founder
            # contrasts learn departures. Both jobs can only lower cost.
            gain = common(a).mean(0) + move(a - a.mean(0))
            better = np.maximum.accumulate(np.maximum(gain, 0), axis=1)
            path[i, :, :, 3:] = path[i, :, :, 2, None] - better[ids]
            left, right = np.triu_indices(len(a), 1)
            cost = np.zeros(len(a))
            cost[ids.ravel()] = path[i, :, :, 2].ravel()
            d = cost[left] - cost[right]
            f = reversal_features(a[left] - a[right], d)
            p = np.clip(reversal(f).ravel(), 0, 1)
            matrix = np.zeros((len(a), len(a)))
            matrix[left, right] = matrix[right, left] = np.where(d == 0, 0, p)
            probs.append(matrix[ids[:, I], ids[:, J]])
        out[method + "_path"] = np.round(path, 8)
        out[method + "_flip"] = np.round(np.array(probs), 8)
    for m in METHODS:
        path = out[m + "_path"]
        end = path[:, :, :, 4]
        out[m] = end
        if m in ("law", "release"):
            start = path[:, :, :, 2]
            out[m + "_flip"] = (
                (start[:, :, I] - start[:, :, J]) * (end[:, :, I] - end[:, :, J]) < 0
            ).astype(float)
        check(
            np.isfinite(path).all()
            and (path[:, :, :, 1:] <= path[:, :, :, :-1]).all()
            and end.min() > 0,
            "non-monotone",
        )
    return out


def choices(out):
    rows = []
    for m in METHODS:
        end = out[m]
        w = out["weights"]
        single = np.round(np.einsum("ns,nsa->na", w, end), 8)
        pair = np.round(
            np.einsum("ns,nsa->na", w, np.minimum(end[:, :, I], end[:, :, J])), 8
        )
        for i in range(len(end)):
            a = single[i].argmin()
            if single[i, a] == single[i, -1]:
                a = sp.H
            b = pair[i].argmin()
            rows.append(
                {
                    "model": m,
                    "case": f"test-{i:03}",
                    "single": sp.ALL[a],
                    "first": sp.ALL[I[b]],
                    "second": sp.ALL[J[b]],
                    "single_price": single[i, a],
                    "pair_price": pair[i, b],
                }
            )
    return rows


def run(q, verify):
    past, held = read(q)
    bank = [
        rows(*item)
        for panel in [past, held]
        for item in zip(panel["weights"], panel["codes"], panel["path"], strict=True)
    ]
    out = evaluate(bank, held, past)
    files = {
        "prices.npz": flow_predict.binary(**out),
        "choices.tsv": ep.tsv(choices(out)),
    }
    lock = {
        "actions": sp.ALL,
        "plan": PLAN,
        "methods": METHODS,
        "sources": ep.pins(ep.SOURCE, SOURCES),
        "menus": ep.pins(q / "paid", ["history/manifest.json", "held/manifest.json"]),
        "files": {k: ep.sha(v) for k, v in files.items()},
    }
    files["freeze.json"] = ep.encode(lock)
    ep.publish(q / "paid", files, verify)
    print(ep.sha(files["freeze.json"]))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("q", type=Path)
    cli.add_argument("--verify", action="store_true")
    args = cli.parse_args()
    run(args.q.resolve(), args.verify)
