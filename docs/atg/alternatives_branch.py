"""Contract the complete d10 occurrence family for exact integer replacement."""

import argparse
from collections import Counter
from pathlib import Path
from time import monotonic

import numpy as np
import preserve_branch as br
import preserve_cover as cover
from alternatives_branch_chordal import ARMS, CENTER, SITES
from construct_records import encode, require
from preserve_branch import banks, bi
from scipy import sparse

BRIDGES = range(485, 674)
PAIR = ((485, 487, 674), (486, 487, 675))


class Projection:
    """Site-only relaxation. All identifiers before the two sums stay in BANK order.

    Bridge inequalities can discard negative occurrence coefficients. The
    two rectangle sums cancel all positive coefficients. Other incidence
    and mixed rounded rows drop out. This last operation may weaken a real
    relaxation. Exact integer proposals must pass the full matrix again.
    """

    def __init__(self, b):
        self.full = b
        require(b.columns == 1441 and b.sites == SITES and b.base == 375, "d10")
        for arm, (_, _, i) in zip(ARMS, PAIR, strict=True):
            require(
                b.rhs[i] == 1
                and b.rows[i].indices.tolist() == [*arm, *CENTER]
                and (b.rows[i].data == 1).all(),
                "rectangle",
            )
        retained = b.rows[:, :SITES].tocsr()
        right = b.rhs.copy()
        O = b.rows[:, SITES:].tocsr()
        ids = np.flatnonzero(O.minimum(0).getnnz(axis=1))
        require(
            ids.tolist() == list(BRIDGES)
            and (O[ids].data == -1).all()
            and (O[ids].getnnz(axis=0) == 1).all(),
            "bridge incidence",
        )
        require((retained.data > 0).all(), "site monotonicity")
        for j, c in enumerate((*ARMS, CENTER)):
            require(set(c) <= set(O[485 + j].indices + SITES), "bridge owner")
        mixed = np.flatnonzero(O.maximum(0).getnnz(axis=1))
        right[mixed] = 0
        # Keeping their nonnegative site sides and rhs zero makes the
        # mixed rows tautologies, so no dense relabeling map is needed.
        self.mixed = mixed
        added = []
        costs = []
        self.first = len(right)
        for triplet in PAIR:
            total = sum(
                (b.rows[i] for i in triplet),
                sparse.csr_matrix((1, b.columns), dtype=np.int64),
            )
            require((total[:, SITES:].data <= 0).all(), "rectangle lift")
            added.append(total[:, :SITES])
            costs.append(sum(int(b.rhs[i]) for i in triplet))
        A = sparse.vstack([retained, *added], format="csr")
        self.bank = banks.Bank(SITES, b.base, A, np.r_[right, costs], {})

    def start(self, data):
        old = data["active"][data["y"] > 1e-9]
        ids = np.r_[np.setdiff1d(old, self.mixed), self.first, self.first + 1]
        return {"active": ids, "y": np.ones(len(ids))}

    def lift(self, x):
        """Minimum total occurrence support with deterministic ties."""
        require(
            x.ndim == 2 and x.shape[1] == SITES and x.dtype == np.int64, "lift columns"
        )
        center = (self.bank.rows[487] @ x.T).ravel() - self.bank.rhs[487]
        p = np.zeros((len(x), self.full.columns), dtype=np.int64)
        p[:, :SITES] = x
        p[center >= 1, CENTER[1]] = 1
        for arm in ARMS:
            p[center < 1, arm[0]] = 1
        self.full.verify(p)
        return p

    def expand(self, tree):
        """A certificate uses only original rows, with all masses added exactly."""
        if type(tree[0]) is int:
            j, k, l, r = tree
            return [j, k, self.expand(l), self.expand(r)]
        charge = Counter()
        for i, mass in tree:
            if i >= self.first:
                for j in PAIR[i - self.first]:
                    charge[j] += mass
            else:
                require(i not in self.mixed, "nonzero price on tautology")
                charge[i] += mass
        return [[int(i), int(m)] for i, m in sorted(charge.items()) if m]


def grade(b, panels, tag):
    """Report each witness independently and bind the actual integer objective."""
    out = {}
    for path in panels:
        x = banks.decode(path.read_bytes(), b"POINTS2")
        missed = np.count_nonzero(b.evaluate(x) < 0, axis=0)
        out[path.name] = {"missed": missed.tolist(), "cost": b.objective(x).tolist()}
        print(
            "panel",
            path.name,
            len(x),
            "surviving",
            int((missed == 0).sum()),
            flush=True,
        )
    tag.with_suffix(".grade").write_bytes(encode(out))


def panel(pr, a, tag):
    b = pr.bank
    A = sparse.hstack(
        [b.rows, sparse.csr_matrix((len(b.rhs), 774), dtype=np.int64)], format="csr"
    )
    eg = cover.Engine(a.root / "fast.so", A, b.rhs)
    seeds = np.vstack([banks.decode(p.read_bytes(), b"POINTS2") for p in a.seeds])
    found = {}
    reports = []
    for i, seed in enumerate(seeds):
        require(pr.full.objective(seed[None, :])[0] == a.target, "seed score")
        for drop in a.drops:
            t = monotonic()
            pts, stats = eg.search(seed, drop, a.target, a.limit)
            fixed = 0
            for j in range(0, len(pts), 8):
                same = np.stack(pts[j : j + 8])
                fixed += int((pr.full.evaluate(same) >= 0).all(axis=0).sum())
                for x in pr.lift(same[:, :SITES]):
                    found[x[:SITES].tobytes()] = x
            record = {
                "start": i,
                "d": drop,
                "projected": len(pts),
                "fixed": fixed,
                "unique": len(found),
                "capped": len(pts) == a.limit,
                "visits": stats.tolist(),
                "seconds": round(monotonic() - t, 4),
            }
            reports.append(record)
            print(record, flush=True)
    tag.with_suffix(".counts").write_bytes(encode(reports))
    if found:
        x = np.stack(list(found.values()))
        for i in range(0, len(x), 64):
            path = tag.with_suffix(".points" if not i else f".{i // 64}.points")
            path.write_bytes(banks.wire(x[i : i + 64]))


def solve(pr, data, a, tag, source):
    seed = banks.decode(a.seeds[0].read_bytes(), b"POINTS2")[0, :SITES]
    sl = br.Solver(pr.bank, pr.start(data), seed, a)
    try:
        tree = sl.visit("")
    except br.Limit:
        print("unresolved")
        return
    except bi.Survivor as win:
        pt = pr.lift(win.args[0][None, :])
        if a.cached:
            bi.problem(a.root, a.prefix)[0].verify(pt)
        print("full survivor", pr.full.objective(pt), flush=True)
        tag.with_suffix(".point").write_bytes(banks.wire(pt))
        return
    finally:
        tag.with_suffix(".stats").write_bytes(
            encode({"clock": sl.log, "counts": sl.count})
        )
        print("cost", sl.count, flush=True)
    b, s, recipes, _d = bi.problem(a.root, a.prefix) if a.cached else source
    expanded = pr.expand(tree)
    leaves = bi.assess(b, a.target, expanded)
    tag.with_suffix(".json").write_bytes(encode(expanded))
    tag.with_suffix(".bounds").write_bytes(encode(leaves))
    bi.compact(a.root, tag, b, s, recipes, expanded, a.target)
    result = br.audit(tag / "source.pb", tag / "proof.txt")
    native = br.replay(tag, a.binary)
    require(
        result["lower"] == int(native["receipt"]["lower_bound"]) == a.target + 1,
        "full exact replay",
    )
    (tag / "audit.json").write_bytes(encode(result))
    (tag / "replay.json").write_bytes(encode(native))


def main(a):
    require(
        a.name
        and Path(a.name).name == a.name
        and not Path(a.name).suffix
        and a.name != a.prefix.name,
        "tag",
    )
    tag = a.root / a.name
    if a.cached:
        A, B = cover.load(a.root, a.prefix.name)
        b = banks.Bank(SITES, 375, A, B, {})
        d = np.load(str(a.prefix) + "-round.npz")
        require(np.array_equal(d["B"], B), "cache mismatch")
        source = None
    else:
        source = bi.problem(a.root, a.prefix)
        b, _, _, d = source
    print("full", b.rows.shape, flush=True)
    grade(b, a.seeds, tag)
    pr = Projection(b)
    print("projected", pr.bank.rows.shape, "mixed dropped", len(pr.mixed), flush=True)
    if a.drops:
        panel(pr, a, tag)
    if a.binary:
        solve(pr, d, a, tag, source)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("root", type=Path)
    cli.add_argument("prefix", type=Path)
    cli.add_argument("name")
    cli.add_argument("seeds", type=Path, nargs="+")
    cli.add_argument(
        "--binary",
        type=Path,
        help="Search projected boxes and replay on complete banks",
    )
    cli.add_argument("--drops", type=int, nargs="+", choices=[0, 1, 2])
    cli.add_argument("--limit", type=int, default=128)
    cli.add_argument("--target", type=int, default=625)
    cli.add_argument("--rounds", type=int, default=3)
    cli.add_argument("--keep", type=int, default=470)
    cli.add_argument("--batch", type=int, default=32)
    cli.add_argument("--probes", type=int, default=7)
    cli.add_argument("--seconds", type=float, default=240)
    cli.add_argument("--pivots", type=int, default=0)
    cli.add_argument("--near", action="store_true")
    cli.add_argument("--cached", action="store_true", help="Exploratory only")
    main(cli.parse_args())
