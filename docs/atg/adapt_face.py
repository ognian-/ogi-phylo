"""Find weak spots of a frozen optimal face by repeated native separation."""

import argparse
import json
from fractions import Fraction as Q
from pathlib import Path

import hybrid
from adapt_face_bank import CASES, PREVIOUS, add, key, load
from adapt_face_lp import Face
from adapt_separate import Native
from flow_records import require, sha


def record(path, value):
    path.write_text(json.dumps(value, separators=(",", ":"), allow_nan=False) + "\n")


def decode_point(pairs):
    return {k if type(k) is int else tuple(k): Q(n, d) for k, n, d in pairs}


def search(name, folder, runner, bank, passes):
    ledger, rows, old = bank
    goal = Q(old["total"])
    model = Face(rows, goal - ledger.base)
    engine = Native(name, runner)
    subtotal, residual, *_ = hybrid.exact(ledger.base, ledger.decode(old["terms"]))
    require(goal == subtotal, "baseline")
    raw = (PREVIOUS / "records-pool" / name / "shapes.json").read_bytes()
    proposed = json.loads(raw)
    ids = {key(p): p for p in proposed}
    pool = {}
    add(pool, proposed)
    base = decode_point(old["point"])
    points = [[(k, float(v)) for k, v in base.items()]]
    stages = []
    for t in range(passes + 1):
        gap, point, weights = model.solve(pool, True)
        p = {k: float(v) for k, v in point.items() if type(k) is int}
        points.append(list(point.items()))
        order = {k: i for i, k in enumerate(pool)}
        stage = {
            "turn": t,
            "rows": len(pool),
            "margin": gap,
            "mixture": [(order[k], w) for k, w in weights.items()],
        }
        print(name, t, len(pool), "worst", gap, "weights", len(weights), flush=True)
        stages.append(stage)
        if t >= passes:
            break
        # The current violation oracle sees one point on the *old* face.
        # Reusing the frozen slack hint leaves price selection as the only
        # source of adaptation besides the deterministic panel-order change.
        extra = engine.separate(p, t + 1, residual)
        stage["native"] = engine.stats
        stage["new"] = len(extra)
        add(pool, extra)
        ids.update((key(a), a) for a in extra)
        if len(order) == len(pool):
            break
    record(folder / "points.json", points)
    record(folder / "steps.json", stages)
    record(
        folder / "inputs.json",
        {
            "before": str(goal),
            "rows": len(rows),
            "initial": len(proposed),
            "previous": sha(raw),
            "separator": engine.pin,
            "passes": passes,
        },
    )
    record(folder / "shapes.json", list(ids.values()))
    return pool


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out", type=Path)
    parser.add_argument("runner", type=Path)
    parser.add_argument("cases", nargs="+", choices=CASES)
    parser.add_argument("--rounds", type=int, default=5)
    opts = parser.parse_args()
    require(opts.rounds >= 0, "negative round count")
    for case in opts.cases:
        path = opts.out / case
        path.mkdir(parents=True)
        search(case, path, opts.runner, load(case, path), opts.rounds)


if __name__ == "__main__":
    main()
