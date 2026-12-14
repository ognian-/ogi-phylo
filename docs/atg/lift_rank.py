"""Small-panel H F^T probe, called by implicit_lift.py --rank. Requires NumPy."""

from itertools import combinations

import numpy as np

P = range(12)
TRI = np.array(list(combinations(P, 3)))
PAIRS = np.array(list(combinations(P, 2)))
I, J, K = TRI.T
LOOKUP = {tuple(p): i for i, p in enumerate(PAIRS)}
ROWS = np.array([[LOOKUP[a, b], LOOKUP[a, c], LOOKUP[b, c]] for a, b, c in TRI]).T


def three(M):
    # After truncation average over which of three distinct indices acts alone.
    return (M[ROWS[0], K] + M[ROWS[1], J] + M[ROWS[2], I]) / 3


def lift(F):
    H = F[PAIRS[:, 0]] * F[PAIRS[:, 1]]
    M = H @ F.T
    assert np.allclose(three(M), (F[I] * F[J] * F[K]).sum(axis=1))
    # Verify a production-side calculation without storing H or M.
    gram = F.T @ F
    sq = F * F
    assert np.allclose(M.T @ M, F @ ((gram * gram - sq.T @ sq) / 2) @ F.T)
    u, s, v = np.linalg.svd(M, full_matrices=False)
    keep = (s >= s[1] - 1e-10 * max(1, s[0])) & (s > 1e-12)
    return three(M), three((u[:, keep] * s[keep]) @ v[keep])


def lifted(groups, t):
    # Duplicate choices within one group retain their multiplicity.
    # A repeated entire group cannot change a max across groups.
    h = np.full((4, len(TRI)), -np.inf)
    for g in sorted({tuple(sorted(group)) for group in groups}):
        delta = np.array(g, dtype=float).T
        F = (delta == 0).astype(float) if t == 0 else t**delta
        unit = F / np.cbrt((F**3).sum(axis=1, keepdims=True))
        full, rank = lift(unit)
        centered = F - F.mean(axis=1, keepdims=True)
        fc, rc = lift(centered)
        h = np.maximum(
            h, np.stack((1 - full, 1 - rank, -fc / F.shape[1], -rc / F.shape[1]))
        )
    return h.round(9)


def gain(order, prize, cap):
    # Exact expected gain over uniform ties, up to float arithmetic.
    threshold = sorted(order, reverse=True)[cap - 1]
    hard = order > threshold
    tied = order == threshold
    return prize[hard].sum() + (cap - hard.sum()) * prize[tied].mean()


def rank(name, kind, groups, one, many, target, conditioned):
    ix = (1 << TRI).sum(axis=1)
    pair = np.array(target)[(1 << PAIRS).sum(axis=1)][ROWS]
    bound = np.maximum(pair.max(axis=0), (pair.sum(axis=0) + 1) // 2)
    a = np.array(one)[ix]
    b = np.array(many)[ix]
    controls = {
        "random": np.zeros(len(TRI)),
        "pair": bound,
        "one": a,
        "common": b,
        "pair_sum": pair.sum(axis=0),
        "pair_sum_minus_strongest_pair": pair.sum(axis=0) - pair.max(axis=0),
        "pair_sum_minus_covered": pair.sum(axis=0) - np.maximum(b, bound),
    }
    for key, row in (("coverage", np.maximum(b, bound)), ("largest", pair.max(axis=0))):
        _, ordinal = np.unique(-row, return_inverse=True)
        controls[f"tie_less_{key}"] = controls["pair_sum"] * (len(row) + 1) + ordinal
    for t in (0, 0.5):
        h = lifted(groups, t)
        for key, row in zip(
            ("overlap", "overlap2", "centered", "centered2"), h, strict=True
        ):
            controls[f"{key}@{t}"] = row
            # Integer ranks avoid tiny numerical changes in direct-score ties.
            _, ordinal = np.unique(row, return_inverse=True)
            controls[f"tie_{key}@{t}"] = controls["pair_sum"] * (len(row) + 1) + ordinal
    # The order scripts above include exact pair prices, no exact triple prices.
    prize = np.array(target)[ix] - np.maximum(bound, b)
    assert np.all(prize >= 0)
    for key, order in controls.items():
        scores = [gain(order, prize, cap) for cap in (10, 30, 60)]
        print("rank", name, kind, key, int(prize.sum()), *(f"{x:.6f}" for x in scores))
    joint = np.array(conditioned)[ix]
    prize = np.array(target)[ix] - joint
    assert np.all(prize >= 0)
    controls["pair_sum_minus_joint"] = pair.sum(axis=0) - joint
    for key, order in controls.items():
        scores = [gain(order, prize, cap) for cap in (10, 30, 60)]
        print("joint", name, kind, key, int(prize.sum()), *(f"{x:.6f}" for x in scores))
