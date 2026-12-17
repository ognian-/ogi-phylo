"""Chronological features on d10 projection claims, evaluated before admitting the next menu."""

from pathlib import Path

import numpy as np
from cursors_dual_rank import pivot
from foundry_face import require
from turns_dual_rank import metric, pressure

WINDOW = ("base", "tight", "union", "triad", "pass2", "pass3", "pass4", "pass5")
BRANCHES = ("coarse", "full2", "mesh2")


def snapshots(root):
    root = Path(root)
    series = [np.load(root / (label + ".npz"))["x"][:667] for label in WINDOW]
    old = []
    for label in BRANCHES:
        f = np.load(root / (label + ".npz"))
        old.append((f["x"], f["paths"].tolist()))
    return np.stack(series), old


def temporal(A, B, snapshots):
    """History without the last search. Compare parent-to-child changes at each split."""
    series, old = snapshots
    G = B[:, None] - A @ series.T
    envelope = np.exp(np.clip(G, -8, 2))
    features = [envelope, np.diff(envelope, axis=1)]
    scalar = 0
    for x, paths in old:
        require(x.shape == (len(paths), A.shape[1]) and paths[0] == "", "split frames")
        g = B[:, None] - A @ x.T
        activity = np.exp(np.clip(g, -8, 2))
        lookup = {p: i for i, p in enumerate(paths)}
        prior = np.array([lookup.get(p[:-1], 0) for p in paths])
        change = activity - activity[:, prior]
        features.append(change)
        scalar += np.mean(activity, axis=1)
    return np.column_stack(features), scalar / len(old)


def whiten(Z, rank=24):
    z = Z - Z.mean(axis=0)
    # Use the smaller of the two Gram matrices.
    if z.shape[1] < z.shape[0]:
        v, U = np.linalg.eigh(z.T @ z)
        V = z @ U[:, -rank:]
    else:
        v, U = np.linalg.eigh(z @ z.T)
        V = U[:, -rank:] * np.sqrt(np.maximum(0, v[-rank:]))
    return V / np.sqrt(np.maximum(0, v[-rank:]) + max(1e-10, 0.01 * v[-1]))


def cheap(M, hits, activity, count, harmonic=False):
    """Count newly excluded assignments exactly. Use repeated coverage and branch activity as ties."""
    free = np.ones(hits.shape[1], dtype=np.int64)
    support = np.ones(M.shape[1], float)
    full = hits.sum(axis=1)
    ids = []
    for _ in range(count):
        fresh = hits @ free
        tie = activity / (1 + activity)
        if harmonic:
            h = M @ (1 / support)
            tie = h / (1 + h) + 1e-7 * tie
        score = fresh.astype(float) + (full + tie) / (hits.shape[1] + 1)
        score[ids] = -np.inf
        pick = int(np.argmax(score))
        ids.append(pick)
        support += M[pick]
        free[hits[pick]] = 0
    return np.array(ids)


def rankings(A, B, history, hits, count, H, seed=1432):
    require(
        len(B) >= count and hits.dtype == bool and len(B) == len(hits),
        "menu dimensions",
    )
    z, activity = temporal(A, B, history)
    features = whiten(z)
    M = A.toarray().astype(float)
    direct = hits.mean(axis=1)
    root = B - A @ history[0][-1]
    weight = 0.05 + direct
    order = np.arange(len(B))
    root_activity = np.exp(np.clip(root, -8, 2))
    # No oracle information here. Root uses only the last preceding LP.
    return {
        "direct": cheap(M, hits, root_activity, count),
        "harmonic": cheap(M, hits, activity, count, True),
        "temporal": cheap(M, hits, activity, count),
        "history": np.argsort(-activity * weight, kind="stable")[:count],
        "spectral": pivot(features, weight, order, count),
        "permuted": pivot(
            np.random.default_rng(seed).permutation(features), weight, order, count
        ),
        "pressure": pressure(M, weight, H, count),
        "time_pressure": pressure(M, weight * activity, H, count),
    }


def paid_metric(root, b, tag="pass5"):
    fit = np.load(root / (tag + ".npz"))
    y = fit["y"]
    paid = fit["active"][y > 1e-9]
    require(
        np.max(paid) < len(fit["B"])
        and np.array_equal(fit["B"], b.rhs[: len(fit["B"])]),
        "prefix",
    )
    return metric(
        fit["x"][:667], b.rows[paid, :667].toarray().astype(float), y[y > 1e-9]
    )
