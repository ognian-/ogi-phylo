"""Steer two-projection menus with and without repeated historical responses."""

import argparse
import time
from pathlib import Path

import numpy as np
from active_parity import restore
from alternatives_dual import save
from bundles_integer import assess
from construct_records_bank import Bank, decode
from foundry_face import require
from preserve_branch import pay
from scipy import sparse
from scipy.optimize import linprog


def quotient(gaps, order):
    """Collapse equal positive deficit *vectors*, retaining multiple distinct inequalities for replay."""
    q = np.maximum(gaps[order], 0)
    _, indices, count = np.unique(q, axis=0, return_index=True, return_counts=True)
    mask = np.zeros(len(order), dtype=bool)
    mask[indices] = True
    return order[mask], count


def minimax(M):
    """Zero-sum historical response game, dropping uniformly uncuttable columns only."""
    active = M.max(axis=0) > 0
    if not np.any(active):
        return np.zeros(len(M)), 0.0
    A = M[:, active].astype(float)
    fit = linprog(
        np.r_[np.zeros(len(A)), -1],
        A_ub=np.c_[-A.T, np.ones(A.shape[1])],
        b_ub=np.zeros(A.shape[1]),
        A_eq=np.r_[np.ones(len(A)), 0][None, :],
        b_eq=[1],
        bounds=(0, None),
        method="highs-ds",
    )
    require(
        fit.success and min(fit.x[:-1] @ A) >= fit.x[-1] - 1e-8, "minimax diagnostic"
    )
    return fit.x[:-1], float(fit.x[-1])


def spectral(matrix, gaps, rank=32):
    """Paid support diversity. Whitening the residual site-incidence Gram prevents common rows from dominating."""
    A = matrix.toarray().astype(float)
    H = np.column_stack([np.ones(len(A)), gaps])
    A -= H @ np.linalg.lstsq(H, A, rcond=1e-9)[0]
    values, V = np.linalg.eigh(A.T @ A)
    v = values[-rank:]
    return (A @ V[:, -rank:]) / np.sqrt(
        np.maximum(v, 0) + max(1e-8, float(values[-1]) * 0.01)
    )


def select(rows, gaps, lp, k):
    t = time.process_time()
    eligible = np.flatnonzero(lp > 1e-7)
    order = eligible[np.argsort(-lp[eligible], kind="stable")]
    first, counts = quotient(gaps, order)
    require(k <= len(order), "candidates")

    def cover(s):
        return np.maximum(gaps[s], 0).astype(float)

    controls = {"direct": order[:k]}
    collapsed = np.r_[first, order[~np.isin(order, first)]]
    controls["distinct"] = collapsed[:k]
    M = cover(first)
    weights, value = minimax(M)
    picked = first[np.flatnonzero(weights > 1e-8)]
    picked = picked[np.argsort(-weights[weights > 1e-8], kind="stable")]
    # Continue after minimax support with smooth worst-covered-first greedy updates.
    ids = list(picked[:k])
    total = cover(ids).sum(axis=0) if ids else np.zeros(gaps.shape[1])
    C = cover(collapsed)
    while len(ids) < k:
        d = np.exp(-np.minimum(40, total))
        score = C @ d / max(d.sum(), 1e-12) + lp[collapsed] * 0.1
        score[np.isin(collapsed, ids)] = -np.inf
        i = int(collapsed[np.argmax(score)])
        ids.append(i)
        total += np.maximum(gaps[i], 0)
    controls["minimax"] = np.array(ids)
    Z = spectral(rows[order, :667], lp[order])
    controls["spectral"] = pivot(Z, lp, order, k)
    stats = {
        "eligible": len(order),
        "responses": len(first),
        "largest": int(max(counts)),
        "game_value": value,
        "game_support": len(picked),
        "cpu": time.process_time() - t,
    }
    return controls, stats


def pivot(Z, lp, order, k):
    P = Z @ np.eye(Z.shape[1])
    bonus = np.sum(P * Z, axis=1)
    sub = []
    scale = 500
    for _ in range(k):
        score = np.log1p(scale * np.maximum(0, bonus)) * lp[order]
        score[sub] = -np.inf
        j = int(np.argmax(score))
        sub.append(j)
        d = P @ Z[j]
        e = (1 / scale) + d[j]
        bonus -= d**2 / e
        P -= d[:, None] * (P[j] / e)
    return order[sub]


def variants(rows, lp, k):
    t = time.process_time()
    eligible = np.flatnonzero(lp > 1e-7)
    order = eligible[np.argsort(-lp[eligible], kind="stable")]
    Z = spectral(rows[order, :667], lp[order])
    controls = {}
    for seed in (452, 453, 454):
        controls["null" + str(seed)] = pivot(
            np.random.default_rng(seed).permutation(Z), lp, order, k
        )
    M = rows[order, :667].astype(float)
    used = np.ones(M.shape[1])
    chosen = []
    for j in range(k):
        novel = (M @ (1 / used)) * lp[order]
        novel[chosen] = -np.inf
        pick = np.argmax(novel)
        chosen.append(pick)
        used += M[pick].toarray()[0]
    controls["harmonic"] = order[chosen]
    return controls, {"cpu": time.process_time() - t}


def grade(f, folder, budgets, comparison=False):
    begin = time.process_time()
    old = np.load(folder / "anchor-round.npz")
    d = np.load(f / "joined.npz")
    n = len(old["B"])
    A = sparse.load_npz(f / "joined.csr.npz")
    B = d["B"]
    require(np.array_equal(old["B"], B[:n]), "old rows")
    pts = np.load(f / "base.npz")["points"]
    M = A[n:]
    gaps = B[n:, None] - M @ pts.T
    slack = B[n:] - M @ old["x"]
    label = "sensitivity-" if comparison else ""
    control, summary = (
        variants(M, slack, max(budgets))
        if comparison
        else select(M, gaps, slack, max(budgets))
    )
    save(
        f / (label + "nominations.json"),
        {"summary": summary, "order": {k: v.tolist() for k, v in control.items()}},
    )
    print(summary, flush=True)
    hold = np.vstack(
        [
            decode(p.read_bytes(), b"POINTS2")
            for p in (f / "public.point", f.parent / "branch/panchor.point")
        ]
    )
    bank = Bank(667, 375, A[:n], B[:n], {})
    require(np.all(bank.verify(hold) == 625), "old replacement validity")
    unseen = B[n:, None] - M @ hold.T
    reports = []
    for arm, rank in control.items():
        for k in budgets:
            if arm in ("null453", "null454") and k != 32:
                continue
            start = time.process_time()
            picked = rank[:k]
            hits = np.maximum(gaps[picked], 0)
            b = Bank(
                667,
                375,
                sparse.vstack((bank.rows, M[picked]), format="csr"),
                np.r_[bank.rhs, B[n + picked]],
                {},
            )
            active = np.r_[old["active"][old["y"] > 1e-9], np.arange(n, n + k)]
            v, _x, y, act = restore(b, b.rows, b.rhs, active)
            certificate = assess(b, int(v - 1e-6), pay(act, y))[0]
            info = {
                "policy": arm,
                "k": k,
                "distinct": len(np.unique(hits, axis=0)),
                "coverage": int(np.sum(hits.max(axis=0) > 0)),
                "worst": int(hits.sum(axis=0).min()),
                "fresh": (unseen[picked] > 0).sum(axis=0).tolist(),
                "lp": float(v),
                "paid": int(sum((act >= n) & (y > 1e-9))),
                "dual": certificate,
                "cpu": time.process_time() - start,
            }
            reports.append(info)
            print(info, flush=True)
            save(
                f / (label + "grade.json"),
                {
                    "summary": summary,
                    "cpu": time.process_time() - begin,
                    "experiments": reports,
                },
            )


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("folder", type=Path)
    p.add_argument("growth", type=Path)
    p.add_argument("--budgets", type=int, nargs="+", default=[8, 32, 128])
    p.add_argument("--sensitivity", action="store_true")
    a = p.parse_args()
    grade(a.folder, a.growth, a.budgets, a.sensitivity)
