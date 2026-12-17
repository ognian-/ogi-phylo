"""Price all singleton additions from the combined positive supports."""

import argparse
import json
import time
from pathlib import Path

import numpy as np
from bundles_cap import TOL, add, price, setup, solve, validate
from bundles_cap_pool import CASES, task
from foundry_face import require


def singles(g, active, pool, base, x0):
    """Reuse the active LP. Remove the last row after each independent refit."""
    h = setup(g.c)
    add(h, g.a[active], g.b[active])
    n = len(active)
    x, _, _ = solve(h)
    require(abs(g.c @ x + g.bank.base - base) < 3e-6, "prefix cost")
    basis = h.getBasis()
    deferred = []
    costs = []
    deficits = (g.b - g.bank.rows @ x0) / g.scale
    for j in pool:
        if deficits[j] <= TOL:
            costs.append(float(base))
            continue
        add(h, g.a[[j]], g.b[[j]])
        x, y, _it = solve(h)
        m = np.zeros(len(g.b))
        m[active] = y[:-1]
        m[j] = y[-1]
        z = g.expand(x)
        validate(g, active, np.array([j]), None, z, m, 0.0, 0.0)
        costs.append(float(g.c @ x + g.bank.base))
        h.deleteRows(1, np.array([n], dtype=np.int32))
        h.setBasis(basis)
        deferred.append(int(j))
    return np.array(costs), deferred


def experiment(folder, g, case, pin):
    t0 = time.process_time()
    start = np.load(folder / "start.npz")
    active = start["active"]
    r = json.loads((folder / "pricing.json").read_text())
    require(r["sha"] == pin and r["case"] == case, "state")
    base = r["initial"]["objective"]
    pool = g.index(sorted({j for t in r["probes"] for j in t["new"]}))
    vals, refit = singles(g, active, pool, base, start["x"])
    direct = pool[vals > base + TOL]
    residual = pool[vals <= base + TOL]
    info = {
        "pin": pin,
        "base": base,
        "pool": pool.tolist(),
        "values": vals.tolist(),
        "refit": refit,
        "singleton_cpu": time.process_time() - t0,
        "direct": direct.tolist(),
        "residual": residual.tolist(),
    }
    print(
        case,
        "singleton",
        len(pool),
        len(refit),
        len(direct),
        len(residual),
        "best",
        max(vals),
        round(info["singleton_cpu"], 2),
        flush=True,
    )
    for name, q in [("direct", direct), ("residual", residual)]:
        summary, z, m = price(g, active, q)
        info[name + "_fit"] = summary
        np.savez_compressed(
            folder / (name + ".npz"), mass=m, x=z, active=np.union1d(active, q)
        )
        print(case, name, summary["objective"], len(summary["new"]), flush=True)
    info["synergy"] = (
        r["probes"][0]["after"]
        - sum(info[k + "_fit"]["objective"] for k in ("direct", "residual"))
        + base
    )
    info["cpu"] = time.process_time() - t0
    (folder / "singles.json").write_text(json.dumps(info, indent=2) + "\n")
    return info


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("out", type=Path)
    cli.add_argument("cases", choices=CASES, nargs="+")
    cli.add_argument("--archive", type=Path, default=Path("../ogi-phylo-results"))
    args = cli.parse_args()
    for c in args.cases:
        g, active, pin = task(args.archive, c)
        experiment(args.out / c, g, c, pin)
