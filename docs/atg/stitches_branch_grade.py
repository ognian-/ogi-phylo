"""Price distinct integer families exactly, preserving each menu's marginal response."""

import argparse
from pathlib import Path

import numpy as np
from construct_records import encode, sha
from scipy import sparse
from stitches_branch import output, panel
from stitches_branch_price import claim, menus


def run(a):
    x = panel(a.panels)
    alive = np.ones(len(x), dtype=bool)
    stats = []
    for f, rows in menus(a.menus):
        ms = [claim(q) for q in rows]
        if not len(ms):
            continue
        cols = np.concatenate([q for q, d in ms])
        rhs = np.array([d for q, d in ms], dtype=np.int64)
        ind = np.r_[0, np.cumsum([len(q) for q, d in ms])]
        b = sparse.csr_matrix(
            (np.ones(len(cols), dtype=np.int64), cols, ind), shape=(len(rows), 667)
        )
        misses = b @ x[:, :667].T < rhs[:, None]
        anyhit = misses.any(axis=0)
        record = {
            "name": str(f),
            "rows": len(rows),
            "hits": int(anyhit.sum()),
            "marginal": int((alive & anyhit).sum()),
            "sha256": sha(f.read_bytes()),
            "failures": np.flatnonzero(anyhit).tolist(),
        }
        stats.append(record)
        print(f.name, len(rows), record["hits"], record["marginal"])
        alive &= ~anyhit
    print("survive", int(alive.sum()), len(x), np.flatnonzero(alive)[:30])
    if alive.any():
        output(a.out, x[alive])
    a.out.with_suffix(".summary").write_bytes(
        encode({"menus": stats, "n": len(x), "survive": np.flatnonzero(alive).tolist()})
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("out", type=Path)
    cli.add_argument("panels", nargs="+", type=Path)
    cli.add_argument("--menus", nargs="+", type=Path, required=True)
    run(cli.parse_args())
