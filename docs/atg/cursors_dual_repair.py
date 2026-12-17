"""Find least-cost replacements in the d10 site metric and check full occurrence lifts."""

import argparse
import time
from pathlib import Path

import numpy as np
from alternatives_branch import Projection
from alternatives_dual import save
from construct_records_bank import Bank, wire
from foundry_face import require
from preserve_cover import Engine
from scipy import sparse


def run(a):
    t = time.process_time()
    f = a.folder
    d = np.load(f / "base.npz")
    seeds = d["points"]
    base = f / a.start
    data = np.load(base.with_suffix(".npz"))
    b = Bank(667, 375, sparse.load_npz(base.with_suffix(".csr.npz")), data["B"], {})
    pr = Projection(b)
    P = pr.bank
    rows = sparse.hstack(
        [P.rows, sparse.csr_matrix((len(P.rhs), 774), dtype=np.int64)], format="csr"
    )
    eg = Engine(a.lib, rows, P.rhs)
    print("ready", len(seeds), len(b.rhs), time.process_time() - t, flush=True)
    found = {}
    records = []
    best = np.full(len(seeds), -1)
    for drop in range(a.depth + 1):
        for i in np.flatnonzero(best < 0):
            if drop == 2 and i >= a.strong:
                continue
            seed = seeds[i]
            pts, stats = eg.search(seed, drop, a.target, a.limit)
            if pts:
                x = np.stack(pts)[:, :667]
                require(
                    np.all(np.maximum(seed[:667] - x, 0).sum(axis=1) == drop),
                    "distance",
                )
                for j in range(0, len(x), 16):
                    for row in pr.lift(x[j : j + 16]):
                        found[row[:667].tobytes()] = row
                best[i] = drop
            row = {
                "seed": int(i),
                "drop": drop,
                "found": len(pts),
                "visits": stats.tolist(),
                "cap": len(pts) == a.limit,
                "unique": len(found),
                "cpu": time.process_time() - t,
            }
            records.append(row)
            if i % 5 == 0 or len(pts):
                print(row, flush=True)
            if pts and len(found) <= a.limit:
                (f / (a.name + ".early")).write_bytes(
                    wire(np.stack(list(found.values()))[:64])
                )
        print(
            "depth",
            drop,
            "remaining",
            sum(best < 0),
            "count",
            len(found),
            "cpu",
            time.process_time() - t,
            flush=True,
        )
        for j in range(0, len(found), 64):
            suffix = "" if not j else "." + str(j // 64)
            (f / (a.name + suffix + ".points")).write_bytes(
                wire(np.stack(list(found.values())[j : j + 64]))
            )
        save(
            f / (a.name + "-log.json"),
            {
                "best": best.tolist(),
                "records": records,
                "target": a.target,
                "source": a.start,
            },
        )


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("folder", type=Path)
    p.add_argument("lib", type=Path)
    p.add_argument("name")
    p.add_argument("--start", default="joined")
    p.add_argument("--depth", type=int, choices=[0, 1, 2], default=1)
    p.add_argument("--strong", type=int, default=5)
    p.add_argument("--limit", type=int, default=32)
    p.add_argument("--target", type=int, default=626)
    run(p.parse_args())
