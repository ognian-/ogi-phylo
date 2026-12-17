"""Finite integer panels and the exact fixed-coordinate restriction for d10."""

import json
from pathlib import Path

import numpy as np
from construct_records import require
from construct_records_bank import decode, wire
from turns_branch import load


def read(path):
    return json.loads(path.read_bytes())


def panel(paths):
    pts = {}
    for path in paths:
        x = decode(path.read_bytes(), b"POINTS2")
        require(
            x.shape[1] == 1441
            and (x[:, :667].sum(axis=1) == 253).all()
            and (x >= 0).all(),
            "628 panel",
        )
        for p in x:
            pts.setdefault(p[:667].tobytes(), p)
    return np.stack(list(pts.values()))


def output(parent, pts):
    for i in range(0, len(pts), 64):
        parent.with_suffix(f".{i // 64}.points" if i else ".points").write_bytes(
            wire(pts[i : i + 64])
        )


def reduced(A, lo, hi, rhs):
    require(
        A.shape[1] == len(lo) == len(hi)
        and np.all(lo <= hi)
        and lo.dtype == hi.dtype == np.int64
        and np.all(lo >= 0)
        and np.max(hi) <= 253,
        "extent",
    )
    ids = np.flatnonzero(lo < hi)
    debit = rhs - A @ lo
    idx = np.flatnonzero(debit > 0)
    require(np.max(debit, initial=0) < 255 and (A.data.max(initial=0) < 255), "range")
    dense = A[idx][:, ids].toarray()
    require(dense.min(initial=0) >= 0 and dense.max(initial=0) < 255, "monotone")
    # Identical restricted coefficient and unpaid-debit tuples collapse.
    raw = np.column_stack([dense, debit[idx]]).astype(np.uint8)
    width = len(ids) + 1
    packed = raw.view(("V", width)).ravel()
    _, order = np.unique(packed, return_index=True)
    red = raw[order]
    print(
        "free",
        len(ids),
        "residual",
        253 - lo[:667].sum(),
        "rows",
        len(idx),
        "unique",
        len(red),
        flush=True,
    )
    return ids, red, idx[order]


def scan(b, points, out, slack=False):
    from alternatives_branch import Projection

    low = points.min(axis=0)
    high = points.max(axis=0)
    require(np.array_equal(low[667:], high[667:]), "common occurrences")
    if slack:
        mask = low[:667] != high[:667]
        low[:667][mask] = np.maximum(low[:667][mask] - 1, 0)
        high[:667][mask] += 1
    pr = Projection(b)
    ids, red, src = reduced(pr.bank.rows, low[:667], high[:667], pr.bank.rhs)
    rows = b.rows
    relaxed = np.flatnonzero(rows[:, 667:].getnnz(axis=1))
    # For every assignment in the box, the same occurrence extension
    # works if all affected rows hold at its coordinate-wise minimum.
    failed = relaxed[(rows[relaxed] @ low) < b.rhs[relaxed]]
    print("mixed", len(relaxed), len(failed), "sites", ids.tolist(), flush=True)
    private = (rows[failed][:, ids].toarray(), b.rhs[failed] - rows[failed] @ low)
    np.savez(
        out.with_suffix(".box.npz"),
        low=low,
        high=high,
        ids=ids,
        red=red,
        src=src,
        aux=private[0],
        debit=private[1],
    )


if __name__ == "__main__":
    import argparse

    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("old", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("panels", type=Path, nargs="+")
    cli.add_argument("--widen", action="store_true")
    a = cli.parse_args()
    b, d = load(a.old)
    p = panel(a.panels)
    output(a.out, p)
    scan(b, p, a.out, a.widen)
