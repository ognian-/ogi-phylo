"""Cross-check every E4 assignment against the cumulative d10 discovery bank."""

import argparse
from pathlib import Path

import numpy as np
from construct_records import encode, require
from futures_branch_reduce import differences
from futures_branch_roster import read_layer
from stitches_branch import output, read
from stitches_branch_summary import greedy
from turns_branch import load


def lift(b, x):
    y = np.zeros((len(x), 1441), np.int64)
    y[:, :667] = x
    c = (b.rows[487] @ y.T).ravel() - b.rhs[487]
    y[c >= 1, 910] = 1
    y[c < 1, 685] = 1
    y[c < 1, 806] = 1
    return y


def hits(b, y, t):
    # All rows are evaluated. Only changed columns of the matrix need repeated products.
    anchor = np.r_[t, np.zeros(1441 - 667, dtype=np.int64)]
    gap = b.rows @ anchor - b.rhs
    delta = y - anchor
    cols = np.flatnonzero(np.any(delta != 0, axis=0))
    D = delta[:, cols].T.copy()
    A = b.rows[:, cols]
    out = {}
    for l in range(0, len(b.rhs), 4096):
        w = slice(l, l + 4096)
        bad = A[w] @ D < -gap[w, None]
        for j in np.flatnonzero(np.any(bad, axis=1)):
            out.setdefault(np.packbits(bad[j]).tobytes(), int(l + j))
    if not out:
        return np.ones(len(y), bool), {}
    M = np.unpackbits(
        np.frombuffer(b"".join(out), np.uint8).reshape(len(out), -1),
        axis=1,
        count=len(y),
    ).astype(bool)
    ids = list(out.values())
    layers = greedy(M)
    return ~M.any(axis=0), {ids[j]: np.flatnonzero(M[j]).tolist() for j in layers}


def run(a):
    t = np.loadtxt(a.anchor, dtype=np.int64)
    z = np.load(a.moves)
    x = differences(t, z, 4) + t
    require(
        len(x) == len(np.unique(x, axis=0))
        and np.min(x) >= 0
        and (x.sum(axis=1) == 253).all()
        and (np.maximum(x - t, 0).sum(axis=1) == 4).all(),
        "distinct E4",
    )
    old = read_layer(a.previous, "d4")[:, :667]
    isnew = np.array([not np.any(np.all(y == old, axis=1)) for y in x])
    print("all", len(x), "novel", isnew.sum(), flush=True)
    b, _d = load(a.prefix)
    both = np.vstack(
        [read_layer(a.previous, "d3")[read(a.previous / "grade.json")["d3"], :667], x]
    )
    y = lift(b, both)
    live, cover = hits(b, y, t)
    survivors = np.flatnonzero(live[3:])
    print(
        "E3",
        live[:3].sum(),
        "E4",
        len(survivors),
        "new",
        sum(isnew[survivors]),
        "cover",
        len(cover),
        flush=True,
    )
    new = survivors[isnew[survivors]]
    output(a.out, y[3:][survivors])
    output(a.out.with_name(a.out.name + "new"), y[3:][new])
    result = {
        "input": len(x),
        "bank": len(b.rhs),
        "d3": np.flatnonzero(live[:3]).tolist(),
        "d4": survivors.tolist(),
        "new": new.tolist(),
        "cover": cover,
    }
    if a.cases:
        from reversals_growth_check import check

        for path in a.cases:
            m = check(a.previous.parent / "split/final/source.pb", path)
            keep = np.array([not m(r.tolist()) for r in y])
            print(
                path.name,
                "E3",
                (live[:3] & keep[:3]).sum(),
                "E4",
                (live[3:] & keep[3:]).sum(),
                flush=True,
            )
            result[path.name] = np.flatnonzero(live & ~keep).tolist()
            live &= keep
        result["offline_survivors"] = np.flatnonzero(live[3:]).tolist()
    a.out.with_suffix(".json").write_bytes(encode(result))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    for k in ("anchor", "moves", "previous", "prefix", "out"):
        cli.add_argument(k, type=Path)
    cli.add_argument("cases", type=Path, nargs="*")
    run(cli.parse_args())
