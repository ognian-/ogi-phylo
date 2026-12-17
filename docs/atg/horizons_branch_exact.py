"""Bracket finite d10 LP objectives by independent exact feasible vectors."""

from argparse import ArgumentParser
from fractions import Fraction
from pathlib import Path

import numpy as np
from construct_records import encode, require, sha
from horizons_branch_price import matrix
from stitches_branch import read
from turns_branch import load

D = 10**10


def check(b, r):
    rhs = b.rhs
    y = np.zeros(len(rhs), np.int64)
    for i, n in r["support"]:
        require(y[i] == 0 and 0 <= i < len(y) and 0 < n < 10**13, "support extent")
        y[i] = n
    x = np.array(r["x"], dtype=np.int64)
    require(
        min(x) >= 0
        and x.shape == (1441,)
        and max(x) < 10**13
        and 0 < r["denominator"] < 10**13,
        "values",
    )
    rowwidth = int(np.diff(b.rows.indptr).max())
    vmax = max(abs(int(b.rows.data.min())), abs(int(b.rows.data.max())))
    require(
        rowwidth * vmax * int(max(x)) + int(rhs.max()) * D < 2**63
        and sum(map(int, y)) * vmax < 2**63,
        "dot-product limits",
    )
    charged = b.rows.T @ y
    require(
        (charged[:667] <= r["denominator"]).all() and (charged[667:] <= 0).all(),
        "negative residual",
    )
    require((b.rows @ x >= D * rhs).all(), "upper point violates row")
    low = 375 + Fraction(
        sum(int(rhs[i]) * n for i, n in r["support"]), r["denominator"]
    )
    high = 375 + Fraction(sum(map(int, x[:667])), D)
    require(low <= high, "inverted interval")
    return low, high


def recover(b, d):
    ids = d["active"]
    weight = np.floor(D * d["y"].clip(min=0)).astype(np.int64)
    used = weight > 0
    z = b.rows[ids[used]].T @ weight[used]
    require((z[667:] <= 0).all(), "occurrence overcharge")
    pt = np.ceil(D * d["x"].clip(min=0)).astype(np.int64)
    short = D * b.rhs - b.rows @ pt
    # The only negative entries multiply free occurrence counts. Top up a
    # positive site coordinate anywhere a ceiling step consumed too much.
    for j in np.flatnonzero(short > 0):
        i = b.rows[j].indices
        require(i.min() < 667, "no charged site")
        pt[i.min()] += short[j]
    return {
        "support": sorted(
            [[int(i), int(n)] for i, n in zip(ids[used], weight[used], strict=True)]
        ),
        "denominator": max(D, int(z[:667].max())),
        "point_denominator": D,
        "x": pt.tolist(),
        "rows": len(b.rhs),
    }


def run(a):
    report = {}
    for path in (a.base, a.strong):
        b, d = load(path)
        key = path.name
        r = read(a.out)[key] if a.check else recover(b, d)
        low, high = check(b, r)
        r.update(lower=str(low), upper=str(high))
        report[key] = r
        print(
            key,
            low,
            high,
            float(low),
            float(high),
            "width",
            float(high - low),
            flush=True,
        )
        if path == a.base:
            n = len(b.rhs)
            prior = high
        else:
            additional = read(path.with_suffix(".json"))
            claims = read(a.published)
            A, B = matrix(additional, b.columns)
            require(
                (b.rows[n:] - A).nnz == 0 and np.array_equal(b.rhs[n:], B), "append"
            )
            active = [[i - n, v] for i, v in r["support"] if i >= n]
            require(all(additional[i] in claims for i, v in active), "unpublished pay")
            r["extra"] = active
            r["indices"] = [claims.index(additional[i]) for i, v in active]
            r["added_sha"] = sha(a.published.read_bytes())
            r["minimum_gain"] = str(low - prior)
            require(low > prior, "unchanged")
            print(
                "active",
                active,
                "indices",
                r["indices"],
                "minimal gain",
                float(low - prior),
                flush=True,
            )
        del b, d
    if a.check:
        require(report == read(a.out), "changed record")
    else:
        a.out.write_bytes(encode(report))


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    for k in ("base", "strong", "published", "out"):
        cli.add_argument(k, type=Path)
    cli.add_argument("--check", action="store_true")
    run(cli.parse_args())
