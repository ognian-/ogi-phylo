"""E3. Seal signed forecasts and choices without opening a fresh endpoint."""

import argparse
import io
import json
from pathlib import Path

import flow_panel as panel
import geo_panel as ep
import numpy as np
import survive_predict as sp
import temporal_operator as rr
from directed_geometry import check
from geo_predict import choose

VIEWS = ("profiles.site", "profiles.grammar", "profiles.physical", "base.proof")
TIES = {
    "temporal_tie": "rank1",
    "rank2_tie": "rank2",
    "full_tie": "full",
    "profiles_tie": "profiles",
    "snapshot_tie": "snapshot",
    "shuffled_tie": "shuffled",
    "raw_tie": "raw",
}


def series(x):
    return x.transpose(0, 2, 1, 3).reshape(len(x), sp.H, -1)


def lag_projection(x, train, randomized=False):
    """Whiten the two training marginals separately. Map only past rows."""

    def whiten(t):
        m = t.reshape(-1, t.shape[-1])
        center = m.mean(0)
        m = m - center
        d, q = np.linalg.eigh(m.T @ m / len(m))
        w = (q / np.sqrt(np.maximum(d, 0) + 0.1)) @ q.T
        return (m @ w, center, w)

    left, mu, w = whiten(x[:train, :-1])
    right, _, _ = whiten(x[:train, 1:])
    u, s, _ = np.linalg.svd(left.T @ right / len(left), full_matrices=False)
    # Include the complete tied space at rank two, discarding null modes.
    k = int(np.sum((s > 1e-10) & (s >= s[min(1, len(s) - 1)] - 1e-10)))
    if not k:
        return np.zeros((*x.shape[:3], 1))
    v = u[:, :k]
    if randomized:
        v = np.linalg.qr(np.random.default_rng(413).normal(size=v.shape))[0]
    # A projector makes the result independent of sign and basis in a tied band.
    return ((x - mu) @ (w @ v)) @ v.T


def standardize(x, train):
    axis = tuple(range(x.ndim - 1))
    m = x[:train].mean(axis)
    s = x[:train].std(axis)
    return (x - m) * np.divide(1, s, out=np.zeros_like(s), where=s > 1e-9)


def forecast(d, x, y, rank):
    n = len(y) * sp.H

    def flat(v):
        return v.reshape(len(v) * sp.H, -1)

    d, x = flat(d), flat(x)
    model = rr.fit(
        d[:n], x[:n], flat(y), np.repeat(np.arange(len(y)), sp.H), rank=rank, ridge=0.1
    )
    p = rr.predict(model, d[n:], x[n:]).reshape(-1, sp.H, y.shape[-1])
    check(np.isfinite(p).all(), "nonfinite forecast")
    return p


def tie(base, early, score):
    price = np.column_stack([early, np.zeros(len(base))])[
        np.arange(len(base)), base, None
    ]
    idx = np.where(early == price, score, -np.inf).argmax(1)
    return np.where(base == sp.H, sp.H, idx)


def policies(pred, early):
    chosen = {k: choose(v[:, :, -1]) for k, v in pred.items()}
    for name, key in TIES.items():
        chosen[name] = tie(chosen["direct"], early, pred[key][:, :, -1])
    chosen.update(hold=np.full(len(early), sp.H), greedy=early.argmax(1))
    return chosen


def evaluate(a, y):
    d = a["base.direct"]
    frames = np.concatenate([a[k] for k in VIEWS], axis=-1)
    lags = series(frames)
    z = standardize(frames, len(y))

    def stack(*blocks):
        return np.concatenate([lags, *[a[k] for k in blocks]], axis=-1)

    full = stack(
        "transport.square", "transport.causal", "zigzag.age", "zigzag.deletion"
    )
    # Shuffle older stages independently within the founder and keep the last
    # measurement and direct quotes fixed. This is a chronology control.
    mix = frames.copy()
    swap = np.random.default_rng(513).random(len(mix)) < 0.5
    mix[swap, :2] = mix[swap, :2][:, ::-1]
    models = {
        "direct": (d[:, :, :0], 0),
        "snapshot": (frames[:, -1], 1),
        "profiles": (lags, 1),
        "increments": (
            series(np.concatenate((frames[:, [-1]], np.diff(frames, axis=1)), 1)),
            1,
        ),
        "mixed_lags": (series(mix), 1),
        "lag_svd": (series(lag_projection(z, len(y))), None),
        "random_lag": (series(lag_projection(z, len(y), True)), None),
        "profiles_full": (lags, None),
        "raw": (stack("transport.raw", "zigzag.raw"), 1),
        "shuffled": (
            stack("transport.square_shuffle", "transport.shuffle", "zigzag.control"),
            1,
        ),
        "rank1": (full, 1),
        "rank2": (full, 2),
        "full": (full, None),
        "past_only": (series(frames[:, :-1]), 1),
    }
    for k in VIEWS:
        models[k] = (series(a[k]), 1)
    for k in a:
        if k.startswith(("transport.", "zigzag.")):
            models[k] = (stack(k), 1)
    return {k: forecast(d, x, y, rank) for k, (x, rank) in models.items()}


def binary(**arrays):
    buf = io.BytesIO()
    np.savez(buf, **arrays)
    return buf.getvalue()


def pin(run):
    return ep.pins(
        run / "panel",
        ["manifest.json", "plan.json", *[k + ".json" for k in panel.MODULES]],
    )


def seal(run, verify):
    rec, a, y = panel.load(run)
    preds = evaluate(a, y)
    cases = [r["row"]["case"] for r in rec[len(y) :]]
    picked = policies(preds, a["base.direct"][len(y) :, :, 0])
    rows = [
        {"case": c, "model": m, "candidate_id": sp.ALL[v[i]]}
        for i, c in enumerate(cases)
        for m, v in picked.items()
    ]
    files = {"choices.tsv": ep.tsv(rows), "forecast.npz": binary(**preds)}
    info = {
        "cases": cases,
        "actions": sp.IDS,
        "horizons": ["arrival", "search1", "search2"],
        "choices_sha256": ep.sha(files["choices.tsv"]),
        "panel": pin(run),
        "files": {k: ep.sha(v) for k, v in files.items()},
        "source": ep.pins(
            ep.SOURCE,
            [
                "flow_predict.py",
                "flow_panel.py",
                "temporal_operator.py",
                "geo_predict.py",
                "survive_predict.py",
                "geo_panel.py",
            ],
        ),
    }
    files["freeze.json"] = ep.encode(info)
    ep.publish(run / "fresh/predict", files, verify)
    print(len(preds), "forecasts", len(picked), "policies", info["choices_sha256"])


def load(run, early):
    folder = run / "fresh/predict"
    info = json.loads((folder / "freeze.json").read_bytes())
    ep.require_pins(ep.SOURCE, info["source"])
    ep.require_pins(folder, info["files"])
    check(
        pin(run) == info["panel"] and info["actions"] == list(sp.IDS), "changed inputs"
    )
    with np.load(folder / "forecast.npz", allow_pickle=False) as archive:
        preds = dict(archive)
    choices = policies(preds, early)
    rows = [
        {"case": c, "model": m, "candidate_id": sp.ALL[v[i]]}
        for i, c in enumerate(info["cases"])
        for m, v in choices.items()
    ]
    check(ep.sha(ep.tsv(rows)) == info["choices_sha256"], "choices changed")
    return info, preds, choices


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("run", type=Path)
    p.add_argument("--verify", action="store_true")
    args = p.parse_args()
    seal(args.run, args.verify)
