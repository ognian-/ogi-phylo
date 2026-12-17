"""Replay a projected d10 replacement search after adding explicit offers."""

import argparse
import json
import time
from pathlib import Path
from types import SimpleNamespace

import numpy as np
import preserve_branch as br
from alternatives_branch import Projection
from alternatives_dual import save
from construct_records_bank import Bank, wire
from cursors_dual_data import bank
from foundry_face import digest, require
from scipy import sparse


def offers(paths):
    result = {}
    for path in paths:
        for cols, rhs in json.loads(path.read_text()):
            require(
                type(rhs) is int
                and 0 < rhs < 10000
                and 0 < len(cols) < 2000
                and all(type(j) is int and 0 <= j < 667 for j in cols),
                "row format",
            )
            key = tuple(sorted(cols))
            result[key] = max(result.get(key, 0), rhs)
    return list(result.items())


def expand(b, rows):
    if not rows:
        return b
    off = np.cumsum([0] + [len(c) for c, v in rows])
    col = np.fromiter((i for c, v in rows for i in c), np.int32)
    matrix = sparse.csr_matrix(
        (np.ones(len(col), np.int64), col, off), shape=(len(rows), b.columns)
    )
    matrix.sum_duplicates()
    return Bank(
        b.sites,
        b.base,
        sparse.vstack((b.rows, matrix), format="csr"),
        np.r_[b.rhs, [v for c, v in rows]],
        {},
    )


def solve(folder, files, tag, seconds=180, seed=0, probes=7):
    start = time.process_time()
    b = bank(folder)
    n = len(b.rhs)
    rows = offers(files)
    b = expand(b, rows)
    d = np.load(folder / "base.npz")
    pr = Projection(b)
    active = np.r_[d["paid"], np.arange(n, len(b.rhs))]
    a = SimpleNamespace(
        name=tag,
        root=folder,
        near=seed >= 0,
        probes=probes,
        seconds=seconds,
        rounds=3,
        pivots=0,
        batch=32,
        keep=470,
        target=625,
    )
    solver = br.Solver(
        pr.bank,
        pr.start({"active": active, "y": np.ones(len(active))}),
        d["points"][max(0, seed), :667],
        a,
    )
    out = folder / tag
    info = {
        "files": {str(f): digest(f) for f in files},
        "rows": len(rows),
        "seed": seed,
        "probes": probes,
    }
    try:
        tree = solver.visit("")
    except br.Limit:
        info.update(status="limit")
    except br.bi.Survivor as win:
        pt = pr.lift(win.args[0][None, :])
        require(b.verify(pt)[0] == 625, "checked survivor")
        out.with_suffix(".point").write_bytes(wire(pt))
        distance = abs(d["points"][:, :667] - pt[0, :667]).sum(axis=1) // 2
        info.update(
            status="replacement",
            nearest=int(min(distance)),
            nearest_seed=int(np.argmin(distance)),
        )
    else:
        full = pr.expand(tree)
        exact = br.bi.assess(b, 625, full)
        save(out.with_suffix(".tree"), full)
        save(out.with_suffix(".leaves"), exact)
        info.update(status="conditional-prune", leaves=len(exact))
    info.update(cpu=time.process_time() - start, count=solver.count, clock=solver.log)
    save(out.with_suffix(".stats"), info)
    print({k: v for k, v in info.items() if k != "clock"}, flush=True)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("folder", type=Path)
    p.add_argument("tag")
    p.add_argument("offers", type=Path, nargs="+")
    p.add_argument("--seed", type=int, default=0)
    p.add_argument("--seconds", type=int, default=180)
    p.add_argument("--probes", type=int, default=7)
    a = p.parse_args()
    solve(a.folder, a.offers, a.tag, a.seconds, a.seed, a.probes)
