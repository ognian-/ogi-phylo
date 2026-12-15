"""Small action filters for the E4 response, context-pair and Euclidean panels."""

import numpy as np


def gram(x, pairs=False):
    """The pair lift has one column for each unordered i < j, without squares."""
    g = x @ x.swapaxes(-1, -2)
    if pairs:
        sq = x * x
        g = (g * g - sq @ sq.swapaxes(-1, -2)) / 2
    return g


def diagonal(g):
    return np.diagonal(g, axis1=-2, axis2=-1)


def filters(m, laplacian):
    lam, v = np.linalg.eigh((m + m.swapaxes(-1, -2)) / 2)
    tol = 1e-10 * np.maximum(1, lam[..., [-1]])
    if np.any(lam < -tol):
        raise ValueError("nonpositive kernel")
    lam = np.where(lam > tol, lam, 0)
    count = (lam > 0).sum(-1, keepdims=True)
    mid = lam.shape[-1] - (count + 1) // 2
    lo = lam.shape[-1] - 1 - count // 2
    scale = (
        np.take_along_axis(lam, np.minimum(mid, m.shape[-1] - 1), -1)
        + np.take_along_axis(lam, lo, -1)
    ) / 2
    z = lam / np.where(scale > 0, scale, 1)
    if laplacian:
        gains = {"heat": np.exp(-z), "resolvent": 1 / (1 + z)}
    else:
        gains = {"svd": (lam > 0) & (lam >= lam[..., [-2]] - tol), "ridge": z / (1 + z)}
    return {k: (v * w[..., None, :]) @ v.swapaxes(-1, -2) for k, w in gains.items()}


def responses(f, load, far):
    d = diagonal(f)
    off = f - np.eye(f.shape[-1]) * d[..., None, :]
    return {
        "local": np.concatenate(
            (d[..., None], (d * d)[..., None], d[..., None] * load), -1
        ),
        "transfer": np.concatenate(
            (
                np.sum(off**2, -2)[..., None],
                np.sum((off * far) ** 2, -2)[..., None],
                off.swapaxes(-1, -2) @ load,
            ),
            -1,
        ),
    }


def prepare(a, n):
    # The same two current within-root gains and two rival debits are
    # available to all carriers. Preserve the two roots separately.
    p = a["profiles.physical"]
    return n, np.stack((p[..., 1] - p[..., 0], p[..., 21] - p[..., 20]), -1)


def readouts(cache, X):
    train, load = cache
    g = gram(X)
    d = diagonal(g)
    dist = np.maximum(0, d[..., None] + d[..., None, :] - 2 * g)
    positive = dist[:train][dist[:train] > 1e-10]
    width = np.median(positive) if len(positive) else 1.0
    eye = np.eye(g.shape[-1])
    affinity = np.exp(-dist / (2 * width)) * (1 - eye)
    deg = affinity.sum(-1)
    norm = 1 / np.sqrt(np.where(deg > 0, deg, 1))
    lap = (
        eye * (deg > 0)[..., None, :] - affinity * norm[..., None] * norm[..., None, :]
    )
    c = eye - 1 / g.shape[-1]
    result = {}
    for name, m in [
        ("response", c @ g @ c),
        ("lift", c @ gram(X, True) @ c),
        ("metric", lap),
    ]:
        for method, f in filters(m, name == "metric").items():
            for kind, z in responses(f, load, dist > width).items():
                result[name, method, kind] = z
    return result
