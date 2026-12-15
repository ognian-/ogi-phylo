"""Prefix-only, view-modulated directed transport and graph zigzags."""

from typing import NamedTuple

import numpy as np
from flow_transport import _root
from survive_predict import IDS


class Cache(NamedTuple):
    present: np.ndarray
    edges: np.ndarray
    gain: np.ndarray
    visible: np.ndarray
    bundle: np.ndarray


def prepare(records):
    rows = [r["row"] for r in records]
    names = [
        sorted({k for stage in r["stages"] for k in stage["contacts"]}) for r in rows
    ]
    n = max(map(len, names))
    shape = (len(rows), 3, n)
    present = np.zeros(shape, bool)
    edge = np.zeros((*shape, n))
    gain = np.zeros(shape)
    visible = np.zeros(shape)
    bundle = np.zeros((len(rows), len(IDS), n), bool)
    for i, (row, keys) in enumerate(zip(rows, names)):
        if len(row["stages"]) != 3:
            raise ValueError("need three measured slices")
        for t, s in enumerate(row["stages"]):
            for r in range(2):
                block = _root(s, r)
                j = [keys.index(k) for k in block.names]
                if present[i, t, j].any():
                    raise ValueError("ambiguous root identity")
                present[i, t, j] = True
                edge[i, t][np.ix_(j, j)] = block.a[0]
                gain[i, t, j] = block.gain
                visible[i, t, j] = block.visible
            if present[i, t].sum() != len(s["contacts"]):
                raise ValueError("unassigned contact")
        by_id = {c["id"]: c for c in row["candidates"]}
        for j, k in enumerate(IDS):
            for key in by_id[k]["installed"]:
                bundle[i, j, keys.index(key)] = True
    if np.any(bundle & ~present[:, 2, None, :]):
        raise ValueError("unavailable proposal")
    return Cache(present, edge, gain, visible, bundle)


def weights(c, x):
    x = np.asarray(x, float)
    if x.shape[:3] != (*c.present.shape[:2], len(IDS)) or x.ndim != 4:
        raise ValueError("incorrect action tensor")
    # Keep actions that could be placed as a complete bundle in this slice.
    live = ~np.any(c.bundle[:, None] & ~c.present[:, :, None, :], axis=-1)
    j = live[:, :, :, None] * c.bundle[:, None]
    count = j.sum(2)
    profile = j.swapaxes(-1, -2) @ x / np.maximum(1, count[..., None])
    dot = profile @ profile.swapaxes(-1, -2)
    norm = np.diagonal(dot, axis1=-2, axis2=-1)
    d = np.maximum(0, norm[..., None] + norm[..., None, :] - 2 * dot)
    measured = (count[..., None] > 0) & (count[..., None, :] > 0)
    weight = c.edges / (1 + d * measured)
    dt = (np.diff(profile, axis=1) ** 2).sum(-1)
    both = (count[:, 1:] > 0) & (count[:, :-1] > 0)
    match = c.present[:, 1:] & c.present[:, :-1]
    return weight, match / (1 + dt * both)


def flow(c, w, t):
    # Signed directed filter, then two consecutive squares and one causal history.
    scale = (1 + np.abs(w).sum(-1, keepdims=True)) * (
        1 + np.abs(w).sum(-2, keepdims=True)
    )
    f = np.linalg.inv(np.eye(w.shape[-1]) - 0.5 * w / np.sqrt(scale))
    j = c.bundle.swapaxes(-1, -2).astype(float)
    j /= np.sqrt(j.sum(-2, keepdims=True))
    answer = {}

    def emit(op, kind, replies):
        features = []
        for r, v in replies:
            features.extend(
                (
                    (j * v).sum(-2),
                    np.linalg.norm(v, axis=-2),
                    (v * c.gain[:, r, :, None]).sum(-2),
                    (v * c.visible[:, r, :, None]).sum(-2),
                )
            )
        answer["flow", op, kind] = np.stack(features, axis=-1)

    square = []
    defect = []
    history = np.zeros_like(j)
    propagated = []
    innovation = []
    for r in range(3):
        here = j * c.present[:, r, :, None]
        # Source injection carries measured signed disagreement and unit input.
        current = f[:, r] @ (here + w[:, r] @ here)
        if r:
            p = t[:, r - 1, :, None]
            both = p > 0
            earlier = p * (f[:, r - 1] @ (both * j))
            later = both * (f[:, r] @ (p * j))
            square.append((r, earlier))
            defect.append((r, earlier - later))
            carry = f[:, r] @ (0.5 * p * history)
            propagated.append((r, carry))
            innovation.append((r, current - carry))
            history = carry + current
        else:
            history = current
    emit("squares", "transport", square)
    emit("squares", "defect", defect)
    emit("causal", "transport", propagated)
    emit("causal", "defect", innovation)
    return answer


def closure(adj):
    # Reflexivity on the active vertices is encoded on the diagonal.
    g = adj.copy()
    for i in range(g.shape[-1]):
        g |= g[..., i, :, None] & g[..., i, None, :]
    return g


def ages(g):
    # Endpoint ranks in graph zigzags. A vertex occupies a single interval.
    # H0 = components spanning the colimit, H1 = common cycle subspace.
    nodes = np.diagonal(g, axis1=-2, axis2=-1)
    if np.any(nodes[..., 0, :] & ~nodes[..., 1, :] & nodes[..., 2, :]):
        # A reappearing vertex gets an independent name at its new birth.
        split = nodes[..., 0, :] & ~nodes[..., 1, :] & nodes[..., 2, :]
        ext = np.zeros((*g.shape[:-2], 2 * g.shape[-1], 2 * g.shape[-1]), bool)
        n = g.shape[-1]
        ext[..., :2, :n, :n] = g[..., :2, :, :]
        for a, b in enumerate((~split, split)):
            for d, e in enumerate((~split, split)):
                ext[..., 2, a * n : (a + 1) * n, d * n : (d + 1) * n] = (
                    g[..., 2, :, :] & b[..., None] & e[..., None, :]
                )
        return ages(ext)
    union = np.logical_or.accumulate(g[..., ::-1, :, :], axis=-3)[..., ::-1, :, :]
    common = np.logical_and.accumulate(g[..., ::-1, :, :], axis=-3)[..., ::-1, :, :]
    lower = np.tril(np.ones(g.shape[-2:], bool), -1)

    def representatives(reach):
        return np.diagonal(reach, axis1=-2, axis2=-1) & ~(reach & lower).any(-1)

    u = closure(union)
    h0 = (
        representatives(u)
        & (u & nodes[..., None, :]).any(-1)
        & (u & nodes[..., 2:3, None, :]).any(-1)
    ).sum(-1)
    # Intersections can carry independent H0 branches merged in the older
    # slice. Starting at the intersection only restricts the initial vertices.
    bridge = (
        representatives(u)[..., 1:, :]
        & (
            u[..., 1:, :, :] & (nodes[..., :-1, :] & nodes[..., 1:, :])[..., None, :]
        ).any(-1)
        & (u[..., 1:, :, :] & nodes[..., 2:3, None, :]).any(-1)
    ).sum(-1)
    h0 = np.stack(
        (h0[..., 0], bridge[..., 0], h0[..., 1], bridge[..., 1], h0[..., 2]), axis=-1
    )
    h1 = (
        (common & lower).sum((-2, -1))
        - np.diagonal(common, axis1=-2, axis2=-1).sum(-1)
        + representatives(closure(common)).sum(-1)
    )
    return np.concatenate([np.diff(h, axis=-1, prepend=0) for h in (h0, h1)], axis=-1)


def zigzag(c, w, threshold=0.75):
    g = np.maximum(abs(w), abs(w.swapaxes(-1, -2))) >= threshold - 1e-12
    i = np.arange(w.shape[-1])
    g[..., i, i] = c.present
    # Evaluate repeated bundles only once within each founder.
    b, ids = np.unique(c.bundle, axis=1, return_inverse=True)
    reach = closure(g)
    touch = (reach[:, None] & b[:, :, None, None, :]).any(-1)

    def restrict(v):
        return g[:, None] & v[..., None] & v[..., None, :]

    local = ages(restrict(touch))
    deletion = ages(g)[:, None] - ages(restrict(~b[:, :, None, :]))
    return {
        ("zigzag", "inclusion", k): v[:, ids.ravel()].astype(float)
        for k, v in (("age", local), ("deletion", deletion))
    }


def readouts(cache, X):
    w, t = weights(cache, X)
    return flow(cache, w, t) | zigzag(cache, w)
