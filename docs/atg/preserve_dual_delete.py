"""Try global row deletion against all affected branches. Require exact replacement leaves."""

import argparse
import json
import time
from pathlib import Path

import numpy as np
from bundles_cap import add, setup, solve
from bundles_integer import UNIT, compact, problem, terms
from bundles_integer_audit import audit, replay
from foundry_face import digest, require
from preserve_dual import PREVIOUS, ROOT
from preserve_dual_probe import leaf_charge
from preserve_dual_shared import assign, stats, walk, write


def delete(b, tree, goal):
    t = time.process_time()
    frames = list(walk(b, tree, goal))
    out = [s for lo, hi, s in frames]
    support = [{j for j, _ in q} for q in out]
    ids = np.array(sorted(terms(tree)))
    h = setup(np.array(np.arange(b.columns) < b.sites, float))
    h.setOptionValue("time_limit", 300.0)
    add(h, b.rows[ids], b.rhs[ids])
    prior = np.zeros(b.columns, np.int64)
    upper = prior + goal - b.base
    considered = set()
    kept = set(ids)
    steps = []
    while len(considered) < len(ids):

        def cost(i):
            return (
                sum(ids[i] in q for q in support),
                -int(b.rows.indptr[ids[i] + 1] - b.rows.indptr[ids[i]]),
                i,
            )

        n, _width, i = min(cost(i) for i in range(len(ids)) if i not in considered)
        considered.add(i)
        j = ids[i]
        h.changeRowBounds(i, -np.inf, np.inf)
        proposed = {}
        pivots = 0
        solves = 0
        finish = 0.0
        for k, (lo, hi, _) in enumerate(frames):
            if j not in support[k]:
                continue
            for z in np.flatnonzero((lo != prior) | (hi != upper)):
                h.changeColBounds(z, float(lo[z]), float(hi[z]))
            prior, upper = lo, hi
            x, y, it = solve(h)
            pivots += it
            solves += 1
            finish = float(x[: b.sites].sum()) + b.base
            if finish <= goal + 1e-8:
                break
            num, leaf = leaf_charge(b, goal, ids, y, lo, hi)
            require(all(r in kept and r != j for r, _ in leaf), "disabled row")
            if num <= goal * UNIT:
                break
            proposed[k] = leaf
        if len(proposed) == n:
            kept.remove(j)
            for k, leaf in proposed.items():
                out[k] = leaf
                support[k] = {r for r, _ in leaf}
        else:
            h.changeRowBounds(i, float(b.rhs[j]), np.inf)
        steps.append(
            {
                "row": int(j),
                "touch": n,
                "solves": solves,
                "iterations": pivots,
                "last": finish,
                "drop": j not in kept,
            }
        )
        if len(steps) % 25 == 0:
            print(len(steps), len(kept), time.process_time() - t, flush=True)
    obj = assign(tree, out)
    require(terms(obj) <= kept, "removed row used")
    return (
        obj,
        dict(
            **stats(b, obj, goal),
            cpu=time.process_time() - t,
            solves=sum(r["solves"] for r in steps),
            pivots=sum(r["iterations"] for r in steps),
        ),
        steps,
    )


def run(root, tag, goal, source, binary, dest):
    t = time.process_time()
    outer = root / ROOT
    folder = dest / (tag + "-delete")
    folder.mkdir(exist_ok=True, parents=True)
    b, s, recipes, _d = problem(outer / "dual", outer / "growth" / tag)
    tree = json.loads(source.read_text())
    result = {
        "hash": digest(source),
        "initial": stats(b, tree, goal),
        "setup": time.process_time() - t,
    }
    obj, result["delete"], steps = delete(b, tree, goal)
    print(result, flush=True)
    write(folder, "tree", obj)
    write(folder, "trace", steps)
    write(folder, "stats", result)
    compact(outer / "dual", folder, b, s, recipes, obj, goal)
    checked = audit(folder / "source.pb", folder / "proof.txt")
    write(folder, "audit", checked)
    native = replay(folder, binary)
    require(
        int(native["receipt"]["lower_bound"]) == checked["lower"] == goal + 1,
        "replay mismatch",
    )
    write(folder, "replay", native)
    result["cpu_excluding_native"] = time.process_time() - t
    write(folder, "stats", result)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--root", type=Path, default=Path("../ogi-phylo-results"))
    p.add_argument("--tag", default="u6")
    p.add_argument("--goal", type=int, default=624)
    p.add_argument("--source", type=Path)
    p.add_argument("--binary", type=Path)
    p.add_argument("--dest", type=Path, required=True)
    a = p.parse_args()
    run(
        a.root,
        a.tag,
        a.goal,
        a.source or a.dest / (a.tag + "-shared") / "mix.json",
        a.binary or a.root / PREVIOUS / "release/install/bin/larch3",
        a.dest,
    )
