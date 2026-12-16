"""Lock temporal gate, matched tie choices and donor-integrated previews.

Only the historical panels supply outcomes. The fresh allowlist comprises
the stage/candidate menu and its prefix and submission literals.
"""

import argparse
import json
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

import numpy as np

import diverge_exact
import diverge_panel as dp
import diverge_spectrum as ds
import flow_panel
import flow_predict as fp
import geo_panel as ep
import response_intervene_pure as pure
import survive_predict as sp
from directed_geometry import check

SEED, SIZE, HISTORY = 7719307, 120, 420
PREVIOUS = "atg-diverge.J37CS3H5"
SOURCES = [
    "response_intervene.py",
    "response_intervene_pure.py",
    "diverge_panel.py",
    "diverge_spectrum.py",
    "diverge_exact.py",
    "diverge_donor.py",
    "diverge_labels_prefix.py",
    "geo_panel.py",
    "flow_panel.py",
    "flow_predict.py",
    "geo_predict.py",
    "temporal_operator.py",
    "survive_predict.py",
    "frontier_trials.py",
    "realize_geometry.py",
    "geo_hull.py",
    "realize_trials.py",
]
PLAN = {
    "primary_gate": "gate_partners vs gate_direct on final total. Submit the same greedy candidate or hold.",
    "primary_tie": "tie_spectral vs tie_partners on final total, both using the gate_partners decision and greedy price.",
    "inference": "Paired 97.5% two-sided percentile intervals, 4000 whole founder draws, seed 851403. Positive gain favors challenger.",
    "secondary": "Hold, greedy, old direct, availability, retained IDs, shuffled histories, mechanistic preview by depth and risk of loss.",
    "producer": "Four one-job slices. Second producer, if available, is a transfer check only.",
    "training": "420 complete historical menus, labels from archived searches only. Founder split. Fixed ridge 0.1.",
    "rule": "Learned gates require expected gain >0.5. Mechanistic gates require strictly positive expected gain. Use first action among exact ties.",
}


def memory(panels):
    """Match exact partner IDs. Unknown previous activation is its own stratum."""
    current = panels[-1]
    observed = [set(p.keys) for p in panels[:-1]]
    active = [
        {k for k, g in zip(p.keys, p.data[1].T, strict=True) if g.max() > 0}
        for p in panels[:-1]
    ]
    availability = np.array(
        [sum((k in v) << j for j, v in enumerate(observed)) for k in current.keys]
    )
    ids = np.array(
        [sum((k in v) << j for j, v in enumerate(active)) for k in current.keys]
    )
    check(np.all((ids & availability) == ids), "unobserved activity")
    f = current.data[1]
    lift = current.data[0]
    hidden = current.data[3]
    marks = np.stack((f > 0, lift > 0, lift < 0, hidden > 0)).astype(float)

    def partition(label):
        return np.column_stack([marks[:, :, label == i].sum(2).T for i in range(4)])

    # A previous interaction matters only when the partner carries a matching ID.
    # Preserve both its existence and its measured response, including zero.
    seen = [{k: j for j, k in enumerate(p.keys)} for p in panels[:-1]]
    aligned = []
    transitions = []
    for p, idx in zip(panels[:-1], seen, strict=True):
        common = [j for j, k in enumerate(current.keys) if k in idx]
        old = [idx[current.keys[j]] for j in common]
        x = p.data[1][:, old]
        y = f[:, common]
        m = p.data[0][:, old]
        n = lift[:, common]
        transitions.extend(
            [
                (x * y > 0).sum(1),
                ((x == 0) & (y > 0)).sum(1),
                ((x > 0) & (y == 0)).sum(1),
                (m * n).sum(1),
                abs(m - n).sum(1),
            ]
        )
        aligned.extend((m * n, n - m, (x > 0) * y, (x == 0) * y))
    channels = [lift, hidden, f * (ids > 0), f * (availability == 0)]
    channels.extend(np.concatenate(aligned[i::4], axis=1) for i in range(4))
    # Pad each already-intersected matrix with algebraic zero columns
    # to batch the eigensystems. This does not assign a historical price.
    width = max(v.shape[1] for v in channels)
    gram, filt = ds.kernels(
        np.stack([np.pad(v, ((0, 0), (0, width - v.shape[1]))) for v in channels])
    )
    gain = current.costs[-1] - current.costs
    return (
        partition(availability),
        np.column_stack([partition(ids), *transitions]),
        ds.readout(gram, gain)[0],
        ds.readout(filt, gain)[0],
    )


def measure(r):
    row, x, prefix, offers = ep.decode(r)
    direct = np.array([list(u.values()) for u in sp.features(row)], float)
    bank = ds.Bank(x)
    panels = [
        ds.stage(bank, s, [prefix[i] for i in s["input"]], offers)
        for s in row["stages"]
    ]
    final = panels[-1]
    check(np.array_equal(direct[:, 0], final.costs[-1] - final.costs[:-1]), "prefix")
    available, activity, raw, spectral = memory(panels)
    shuffled = memory(ds.permute(panels))[-1]
    snapshot = np.column_stack(
        (final.data.mean(2).T, final.data.max(2).T, final.data.min(2).T)
    )
    return {
        "direct": direct,
        "snapshot": snapshot[:-1],
        "available": available[:-1],
        "activity": activity[:-1],
        "raw": raw[:-1],
        "spectral": spectral[:-1],
        "shuffle": shuffled[:-1],
    }


def forecast(r):
    weights, codes = diverge_exact.outcomes(r)
    x = r["data"]
    scores = pure.predict(x, codes, np.ravel(ep.ft.scores(x)))
    return weights, codes, scores


def decisions(a, gains, weights, scores):
    d = a["direct"]
    early = d[len(gains) :, :, 0]
    greedy = early.argmax(1)
    n = len(greedy)
    index = np.arange(n)
    check(
        scores.shape == (n, 50, len(sp.ALL), 5) and weights.shape == (n, 50),
        "forecast shape",
    )
    labels = gains[:, :, None]
    bases = {
        "direct": [],
        "snapshot": ["snapshot"],
        "available": ["snapshot", "available"],
        "activity": ["snapshot", "available", "activity"],
        "partners": ["snapshot", "available", "activity", "raw"],
        "spectral": ["snapshot", "available", "activity", "raw", "spectral"],
        "shuffle": ["snapshot", "available", "activity", "raw", "shuffle"],
    }
    # Estimate action gains with one shared ridge. Restrict its use in turn
    # to the submit decision alone and the conditional tied menu alone.
    preds = {}
    for name, blocks in bases.items():
        x = np.concatenate([d, *[a[k] for k in blocks]], -1)
        preds[name] = fp.forecast(x, x[:, :, :0], labels, 0)[:, :, 0]
    check(
        np.allclose(weights.sum(1), 1) and np.all(weights >= 0),
        "scenario probabilities",
    )
    effects = scores[:, :, [-1]] - scores[:, :, : sp.H]
    for j in range(5):
        preds["depth" + str(j)] = np.einsum("ij,ijk->ik", weights, effects[:, :, :, j])
    preds["risk"] = np.einsum("ij,ijk->ik", weights, np.sign(effects[:, :, :, -1]))
    preds = {k: np.round(v, 10) for k, v in preds.items()}
    picks = {"hold": np.full(n, sp.H), "greedy": greedy}
    for k, v in preds.items():
        threshold = 0.5 if k in bases else 0
        check(v.shape == (n, sp.H) and np.isfinite(v).all(), "invalid margin")
        picks["gate_" + k] = np.where(v[index, greedy] > threshold, greedy, sp.H)
        picks["free_" + k] = np.where(v.max(1) > threshold, v.argmax(1), sp.H)
    for k, v in preds.items():
        picks["tie_" + k] = fp.tie(picks["gate_partners"], early, v)
        picks["force_" + k] = fp.tie(greedy, early, v)
    return preds, picks


def fresh(q, pool, seed):
    source = q / "fresh/physical"
    return list(
        pool.map(
            ep.capture,
            [
                (source, seed, json.loads(line))
                for line in (source / "test.jsonl").read_bytes().splitlines()
            ],
            chunksize=2,
        )
    )


def historical(q, pool):
    prior = q.parent / PREVIOUS
    old = flow_panel.records(q.parent / dp.PRIOR)[-dp.TRAIN :] + fresh(
        prior, pool, dp.SEED
    )
    roster, a, training = dp.load(prior)
    check([r["uid"] for r in old] == [r["uid"] for r in roster], "training order")
    later = dp.labels(prior, "test", roster[dp.TRAIN :], a["direct"][dp.TRAIN :, :, 0])
    y = np.vstack((training["literal"], later["literal"]))
    check(len(old) == len(y) == HISTORY, "historical endpoints")
    return old, y[:, [-1]] - y[:, : sp.H]


def build(q, jobs, verify):
    with ProcessPoolExecutor(jobs) as pool:
        old, gains = historical(q, pool)
        new = fresh(q, pool, SEED)
        records = old + new
        check(
            len(new) == SIZE
            and all(
                len({r[k] for r in records}) == len(records)
                for k in ("uid", "obs", "prefix_key")
            ),
            "overlap",
        )
        parts = list(pool.map(measure, records, chunksize=2))
        projection = list(pool.map(forecast, new, chunksize=2))
    values = {k: np.round(np.stack([p[k] for p in parts]), 10) for k in parts[0]}
    for v in values.values():
        v[v == 0] = 0
    weights, codes, scores = (np.stack(v) for v in zip(*projection, strict=True))
    preds, picks = decisions(values, gains, weights, scores)

    def row(r):
        return {
            "uid": r["uid"],
            "case": r["row"]["case"],
            "obs": r["obs"],
            "prefix_key": r["prefix_key"],
            "literals": ep.sha(ep.encode(r["literals"])),
        }

    choices = ep.tsv(
        [
            {"case": r["row"]["case"], "model": k, "candidate_id": sp.ALL[v[i]]}
            for i, r in enumerate(new)
            for k, v in picks.items()
        ]
    )
    files = {
        "cases.tsv": ep.tsv([row(r) for r in records]),
        "choices.tsv": choices,
        "forecast.npz": fp.binary(**preds),
        "preview.npz": fp.binary(weights=weights, codes=codes, scores=scores),
        "features.npz": fp.binary(**values, gains=gains),
    }
    lock = {
        "seed": SEED,
        "training": HISTORY,
        "test": SIZE,
        "actions": sp.ALL,
        "plan": PLAN,
        "source": ep.pins(ep.SOURCE, SOURCES),
        "history": ep.pins(
            q.parent / PREVIOUS,
            ["panel/manifest.json", "labels/train.tsv", "labels/test.tsv"],
        ),
        "menu": ep.pins(q, ["fresh/physical/test.jsonl"]),
        "files": {k: ep.sha(v) for k, v in files.items()},
    }
    files["freeze.json"] = ep.encode(lock)
    ep.publish(q / "intervene", files, verify)
    print(len(picks), "policies", len(preds), "scores", ep.sha(files["freeze.json"]))


def load(q):
    folder = q / "intervene"
    lock = json.loads((folder / "freeze.json").read_bytes())
    check(
        lock["seed"] == SEED
        and lock["training"] == HISTORY
        and lock["test"] == SIZE
        and lock["plan"] == PLAN
        and lock["actions"] == sp.ALL,
        "design",
    )
    ep.require_pins(folder, lock["files"])
    ep.require_pins(ep.SOURCE, lock["source"])
    ep.require_pins(q.parent / PREVIOUS, lock["history"])
    ep.require_pins(q, lock["menu"])

    def read(name):
        with np.load(folder / name, allow_pickle=False) as archive:
            return dict(archive)

    a = read("features.npz")
    y = a.pop("gains")
    p = read("preview.npz")
    preds, picks = decisions(a, y, p["weights"], p["scores"])
    actual = read("forecast.npz")
    check(
        set(actual) == set(preds)
        and all(np.array_equal(preds[k], v) for k, v in actual.items()),
        "changed forecast",
    )
    cases = [r["case"] for r in sp.read_rows(folder / "cases.tsv")[HISTORY:]]
    check(
        (folder / "choices.tsv").read_bytes()
        == ep.tsv(
            [
                {"case": c, "model": k, "candidate_id": sp.ALL[v[i]]}
                for i, c in enumerate(cases)
                for k, v in picks.items()
            ]
        ),
        "changed decision",
    )
    return cases, a["direct"][HISTORY:, :, 0], preds, picks, p


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("q", type=Path)
    cli.add_argument("--workers", type=int, default=3)
    cli.add_argument("--verify", action="store_true")
    args = cli.parse_args()
    build(args.q.resolve(), args.workers, args.verify)
