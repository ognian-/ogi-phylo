"""Diversify exact d10 assignment searches while retaining a shared branch LP."""

import argparse
from pathlib import Path
from time import monotonic
from types import SimpleNamespace

import numpy as np
import preserve_branch as br
from alternatives_branch import Projection
from construct_records import encode, require
from horizons_branch_roster import domain
from reversals_branch_search import Support
from stitches_branch import output, panel, read
from turns_branch import load


def run(a):
    old = a.previous
    args = SimpleNamespace(
        old=a.futures,
        root=a.out.parent,
        name=a.out.stem,
        target=628,
        seconds=a.seconds,
        pivots=0,
        probes=1,
        interval=21,
        batch=64,
        rounds=2,
        keep=1600,
        near=True,
    )
    t = np.loadtxt(a.anchor, dtype=np.int64)
    higher = domain(old)
    former = panel([a.futures / "branch/hot.point"])[0]
    idx = read(args.root / "roster.json")
    known = np.vstack([higher, panel([old / "live.points"])])
    oldset = {r[:667].tobytes() for r in known}
    base, d = load(a.prefix)
    p = Projection(base)
    solver = Support(p.bank, p.start(d), t, args)
    start = monotonic()
    rng = np.random.default_rng(62529)
    successes = []
    trials = []
    previous = set()
    for i in range(a.count):
        before = monotonic()
        args.seconds = min(a.seconds, before - start + a.trial)
        if args.seconds <= before - start:
            break
        args.probes = 1 + (i % 3 == 2)
        seed = (
            former[:667].copy()
            if i == 0
            else higher[int(rng.choice(idx["pool"])), :667].copy()
        )
        if i % 4 == 1:
            seed = np.rint(d["x"][:667]).astype(np.int64)
        if i % 4 == 2:
            seed = np.maximum(0, 2 * t - seed)
        if i:
            changes = rng.choice(np.flatnonzero(seed), size=3, replace=False)
            seed[changes] = 0
            suggestions = rng.choice(np.flatnonzero(t), size=4, replace=False)
            seed[suggestions] += 1
        solver.seed = seed
        oldcount = solver.count["nodes"]
        rec = {"trial": i, "probes": args.probes}
        try:
            solver.visit("")
            raise ValueError("contradiction with known 628 assignments")
        except br.bi.Survivor as win:
            x = p.lift(win.args[0][None, :])[0]
            require(base.verify(x[None, :]).tolist() == [628], "witness")
            key = x[:667].tobytes()
            E = int(np.maximum(x[:667] - t, 0).sum())
            novel = key not in oldset
            fresh = key not in previous
            previous.add(key)
            if fresh:
                successes.append(x.copy())
            rec.update(E=E, novel=novel, new=fresh)
            if successes:
                output(a.out, np.stack(successes))
        except br.Limit:
            rec.update(incomplete=True)
        for j in np.flatnonzero((solver.lo != 0) | np.isfinite(solver.hi)):
            solver.bound(int(j), (0, np.inf))
        rec.update(
            nodes=solver.count["nodes"] - oldcount,
            seconds=round(monotonic() - before, 3),
            total=round(monotonic() - start, 3),
        )
        print("TRIAL", rec, flush=True)
        trials.append(rec)
        a.out.with_suffix(".json").write_bytes(
            encode({"counts": solver.count, "trials": trials})
        )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    for k in ("previous", "futures", "prefix", "anchor", "out"):
        cli.add_argument(k, type=Path)
    cli.add_argument("--count", type=int, default=30)
    cli.add_argument("--trial", type=int, default=17)
    cli.add_argument("--seconds", type=int, default=240)
    run(cli.parse_args())
