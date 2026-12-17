"""Enumerate all d10 scores through E4 using an independently replayed v6 proof."""

import json
from argparse import ArgumentParser
from math import comb
from pathlib import Path
from time import monotonic

import bundles_integer_audit as ba
import numpy as np
from construct_records import encode, require, sha
from futures_branch import layer
from futures_branch_native import project
from futures_branch_reduce import differences, generate
from scipy import sparse
from stitches_branch_neighborhood import enumerate_once


def project_exact(rows, sites=667):
    # Every projected solution with this sign profile lifts by setting all
    # free occurrence counts to zero. Necessary for the support argument.
    require(
        all(v >= 0 if j < sites else v <= 0 for C, b in rows for j, v in C.items()),
        "signs",
    )
    A, B, idx = project(rows, n=sites)
    require(len(idx) == len(rows), "unprojectable row")
    return A, B


def support(A, tree, t):
    # Keep every column charged in *any* leaf. If an omitted column had
    # positive excess at 628, removing a unit (possibly changing its leaf)
    # gives 627 without hurting any of the rows used to rule out 627.
    paid = sorted({i for r in tree if r["kind"] == "leaf" for i, _ in ba.terms(r)})
    cols = np.flatnonzero(A[paid].getnnz(axis=0))
    require(len(cols) <= 256 and t[cols].sum() == t.sum(), "support or anchor")
    return cols


def run(a):
    s = monotonic()
    t = np.loadtxt(a.anchor, dtype=np.int64)
    require(t.shape == (667,) and int(t.sum()) == 254 and min(t) >= 0, "anchor")
    receipt = a.receipt / "proof.txt"
    source = a.receipt / "source.pb"
    if a.cached_replay:
        # Internal pipeline only. For independent reproduction use the default native replay.
        replay = json.loads((a.receipt / "replay.json").read_bytes())
        require(
            replay["binary"] == sha(a.binary.read_bytes())
            and replay["proof"] == sha(receipt.read_bytes())
            and replay["receipt"]["status"] == "verified"
            and replay["receipt"]["accepted"] == "1",
            "mismatched cached replay",
        )
    else:
        replay = ba.replay(a.receipt, a.binary)
    h, rows, tree, n = ba.reconstruct(source, receipt)
    leaves = ba.evaluate(h, rows, tree, n)
    require(
        h["hybrid_lower"] == 628
        and h["distinct_floor"] == 375
        and h["sites"] == 667
        and replay["receipt"]["lower_bound"] == "628",
        "628 premise",
    )
    A, B = project_exact(rows)
    require((A @ t >= B).all(), "negative slack")
    domain = support(A, tree, t)
    if a.matrices:
        sparse.save_npz(a.out.parent / "premises.npz", A)
        np.save(a.out.parent / "rhs.npy", B)
    print(
        "independently checked",
        len(B),
        len(leaves),
        "paid coordinates",
        len(domain),
        "clock",
        monotonic() - s,
        flush=True,
    )
    stats = {
        "anchor": sha(a.anchor.read_bytes()),
        "proof": sha(receipt.read_bytes()),
        "source": sha(source.read_bytes()),
        "replay": replay,
        "rows": len(B),
        "leaves": len(leaves),
        "domain": domain.tolist(),
    }
    # No extra coordinate is available even for a repeated increase.
    left = enumerate_once(a.small, A, B, t)
    stats["E01"] = len(left)
    for k in (2, 3):
        z, c, u = generate(a.small, A[:, domain], B, t[domain], k)
        moves = domain[z]
        stats["E" + str(k)] = {"moves": moves.tolist(), "stats": c, "count": len(z)}
        print("layer", k, "count", len(z), c, flush=True)
    require(not len(left) and not stats["E2"]["count"], "earlier survivor")
    slack = A @ t - B
    ids = np.argsort(A.getnnz(axis=1), kind="stable")
    data = np.ascontiguousarray(A[ids].T.astype(np.uint8).toarray(order="C"))
    z, c, u = layer(a.lib, data, slack[ids], t, degree=4, domain=domain)
    require(c[0] == comb(len(domain) + 3, 4) and len(set(u)) == len(u), "incomplete")
    stats["E4"] = {
        "moves": z.tolist(),
        "stats": c,
        "count": len(z),
        "promoted": ids[u].tolist(),
    }
    print("layer", 4, "count", len(z), c, flush=True)
    for k in (3, 4):
        moves = np.asarray(stats["E" + str(k)]["moves"], dtype=int).reshape(
            -1, 2 * k + 1
        )
        if not len(moves):
            continue
        X = t + differences(t, moves, k)
        require(
            np.min(X) >= 0
            and (X.sum(axis=1) == 253).all()
            and (np.maximum(X - t, 0).sum(axis=1) == k).all()
            and len(np.unique(X, axis=0)) == len(X)
            and (A @ X.T >= B[:, None]).all(),
            "witness",
        )
    print("total", monotonic() - s, flush=True)
    a.out.with_suffix(".json").write_bytes(encode(stats))
    np.save(a.out.with_suffix(".npy"), z)


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    for k in ("binary", "lib", "small", "receipt", "anchor", "out"):
        cli.add_argument(k, type=Path)
    cli.add_argument("--matrices", action="store_true")
    cli.add_argument("--cached-replay", action="store_true")
    run(cli.parse_args())
