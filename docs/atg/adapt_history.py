"""Startmat conditional responses with one shared root perturbation through time."""

import hashlib
from collections import defaultdict
from itertools import combinations

import numpy as np
from qualify_joint import require

VARIANTS = ("direct", "raw", "spectral", "shuffle", "snapshot", "marginal")
PERTURBATIONS = (1, 2, 3)


def arms(cur):
    return sorted((a, b) for i, j in cur.strict for a, b in [(i, j), (j, i)])


def slots(cur, pairs):
    groups = defaultdict(list)
    for k, (i, j) in enumerate(pairs):
        groups[i].append(k)
    a, b = [], []
    for rows in groups.values():
        for i, j in combinations(rows, 2):
            a.append(i)
            b.append(j)
    return list(groups.values()), (np.array(a, int), np.array(b, int))


def prices(frame, cur, pairs):
    """Anchor-only, partner-only and joint scores on every root.

    A donor installation is free. Older unknown contacts are masked and must
    not generate observations or changes. Return a mask in current row order.
    """
    lookup = {i: frame.keys.get(cur.edges[i]) for p in pairs for i in p}
    known = {
        i: v is not None or cur.edges[i] in frame.installed for i, v in lookup.items()
    }
    keys = [(lookup[i], lookup[j]) for i, j in pairs]
    out = np.empty((len(keys), len(frame.rows), 3), int)
    for k, r in enumerate(sorted(frame.rows)):
        row = frame.rows[r]
        for x, (a, b) in enumerate(keys):
            u, v = row.get((a,), row[()]), row.get((b,), row[()])
            w = (
                row.get(tuple(sorted((a, b))), row[()])
                if a is not None and b is not None
                else row[()]
            )
            out[x, k] = u, v, min(u, v, w)
    return out, np.array([known[i] and known[j] for i, j in pairs], bool)


def effects(costs):
    hold, partner, both = np.moveaxis(costs, -1, 0)
    return hold - both, np.minimum(hold, partner) - both


def perturb(costs):
    # Discounting a single root by d under both choices preserves
    # min_r cost(r) as an explicit competitor to cost(k) - d.
    adjusted = np.minimum(
        costs.min(1)[:, None, None, :],
        costs[:, :, None, :] - np.array(PERTURBATIONS)[None, None, :, None],
    )
    return effects(adjusted)


def stacked(prefix, pairs):
    """Root/perturbation trajectories and price trajectory controls."""
    cur = prefix[-1]
    roots = sorted(cur.rows)
    obs = np.zeros((len(pairs), len(prefix), len(roots)), bool)
    z = np.zeros((*obs.shape, 3, 4), float)
    for t, frame in enumerate(prefix):
        keys = sorted(frame.rows)
        require(set(keys) <= set(roots), "root disappeared")
        idx = [roots.index(k) for k in keys]
        costs, ok = prices(frame, cur, pairs)
        g, e = perturb(costs)
        obs[:, t, idx] = ok[:, None]
        # The third channel measures local strict improvement before competition
        # across roots. The fourth captures uncertainty of a global hit.
        _, local = effects(costs)
        z[:, t, idx] = (
            np.stack(
                (g, e, np.broadcast_to(local[:, :, None], g.shape), g > 0), axis=-1
            )
            * ok[:, None, None, None]
        )
    require(obs[:, -1].all(), "current option absent")
    g, e = effects(costs.min(1))
    return z, obs, np.stack([g, e], 1)


def shuffle(z, obs):
    """Permute roots with equal exposure by row. Keep whole trajectories intact."""
    out = z.copy()
    for i, x in enumerate(z):
        seed = hashlib.sha256(x.astype("<i8").tobytes() + obs[i].tobytes()).digest()
        rng = np.random.default_rng(int.from_bytes(seed[:8], "big"))
        groups = defaultdict(list)
        for k, bits in enumerate(obs[i].T):
            groups[tuple(bits)].append(k)
        for group in groups.values():
            out[i][:, group] = x[:, rng.permutation(group)]
    return out


def layers(z, obs, last=False):
    """Three response channels, hit uncertainty and signed common changes."""
    if last:
        z, obs = z[:, -1:], obs[:, -1:]
    valid = obs[:, :, :, None, None]
    count = np.maximum(1, obs.sum(2)) * z.shape[3]
    mu = z.sum((2, 3)) / count[:, :, None]
    centered = (z - mu[:, :, None, None, :]) * valid
    d = (z[:, 1:] - z[:, :-1]) * (valid[:, 1:] & valid[:, :-1])
    blocks = []
    for j in range(z.shape[-1]):
        block = centered[..., j].reshape(len(z), -1)
        if d.shape[1]:
            block = np.hstack([block, d[..., j].reshape(len(z), -1)])
        scale = np.sqrt(np.sum(block**2) / len(z))
        blocks.append(block / max(1e-12, scale))
    return blocks


def readouts(blocks, flow, ix, filtered):
    """Evaluate diagonals, influence and overlaps using thin factors."""
    i, j = ix
    act = []
    pair = []
    for x in blocks:
        if filtered:
            # F=X(I+X'X)^-1 X' equals K(I+K)^-1. Avoid action-square storage.
            chol = np.linalg.cholesky(np.eye(x.shape[1]) + x.T @ x)
            x = np.linalg.solve(chol, x.T).T
        diag = np.sum(x * x, axis=1)
        mat = x @ (x.T @ flow)
        act.append(np.column_stack((diag, mat)))
        overlap = np.einsum("ab,ab->a", x[i], x[j])
        pair.append(np.column_stack((overlap, diag[i] + diag[j] - 2 * overlap)))
    return np.round(np.hstack(act), 9), np.round(np.hstack(pair), 9)


def trajectory(z, obs, now):
    """Scalar summaries available to every geometry. Use matched deltas only."""
    active = obs.any(2)
    counts = np.maximum(1, active.sum(1))
    valid = obs[:, 1:] & obs[:, :-1]
    den = np.maximum(1, valid.sum((1, 2)) * z.shape[3])
    fields = [now, active.mean(1)]
    for x in np.moveaxis(z, -1, 0):
        latest = x[:, -1].reshape(len(x), -1)
        avg = x.sum((2, 3)) / (np.maximum(1, obs.sum(2)) * x.shape[3])
        d = (x[:, 1:] - x[:, :-1]) * valid[:, :, :, None]
        fields.extend(
            [
                latest.mean(1),
                latest.std(1),
                latest.max(1),
                avg.sum(1) / counts,
                d.sum((1, 2, 3)) / den,
                np.abs(d).sum((1, 2, 3)) / den,
            ]
        )
    return np.round(np.column_stack(fields), 9)


def shared(x, ix):
    """Mean of the best probe with either a shared or independent root."""
    i, j = ix
    a, b = x[i], x[j]
    same = np.maximum(a, b).mean(1)
    # E[min(U,V)] for independent nonnegative integer U,V via tail probabilities.
    independent = a.mean(1) + b.mean(1)
    for u in range(1, int(x.max()) + 1):
        independent -= (a >= u).mean(1) * (b >= u).mean(1)
    return same, independent


def features(prefix):
    cur = prefix[-1]
    pairs = arms(cur)
    if not pairs:
        return None
    groups, ix = slots(cur, pairs)
    i, j = ix
    z, obs, now = stacked(prefix, pairs)
    scalar = trajectory(z, obs, now)
    gain = z[:, -1, :, :, 0].reshape(len(pairs), -1)
    paid = z[:, -1, :, :, 1].reshape(len(pairs), -1)
    base = np.column_stack(
        (gain.mean(1), paid.mean(1), (gain > 0).mean(1), (paid > 0).mean(1))
    )
    both, independent = shared(gain, ix)
    due, uncoupled = shared(paid, ix)
    coupling = np.column_stack(
        [both, independent, due, uncoupled, np.abs(gain[i] - gain[j]).mean(1)]
    )
    marginal = np.column_stack([now, base, gain.std(1), paid.std(1)])

    def duo(inp):
        return np.hstack(
            (np.minimum(inp[i], inp[j]), np.maximum(inp[i], inp[j]), coupling)
        )

    flow = base[:, :2] - base[:, :2].mean(0)
    flow /= np.maximum(1.0, np.linalg.norm(flow, axis=0))
    outputs = {"marginal": (marginal, duo(marginal)), "direct": (scalar, duo(scalar))}
    for name in ("raw", "spectral", "shuffle", "snapshot"):
        blocks = layers(
            shuffle(z, obs) if name == "shuffle" else z, obs, name == "snapshot"
        )
        a, p = readouts(blocks, flow, ix, name != "raw")
        outputs[name] = (np.hstack([scalar, a]), np.hstack([duo(scalar), p]))
    return {
        "pairs": pairs,
        "groups": groups,
        "ix": ix,
        "base": base,
        "shared": both,
        "independent": independent,
        "now": now,
        "outputs": outputs,
    }


def targets(src, nxt, f):
    out, ok = prices(nxt, src, f["pairs"])
    require(ok.all(), "future unknown")
    g, p = effects(out.min(1))
    require(np.all((g >= p) & (p >= 0)), "negative optional gain")
    return np.column_stack((g, p, g > 0, p > 0))
