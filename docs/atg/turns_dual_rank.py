"""Frozen ranking rules for cycle menus. No endpoint labels enter proposal discovery."""

import argparse
import time
from pathlib import Path

import numpy as np
from alternatives_dual import save
from foundry_face import digest, require
from turns_branch import load

POLICIES = (
    "direct",
    "harmonic",
    "spectral",
    "local",
    "shuffle",
    "joint",
    "pressure",
    "sphere",
)


def transform(train, test, dtrain, dtest, rank=32):
    """Fit the residual operator in the training support space."""
    X = np.column_stack([np.ones(len(dtrain)), dtrain])
    coeff = np.linalg.lstsq(X, train, rcond=1e-9)[0]
    A = train - X @ coeff
    values, V = np.linalg.eigh(A.T @ A)
    v = values[-rank:]
    W = V[:, -rank:] / np.sqrt(np.maximum(v, 0) + max(1e-8, float(values[-1]) * 0.01))
    return (test - np.column_stack([np.ones(len(dtest)), dtest]) @ coeff) @ W


def select(M, g, Z, k, mode):
    """Harmonic marginal rarity, log determinant, or geometric mean of both gains."""
    V = Z.copy()
    rarity = np.ones(M.shape[1])
    ids = []
    for j in range(k):
        if mode in ("harmonic", "joint"):
            value = M @ (1 / rarity)
        if mode != "harmonic":
            diversity = np.log1p(500 * np.maximum(0, (V * Z).sum(axis=1)))
            value = np.sqrt(value * diversity) if mode == "joint" else diversity
        score = g * value
        score[ids] = -np.inf
        pick = int(np.argmax(score))
        ids.append(pick)
        rarity += M[pick]
        if mode != "harmonic":
            corr = V @ Z[pick]
            V -= corr[:, None] * (V[pick] / (1 / 500 + corr[pick]))
    return np.array(ids)


def metric(x, paid, weights):
    """Penalize movement through costly tight rows and changes of total site budget."""
    n = paid.shape[1]
    require(
        x.shape == (n,) and weights.shape == (len(paid),) and np.all(weights > 0),
        "payment",
    )
    G = np.diag(1 / (0.001 + np.clip(x, 0, 1))) + 25 * (paid.T * weights) @ paid
    G += 10
    return np.linalg.inv(G)


def pressure(M, g, H, k):
    """Nonnegative dual matching pursuit on a soft minimum-displacement model."""
    R = M if H is None else M @ H
    diagonal = np.sum(M * R, axis=1)
    ridge = max(1e-10, 0.01 * np.median(diagonal))
    denom = diagonal + ridge
    columns = np.empty((len(g), k))
    ids = []
    mass = np.zeros(k)
    residual = g.copy()
    for j in range(k):
        score = np.maximum(0, residual) ** 2 / denom
        score[ids] = -np.inf
        z = int(np.argmax(score))
        ids.append(z)
        columns[:, j] = M @ R[z]
        # Three cyclic Gauss-Seidel passes. Penalize the diagonal of the kernel.
        for _ in range(3):
            for h, i in enumerate(ids):
                change = max(-mass[h], (residual[i] - ridge * mass[h]) / denom[i])
                mass[h] += change
                residual -= change * columns[:, h]
    return np.array(ids)


def nominate(rows, gaps, train, test, H, k, seed):
    require(
        k <= len(test) and len(train) > 0 and not len(np.intersect1d(train, test)),
        "fold size",
    )
    ids = test[np.argsort(-gaps[test], kind="stable")]
    Z = rows[ids, :667].toarray().astype(float)
    g = gaps[ids]
    fit = rows[train, :667].toarray().astype(float)
    features = transform(fit, Z, gaps[train], g)
    local = transform(Z, Z, g, g)
    arm = {}
    for mode in POLICIES:
        if mode == "direct":
            chosen = np.arange(k)
        elif mode in ("pressure", "sphere"):
            chosen = pressure(Z, g, H if mode == "pressure" else None, k)
        else:
            code = {
                "shuffle": np.random.default_rng(seed).permutation(features),
                "local": local,
            }.get(mode, features)
            chosen = select(Z, g, code, k, mode)
        require(len(chosen) == len(set(chosen)) == k, "quota")
        arm[mode] = ids[chosen].tolist()
    return arm


def freeze(folder, tag, b, base, limits):
    start = time.process_time()
    n = int(base["n"])
    y = base["y"]
    paid = base["active"][y > 1e-9]
    H = metric(base["x"][:667], b.rows[paid, :667].toarray().astype(float), y[y > 1e-9])
    k = max(limits)
    rows = b.rows[n:]
    groups = base["folds"]
    gap = base["gap"]
    eligible = (gap > 1e-6) & (groups >= 0)
    panels = []
    for fold in range(int(base["nfold"])):
        train = np.flatnonzero(eligible & (groups != fold))
        test = np.flatnonzero(eligible & (groups == fold))
        choices = nominate(rows, gap, train, test, H, k, 6613 + fold)
        panels.append(
            {"fold": fold, "train": len(train), "test": len(test), "choices": choices}
        )
    info = {
        "label": tag,
        "panels": panels,
        "slots": limits,
        "n": n,
        "v": float(base["x"][:667].sum() + 375),
        "source": digest(folder / (tag + "-base.npz")),
        "cpu": time.process_time() - start,
    }
    save(folder / (tag + "-freeze.json"), info)
    print(tag, n, [v["test"] for v in panels], info["cpu"], flush=True)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("parent", type=Path)
    p.add_argument("folder", type=Path)
    p.add_argument("--limits", nargs="+", type=int, default=[8, 32, 128])
    a = p.parse_args()
    for label in ("search", "deeper"):
        b, _ = load(a.parent / "growth" / label)
        freeze(a.folder, label, b, np.load(a.folder / (label + "-base.npz")), a.limits)
