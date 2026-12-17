"""Reprice single-operand mutations around ambiguous fiber witnesses."""

import argparse
from pathlib import Path

import numpy as np
from construct_records import encode, require
from cursors_growth_pairs import prices
from futures_branch_roster import read_layer
from repairs_triple_data import profiles
from stitches_branch import read
from stitches_branch_price import claim
from stitches_triple_audit import blocked


def variants(center, down):
    s = set(center)
    for x in [None, *center]:
        rem = s if x is None else s - {x}
        if x is not None:
            yield tuple(sorted(rem))
        if len(rem) < 32:
            for j in down - s:
                yield tuple(sorted(rem | {j}))


def run(a):
    rows = [row for f in a.menus for row in read(f) if row[-1] == "f"]
    anchors = read(a.root / "grade.json")
    X = read_layer(a.root, "d3")[anchors["d3"], :667]
    down = {j for z in anchors["moves"] for j in z[3:]}
    if a.broad:
        down = {j for z in read(a.root / "d3.json")["moves"] for j in z[3:]}
    raw = np.load(a.cursors / "dual/base.npz")["raw"]
    single = raw.max(1).astype(int)
    sets = {tuple(s) for row in rows for s in row[0]}
    keys = sorted(sets | {k for s in sets for k in variants(s, down)})
    idx = {s: j for j, s in enumerate(keys)}
    print("probes", len(rows), len(keys), flush=True)
    M, _, _, charge, _ = prices(a.cursors / "growth", raw, keys, single)
    for parts, d, _, _ in rows:
        for s, b in zip(parts, d, strict=True):
            i = idx[tuple(s)]
            charge[i] = max(charge[i], b)
    q = M @ X.T - charge[:, None]
    viable = np.flatnonzero((q.min(axis=1) <= 3) & (charge > 0))
    labels, _ = profiles(raw.astype(np.uint64), [keys[j] for j in viable])
    table = {int(i): s.tolist() for i, s in zip(viable, labels, strict=True)}
    print("viable", len(viable), "direct", int((q.min(axis=1) < 0).sum()), flush=True)
    offers = {}
    checked = 0
    for parts, _, _, _ in rows:
        for j, s in enumerate(parts):
            ids = [idx[tuple(v)] for v in parts]
            for k in variants(s, down):
                ids[j] = idx[k]
                if not all(i in table for i in ids) or len(set(ids)) != 3:
                    continue
                l, r, t = q[ids]
                if not np.any((l == 1) & ((r == 0) | (t == 0))):
                    continue
                checked += 1
                rank = blocked(*(table[i] for i in ids))
                if not rank:
                    continue
                hit = l + r + t < 2 if rank == 2 else 3 * l + 2 * r + 2 * t < 2 * rank
                if hit.any():
                    record = [
                        [list(keys[i]) for i in ids],
                        [int(charge[i]) for i in ids],
                        int(rank),
                        "f",
                    ]
                    c, b = claim(record)
                    require(np.array_equal(hit, X[:, c].sum(axis=1) < b), "response")
                    offers.setdefault(tuple(hit.tolist()), record)
    print("checked", checked, "hit", list(offers), flush=True)
    a.out.write_bytes(encode(list(offers.values())))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    for k in ("root", "cursors", "out"):
        cli.add_argument(k, type=Path)
    cli.add_argument("menus", type=Path, nargs="+")
    cli.add_argument("--broad", action="store_true")
    run(cli.parse_args())
