"""Directed transfer over physically realizable two- and three-NNI prefixes."""

from hashlib import sha256

import numpy as np
from construct_spectral_graph import Landscape
from frontier_actions import require

MODELS = ("clock", "direct", "raw", "spectral", "shuffle")


def select(edges):
    order = sorted(edges, key=lambda k: (-edges[k][0], k))
    band = [k for k in order if edges[k][0] >= edges[order[0]][0] - 3]
    outside = order[len(band) :]
    # One near miss and one farthest miss, resolved by named split order.
    return band, list(dict.fromkeys(outside[:1] + outside[-1:]))


def incidence(matrix):
    """Directed, rectangular transfer. Singular-value filtering keeps both bases."""
    den = np.sqrt(
        np.maximum(1, matrix.sum(1))[:, None] * np.maximum(1, matrix.sum(0))[None, :]
    )
    raw = matrix / den
    u, s, vt = np.linalg.svd(raw, full_matrices=False)
    spec = (u * (2 * s / (1 + s * s))) @ vt
    seed = int.from_bytes(sha256(matrix.astype("<i8").tobytes()).digest()[:8], "big")
    shuffled = spec[np.random.default_rng(seed).permutation(len(spec))]
    return raw, spec, shuffled


def message(weights, prices, legal, gains):
    # Project back to true arcs before evaluating any child. Every scanned
    # reply is legal in this parent. A tiny uniform mass protects empty shuffles.
    support = np.maximum(weights, 0) * legal + 1e-6 * legal
    z = (support * prices).sum(1) / np.maximum(support.sum(1), 1e-12)
    total = gains + z
    return [
        round(float(total.max(initial=0)), 8),
        round(float(total.sum() / max(1, len(total))), 8),
    ]


def clades(t):
    out = set()

    def visit(a):
        if isinstance(a, str):
            return frozenset((a,))
        u = frozenset().union(*map(visit, a))
        out.add(u)
        return u

    visit(t)
    return out


def describe(x, initial, current):
    graph = Landscape(x)
    edges = graph.moves(current)
    band, extra = select(edges)
    rows = band + extra
    gains = np.array([edges[k][0] for k in rows], float)
    successors = [graph.moves(edges[k][1]) for k in rows]
    labels = sorted(set().union(*successors))
    a = np.zeros((len(rows), len(labels)))
    reply = np.zeros_like(a)
    for i, menu in enumerate(successors):
        # Budget two additional child scans per retained first choice.
        selected = sorted(menu, key=lambda k: (-menu[k][0], k))[:2]
        for j, k in enumerate(labels):
            if k not in menu:
                continue
            gain, t = menu[k]
            a[i, j] = gain
            third = graph.moves(t) if k in selected else {}
            reply[i, j] = gain + max((v[0] for v in third.values()), default=0)
    legal = a > 0
    controls = (np.ones_like(a), *incidence(a))
    messages = {
        m: message(op, reply, legal, gains)
        for m, op in zip(MODELS[1:], controls, strict=True)
    }
    pair = gains + a.max(axis=1, initial=0)
    three = gains + reply.max(axis=1, initial=0)

    # Exhaustive scan is an audit only. Removed edges never enter predictors.
    def optimum(k):
        gain, t = edges[k]
        return gain + max((v[0] for v in graph.moves(t).values()), default=0)

    exact = max(map(optimum, edges), default=0)
    added = clades(current) - clades(initial)
    direct = [
        len(added),
        graph.score(initial) - graph.score(current),
        len(edges),
        len(rows),
        len(labels),
        int(legal.sum()),
        int(gains.max(initial=0)),
        int(pair.max(initial=0)),
        int(three.max(initial=0)),
    ]
    audit = {
        "new_clades": len(added),
        "first": len(edges),
        "band": len(band),
        "probe": len(extra),
        "scans": len(rows),
        "third_scans": sum(min(2, len(m)) for m in successors),
        "band_pair": int(pair[: len(band)].max(initial=0)),
        "probe_pair": direct[-2],
        "best3": direct[-1],
        "exact_pair": exact,
    }
    require(exact >= direct[-2] >= audit["band_pair"], "invalid scan ordering")
    return {"clock": [], **{k: direct + v for k, v in messages.items()}}, audit
