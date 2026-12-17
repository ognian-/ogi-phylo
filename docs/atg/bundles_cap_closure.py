"""Reprice previously inactive rows after each batch, then try the signed game."""

import argparse
import json
import time
from pathlib import Path

import numpy as np
from bundles_cap import TOL, price
from bundles_cap_pool import CASES, task
from bundles_cap_singles import singles
from foundry_face import require


def closure(g, active, pool, full):
    started = time.process_time()
    steps = []
    mode = "single"
    while len(pool):
        old, x, _ = price(g, active, [])
        value = old["objective"]
        if value >= full - TOL:
            break
        before = time.process_time()
        scores, touched = singles(g, active, pool, value, x)
        picks = pool[scores > value + TOL]
        t = time.process_time() - before
        game = None
        if not len(picks):
            mode = "interaction"
            game, _, _ = price(g, active, pool, value)
            picks = np.array(game["new"], np.int64)
            if not len(picks):
                break
        active = np.union1d(active, picks)
        pool = np.setdiff1d(pool, picks)
        after, _, _ = price(g, active, [])
        steps.append(
            {
                "mode": mode,
                "before": value,
                "after": after["objective"],
                "picks": picks.tolist(),
                "touched": len(touched),
                "checks": len(scores),
                "game": game,
                "singleton_cpu": t,
                "elapsed_cpu": time.process_time() - started,
            }
        )
        require(after["objective"] > value - TOL, "nonmonotone fit")
        print(
            mode,
            len(steps),
            value,
            len(picks),
            after["objective"],
            round(steps[-1]["elapsed_cpu"], 3),
            flush=True,
        )
        mode = "single"
        if len(steps) >= 24:
            break
    return steps


def trace(folder, g, case, pin):
    info = json.loads((folder / "singles.json").read_text())
    require(info["pin"] == pin, "state")
    active = np.load(folder / "start.npz")["active"]
    full = json.loads((folder / "pricing.json").read_text())["probes"][0]["after"]
    print(case, flush=True)
    steps = closure(g, active, np.array(info["pool"], np.int64), full)
    require(
        not steps
        or steps[0]["mode"] != "single"
        or steps[0]["picks"] == info["direct"],
        "changed initial activation",
    )
    (folder / "closure.json").write_text(json.dumps(steps, indent=2) + "\n")


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("out", type=Path)
    cli.add_argument("cases", choices=CASES, nargs="+")
    cli.add_argument("--archive", type=Path, default=Path("../ogi-phylo-results"))
    args = cli.parse_args()
    for c in args.cases:
        g, active, pin = task(args.archive, c)
        trace(args.out / c, g, c, pin)
