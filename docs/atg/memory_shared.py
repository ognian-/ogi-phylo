"""Prefix-only response models shared by grammar proposals and certificate actions.

Y contains observed responses, never held suffix outcomes. Forecasts are for
selection only. They do not prove a bound or validate a derivation.
"""

import numpy as np

MODES = ("direct", "normalized", "spectral", "residual", "shuffle")
SEED = 73401


def history_features(signed, observed=None, *, tolerance=1e-10):
    """Summarize chronological signed margins without treating missing as tight.

    A row is one action. Columns are successive previous states. Transitions
    cross only pairs of jointly observed adjacent states. Positive denotes
    strict demand, zero a tight response and negative slack.
    """
    s = np.asarray(signed, dtype=float)
    if s.ndim != 2 or s.shape[1] == 0 or tolerance < 0 or not np.isfinite(tolerance):
        raise ValueError("expected nonempty history columns and a finite tolerance")
    seen = (
        np.ones_like(s, dtype=bool)
        if observed is None
        else np.asarray(observed, dtype=bool)
    )
    if seen.shape != s.shape or not np.isfinite(s[seen]).all():
        raise ValueError("invalid observed margins")
    s = np.where(seen, s, 0.0)
    n = np.maximum(1, seen.sum(axis=1))
    edges = seen[:, :-1] & seen[:, 1:]
    total = np.maximum(1, edges.sum(axis=1))
    hit = s > tolerance
    tight = seen & (abs(s) <= tolerance)

    def rate(test):
        return (edges * test).sum(axis=1) / total

    return np.column_stack(
        (
            seen.mean(axis=1),
            s.sum(axis=1) / n,
            np.maximum(s, 0).sum(axis=1) / n,
            hit.sum(axis=1) / n,
            tight.sum(axis=1) / n,
            s[:, -1],
            seen[:, -1],
            rate(~hit[:, :-1] & hit[:, 1:]),
            rate(hit[:, :-1] & ~hit[:, 1:]),
            rate(tight[:, :-1] & hit[:, 1:]),
            rate((s[:, :-1] < -tolerance) & hit[:, 1:]),
            rate(abs(np.diff(s, axis=1))),
            rate(np.diff(s, axis=1)),
        )
    )


def _weights(n, weights, groups):
    w = np.ones(n) if weights is None else np.array(weights, dtype=float, copy=True)
    if w.shape != (n,) or not np.isfinite(w).all() or np.any(w < 0) or not w.sum() > 0:
        raise ValueError("expected finite nonnegative training weights")
    labels = None
    if groups is not None:
        if np.asarray(groups).shape != (n,):
            raise ValueError("expected one group per training action")
        _, labels = np.unique(groups, return_inverse=True)
        totals = np.bincount(labels, weights=w)
        w /= np.where(totals > 0, totals, 1.0)[labels]
    return w / w.sum(), labels


def _normalized(raw, z, n, w):
    # Unsigned incidence channels distinguish a feature above or below
    # its training mean. A third channel preserves its physical zero set.
    channels = [np.maximum(z, 0), np.maximum(-z, 0), (raw == 0).astype(float)]
    if z.shape[1] > 24:
        # Keep the three polarities apart even for very wide inputs.
        codes = np.random.default_rng(SEED).integers(0, 24, z.shape[1])
        fold = np.eye(24)[codes]
        channels = [c @ fold for c in channels]
    a = np.column_stack(channels)
    degree = w @ a[:n]
    # The ridge on the column degree avoids extrapolation from unseen rights.
    row = np.maximum(1.0, a.sum(axis=1))
    return a / np.sqrt(row[:, None] * (degree + 1 / max(1, n)))


def _pairs(z):
    """Exact signed off-diagonal products when small, else 24 fixed probes."""
    d = z.shape[1]
    if d <= 7:
        i, j = np.triu_indices(d, 1)
        return z[:, i] * z[:, j]
    signs = np.random.default_rng(SEED + 1).choice([-1.0, 1.0], size=(d, 24))
    # (x.s)^2 minus its diagonal is twice the signed pair sum.
    return ((z @ signs) ** 2 - (z * z).sum(axis=1, keepdims=True)) / np.sqrt(
        2 * d * (d - 1)
    )


def _fit(a, y, w, *, spectral=False):
    """Weighted ridge in feature space. The intercept is unpenalized."""
    n = len(w)
    x = a - w @ a[:n]
    center = w @ y
    gram = x[:n].T @ (w[:, None] * x[:n])
    cov = x[:n].T @ (w[:, None] * (y - center))
    ridge = max(1e-10, 0.1 * np.trace(gram) / len(gram))
    if spectral:
        # Filter all singular modes s by s/(s²+ridge), including weak ones.
        eig, vec = np.linalg.eigh(gram)
        coefficient = vec @ ((vec.T @ cov) / (np.maximum(eig, 0) + ridge)[:, None])
    else:
        coefficient = np.linalg.solve(gram + ridge * np.eye(len(gram)), cov)
    return center + x @ coefficient


def _permutation(n, labels, seed):
    rng = np.random.default_rng(seed)
    if labels is None or np.unique(labels).size == n:
        return rng.permutation(n)
    order = np.arange(n)
    for group in np.unique(labels):
        ids = np.flatnonzero(labels == group)
        order[ids] = rng.permutation(ids)
    return order


def scores(
    X,
    Y,
    held,
    mode="spectral",
    seed=SEED,
    *,
    weights=None,
    groups=None,
    feasible=None,
    history=None,
):
    """Return one forecast per held row, in the same response units and rank as Y.

    X and held contain finite features observable before acting. Y may be
    (n,) or (n,k). Groups receive equal total mass. Optional history is a
    pair of signed chronological margins for training and held actions.
    An optional (m,) feasibility mask assigns -inf to illegal actions and
    is intended for maximizing utilities. For costs, mask after negating.
    """
    if mode not in MODES:
        raise ValueError(f"unknown response model {mode}")
    train = np.asarray(X, dtype=float)
    held = np.asarray(held, dtype=float)
    y = np.asarray(Y, dtype=float)
    if (
        train.ndim != 2
        or not all(train.shape)
        or held.ndim != 2
        or held.shape[1] != train.shape[1]
    ):
        raise ValueError("incompatible feature matrices")
    n = len(train)
    flat = y.ndim == 1
    if flat:
        y = y[:, None]
    if y.ndim != 2 or y.shape[0] != n or not y.shape[1]:
        raise ValueError("wrong response shape")
    if history is not None:
        a, b = history
        train = np.column_stack((train, history_features(a)))
        held = np.column_stack((held, history_features(b)))
    if not all(np.isfinite(v).all() for v in (train, held, y)):
        raise ValueError("nonfinite predictors or responses")
    w, labels = _weights(n, weights, groups)
    raw = np.vstack((train, held))
    centered = raw - w @ train
    spread = np.sqrt(w @ (centered[:n] ** 2))
    z = np.clip(centered / np.where(spread > 1e-10, spread, 1.0), -8.0, 8.0)
    z[:, spread <= 1e-10] = 0.0
    if mode == "direct":
        pred = _fit(z, y, w)
    else:
        incidence = _normalized(raw, z, n, w)
        if mode == "normalized":
            pred = _fit(incidence, y, w, spectral=True)
        else:
            lift = np.column_stack((incidence, _pairs(z)))
            if mode == "spectral":
                pred = _fit(lift, y, w, spectral=True)
            else:
                direct = _fit(z, y, w)
                resid = y - direct[:n]
                if mode == "shuffle":
                    resid = resid[_permutation(n, labels, seed)]
                pred = direct + _fit(lift, resid, w, spectral=True)
    out = pred[n:].copy()
    if not np.isfinite(out).all():
        raise FloatingPointError("unstable action prediction")
    if feasible is not None:
        mask = np.asarray(feasible, dtype=bool)
        if mask.shape != (len(out),):
            raise ValueError("wrong action mask")
        out[~mask] = -np.inf
    return out[:, 0] if flat else out
