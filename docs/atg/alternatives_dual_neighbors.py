"""Enumerate exact near replacements and validate against the complete bank."""

import argparse
import time
from pathlib import Path

import numpy as np
from alternatives_dual import save
from alternatives_dual_data import load, p0
from foundry_face import require
from preserve_cover import Engine


def neighbors(folder, root, limit):
    t = time.process_time()
    b = load(folder)
    seeds = p0(root)
    require(np.all(b.verify(seeds) == 625), "seed")
    e = Engine(folder / "fast.so", b.rows, b.rhs)
    results = []
    print("loaded", time.process_time() - t, flush=True)
    for j, p in enumerate(seeds):
        for d in [1, 2]:
            begin = time.process_time()
            hits, stats = e.search(p, d, 625, limit)
            arr = np.array(hits, np.int64).reshape(-1, b.columns)
            require(
                np.all(np.abs(arr - p).sum(axis=1) == 2 * d)
                and not np.any(arr[:, 667:] != p[None, 667:]),
                "movement",
            )
            result = {
                "seed": j,
                "drops": d,
                "hits": len(hits),
                "visits": stats.tolist(),
                "cpu": time.process_time() - begin,
                "truncated": len(hits) == limit,
            }
            print(result, flush=True)
            np.save(folder / f"edit-{j}-{d}.npy", arr)
            results.append(result)
            save(folder / "edits.json", results)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("folder", type=Path)
    p.add_argument("--root", type=Path, default=Path("../ogi-phylo-results"))
    p.add_argument("--limit", type=int, default=512)
    a = p.parse_args()
    neighbors(a.folder, a.root, a.limit)
