"""Threshold minimax via complete separation, hard-support and target controls."""

import argparse
import json
import math
import time
from pathlib import Path

import numpy as np
from bundles_cap_pool import CASES, task
from foundry_face import require
from scipy.optimize._highspy._core import _Highs
from scipy.sparse import csr_matrix, hstack

TOL = 1e-7
CHECK = 3e-6
BUDGET_EPS = 1e-7


def next_target(value):
    return math.ceil(value - TOL)


def setup(c):
    h = _Highs()
    for k, v in [
        ("output_flag", False),
        ("threads", 1),
        ("time_limit", 180.0),
        ("solver", "simplex"),
        ("presolve", "off"),
    ]:
        h.setOptionValue(k, v)
    n = len(c)
    h.addCols(n, c, np.zeros(n), np.full(n, np.inf), 0, [], [], [])
    return h


def add(h, A, b):
    if len(b):
        h.addRows(
            len(b), b, np.full(len(b), np.inf), A.nnz, A.indptr, A.indices, A.data
        )


def solve(h):
    h.run()
    require(int(h.getModelStatus()) == 7, str(h.getModelStatus()))
    sol = h.getSolution()
    return (
        np.array(sol.col_value),
        np.array(sol.row_dual),
        int(h.getInfo().simplex_iteration_count),
    )


def validate(g, active, pool, cap, z, m, k, t):
    # Check every original column, even when solving with representatives.
    multiplier = k if cap is not None else 1.0
    require(
        min(z) >= -CHECK and min(m) >= -CHECK and k >= -CHECK and t >= -CHECK,
        "negative variable",
    )
    budget = np.arange(g.bank.columns) < g.bank.sites
    residual = g.b - g.bank.rows @ z
    cost = g.bank.base + sum(z[: g.bank.sites])
    require(
        max(residual[active], default=0) <= CHECK
        and np.all(residual[pool] - g.scale[pool] * t <= CHECK),
        "missed constraint",
    )
    require(max(g.bank.rows.T @ m - budget * multiplier) <= CHECK, "dual column")
    if cap is not None:
        require(cost <= cap + CHECK and g.scale[pool] @ m[pool] <= 1 + CHECK, "cap")
        gap = g.b @ m - (cap - g.bank.base) * k - t
    else:
        gap = g.b @ m + g.bank.base - cost
    require(abs(gap) <= CHECK, "objective check")


def price(g, active, pool, cap=None, batch=256):
    """Cold start every arm. Add omitted hard or softened rows until feasible."""
    active, pool = g.index(active), g.index(pool)
    require(batch > 0 and not len(np.intersect1d(active, pool)), "invalid pricing menu")
    t0 = time.process_time()
    soft = cap is not None
    h = setup(np.r_[g.c * 0.0, 1.0] if soft else g.c)
    if soft:
        cap = float(cap) + BUDGET_EPS
        add(h, csr_matrix(np.r_[-g.c, 0][None, :]), np.array([g.bank.base - cap]))
        add(
            h,
            hstack([g.a[active], np.zeros((len(active), 1))], format="csr"),
            g.b[active],
        )
    else:
        add(h, g.a[active], g.b[active])
    loaded = np.zeros(len(g.b), bool)
    loaded[active] = True
    order = [active]
    pivots = scans = 0
    while True:
        x, y, it = solve(h)
        pivots += it
        scans += 1
        lag = float(y[0]) if soft else 0.0
        t = float(x[-1]) if soft else 0.0
        z = g.expand(x[:-1] if soft else x)
        residual = (g.b - g.bank.rows @ z) - t * g.scale
        bad = pool[(residual[pool] > TOL) & (~loaded[pool])]
        if not len(bad):
            break
        ids = bad[np.argsort(-residual[bad] / g.scale[bad], kind="stable")[:batch]]
        A = g.a[ids]
        if soft:
            A = hstack([A, g.scale[ids, None]], format="csr")
        add(h, A, g.b[ids])
        loaded[ids] = True
        order.append(ids)
    m = np.zeros(len(g.b))
    m[np.concatenate(order)] = y[1:] if soft else y
    validate(g, active, pool, cap, z, m, lag, t)
    if soft and t <= TOL:
        new = pool[:0]
    else:
        new = pool[m[pool] > 1e-10]
    value = g.bank.base + float(sum(z[: g.bank.sites]))
    forecast = value if not soft else None
    if soft and t > TOL:
        require(lag > 1e-12 and len(new), "positive margin without binding support")
        forecast = cap + t / lag
    report = {
        "cap": cap,
        "margin": t,
        "lag": lag,
        "forecast": forecast,
        "objective": value,
        "new": new.tolist(),
        "active_payments": int(sum(m[active] > 1e-10)),
        "pivots": pivots,
        "scans": scans,
        "loaded": int(sum(loaded)),
        "cpu": time.process_time() - t0,
    }
    return report, z, m


def backoff(start, cap, depth=8):
    yield cap
    if abs(cap - start) <= TOL:
        return
    for i in range(1, depth + 1):
        cand = start + (cap - start) * 2 ** (-i)
        if cand <= start + TOL:
            break
        yield cand
    yield start


def run(g, active, folder, case, pin, setup_cpu):
    pool = np.setdiff1d(g.ids, active)
    initial, x, mass = price(g, active, [])
    value = initial["objective"]
    target = next_target(value)
    print(case, "initial", value, len(active), "target", target, flush=True)
    np.savez_compressed(folder / "start.npz", active=active, x=x, mass=mass)
    deficit = (g.b - g.bank.rows @ x) / g.scale
    log = {
        "case": case,
        "sha": pin,
        "setup": setup_cpu,
        "initial": initial,
        "target": target,
        "pool": len(pool),
        "violations": int(sum(deficit[pool] > TOL)),
        "probes": [],
    }

    def record(label, cap=None):
        info, z, m = price(g, active, pool, cap)
        new = np.array(info["new"], dtype=np.int64)
        available = np.union1d(active, new)
        info.update(label=label, invisible=new[deficit[new] <= TOL].tolist())
        if len(new):
            fit, charged, hard = price(g, available, [])
            info.update(
                after=fit["objective"],
                refit=fit["cpu"],
                paid=new[hard[new] > 1e-10].tolist(),
            )
            require(
                fit["objective"] + CHECK >= info["forecast"]
                and (
                    cap is not None or abs(fit["objective"] - info["forecast"]) <= CHECK
                ),
                "unsupported forecast",
            )
            np.savez_compressed(
                folder / (label + ".npz"),
                z=z,
                m=m,
                active=available,
                x=charged,
                mass=hard,
            )
        else:
            info.update(after=value, refit=0.0, paid=[])
            np.savez_compressed(folder / (label + ".npz"), z=z, m=m)
        log["probes"].append(info)
        (folder / "pricing.json").write_text(json.dumps(log, indent=2) + "\n")
        print(
            case,
            label,
            len(new),
            info["after"],
            info["forecast"],
            round(info["cpu"], 2),
            flush=True,
        )
        return bool(len(new))

    record("hard")
    record("old", value)
    if abs(target - value) > TOL:
        for i, k in enumerate(backoff(value, target)):
            if k <= value + TOL:
                break
            if record("target" if not i else f"backoff{i}", k):
                break
    return log


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("out", type=Path)
    cli.add_argument("cases", choices=CASES, nargs="+")
    cli.add_argument("--archive", default=Path("../ogi-phylo-results"), type=Path)
    args = cli.parse_args()
    for case in args.cases:
        folder = args.out / case
        folder.mkdir(parents=True)
        t0 = time.process_time()
        g, active, pin = task(args.archive, case)
        run(g, active, folder, case, pin, time.process_time() - t0)
