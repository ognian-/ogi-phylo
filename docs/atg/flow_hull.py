"""Prefix-only fingerprints on physically admissible sibling products."""

from dataclasses import dataclass

import geo_hull as h
import geo_panel as ep
import numpy as np

NAMES = {
    ("hull", op, read): fields
    for op in ("isotropic", "conditional")
    for read, fields in (
        (
            "exposure",
            (
                "mean_gain",
                "win_share",
                "peak_gain",
                "folded_debt",
                "debt_relief",
                "challenged_wins",
                "tilt_change",
                "spread",
            ),
        ),
        (
            "margin",
            (
                "gap",
                "radius",
                "ties",
                "isolated",
                "onehot_radius",
                "radius_loss",
                "switch",
                "close",
            ),
        ),
    )
}
R = 8
A = len(h.IDS)
BITS = h.BITS.astype(float)


@dataclass
class Panel:
    count: int
    ids: np.ndarray
    folded: np.ndarray
    weights: np.ndarray
    conditional: np.ndarray


def prepare(records):
    """Freeze each physical menu before seeing view vectors or labels."""
    n = len(records)
    weights = np.zeros((n, 3, 2, 8, 2, A))
    conditional = np.empty((n, 3, R, 8))
    legal = []
    outer = []
    for f, record in enumerate(records):
        row, x, prefix, offers = ep.decode(record)
        h.require(
            len(row["stages"]) == 3
            and set(offers) == set(h.ALL)
            and not offers["hold"],
            "menu",
        )
        bank = h.Messages(x)
        for t, stage in enumerate(row["stages"]):
            previous = [prefix[j] for j in stage["input"]]
            hold = h.Menu(previous, bank)
            menus = [h.Menu(previous + offers[k], bank) for k in h.IDS] + [hold]
            cost, _ = h.contexts(bank, previous, hold)
            # Eight deterministic mid-quantiles of ordered distinct parent
            # words. With fewer words a probe can repeat under another tilt.
            chosen = (2 * np.arange(R) + 1) * len(cost) // (2 * R)
            conditional[f, t] = cost[chosen, :, 0] - cost[chosen, :, 1]
            for root in range(2):
                allowed = [m.legal[root] for m in menus]
                legal.extend(allowed)
                outer.extend(m.outer[root][0] for m in menus)
                # Average over distinct newly enabled physical tuples, not
                # aliases or stored labels. A slot absent in this action
                # receives no incidence weight.
                old = np.zeros(256, bool)
                old[hold.legal[root]] = True
                for a, words in enumerate(allowed[:-1]):
                    fresh = words[~old[words]]
                    if len(fresh):
                        p = BITS[fresh].mean(axis=0)
                        weights[f, t, root, :, 0, a] = 1 - p
                        weights[f, t, root, :, 1, a] = p
    width = max(map(len, legal))
    ids = np.full((len(legal), width), -1, dtype=np.int16)
    for i, words in enumerate(legal):
        ids[i, : len(words)] = words
    return Panel(
        n,
        ids.reshape(-1, A + 1, width),
        BITS[np.array(outer)].reshape(-1, A + 1, 2, 8),
        weights.reshape(-1, 16, A),
        np.repeat(conditional.reshape(-1, R, 8), 2, axis=0),
    )


def placement(panel, X):
    X = np.asarray(X, dtype=float)
    h.require(
        X.ndim == 4
        and X.shape[:3] == (panel.count, 3, A)
        and X.shape[-1] > 0
        and np.isfinite(X).all(),
        "input panel",
    )
    G = (X @ X.swapaxes(-1, -2)).reshape(-1, A, A)
    lam, U = np.linalg.eigh(G)
    # A fixed random direction in the symmetric Gram embedding gives a
    # matched Gaussian probe independent of the number of input features.
    sqrtG = (U * np.sqrt(np.maximum(0, lam))[:, None]) @ U.transpose(0, 2, 1)
    pooled = (panel.weights @ np.repeat(sqrtG, 2, axis=0)).reshape(-1, 8, 2, A)
    norm = np.linalg.norm(pooled, axis=-1, keepdims=True)
    typed = np.divide(pooled, norm, out=np.zeros_like(pooled), where=norm > 1e-10)
    delta = typed[:, :, 1] - typed[:, :, 0]
    K = 2 * np.eye(8) + delta @ delta.transpose(0, 2, 1)
    rng = np.random.default_rng(814108)
    one = rng.normal(size=(R, 8, 2))
    base = one[None, :, :, 1] - one[None, :, :, 0]
    tilt = base + rng.normal(size=(R, A)) @ delta.transpose(0, 2, 1)
    return K, tilt, base


def quote(ids, outer, g):
    # The slot-0 constants cancel for within-root support differences.
    words = g @ BITS.T
    scores = np.take_along_axis(words[:, None], ids[:, :, None, :], axis=-1)
    scores = np.where(ids[:, :, None, :] >= 0, scores, -np.inf)
    best = scores.max(axis=-1)
    lo, hi = outer[:, :, 0], outer[:, :, 1]
    relaxed = lo @ g.transpose(0, 2, 1) + (hi - lo) @ np.maximum(0, g).transpose(
        0, 2, 1
    )
    debt = relaxed - best
    gain = best[:, :-1] - best[:, [-1]]
    h.require(gain.min() > -1e-8 and debt.min() > -1e-8, "negative physical gap")
    return gain, debt, scores[:, :-1], best[:, :-1]


def radii(ids, scores, best, K):
    index = np.argmax(scores, axis=-1)
    winner = np.take_along_axis(ids, index, axis=-1)
    other = (ids[:, :, None, :] >= 0) & (ids[:, :, None, :] != winner[..., None])
    slack = np.where(other, best[..., None] - scores, np.inf)
    W = BITS[winner]
    T = BITS[ids]
    WK = W @ K[:, None]
    diag = (T * (T @ K[:, None])).sum(axis=-1)
    squared = (
        (W * WK).sum(axis=-1)[..., None]
        + diag[:, :, None, :]
        - 2 * WK @ T.swapaxes(-1, -2)
    )
    ordinary = 2 * np.bitwise_count(
        (ids[:, :, None, :] ^ winner[..., None]).astype(np.uint8)
    )

    def ratio(den):
        radius = (slack / np.sqrt(np.maximum(1.0, den.astype(float)))).min(axis=-1)
        return np.where(np.isfinite(radius), radius, 0)

    return (
        index,
        ratio(np.ones_like(squared)),
        ratio(squared),
        ratio(ordinary),
        ~other.any(axis=-1),
    )


def block(panel, where, g, reference, K):
    ids = panel.ids[where]
    outer = panel.folded[where]
    gain, debt, scores, best = quote(ids, outer, g)
    orig, _, previous, _ = quote(ids, outer, np.broadcast_to(reference, g.shape))
    challenge = debt[:, [-1]] > 1e-9
    now = debt[:, :-1]
    winner, gap, radius, plain, isolated = radii(ids[:, :-1], scores, best, K)

    def mean(x):
        return x.mean(axis=-1)

    hit = gain > 1e-9
    exposure = np.stack(
        (
            mean(gain),
            mean(hit),
            gain.max(axis=-1),
            mean(now),
            mean(debt[:, [-1]] - now),
            mean(challenge & hit),
            mean(gain - orig),
            gain.std(axis=-1),
        ),
        axis=-1,
    )
    margin = np.stack(
        (
            mean(gap),
            mean(radius),
            mean((gap <= 1e-9) & ~isolated),
            mean(isolated),
            mean(plain),
            mean(plain - radius),
            mean(winner != previous.argmax(axis=-1)),
            mean((radius < 1) & ~isolated),
        ),
        axis=-1,
    )
    return exposure, margin


def readouts(cache, X):
    """Emit the four hull readouts, leaving current/lag handling to the caller."""
    K, tilt, base = placement(cache, X)
    out = {}
    for op in ("isotropic", "conditional"):
        pieces = []
        for i in range(0, len(K), 128):
            s = slice(i, i + 128)
            ref = base if op == "isotropic" else cache.conditional[s]
            g = tilt[s] if op == "isotropic" else tilt[s] + ref
            pieces.append(block(cache, s, g, ref, K[s]))
        for j, read in enumerate(("exposure", "margin")):
            key = ("hull", op, read)
            v = (
                np.concatenate([p[j] for p in pieces])
                .reshape(cache.count, 3, 2, A, -1)
                .mean(axis=2)
            )
            h.require(
                v.shape == (cache.count, 3, A, len(NAMES[key]))
                and np.isfinite(v).all(),
                "invalid hull",
            )
            out[key] = v
    return out
