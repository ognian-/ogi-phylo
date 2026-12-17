"""Warm branch separation and exact split proof generation for d10."""

import argparse
import json
from collections import Counter
from pathlib import Path
from time import monotonic

import active_parity as ap
import bundles_integer as bi
import construct_records_bank as banks
import numpy as np
from bundles_integer_audit import audit, replay
from construct_records import encode, require
from scipy import sparse


class Limit(Exception):
    """The search budget ended before a complete proof or witness."""


def cache(root, prefix):
    """Optional exploratory cache. Every published answer uses the full source."""
    bank, _, _, _ = bi.problem(root, prefix)
    sparse.save_npz(root / "bank.npz", bank.rows, compressed=False)
    np.save(root / "rhs.npy", bank.rhs)


def cached(root, prefix):
    data = np.load(str(prefix) + "-round.npz")
    A = sparse.load_npz(root / "bank.npz")
    B = np.load(root / "rhs.npy")
    n = len(data["B"])
    require(np.array_equal(B[:n], data["B"]), "cache prefix")
    return banks.Bank(667, 375, A[:n], B[:n], {}), data


def pay(ids, y):
    return sorted(
        [int(ids[j]), round(float(y[j]) * bi.UNIT)] for j in np.flatnonzero(y > 1.0e-11)
    )


def gain(left, right, base, target):
    worst, best = sorted((left, right))
    return max(0.0, min(target, worst) - base) + 0.22 * max(
        0.0, min(target, best) - base
    )


class Solver:
    """One bounded working LP through trial splits, recursion and backtracking.

    The full bank is immutable. A branch may stop separating before all rows
    are satisfied. Its lower-bound combination is useful on its own. An
    integral proposal must always satisfy the complete bank.
    """

    def __init__(self, bank, d, seed, args):
        self.b = bank
        self.a = args
        self.target = args.target
        self.h = h = ap.model(bank)
        h.setOptionValue("time_limit", float(args.seconds) + 5)
        ids = d["active"][d["y"] > 1.0e-9]
        require(
            len(set(ids)) == len(ids) and 0 <= ids.min() <= ids.max() < len(bank.rhs),
            "active identifiers",
        )
        self.ids = ids.copy()
        self.stamp = np.zeros(len(bank.rhs), dtype=int)
        self.stamp[ids] = 10
        ap.add(h, bank.rows[ids], bank.rhs[ids])
        self.costs = bank.rows.astype(np.float64)
        self.seed = seed
        self.lo = np.zeros(bank.columns, dtype=int)
        self.hi = np.full(bank.columns, np.inf)
        self.started = monotonic()
        self.count = Counter()
        self.log = []
        self.prices = []

    def solve(self):
        if monotonic() - self.started > self.a.seconds or (
            self.a.pivots and self.count["pivots"] >= self.a.pivots
        ):
            raise Limit
        v, x, y = ap.solve(self.h, self.b)
        self.count["solves"] += 1
        self.count["pivots"] += self.h.getInfo().simplex_iteration_count
        return float(v), x, y

    def bound(self, j, bounds):
        self.lo[j], self.hi[j] = bounds
        require(int(self.h.changeColBounds(j, *bounds)) == 0, "branch bound")

    def prune(self, x, y):
        ids = self.ids
        if len(ids) <= self.a.keep:
            return
        basis = self.h.getBasis()
        status = np.asarray(basis.row_status, dtype=int)
        # A basic slack can leave with its row. All nonbasic rows stay.
        free = np.flatnonzero((status == 1) & (y < 1.0e-12))
        used = ids[free]
        gap = self.costs[used] @ x - self.b.rhs[used]
        order = np.argsort(
            self.stamp[used] + 20 * (gap < 1.0e-6) - np.minimum(gap, 1.0)
        )
        drop = np.sort(free[order[: max(0, len(ids) - self.a.keep)]]).astype(np.int32)
        if not len(drop):
            return
        require(int(self.h.deleteRows(len(drop), drop)) == 0, "drop")
        self.ids = np.delete(ids, drop)
        self.count["evicted"] += len(drop)
        self.count["invalidated"] += int(not self.h.getBasis().valid)

    def fit(self):
        """Retain the basis, then add a small batch using the original prices."""
        for step in range(300):
            v, x, y = self.solve()
            self.stamp[self.ids[y > 1.0e-9]] += 1
            if v > self.target + 1.0e-5:
                return v, x, pay(self.ids, y), step
            if step >= self.a.rounds and np.max(np.abs(x - np.round(x))) > 1.0e-6:
                return v, x, None, step
            g = self.b.rhs - self.costs @ x
            self.count["scans"] += 1
            candidates = np.flatnonzero(g > 1.0e-6)
            if not len(candidates):
                return v, x, None, step
            self.prune(x, y)
            rank = np.argsort(-g[candidates], kind="stable")
            batch = candidates[rank[: self.a.batch]]
            self.ids = np.r_[self.ids, batch]
            self.count["peak_rows"] = max(self.count["peak_rows"], len(self.ids))
            ap.add(self.h, self.b.rows[batch], self.b.rhs[batch])
        raise Limit

    def visit(self, path):
        v, x, leaf, steps = self.fit()
        self.count["nodes"] += 1
        row = {
            "path": path,
            "v": v,
            "steps": steps,
            "active": len(self.ids),
            "t": round(monotonic() - self.started, 3),
        }
        self.log.append(row)
        if leaf is not None:
            self.count["leaves"] += 1
            print("leaf", path, v, steps, row["t"], flush=True)
            return leaf
        frac = abs(x - np.round(x))
        choices = np.flatnonzero(frac > 1.0e-6)
        if not len(choices):
            p = np.rint(x).astype(np.int64)
            require(self.b.verify(p[None, :])[0] <= self.target, "challenger")
            raise bi.Survivor(p)
        if len(self.prices) < 128:
            self.prices.append((path, x.copy()))
            if len(self.prices) % 5 == 0:
                w = self.a.root / self.a.name
                tmp = w.with_suffix(".tmp.npz")
                np.savez(
                    tmp,
                    paths=[k for k, x in self.prices],
                    x=[x for k, x in self.prices],
                )
                tmp.replace(w.with_suffix(".npz"))
        order = choices[np.argsort(-frac[choices], kind="stable")]
        best = None
        # Strong branching on the most fractional columns. Use the same
        # restricted LP on both sides. A successful child dual is already
        # a candidate leaf, even when its sibling needs full separation.
        for j in order[: self.a.probes]:
            j = int(j)
            k = int(np.floor(x[j]))
            old = (int(self.lo[j]), float(self.hi[j]))
            require(old[0] <= k < old[1], "split")
            boxes = [(old[0], k), (k + 1, old[1])]
            vals = []
            leaves = []
            for box in boxes:
                self.bound(j, box)
                w, _, dual = self.solve()
                vals.append(w)
                leaves.append(pay(self.ids, dual) if w > self.target + 1.0e-5 else None)
            self.bound(j, old)
            val = gain(*vals, v, self.target + 1.0e-5)
            if best is None or val > best[0]:
                best = (val, j, k, boxes, vals, leaves)
            if all(leaves):
                break
        _, j, k, boxes, vals, children = best
        row.update(j=j, k=k, children=vals)
        print("split", path, v, steps, j, k, *vals, row["t"], flush=True)
        old = int(self.lo[j]), float(self.hi[j])
        first = int(self.seed[j] > k) if self.a.near else int(vals[1] < vals[0])
        for r in [first, 1 - first]:
            if children[r] is not None:
                self.count["predicted"] += 1
                continue
            self.bound(j, boxes[r])
            children[r] = self.visit(path + str(r))
            self.bound(j, old)
        return [j, k, *children]


def search(a, b, d, seed):
    sl = Solver(b, d, seed, a)
    base = a.root / a.name
    try:
        tree = sl.visit("")
    except Limit:
        print("unresolved")
        return
    except bi.Survivor as win:
        pt = win.args[0][None, :]
        if a.cached:
            b = bi.problem(a.root, a.prefix)[0]
        value = b.verify(pt)
        require(value[0] <= a.target, "candidate cost")
        print("full survivor", value, flush=True)
        base.with_suffix(".point").write_bytes(banks.wire(pt))
        return
    finally:
        print("cost", sl.count, flush=True)
        base.with_suffix(".stats").write_bytes(
            encode({"clock": sl.log, "counts": sl.count})
        )
        np.savez(
            base.with_suffix(".npz"),
            paths=[k for k, x in sl.prices],
            x=[x for k, x in sl.prices],
        )
    return tree


def run(a):
    require(
        a.probes >= 1
        and a.seconds > 0
        and a.rounds >= 0
        and a.keep > 0
        and a.batch > 0
        and a.pivots >= 0,
        "search budgets",
    )
    require(
        bool(a.name) and Path(a.name).name == a.name and not Path(a.name).suffix,
        "output tag",
    )
    if a.create_cache:
        cache(a.root, a.prefix)
    if a.cached:
        b, d = cached(a.root, a.prefix)
    else:
        b, s, recipes, d = bi.problem(a.root, a.prefix)
    seed = banks.decode(a.seed.read_bytes(), b"POINTS2")[0]
    require(len(seed) == b.columns and np.min(seed) >= 0, "seed dimension")
    base = a.root / a.name
    tree = json.loads(a.tree.read_bytes()) if a.tree else search(a, b, d, seed)
    if tree is None:
        return
    leaves = bi.assess(b, a.target, tree)
    print("exact leaves", len(leaves), min(row["n"] for row in leaves), flush=True)
    base.with_suffix(".json").write_bytes(encode(tree))
    (a.root / (a.name + "-bounds.json")).write_bytes(encode(leaves))
    if a.cached:
        b, s, recipes, d = bi.problem(a.root, a.prefix)
        require(bi.assess(b, a.target, tree) == leaves, "cached proof")
    bi.compact(a.root, base, b, s, recipes, tree, a.target)
    result = audit(base / "source.pb", base / "proof.txt")
    native = replay(base, a.binary)
    require(
        result["lower"] == int(native["receipt"]["lower_bound"]) == a.target + 1,
        "replay mismatch",
    )
    (base / "audit.json").write_bytes(encode(result))
    (base / "replay.json").write_bytes(encode(native))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("root", type=Path)
    cli.add_argument("prefix", type=Path)
    cli.add_argument("seed", type=Path)
    cli.add_argument("binary", type=Path)
    cli.add_argument("name")
    cli.add_argument("--target", type=int, default=624)
    cli.add_argument("--rounds", type=int, default=3)
    cli.add_argument("--keep", type=int, default=470)
    cli.add_argument("--batch", type=int, default=32)
    cli.add_argument("--probes", type=int, default=6)
    cli.add_argument("--seconds", type=float, default=300)
    cli.add_argument(
        "--pivots",
        type=int,
        default=0,
        help="Soft pivot cap checked before each LP call",
    )
    cli.add_argument(
        "--tree", type=Path, help="Skip search and recheck this complete tree"
    )
    cli.add_argument("--near", action="store_true")
    cli.add_argument("--create-cache", action="store_true")
    cli.add_argument("--cached", action="store_true")
    run(cli.parse_args())
