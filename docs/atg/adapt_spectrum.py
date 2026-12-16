"""Forecast terminal interventions, donor uncertainty and complementary pairs.

Stock and transfer models see complete archived outcomes. The only fresh
input is the sealed menu with its proxy trajectories.
"""

import argparse
import hashlib
import json
from pathlib import Path

import numpy as np

import adapt_spectrum_menu as menu
import adapt_spectrum_word as word
import flow_predict
import geo_panel as ep
import survive_predict as sp
from directed_geometry import check

N = len(sp.ALL)
I, J = np.triu_indices(N, 1)
TR = 120
MIX = 32
SCOPES = {"oracle": menu.SIZE, "producer": 48}
MODES = ("law", "direct", "raw", "spectral", "shuffle")
PLAN = {
    "additional": "Secondary matched word policies regress mixed residuals on distinct realized topology pairs, then integrate predicted trajectories under the same donor.",
    "scope": "Train on previous 120 pure menus and 32 of them with matched mixed outcomes. Evaluate 96 fresh pure and the first 48 mixed.",
    "primary": [
        "Action residual MSE on mixed minus pure improvement relative to hold, on eleven interventions.",
        "Brier of strict improvement over hold after the mixed continuation on eleven interventions.",
        "Verified terminal sum of the predicted best complementary pair under mixed continuation.",
    ],
    "comparison": "Spectral vs raw unfiltered geometry. 5000 whole founder bootstrap replicates, seed 813327. 98 1/3 percent two-sided intervals, Bonferroni for three primaries. Positive savings favor spectral.",
    "secondary": "Direct and law baselines, equal-mass matched trajectory shuffle, pure transfer, calibration, single choices, pair predictions, work and nominal two-action decisions. Lower scores and losses are better.",
    "rule": "Hold when no positive predicted gain. Pairs maximize maximum predicted member gain plus nonnegative incremental value estimated against the higher predicted member. Stable first index ties. Equal gains rounded to 9 places.",
}
SOURCES = [
    "adapt_spectrum.py",
    "adapt_spectrum_word.py",
    "adapt_spectrum_menu.py",
    "geo_panel.py",
    "flow_predict.py",
    "survive_predict.py",
]
TRAIN_FILES = [
    "intervene/oracle/trace.tsv",
    "intervene/freeze.json",
    "intervene/preview.npz",
    "intervene/features.npz",
    "schedule/oracle/actions/held.tsv",
    "schedule/producer/actions/held.tsv",
]


def read(path):
    with np.load(path, allow_pickle=False) as data:
        return dict(data)


def stage_y(folder, n):
    raw = sp.read_rows(folder)
    by = {(r["case"], r["candidate_id"]): r for r in raw}
    keys = [(f"test-{c:03}", a) for c in range(n) for a in sp.ALL]
    check(len(raw) == len(keys) == len(by) and set(by) == set(keys), "coverage")

    def field(name):
        return np.array([int(by[k][name]) for k in keys]).reshape(n, N)

    score = field("score")
    check(
        np.array_equal(score, field("literal"))
        and np.array_equal(score, field("search4")),
        "terminal",
    )
    return score[:, [-1]] - score


def shuffled(weights, prices, codes):
    """Shuffle whole trajectories within each donor mass. Preserve duplicates."""
    p = prices.copy()
    c = codes.copy()
    for a in range(N):
        key = prices[:, a].astype("<i8").tobytes() + codes[:, a].astype("<i8").tobytes()
        rng = np.random.default_rng(
            int.from_bytes(hashlib.sha256(key).digest()[:8], "big")
        )
        for weight in np.unique(weights):
            idx = np.flatnonzero(weights == weight)
            order = rng.permutation(idx)
            p[idx, a] = prices[order, a]
            c[idx, a] = codes[order, a]
    return p, c


def geometry(w, p, c, vector):
    # Center over actions. Keep common scenario and time indices.
    z = p - p.mean(1, keepdims=True)
    effects = p[:, [-1]] - p
    terminal = effects[:, :, -1]
    uncertainty = terminal - w @ terminal
    wins = (terminal > 0).astype(float)
    stable = np.einsum("s,sij->ij", w, (c[:, :, None] == c[:, None, :]).astype(float))

    def gram(x):
        return np.einsum("s,sit,sjt->ij", w, x, x)

    kernels = np.stack(
        [
            stable,
            gram(z),
            gram(np.diff(z, axis=2)),
            gram(uncertainty[:, :, None]),
            gram((wins - w @ wins)[:, :, None]),
        ]
    )
    kernels = (
        kernels
        / np.maximum(np.trace(kernels, axis1=1, axis2=2) / N, 1e-10)[:, None, None]
    )
    lam, v = np.linalg.eigh(kernels)
    check(lam.min() >= -1e-8, "negative gram")
    lam = np.maximum(0, lam)
    selected = (lam >= lam[:, [-2]] - 1e-10) & (lam > 1e-9)
    ridge = (v * (lam / (1 + lam))[:, None]) @ v.swapaxes(1, 2)
    leading = (v * selected[:, None]) @ v.swapaxes(1, 2)

    def readout(k):
        a = []
        pair = []
        for m in k:
            d = np.diag(m)
            a.extend((d, m[:, -1], m @ vector))
            pair.extend((m[I, J], d[I] + d[J] - 2 * m[I, J]))
        return np.column_stack(a), np.column_stack(pair)

    return readout(kernels), readout(np.concatenate([ridge, leading]))


def features(w, p, c, chart):
    check(
        w.shape == (50,) and p.shape == (50, N, 5) and c.shape == (50, N),
        "forecast shape",
    )
    g = p[:, [-1]] - p
    y = g[:, :, -1]
    mean = w @ y
    prob = w @ (y > 0)
    vector = (mean - mean.mean()) / max(np.linalg.norm(mean - mean.mean()), 1)
    raw, spec = geometry(w, p, c, vector)
    alt = geometry(w, *shuffled(w, p, c), vector)[1]
    flat = np.einsum("s,sit->it", w, g)
    std = np.sqrt(np.einsum("s,sit->it", w, (g - flat) ** 2))
    hit = w @ (y < 0)
    chart = np.vstack([chart[:, [0, 1, 4, 5, 8, 10, 12, 16]], np.zeros(8)])
    base = np.column_stack(
        [flat, std, prob, hit, w @ np.maximum(y, 0), w @ np.maximum(-y, 0), chart]
    )
    maxima = w @ np.maximum(y[:, I], y[:, J])
    pairbase = np.column_stack(
        [
            maxima,
            maxima - np.maximum(mean[I], mean[J]),
            w @ (c[:, I] != c[:, J]),
            w @ (y[:, I] > y[:, J]),
            w @ (y[:, I] < y[:, J]),
            w @ abs(y[:, I] - y[:, J]),
        ]
    )

    def pairwise(a):
        return np.column_stack([np.maximum(a[I], a[J]), np.minimum(a[I], a[J])])

    parts = {"direct": (base, np.column_stack([pairwise(base), pairbase]))}
    for k, (acts, pairs) in (("raw", raw), ("spectral", spec), ("shuffle", alt)):
        parts[k] = (acts, np.column_stack([pairwise(acts), pairs]))
    return parts, mean, prob, maxima


def ridge(x, response):
    # Standardize each family on complete historical founders only. Block
    # scaling keeps extra dimensions from increasing total family weight.
    n = len(response)
    design = []
    for block in x:
        z = flow_predict.standardize(block, n)
        design.append(np.clip(z, -6, 6) / np.sqrt(block.shape[2]))
    v = np.concatenate(design, axis=2)
    a = v[:n].reshape(-1, v.shape[2])
    y = response.reshape(len(a), -1)
    center = y.mean(0)
    coef = np.linalg.solve(
        a.T @ a + 0.05 * len(a) * np.eye(a.shape[1]), a.T @ (y - center)
    )
    return center + v[TR:] @ coef


def predict(arrays, pure, mixed, actual):
    records = list(
        map(
            features,
            arrays["weights"],
            arrays["scores"],
            arrays["codes"],
            arrays["direct"],
        )
    )
    keys = {
        "direct": ["direct"],
        "raw": ["direct", "raw"],
        "spectral": ["direct", "raw", "spectral"],
        "shuffle": ["direct", "raw", "shuffle"],
    }
    banks = {
        k: [np.round(np.stack([v[0][k][i] for v in records]), 10) for i in range(2)]
        for k in keys
    }
    gain, prob, best = [np.stack([v[j] for v in records]) for j in (1, 2, 3)]

    def results(y):
        return np.maximum(y[:, I], y[:, J])

    forecasts = {}
    for panel, y in (("oracle", pure), ("producer", mixed)):
        n = len(y)
        base = pure[:n] if panel == "producer" else gain[:n]
        pairbase = results(pure[:n]) if panel == "producer" else best[:n]
        endpoint = np.stack([y - base, (y > 0).astype(float) - prob[:n]], axis=2)[
            :, : sp.H
        ]
        pairtarget = results(y) - pairbase
        for mode in MODES:
            name = panel + "_" + mode + "_"
            g = gain[TR:].copy()
            b = prob[TR:].copy()
            j = best[TR:].copy()
            correction = np.zeros_like(g)
            if mode != "law":
                rows = [banks[k][0][:, : sp.H] for k in keys[mode]]
                acts = ridge(rows, endpoint)
                if panel == "producer":
                    correction[:, : sp.H] = acts[:, :, 0]
                g[:, : sp.H] += acts[:, :, 0]
                b[:, : sp.H] += acts[:, :, 1]
                j += ridge([banks[k][1] for k in keys[mode]], pairtarget)[:, :, 0]
            raw = {
                "gain": g,
                "prob": np.clip(b, 0, 1),
                "pair": np.maximum(j, np.maximum(g[:, I], g[:, J])),
                "correction": correction,
            }
            for k, value in raw.items():
                check(np.isfinite(value).all(), "forecast")
                arr = np.round(value[: SCOPES[panel]], 9)
                arr[arr == 0] = 0
                forecasts[name + k] = arr
    for mode, angular in word.forecasts(
        arrays, mixed - pure[:MIX], actual, TR, keys, shuffled
    ):
        n = SCOPES["producer"]
        w = arrays["weights"][TR : TR + n]
        g = np.round(angular[:n], 9)

        def integrate(v, w=w):
            return np.round(np.einsum("ns,nsa->na", w, v), 9)

        values = {
            "gain": integrate(g),
            "prob": integrate(g > 0),
            "pair": integrate(np.maximum(g[:, :, I], g[:, :, J])),
            "correction": np.round(integrate(g) - gain[TR : TR + n], 9),
        }
        for k, arr in values.items():
            arr[arr == 0] = 0
            forecasts["producer_" + mode + "_" + k] = arr
    return forecasts


def modes(panel):
    return MODES if panel == "oracle" else (*MODES, *["word_" + k for k in MODES[1:]])


def choices(f):
    rows = []
    for panel, size in SCOPES.items():
        for mode in modes(panel):
            name = panel + "_" + mode + "_"
            gain = f[name + "gain"]
            pair = f[name + "pair"].argmax(1)
            for i in range(size):
                a = gain[i].argmax() if gain[i].max() > 0 else sp.H
                j = pair[i]
                rows.append(
                    {
                        "panel": panel,
                        "model": mode,
                        "case": f"test-{i:03}",
                        "single": sp.ALL[a],
                        "first": sp.ALL[I[j]],
                        "second": sp.ALL[J[j]],
                    }
                )
    return ep.tsv(rows)


def run(q, verify):
    folder = q / "spectrum"
    prior = q.parent / menu.PRIOR
    info = json.loads((folder / "menu.json").read_bytes())
    ep.require_pins(folder, info["files"])
    ep.require_pins(ep.SOURCE, info["source"])
    check(
        info["manifest"] == ep.sha((q / "fresh/physical/test.jsonl").read_bytes()),
        "manifest",
    )
    training = ep.pins(prior, TRAIN_FILES)
    before = read(prior / "intervene/preview.npz")
    before["direct"] = read(prior / "intervene/features.npz")["direct"][-TR:]
    after = read(folder / "preview.npz")
    arrays = {k: np.concatenate([before[k], after[k]]) for k in after}
    pure = stage_y(prior / TRAIN_FILES[-2], TR)
    mixed = stage_y(prior / TRAIN_FILES[-1], MIX)
    trace = sp.read_rows(prior / TRAIN_FILES[0])
    ids = {
        (r["case"], r["candidate_id"]): int(r["scenarios"].split(",")[0]) for r in trace
    }
    actual = np.array([ids[f"test-{n:03}", "hold"] for n in range(MIX)])
    check(
        all(ids[f"test-{n:03}", a] == actual[n] for n in range(MIX) for a in sp.ALL),
        "scenario mismatch",
    )
    f = predict(arrays, pure, mixed, actual)
    files = {"choices.tsv": choices(f), "predictions.npz": flow_predict.binary(**f)}
    doc = {
        "plan": PLAN,
        "actions": sp.ALL,
        "scopes": SCOPES,
        "source": ep.pins(ep.SOURCE, SOURCES),
        "archive": training,
        "menu": ep.pins(folder, ["menu.json"]),
        "files": {k: ep.sha(v) for k, v in files.items()},
    }
    files["freeze.json"] = ep.encode(doc)
    ep.publish(folder, files, verify)
    print(ep.sha(files["freeze.json"]))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("q", type=Path)
    cli.add_argument("--verify", action="store_true")
    args = cli.parse_args()
    run(args.q.resolve(), args.verify)
