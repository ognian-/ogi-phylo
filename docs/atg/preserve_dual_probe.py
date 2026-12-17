"""Reuse a growing simplex pool over a d10 split tree and check leaf charges."""

import argparse
import json
import time
from pathlib import Path

import numpy as np
from bundles_cap import add, setup, solve
from bundles_integer import UNIT, assess
from construct_records_bank import wire
from foundry_face import require
from preserve_dual import get_bank, origin

GOAL = 624


def split_rank(b, d):
    x = d["x"]
    ids = d["active"][np.argsort(-d["y"], kind="stable")[:1400]]
    h = setup((np.arange(b.columns) < b.sites).astype(float))
    add(h, b.rows[ids], b.rhs[ids])
    solve(h)
    basis = h.getBasis()
    rank = []
    for j in np.flatnonzero(abs(x - x.round()) > 0.0001):
        k = int(x[j])
        vals = []
        for s in [0, 1]:
            h.changeColBounds(j, s * (k + 1), np.inf if s else k)
            z, _, _ = solve(h)
            vals.append(float(b.base + z[: b.sites].sum()))
            h.changeColBounds(j, 0, np.inf)
            h.setBasis(basis)
        rank.append((min(vals), int(j), k, vals))
    return sorted(rank, reverse=True)


def leaf_charge(b, goal, ids, y, lo, hi):
    paid = y > 1e-11
    terms = [[int(i), round(v * UNIT)] for i, v in zip(ids[paid], y[paid], strict=True)]
    return exact(b, goal, terms, lo, hi), terms


def exact(b, goal, terms, lo, hi):
    residual = [UNIT * int(j < b.sites) for j in range(b.columns)]
    price = b.base * UNIT
    require(
        len(lo) == len(hi) == b.columns
        and np.all(lo >= 0)
        and np.all(lo <= hi)
        and np.all(hi <= goal - b.base),
        "unbounded box",
    )
    used = set()
    for i, w in terms:
        require(
            type(w) is int and w > 0 and i not in used and 0 <= i < len(b.rhs),
            "invalid charge",
        )
        used.add(i)
        price += w * int(b.rhs[i])
        start, end = b.rows.indptr[i : i + 2]
        for j, v in zip(b.rows.indices[start:end], b.rows.data[start:end], strict=True):
            residual[j] -= w * int(v)
    # A finite global upper bound on occurrences is justified by bridge rows
    # in the original problem. The independent v6 checker repeats this.
    return price + sum(
        p * int(a if p > 0 else c) for p, a, c in zip(residual, lo, hi, strict=True)
    )


class Halt(Exception):
    pass


def proof(folder, bank, d, rank, goal, limit):
    b = bank
    t = time.process_time()
    h = setup((np.arange(b.columns) < b.sites).astype(float))
    h.setOptionValue("simplex_dual_edge_weight_strategy", 2)
    ids = np.asarray(d["active"], dtype=np.int64)
    add(h, b.rows[ids], b.rhs[ids])
    lo = np.zeros(b.columns, np.int64)
    hi = lo + goal - b.base
    scores = {i: v for v, i, k, p in rank}
    trial = 0
    nproof = 0
    leaf_costs = []

    def visit(path):
        nonlocal ids, trial, nproof
        if trial == limit:
            raise Halt("node cap")
        node = trial
        trial += 1
        for step in range(128):
            try:
                x, y, _it = solve(h)
            except ValueError as exc:
                if "kTimeLimit" not in str(exc):
                    raise
                raise Halt("solver time cap") from exc
            v = float(b.base + sum(x[: b.sites]))
            if v > goal + 1e-5:
                num, terms = leaf_charge(b, goal, ids, y, lo, hi)
                if num > goal * UNIT:
                    nproof += 1
                    leaf_costs.append(num)
                    status = "excluded"
                    break
            slack = b.rhs - b.rows @ x
            bad = np.flatnonzero(slack > 1e-6)
            if not len(bad):
                status = "open"
                break
            subset = bad[np.argsort(-slack[bad], kind="stable")[:128]]
            ids = np.r_[ids, subset]
            add(h, b.rows[subset], b.rhs[subset])
        else:
            raise Halt("separation cap")
        print(
            node,
            len(path),
            len(ids),
            step,
            nproof,
            round(v, 8),
            status,
            round(time.process_time() - t, 3),
            flush=True,
        )
        paid = y > 1e-10
        np.savez_compressed(
            folder / f"{node:04}.npz",
            path=np.array(path, dtype=np.int64).reshape(-1, 3),
            x=x,
            ids=ids[paid],
            weights=y[paid],
            value=v,
            status=status,
        )
        if status == "excluded":
            return terms
        frac = abs(x - x.round())
        movable = np.flatnonzero(frac > 1e-6)
        if not len(movable):
            pt = x.round().astype(np.int64)[None, :]
            require(b.verify(pt)[0] <= goal, "point cost")
            (folder / "survivor.point").write_bytes(wire(pt))
            raise Halt("survivor")
        j = int(
            max(
                movable,
                key=lambda z: (frac[z] + 3 * max(0, scores.get(z, 0) - 623.52), -z),
            )
        )
        k = int(np.floor(x[j]))
        before = lo[j], hi[j]
        require(before[0] <= k < before[1], "unbranchable box")
        nodes = [j, k]
        for side in [0, 1]:
            lo[j], hi[j] = (before[0], k) if not side else (k + 1, before[1])
            h.changeColBounds(j, float(lo[j]), float(hi[j]))
            nodes.append(visit([*path, (j, k, side)]))
            lo[j], hi[j] = before
            h.changeColBounds(
                j, float(lo[j]), np.inf if hi[j] == goal - b.base else float(hi[j])
            )
        return nodes

    try:
        tree = visit([])
        assess(b, goal, tree)
        (folder / "proof.json").write_text(json.dumps(tree))
        reason = "exact"
    except Halt as e:
        reason = str(e)
    np.save(folder / "loaded.npy", ids)
    result = {
        "trials": trial,
        "goal": goal,
        "leaves": nproof,
        "minimum": min(leaf_costs, default=None),
        "stop": reason,
        "loaded": len(ids),
        "cpu": time.process_time() - t,
    }
    (folder / "summary.json").write_text(json.dumps(result, indent=2) + "\n")
    print(result, flush=True)


def run(root, folder, label, limit, goal):
    folder.mkdir(parents=True)
    b = get_bank(root, label)
    d = np.load(origin(root, label) / (label + "-round.npz"))
    rank = split_rank(b, d)
    (folder / "splits.json").write_text(json.dumps(rank))
    proof(folder, b, d, rank, goal, limit)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("folder", type=Path)
    p.add_argument("label")
    p.add_argument("--root", type=Path, default=Path("../ogi-phylo-results"))
    p.add_argument("--limit", type=int, default=160)
    p.add_argument("--goal", type=int, default=GOAL)
    a = p.parse_args()
    run(a.root, a.folder, a.label, a.limit, a.goal)
