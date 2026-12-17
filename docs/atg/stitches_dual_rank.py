"""Freeze d10 response, pressure and trajectory forecasts before pricing the new menu."""

import json
import time

import numpy as np
from active_parity_project import incidence
from alternatives_dual import save
from cursors_dual_rank import pivot
from foundry_face import digest, require
from repairs_dual_history import cheap, paid_metric, temporal, whiten
from stitches_dual_basis import anchors, cli
from turns_branch import load
from turns_dual_rank import pressure
from turns_dual_survivors import menu


def history(root):
    names = ["pair", "mixed", "core", "second", "edit", "revisit", "beam", "cross"]
    xs = np.vstack([np.load(root / f"{tag}.npz")["x"][:667] for tag in names])
    old = []
    for tag in ["initial", "alt", "third"]:
        f = np.load(root / f"{tag}.npz")
        old.append((f["x"], f["paths"].tolist()))
    return xs, old


def compact(Z, support, x, panel=None):
    """Retain distinct training-hit signatures with high root margin. No held-out scores enter."""
    lp = incidence(support, 667) @ x - Z["B"]
    q = Z["q"]
    size = len(panel)
    margin = np.zeros(size)
    code = np.zeros(size, np.int32)
    for i in range(0, size, 100000):
        z = panel[i : i + 100000]
        a, b, c, r = z.T
        mask = (q[a] + q[b] + q[c]) < r[:, None]
        code[i : i + len(z)] = mask @ np.left_shift(1, np.arange(q.shape[1]))
        margin[i : i + len(z)] = r - (lp[a] + lp[b] + lp[c])
    rank = np.lexsort((np.arange(len(code)), -margin, code))
    starts = np.r_[0, np.flatnonzero(np.diff(code[rank])) + 1]
    ends = np.r_[starts[1:], len(rank)]
    ids = np.concatenate(
        [rank[i : min(i + 32, j)] for i, j in zip(starts, ends, strict=True)]
    )
    rng = np.random.default_rng(174)
    ids = np.unique(
        np.r_[
            ids,
            np.argsort(-margin, kind="stable")[:128],
            rng.choice(size, min(size, 512), replace=False),
        ]
    )
    return ids, {
        "n": size,
        "kept": len(ids),
        "patterns": len(starts),
        "positive": int((code > 0).sum()),
        "lp": int((margin > 1e-8).sum()),
    }


def temporal_reweight(A, B, hist, permute=False):
    """Use branch depths and signed parent-child changes as history features."""
    _xs, old = hist
    rng = np.random.default_rng(89120)
    weights = []
    for X, paths in old:
        lookup = {key: i for i, key in enumerate(paths)}
        parents = [lookup.get(key[:-1], 0) for key in paths]
        M = np.exp(np.clip(B[:, None] - A @ X.T, -8, 2))
        if permute:
            M = M[:, rng.permutation(len(paths))]
        shifted = M[:, parents]
        depths = np.array([len(p) for p in paths], float) + 1.0
        weights.append((M + np.maximum(0, M - shifted)) @ (depths / depths.sum()))
    return np.mean(weights, axis=0)


def policies(A, B, train, hist, H, count):
    gap = B - A @ hist[0][-1]
    root = np.exp(np.clip(gap, -8, 2))
    hits = (A @ train.T) < B[:, None]
    p = 0.05 + hits.mean(1)
    M = A.toarray().astype(float)
    features, activity = temporal(A, B, hist)
    Z = whiten(features)
    index = np.arange(len(B))
    gain = temporal_reweight(A, B, hist)
    control = temporal_reweight(A, B, hist, True)
    result = {
        "direct": cheap(M, hits, root, count),
        "harmonic": cheap(M, hits, root, count, True),
        "root": np.argsort(-gap, kind="stable")[:count],
        "activity": np.argsort(-p * activity, kind="stable")[:count],
        "pressure": pressure(M, p, H, count),
        "root_pressure": pressure(M, p * root, H, count),
        "history_pressure": pressure(M, p * activity, H, count),
        "branch_pressure": pressure(M, p * gain, H, count),
        "shuffled_paths": pressure(M, p * control, H, count),
        "spectral": pivot(Z, p, index, count),
        "exposure_spectral": pivot(Z, p * activity, index, count),
        "uniform": np.random.default_rng(72413).choice(len(B), count, replace=False),
        "shuffled_history": pressure(
            M, p * np.random.default_rng(7021).permutation(activity), H, count
        ),
    }
    for rows in result.values():
        require(len(set(rows)) == count, "selector repetition")
    return result


def run(a):
    t = time.process_time()
    f = a.folder
    root = a.repairs / "branch"
    z = np.load(f / "first.npz")
    labels = json.loads((f / "first.keys").read_bytes())
    panel = np.load(f / "frozen.npy")
    hist = history(root)
    _keys, B, train, _v, _e, _t3 = anchors(f)
    ids, stats = compact(z, labels, hist[0][-1], panel)
    source = [
        [[labels[j] for j in idx[:3]], z["B"][idx[:3]].tolist(), int(idx[3])]
        for idx in panel[ids]
    ]
    A, B = menu(source)
    save(f / (a.name + ".pool"), source)
    print("shortlisted", stats, time.process_time() - t, flush=True)
    b, _d = load(root / "cross")
    H = paid_metric(root, b, tag="cross")
    decisions = policies(A, B, train, hist, H, 32)
    roster = np.unique(np.concatenate(list(decisions.values())))
    selected = [source[i] for i in roster]
    save(f / (a.name + ".json"), selected)
    stats.update(union=len(roster), cpu=time.process_time() - t)
    save(
        f / (a.name + ".lock"),
        {
            "stats": stats,
            "sha": digest(f / (a.name + ".json")),
            "pool": digest(f / (a.name + ".pool")),
            "ids": ids.tolist(),
            "roster": roster.tolist(),
            "orders": {k: v.tolist() for k, v in decisions.items()},
        },
    )
    print(stats, flush=True)


if __name__ == "__main__":
    run(cli().parse_args())
