"""Trim archived d1 projections against the first native bank, then replay."""

import argparse
import json
import warnings
from pathlib import Path
from tempfile import TemporaryDirectory

import numpy as np
from scipy.optimize import OptimizeWarning, linprog
from scipy.sparse import coo_matrix, vstack

import construct_points as c
import construct_points_check as checker
import construct_records_bank as banks
import construct_records_pack as records
import phase_points_residue as residues
from flow_records import require


def trim(bank, rows, candidates, target):
    """Compress equal columns once. Numerical prices propose a small test set."""
    r, i, v = zip(
        *(
            (r, k - 1, weight)
            for r, e in enumerate(candidates)
            for k, weight in rows[e][0].items()
        ),
        strict=True,
    )
    extra = coo_matrix((v, (r, i)), shape=(len(candidates), bank.columns)).tocsr()
    combined = banks.Bank(
        bank.sites,
        bank.base,
        vstack([bank.rows, extra], format="csr"),
        np.r_[bank.rhs, [rows[k][1] for k in candidates]],
        bank.labels,
    )
    indices = [g[0] for g in banks.groups(combined)]
    a = combined.rows[:, indices]
    objective = (np.array(indices) < bank.sites).astype(float)
    n = len(bank.rhs)

    def test(active):
        ix = np.r_[np.arange(n), n + np.array(active, dtype=int)]
        with warnings.catch_warnings():
            warnings.filterwarnings(
                "ignore",
                message="Unrecognized options detected.*",
                category=OptimizeWarning,
            )
            lp = linprog(
                objective,
                A_ub=-a[ix, :],
                b_ub=-combined.rhs[ix],
                method="highs-ds",
                options={"threads": 1},
            )
        require(lp.success, lp.message)
        hits = [
            j
            for j, t in zip(active, lp.ineqlin.marginals[n:], strict=True)
            if t < -1e-8
        ]
        print(lp.fun + bank.base, len(hits), hits, flush=True)
        return hits if lp.fun + bank.base > target + 1e-7 else None

    subset = test(list(range(len(candidates))))
    require(subset, "no rational gain")
    for j in subset.copy():
        if j in subset:
            trial = test([t for t in subset if t != j])
            if trial is not None:
                subset = trial
    return [candidates[j] for j in subset]


def deletions(args):
    """Check that the entire addition is needed, relative to this bank."""
    folder = args.out / "d1"
    native = args.root / "records/d1/first/bank.txt"
    require(
        c.pack.sha(native.read_bytes())
        == "1f20794898988598417e9e4401453e516efa656eab476067eb6eed7269cdcec1",
        "d1 bank",
    )
    bank = banks.load(native)
    keys, _ = records.names(native)
    proof = (folder / "proof.txt").read_bytes()
    source = (folder / "source.pb").read_bytes()
    if args.check:
        with TemporaryDirectory() as d:
            out = Path(d)
            (out / "logs").mkdir()
            checked = c.pack.history.verify(
                args.out,
                args.binary.resolve(),
                out,
                c.pack.bank.spec_for("d1"),
                "d1",
                c.pack.sha(source),
                c.pack.sha(proof),
            )
            require(checked["lower"] == 11007, "wrong proof")
    _, receipt = c.points.receipt(proof.decode())
    order = []
    for row in receipt["topology_certify_hybrid"]:
        order.append(c.recipe(row, order))
    chosen = [
        checker.unkey(k, j) for k, j in json.loads((folder / "rows.json").read_bytes())
    ]
    require(
        set(order) - set(keys) == set(chosen) and len(chosen) == len(set(chosen)),
        "extra support",
    )
    obs, ref = checker.observations("d1")
    rows = np.zeros((len(chosen), bank.columns), dtype=np.int64)
    for j, k in enumerate(chosen):
        require(k[0] == "q", "expected projection")
        a, b = checker.price(k, obs, ref, {})
        require(
            b == 1 and len(a) == 2 and set(a.values()) == {1}, "expected conflict pair"
        )
        for i in a:
            rows[j, i - 1] = 1
    old = banks.decode(
        (args.root / "records/d1/second/points.txt").read_bytes(), b"POINTS2"
    )
    require(len(old) == 16 and np.all(bank.verify(old) == 11006), "old points")
    hits = old @ rows.T < 1
    for j, k in enumerate(chosen):
        path = folder / f"drop-{j}.txt"
        if args.check:
            p = banks.decode(path.read_bytes(), b"POINTS2")
        else:
            remaining = np.delete(rows, j, axis=0)
            p = old[np.all(old @ remaining.T >= 1, axis=1)][:1]
            if not len(p):
                trial = banks.Bank(
                    bank.sites,
                    bank.base,
                    vstack([bank.rows, remaining], format="csr"),
                    np.r_[bank.rhs, [1] * len(remaining)],
                    bank.labels,
                )
                v, _ = banks.feasibility(trial, banks.groups(trial), 11006, 40)
                require(v is not None, "deletion unresolved")
                p = v[None, :]
            path.write_bytes(banks.wire(p))
        require(len(p) == 1 and bank.verify(p)[0] == 11006, "wrong ceiling")
        require(
            np.array_equal(p[0] @ rows.T < 1, np.arange(len(rows)) == j),
            "wrong exclusion",
        )
        print(j, k[1][1], "hits", int(hits[:, j].sum()), "deletion checked", flush=True)


def run(args):
    native = args.root / "records/d1/first/bank.txt"
    keys, _ = records.names(native)
    base, rows, decode = residues.restore(c.ROOT, "d1")
    for k in keys:
        decode(*c.describe(k))
    baseline = rows.copy()
    for path in sorted((c.PRIOR / "cliques/d1").glob("round-*.json")):
        for k, j, _, __ in json.loads(path.read_bytes())["terms"]:
            decode(k, j)
    candidates = [k for k in rows if k not in baseline and k[0] == "q"]
    require(len(candidates) == 73, "unexpected historical pool")
    subset = trim(banks.load(native), rows, candidates, 11006)
    folder = args.out / "d1"
    folder.mkdir(parents=True)
    (args.out / "logs").mkdir()
    (folder / "rows.json").write_bytes(c.pack.encode([c.describe(k) for k in subset]))
    for drop in [None, *subset]:
        sub = baseline | {k: rows[k] for k in subset if k != drop}
        z, m, _ = c.pack_lp(sub, base)
        obj = c.charge(sub, base, m)
        print("omit", drop, z, obj["bonus"], obj["endpoint"], flush=True)
        if drop is None:
            c.publish(args, "d1", obj)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("root", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("--binary", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    args.binary = args.binary or args.root / "final/install/bin/larch3"
    if not args.check:
        run(args)
    deletions(args)
