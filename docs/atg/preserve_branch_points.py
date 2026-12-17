"""Enumerate site-unit substitutions, always checking all original integer inequalities."""

import argparse
from pathlib import Path

import construct_records_bank as banks
import numpy as np
import preserve_branch as br
from construct_records import encode, require, sha


def neighbors(bank, cols, p):
    slack = bank.evaluate(p[None, :])[:, 0]
    require(slack.min() >= 0, "invalid starting vector")
    # Removing a unit of coordinate i can only break the rows in this list.
    # A replacement must have positive coefficient in each of these rows.
    for i in np.flatnonzero(p[: bank.sites]):
        a, z = cols.indptr[i : i + 2]
        row = cols.indices[a:z]
        tight = row[cols.data[a:z] > slack[row]]
        if len(tight):
            targets = set(range(bank.sites))
            for k in tight:
                a, z = bank.rows.indptr[k : k + 2]
                targets.intersection_update(bank.rows.indices[a:z])
                if len(targets) <= 1:
                    break
        else:
            targets = set(range(bank.sites))
        for j in sorted(targets - {i}):
            x = p.copy()
            x[i] -= 1
            x[j] += 1
            if (bank.evaluate(x[None, :]) >= 0).all():
                yield x


def expand(bank, points, limit):
    require(1 <= limit <= 64, "bundle extent")
    cols = bank.rows.tocsc()
    out = {p.tobytes(): p for p in points}
    require(len(out) <= limit, "too many seeds")
    n = 0
    while n < len(out) and len(out) < limit:
        first = list(out.values())[n]
        for x in neighbors(bank, cols, first):
            out[x.tobytes()] = x
            if len(out) == limit:
                break
        n += 1
    return np.array(list(out.values()))


def run(args):
    b, *_ = br.bi.problem(args.out.parent, args.prefix)
    p = np.vstack([banks.decode(f.read_bytes(), b"POINTS2") for f in args.inputs])
    if args.check:
        slack = b.evaluate(p)
        obj = b.objective(p)
        status = {
            "cost": obj.tolist(),
            "rows": len(b.rhs),
            "miss": (slack < 0).sum(axis=0).tolist(),
            "min": slack.min(axis=0).tolist(),
            "ids": [sha(banks.wire(q[None, :])) for q in p],
        }
        args.out.write_bytes(encode(status))
        print(status)
        return
    require((b.verify(p) == args.target).all(), "input budgets")
    out = expand(b, p, args.limit)
    require((b.verify(out) == args.target).all(), "output budgets")
    args.out.write_bytes(banks.wire(out))
    print("full survivors", len(out), len(b.rhs), sha(args.out.read_bytes()))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("prefix", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("inputs", type=Path, nargs="+")
    cli.add_argument("--target", type=int, default=624)
    cli.add_argument("--limit", type=int, default=64)
    cli.add_argument("--check", action="store_true")
    run(cli.parse_args())
