"""Reprice fixed branch boxes and pool compact, exactly checked leaf proofs."""

import argparse
import json
import time
from collections import Counter
from pathlib import Path

import numpy as np
from bundles_cap import add, setup, solve
from bundles_integer import UNIT, assess, compact, problem, terms
from bundles_integer_audit import audit, replay
from foundry_face import digest, require
from preserve_dual import PREVIOUS, ROOT
from preserve_dual_probe import leaf_charge
from scipy.sparse import csr_matrix, hstack


def walk(b, tree, goal):
    lo = np.zeros(b.columns, np.int64)
    hi = lo + goal - b.base

    def visit(t):
        if type(t[0]) is not int:
            yield lo.copy(), hi.copy(), t
            return
        i, j, l, r = t
        require(0 <= i < b.columns and lo[i] <= j < hi[i], "branch interval")
        a, z = lo[i], hi[i]
        hi[i] = j
        yield from visit(l)
        lo[i], hi[i] = j + 1, z
        yield from visit(r)
        lo[i] = a

    yield from visit(tree)


def assign(tree, leaves):
    it = iter(leaves)

    def visit(t):
        return [t[0], t[1], visit(t[2]), visit(t[3])] if type(t[0]) is int else next(it)

    out = visit(tree)
    require(next(it, None) is None, "extra leaves")
    return out


def stats(b, t, goal):
    detail = assess(b, goal, t)
    return {
        "unique": len(terms(t)),
        "total": sum(d["terms"] for d in detail),
        "weakest": min(d["n"] for d in detail) / UNIT,
    }


def reprice(b, tree, goal, ids, kind, discount=64, permutation=None):
    require(0 < discount <= 4096, "discount")
    if permutation is not None:
        require(
            np.array_equal(np.sort(permutation), np.arange(len(ids))), "permutation"
        )
    t = time.process_time()
    frames = list(walk(b, tree, goal))
    a = b.rows[ids]
    rhs = b.rhs[ids]
    scale = np.maximum(1, abs(a).max(axis=1).toarray().ravel()).astype(float)
    c = np.array(np.arange(b.columns) < b.sites, float)
    soft = kind != "hard"
    h = setup(np.r_[0 * c, 1] if soft else c)
    if soft:
        add(h, csr_matrix(np.r_[-c, 0][None, :]), np.array([b.base - goal]))
        add(h, hstack([a, scale[:, None]], format="csr"), rhs)
    else:
        add(h, a, rhs)
    prior = np.zeros_like(c)
    upper = prior + goal - b.base
    used = set()
    out = [None] * len(frames)
    pivots = fallback = 0
    order = list(range(len(frames)))
    if kind == "reverse":
        order.reverse()
    for i in order:
        lo, hi, original = frames[i]
        for j in np.flatnonzero((lo != prior) | (hi != upper)):
            h.changeColBounds(j, float(lo[j]), float(hi[j]))
        prior, upper = lo, hi
        x, y, it = solve(h)
        pivots += it
        if soft:
            require(y[0] > 1e-10 and x[-1] > 0, "missing margin")
            y = y[1:] / y[0]
        n, leaf = leaf_charge(b, goal, ids, y, lo, hi)
        if n <= goal * UNIT:
            leaf = original
            fallback += 1
        out[i] = leaf
        if kind in ("share", "reverse"):
            for j, _ in leaf:
                if j not in used:
                    k = int(np.searchsorted(ids, j))
                    require(k < len(ids) and ids[k] == j, "new payment")
                    if permutation is not None:
                        k = int(permutation[k])
                    if discount != 1:
                        h.changeCoeff(k + 1, len(c), float(scale[k] / discount))
                    used.add(j)
    tree = assign(tree, out)
    return tree, dict(
        **stats(b, tree, goal),
        cpu=time.process_time() - t,
        pivots=pivots,
        fallback=fallback,
    )


def mix(b, goal, menu):
    """Select whole leaf proofs by deterministic coordinate descent."""
    t = time.process_time()
    candidates = [[q[2] for q in walk(b, tree, goal)] for tree in menu.values()]
    m = len(candidates[0])
    best = None
    for start in range(len(candidates)):
        choices = [start] * m
        count = Counter(k for leaf in candidates[start] for k, w in leaf)
        for sweep in range(24):
            changed = 0
            for i in range(m) if sweep % 2 == 0 else reversed(range(m)):
                current = choices[i]
                count.subtract(k for k, w in candidates[current][i])

                def score(j, i=i, count=count):
                    leaf = candidates[j][i]
                    return sum(count[k] == 0 for k, _ in leaf), len(leaf), j

                pick = min(range(len(candidates)), key=score)
                count.update(k for k, _ in candidates[pick][i])
                choices[i] = pick
                changed += pick != current
            if not changed:
                break
        state = (sum(int(v > 0) for v in count.values()), sum(count.values()), choices)
        if best is None or state < best:
            best = state
    rows, total, picks = best
    tree = assign(
        next(iter(menu.values())), [candidates[p][i] for i, p in enumerate(picks)]
    )
    meta = stats(b, tree, goal)
    require((meta["unique"], meta["total"]) == (rows, total), "coordinate total")
    return tree, dict(
        **meta,
        cpu=time.process_time() - t,
        chosen=dict(Counter(list(menu)[i] for i in picks)),
    )


def write(folder, label, obj):
    (folder / (label + ".json")).write_text(json.dumps(obj, indent=2) + "\n")


def run(root, tag, goal, source, variants, binary, dest):
    t = time.process_time()
    outer = root / ROOT
    folder = dest / (tag + "-shared")
    folder.mkdir(exist_ok=True, parents=True)
    b, s, recipes, _d = problem(outer / "dual", outer / "growth" / tag)
    tree = json.loads(source.read_text())
    ids = np.array(sorted(terms(tree)))
    initial = stats(b, tree, goal)
    result = {
        "hash": digest(source),
        "initial": initial,
        "setup": time.process_time() - t,
    }
    print("initial", result, flush=True)
    menu = {"initial": tree}
    for kind in variants:
        obj, metadata = reprice(b, tree, goal, ids, kind)
        print(kind, metadata, flush=True)
        result[kind] = metadata
        menu[kind] = obj
        write(folder, kind, obj)
        write(folder, "stats", result)
    obj, result["mix"] = mix(b, goal, menu)
    print("mix", result["mix"], flush=True)
    write(folder, "mix", obj)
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
    p.add_argument(
        "--variants",
        nargs="+",
        choices=["hard", "uniform", "share", "reverse"],
        default=["hard", "uniform", "share", "reverse"],
    )
    p.add_argument("--binary", type=Path)
    p.add_argument("--dest", type=Path, required=True)
    a = p.parse_args()
    run(
        a.root,
        a.tag,
        a.goal,
        a.source or a.root / ROOT / "branch" / (a.tag + ".json"),
        a.variants,
        a.binary or a.root / PREVIOUS / "release/install/bin/larch3",
        a.dest,
    )
