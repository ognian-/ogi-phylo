"""Reprice every retained menu and separate a minimax game on the old LP face."""

import argparse
import json
import time
from pathlib import Path

import numpy as np
from active_parity_project import incidence
from alternatives_dual import save
from alternatives_dual_data import load, old
from alternatives_dual_grade import freeze
from alternatives_dual_menu import gaps, menu, read
from bundles_cap import add, setup, solve
from foundry_face import require
from scipy.sparse import csr_matrix, hstack


def fit(b, warm, offers, cap=None):
    t = time.process_time()
    c = (np.arange(b.columns) < b.sites).astype(float)
    a = incidence(list(offers), b.columns)
    charges = np.array(list(offers.values()), np.float64)
    h = setup(np.r_[c * 0, 1] if cap else c)
    if cap:
        add(h, csr_matrix(np.r_[-c, 0][None, :]), np.array([b.base - cap]))
        add(h, hstack([a, np.ones((len(offers), 1))], format="csr"), charges)
    else:
        add(h, a, charges)
    loaded = []
    pivots = 0
    batch = warm
    for step in range(160):
        use = b.rows[batch]
        if cap:
            use = hstack([use, np.zeros((len(batch), 1))], format="csr")
        add(h, use, b.rhs[batch])
        loaded.extend(batch)
        x, m, it = solve(h)
        pivots += it
        v = x[:-1] if cap else x
        delta = b.rhs - b.rows @ v
        bad = np.flatnonzero(delta > 2e-6)
        if not len(bad):
            break
        batch = bad[np.argsort(-delta[bad], kind="stable")[:256]]
    else:
        raise ValueError("bank did not separate")
    lag = m[0] if cap else 1.0
    margin = x[-1] if cap else 0.0
    weights = m[1:] if cap else m
    w = weights[: len(offers)]
    y = weights[len(offers) :]
    value = float(c @ v + b.base)
    require(
        min(x) > -2e-6
        and min(m) > -2e-6
        and max(charges - a @ v - margin, default=0) <= 2e-6,
        "primal feasibility",
    )
    require(
        np.max(b.rows[loaded].T @ y + a.T @ w - c * lag) < 2e-6
        and (not cap or (value <= cap + 2e-6 and w.sum() <= 1 + 2e-6)),
        "dual feasibility",
    )
    paid = y @ b.rhs[loaded] + w @ charges
    require(
        abs((paid - (cap - b.base) * lag - margin) if cap else (paid + b.base - value))
        < 2e-6,
        "gap",
    )
    active = np.flatnonzero(w > 1e-10)
    report = {
        "LP": value,
        "margin": float(margin),
        "multiplier": float(lag),
        "positive": len(active),
        "slots": len(offers),
        "cpu": time.process_time() - t,
        "pivots": pivots,
        "rows": len(loaded),
        "scans": step + 1,
    }
    if cap and lag > 1e-8:
        report["predicted"] = float(cap + margin / lag)
    return report, active


def run(root, folder):
    start = time.process_time()
    pin = freeze(folder)
    b = load(folder)
    warm = np.load(old(root) / "growth/pair0-round.npz")["active"]
    pre = read(folder / "union.json")
    orders = json.loads((folder / "orders.json").read_text())
    menu64 = {label: menu(r) for label, r in orders.items()}
    new = {k: dict(list(m.items())[:4]) for k, m in menu64.items()}
    menus = {
        "empty": {},
        "nominees": pre,
        "prefix4": new["direct"],
        "shuffle4": new["shuffle"],
        **menu64,
    }
    cost = b.base + np.load(folder / "state.npz")["x"][: b.sites].sum()
    pts = np.load(folder / "checked.npy")
    out = {"pin": pin, "old": float(cost)}
    for label, m in [("minimum", pre), *menus.items()]:
        result, active = fit(b, warm, m, cost + 1e-7 if label == "minimum" else None)
        chosen = dict(list(m.items())[j] for j in active)
        if label == "minimum":
            save(folder / "face.json", list(chosen.items()))
            verify, _ = fit(b, warm, chosen)
            result["refit"] = verify
        if chosen:
            result["surviving"] = np.flatnonzero(
                (gaps(chosen, pts) <= 0).all(axis=0)
            ).tolist()
        print(label, result, flush=True)
        out[label] = result
        out["cpu"] = time.process_time() - start
        save(folder / "lp.json", out)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("folder", type=Path)
    p.add_argument("--root", type=Path, default=Path("../ogi-phylo-results"))
    a = p.parse_args()
    run(a.root, a.folder)
