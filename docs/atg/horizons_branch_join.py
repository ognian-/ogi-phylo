"""Combine independent path menus, assign masks and restore LP feasibility."""

from argparse import ArgumentParser
from pathlib import Path

import numpy as np
from construct_records import encode, sha
from construct_records_bank import Bank
from horizons_branch_mask import masked, weights, wire
from horizons_branch_price import matrix
from reach_records import columns, data
from repairs_branch import solve
from scipy import sparse
from stitches_branch import read
from turns_branch import load


def run(a):
    parent = a.old / "issued"
    table = weights(parent / "proof.txt")
    raw = columns(*data(parent / "source.pb"))
    claims = []
    seen = set()
    meta = []
    for f in a.menus:
        old = len(claims)
        for q in read(f):
            if "masks" not in q:
                q = masked(raw, table, q)[0]
            key = tuple(tuple(i) for i in q["terms"]), q["rhs"]
            if key not in seen:
                seen.add(key)
                claims.append(q)
        meta.append(
            {"source": str(f), "digest": sha(f.read_bytes()), "kept": len(claims) - old}
        )
    a.out.with_suffix(".json").write_bytes(encode(claims))
    a.out.with_suffix(".txt").write_text(
        "".join(
            f"topology_certify_hybrid S ordinal={i + 4950} " + wire(q) + "\n"
            for i, q in enumerate(claims)
        )
    )
    b, d = load(a.old / "more")
    A, B = matrix(claims, b.columns)
    merged = Bank(
        b.sites, b.base, sparse.vstack([b.rows, A], format="csr"), np.r_[b.rhs, B], {}
    )
    obj, paid = solve(merged, d, a.out)
    tags = (paid[paid >= len(b.rhs)] - len(b.rhs)).tolist()
    info = {
        "inputs": meta,
        "rows": len(merged.rhs),
        "claims": len(claims),
        "LP": obj,
        "active": tags,
    }
    a.out.with_suffix(".info").write_bytes(encode(info))
    print(info, flush=True)


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    cli.add_argument("old", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("menus", nargs="+", type=Path)
    run(cli.parse_args())
