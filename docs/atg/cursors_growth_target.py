"""Look for paired cuts against newly surviving full integer assignments."""

import argparse
import json
from pathlib import Path

import numpy as np
from construct_records import require
from construct_records_bank import Bank, decode
from cursors_branch_price import price
from cursors_dual_reprice import clean_rows, pack
from scipy import sparse


def main(a):
    d = np.load(a.start.with_suffix(".npz"))
    q = decode(a.point.read_bytes(), b"POINTS2")
    b = Bank(667, 375, sparse.load_npz(a.start.with_suffix(".csr.npz")), d["B"], {})
    require(b.verify(q).tolist() == [627], "witness must survive")
    raw = np.load(a.raw)["raw"]
    ids = clean_rows(b, a.extent)
    gap = b.rows @ q[0] - b.rhs
    slack = b.rows @ d["x"] - b.rhs
    choices = ids[gap[ids] < 1]
    active_ids = d["active"][d["y"] > 1.0e-9]
    paid = np.intersect1d(choices, active_ids)
    rng = np.random.default_rng(a.seed)
    order = np.r_[paid, rng.permutation(np.setdiff1d(choices, paid))][: a.limit]
    print("tight", len(choices), len(paid), len(order), flush=True)
    t = pack(b.rows, order)
    g = np.zeros((len(order), 61), np.int16)
    prices = slack[order]
    hits, stats = price(a.lib, raw, t, g, prices, len(order), True, 1000000)
    require(len(hits) < 1000000, "result cap")
    print("found", len(hits), stats.tolist(), flush=True)
    result = []
    for i, j, c, *_ in hits:
        l, r = map(int, (order[i], order[j]))
        result.append(
            [
                l,
                r,
                int(c),
                int(b.rhs[l]),
                int(b.rhs[r]),
                b.rows[l].indices.tolist(),
                b.rows[r].indices.tolist(),
            ]
        )
    a.out.write_text(json.dumps(result))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("start", type=Path)
    cli.add_argument("point", type=Path)
    cli.add_argument("raw", type=Path)
    cli.add_argument("lib", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("--extent", type=int, required=True)
    cli.add_argument("--limit", type=int, default=12000)
    cli.add_argument("--seed", type=int, default=3)
    main(cli.parse_args())
