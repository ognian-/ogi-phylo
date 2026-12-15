"""Cross-fitted reduced-rank regression for signed, multi-horizon gains.

Pass *only* the outer training rows to fit. Split founders and enforce the
forecast-time cutoff, including maturity of all training responses, before
calling this module. Inner folds keep each founder together. They estimate
nuisances within the available training period, not prospective test errors.

The raw linear predictor is intercept + [D, X] @ coef. D contains current
direct signals, X additional proposal and history features. Each row of Y
contains observed signed advantages in their original units. The rank cap
applies only to the extra signal. No predictions are certified scores.
"""

from dataclasses import dataclass
from numbers import Integral, Real

import numpy as np


def _matrix(values, name):
    a = np.asarray(values, dtype=float)
    if a.ndim != 2 or not np.isfinite(a).all():
        raise ValueError(f"{name} must be a finite matrix")
    return a


@dataclass(frozen=True)
class Model:
    n_direct: int
    intercept: np.ndarray
    coef: np.ndarray

    def to_dict(self):
        """Pass the return value to json.dumps with allow_nan=False."""
        return {
            "n_direct": self.n_direct,
            "intercept": self.intercept.tolist(),
            "coef": self.coef.tolist(),
        }


def from_dict(payload):
    """Reconstruct a raw-space predictor without any training observations."""
    d = payload["n_direct"]
    b = np.asarray(payload["intercept"], dtype=float)
    if b.ndim != 1 or not b.size or not np.isfinite(b).all():
        raise ValueError("invalid intercept")
    raw = payload["coef"]
    c = np.empty((0, b.size)) if len(raw) == 0 else _matrix(raw, "coef")
    if not isinstance(d, Integral) or d < 0 or d > c.shape[0] or c.shape[1] != b.size:
        raise ValueError("inconsistent coefficient dimensions")
    return Model(int(d), b, c)


def predict(model, D, X):
    d, x = _matrix(D, "D"), _matrix(X, "X")
    if (
        len(d) != len(x)
        or d.shape[1] != model.n_direct
        or d.shape[1] + x.shape[1] != len(model.coef)
    ):
        raise ValueError("unexpected rows or feature dimensions")
    return model.intercept + np.column_stack((d, x)) @ model.coef


def export_model(model, horizon=-1):
    """Return one signed integer --root-model argument, including 'v1,'.

    The native feature order is 12 direct then 16 additional coordinates.
    Form v = [intercept, slopes] for the chosen horizon. With m=max(abs(v)),
    send q=round_even(1e9*v/m), using all zeros for m=0. Multiplying the
    integer dot product by m/1e9 recovers the predicted gain to within
    m*(1+sum(abs(features)))/(2e9) plus floating-point roundoff. Very small
    predictions can cross the zero threshold. The scale is common to the
    intercept and all slopes, so only a sign decision needs no rescaling.
    """
    b = np.asarray(model.intercept, dtype=float)
    c = _matrix(model.coef, "coef")
    if (
        model.n_direct != 12
        or b.ndim != 1
        or c.shape != (28, b.size)
        or not np.isfinite(b).all()
    ):
        raise ValueError("native export requires 12 direct and 16 additional features")
    if (
        not isinstance(horizon, Integral)
        or isinstance(horizon, bool)
        or not -b.size <= horizon < b.size
    ):
        raise ValueError("invalid horizon")
    v = np.r_[b[horizon], c[:, horizon]]
    m = np.max(np.abs(v))
    q = np.rint(v / m * 1_000_000_000) if m else v
    return "v1," + ",".join(str(int(x)) for x in q)


def _training(D, X, Y, groups, weights, ridge):
    d, x = _matrix(D, "D"), _matrix(X, "X")
    y = np.asarray(Y, dtype=float)
    y = _matrix(y[:, None] if y.ndim == 1 else y, "Y")
    n = len(y)
    groups = list(groups)
    if not n or not y.shape[1] or len(x) != n or len(d) != n or len(groups) != n:
        raise ValueError(
            "expected matching nonempty training rows and response columns"
        )
    if not isinstance(ridge, Real) or not np.isfinite(ridge) or ridge < 0:
        raise ValueError("ridge must be finite and nonnegative")
    w = np.ones(n) if weights is None else np.asarray(weights, dtype=float)
    if (
        w.shape != (n,)
        or not np.isfinite(w).all()
        or np.any(w < 0)
        or not np.any(w > 0)
    ):
        raise ValueError("weights must be finite and nonnegative with positive mass")
    use = w > 0
    return (
        d[use],
        x[use],
        y[use],
        [g for g, v in zip(groups, use, strict=True) if v],
        w[use],
    )


def _folds(groups):
    # Deterministic and invariant to row permutation. Fold counts ignore row
    # multiplicities, labels and weights. IDs are scalar founder identifiers.
    for g in groups:
        if not (
            isinstance(g, (str, bytes)) or (isinstance(g, Real) and np.isfinite(g))
        ):
            raise ValueError("use finite scalar or string founder identifiers")
    founders = sorted(
        set(groups), key=lambda g: (isinstance(g, bytes), isinstance(g, str), g)
    )
    count = min(5, len(founders))
    if count < 2:
        raise ValueError("residual fitting needs at least two positive-weight founders")
    mapping = {g: i % count for i, g in enumerate(founders)}
    return np.array([mapping[g] for g in groups])


def _project(z, rank):
    """Right projection onto the leading response directions of z."""
    _, s, vt = np.linalg.svd(z, full_matrices=False)
    tol = np.finfo(float).eps * max(z.shape) * s[0]
    effective = np.count_nonzero(s > tol)
    if effective <= rank:
        basis = vt[:effective]
        return (z @ basis.T) @ basis
    basis = vt[:rank]
    if s[rank - 1] - s[rank] <= tol:
        # A tie crosses the cutoff. Project the horizon axes into the tied
        # space in input order to avoid arbitrary choices of SVD vectors.
        tied = np.abs(s - s[rank - 1]) <= tol
        fixed = vt[s > s[rank - 1] + tol]
        projector = vt[tied].T @ vt[tied]
        take = rank - len(fixed)
        chosen = []
        for v in projector:
            a = v.copy()
            for u in chosen:
                a -= u @ a * u
            norm = np.linalg.norm(a)
            if norm > np.sqrt(np.finfo(float).eps):
                chosen.append(a / norm)
                if len(chosen) == take:
                    break
        if len(chosen) != take:
            raise ArithmeticError("could not resolve tied singular directions")
        basis = np.vstack((fixed, chosen))
    return (z @ basis.T) @ basis


def _ridge(a, y, w, ridge, rank=None, reference=None):
    """Weighted mean squared loss + ridge times squared standardized slopes.

    For centered, scaled predictors Z and centered responses R, let
    sqrt(W) Z = U S V'. Whiten the cross-moment with (Z' W Z + ridge I)
    before truncation, then undo whitening. This solves reduced-rank ridge
    without forming normal equations. An unpenalized intercept is fitted.
    """
    w = w / w.max()
    w = w / w.sum()
    mean = w @ a
    target = w @ y
    coef = np.zeros((a.shape[1], y.shape[1]))
    delta = a - mean
    scale = np.linalg.norm(np.sqrt(w)[:, None] * delta, axis=0)
    # Exact predictions of a nuisance model can leave roundoff-sized
    # residuals. Do not divide them by their tiny standard deviations.
    ref = a if reference is None else reference
    floor = np.finfo(float).eps * max(a.shape) * np.max(np.abs(ref), axis=0)
    active = scale > floor
    if not active.any():
        return target, coef
    z = np.sqrt(w)[:, None] * (delta[:, active] / scale[active])
    r = np.sqrt(w)[:, None] * (y - target)
    u, s, vt = np.linalg.svd(z, full_matrices=False)
    keep = s > np.finfo(float).eps * max(z.shape) * s[0]
    s = s[keep]
    inv = 1 / np.sqrt(s * s + ridge)
    cross = (s * inv)[:, None] * (u[:, keep].T @ r)
    if rank is not None and rank < min(cross.shape):
        cross = _project(cross, rank)
    coef[active] = (vt[keep].T @ (inv[:, None] * cross)) / scale[active, None]
    return target - mean @ coef, coef


def _crossfit(d, target, groups, w, ridge):
    folds = _folds(groups)
    residual = np.empty_like(target)
    for i in np.unique(folds):
        test = folds == i
        train = ~test
        bias, coef = _ridge(d[train], target[train], w[train], ridge)
        residual[test] = target[test] - (bias + d[test] @ coef)
    return residual


def fit(D, X, Y, groups, *, weights=None, rank=2, ridge=0.1):
    """Fit the direct model plus an out-of-fold residual correction.

    rank=0 uses D only, rank=None keeps all residual dimensions. Weights
    represent relative exposure. Zero-weight rows are ignored. The same
    ridge penalty is used for both nuisance regressions and the correction.
    """
    if rank is not None and (not isinstance(rank, Integral) or rank < 0):
        raise ValueError("rank must be a nonnegative integer or None")
    d, x, y, g, w = _training(D, X, Y, groups, weights, ridge)
    if rank == 0 or not x.shape[1]:
        b, c = _ridge(d, y, w, ridge)
        return Model(d.shape[1], b, np.vstack((c, np.zeros((x.shape[1], y.shape[1])))))
    h = y.shape[1]
    target = np.column_stack((y, x))
    res = _crossfit(d, target, g, w, ridge)
    _, extra = _ridge(res[:, h:], res[:, :h], w, ridge, rank, reference=x)
    # Refit both nuisances on all training founders. Their intercepts
    # already calibrate the weighted training mean. Do not add a second
    # intercept from the artificially held-out folds.
    b, c = _ridge(d, target, w, ridge)
    intercept = b[:h] - b[h:] @ extra
    direct = c[:, :h] - c[:, h:] @ extra
    return Model(d.shape[1], intercept, np.vstack((direct, extra)))


def fit_ridge(D, X, Y, groups, *, weights=None, ridge=0.1):
    """Single ordinary ridge control on the complete [D,X] design."""
    d, x, y, _, w = _training(D, X, Y, groups, weights, ridge)
    b, c = _ridge(np.column_stack((d, x)), y, w, ridge)
    return Model(d.shape[1], b, c)
