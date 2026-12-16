"""Directed transfer on actual child trees with a legal third-move payoff."""

from hashlib import sha256

import numpy as np
from construct_spectral_graph import Landscape
from frontier_actions import require
from shift_spectral_graph import clades

GEOMETRY = ("direct", "raw", "spectral", "shuffle")


def operator(a):
    x = a / np.sqrt(np.maximum(1, a.sum(0))[None, :] * np.maximum(1, a.sum(1))[:, None])
    u, s, vt = np.linalg.svd(x, full_matrices=False)
    f = (u * (s / (0.25 + s * s))) @ vt
    seed = int.from_bytes(sha256(a.astype("<i8").tobytes()).digest()[:8], "big")
    rng = np.random.default_rng(seed)
    shuffled = f[rng.permutation(len(f))][:, rng.permutation(f.shape[1])]
    return np.ones_like(x), x, f, shuffled


def evaluate(w, first, reply, a):
    # Positive projection onto the physical mask. Null rows retain first gain.
    p = (np.maximum(0, w) + 1e-6) * (a > 0)
    p /= np.maximum(1e-12, p.sum(1))[:, None]
    y = first + (p * reply).sum(1)
    if not len(first):
        return [0.0] * 5
    collision = p.sum(0) / len(first)
    return [
        float(v)
        for v in np.round(
            [
                y.max(),
                y.mean(),
                y.std(),
                collision @ collision,
                np.mean(
                    np.sum(p * np.square(reply - (p * reply).sum(1)[:, None]), axis=1)
                ),
            ],
            8,
        )
    ]


def binary(t):
    return isinstance(t, str) or len(t) == 2 and all(binary(child) for child in t)


def describe(graph, tree):
    edges = graph.moves(tree)
    rows = sorted(edges)
    nexts = [graph.moves(edges[k][1]) for k in rows]
    labels = sorted(set().union(*nexts))
    first = np.array([edges[k][0] for k in rows], float)
    a = np.zeros((len(rows), len(labels)))
    reply = np.zeros_like(a)
    for i, menu in enumerate(nexts):
        for j, k in enumerate(labels):
            if k not in menu:
                continue
            gain, t = menu[k]
            third = graph.moves(t)
            a[i, j] = gain
            reply[i, j] = gain + max((v[0] for v in third.values()), default=0)
    pair = (first + a.max(axis=1, initial=0)).max(initial=0)
    triple = (first + reply.max(axis=1, initial=0)).max(initial=0)
    common = [
        len(first),
        len(labels),
        int((a > 0).sum()),
        int(first.max(initial=0)),
        int(pair),
        int(triple),
    ]
    out = {}
    for m, w in zip(GEOMETRY, operator(a), strict=True):
        z = evaluate(w, first, reply, a)
        require(z[0] <= triple + 1e-6, "illegal continuation")
        out[m] = common + z
    return out


class Screen:
    def __init__(self, x, base):
        self.graph = Landscape(x)
        self.base = base
        self.cache = {}

    def features(self, t):
        if t not in self.cache:
            self.cache[t] = describe(self.graph, t)
        return self.cache[t]

    def difference(self, t):
        if not binary(self.base) or not binary(t):
            return None
        new = clades(t) - clades(self.base)
        l = self.features(self.base)
        r = self.features(t)
        return {
            m: [
                len(new),
                sum(map(len, new)),
                *[round(float(a - b), 8) for a, b in zip(r[m], l[m], strict=True)],
            ]
            for m in GEOMETRY
        }
