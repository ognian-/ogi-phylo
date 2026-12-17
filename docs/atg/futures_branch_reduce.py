"""Find a small set of extra native ingredients that excludes a distance layer."""

import argparse
from pathlib import Path

import numpy as np
from alternatives_branch import Projection
from construct_records import encode, require
from futures_branch import layer
from preserve_branch import bi
from stitches_branch import read
from stitches_branch_summary import greedy
from turns_branch import load


def generate(lib, rows, rhs, t, degree):
    gap = rows @ t - rhs
    require(
        gap.min(initial=0) >= 0
        and min(rows.data, default=0) >= 0
        and max(rows.data, default=0) < 255,
        "range",
    )
    ids = np.flatnonzero(gap < (degree + 1) * rows.max(axis=1).toarray().ravel())
    ids = ids[np.argsort(rows.getnnz(axis=1)[ids], kind="stable")]
    cols = np.ascontiguousarray(rows[ids].T.astype(np.uint8).toarray(order="C"))
    z, s, u = layer(lib, cols, gap[ids], t, degree=degree)
    return z, s, ids[u]


def differences(t, z, d):
    change = np.zeros((len(z), len(t)), dtype=np.int64)
    for i in range(2 * d + 1):
        change[np.arange(len(z)), z[:, i]] += 1 if i < d else -1
    return change


def run(a):
    t = np.loadtxt(a.anchor, dtype=np.int64)
    b, _d = load(a.prefix)
    base = sorted(bi.terms(read(a.tree)) | set(read(a.cover)["selected"]))
    p = Projection(b)
    rows = p.bank.rows
    rhs = p.bank.rhs
    z, s, _ = generate(a.lib, rows[base], rhs[base], t, a.degree)
    print("subset", len(base), len(z), s, flush=True)
    np.save(a.out.with_suffix(".npy"), z)
    change = differences(t, z, a.degree)
    cols = np.flatnonzero((change != 0).any(axis=0))
    gap = rows @ t - rhs
    # Keep one representative for each nonzero response bit pattern.
    signatures = {}
    h = rows[:, cols].tocsr()
    step = max(8, min(2048, 20000000 // max(len(z), 1)))
    for i in range(0, len(b.rhs), step):
        stop = min(i + step, len(b.rhs))
        hits = h[i:stop] @ change[:, cols].T < (-gap[i:stop, None])
        keep = np.flatnonzero(hits.any(axis=1))
        if not len(keep):
            continue
        masks = np.packbits(hits[keep], axis=1)
        for k, r in zip(keep, masks, strict=True):
            signatures.setdefault(r.tobytes(), int(i + k))
        require(len(signatures) * len(z) < 800_000_000, "support capacity")
    selected = []
    live = list(range(len(z)))
    if signatures:
        keys = list(signatures)
        hits = np.unpackbits(
            np.frombuffer(b"".join(keys), dtype=np.uint8).reshape(len(keys), -1),
            axis=1,
            count=len(z),
        ).astype(bool)
        selected = [signatures[keys[i]] for i in greedy(hits)]
        live = np.flatnonzero(~hits.any(axis=0)).tolist()
    print(
        "signatures",
        len(signatures),
        "extra",
        len(selected),
        selected[:12],
        "surviving",
        len(live),
        flush=True,
    )
    a.out.with_suffix(".json").write_bytes(
        encode(
            {
                "stats": s,
                "candidates": len(z),
                "extra": selected,
                "live": live,
                "selected": sorted(set(read(a.cover)["selected"]) | set(selected)),
            }
        )
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    for k in ("lib", "prefix", "anchor", "tree", "cover", "out"):
        cli.add_argument(k, type=Path)
    cli.add_argument("--degree", type=int, default=2)
    run(cli.parse_args())
