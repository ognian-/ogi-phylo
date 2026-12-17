"""Price new response families on a complete archived bank and cache a reproducible snapshot."""

import argparse
import time
from pathlib import Path

import numpy as np
from active_parity import restore
from alternatives_dual import save
from bundles_integer import problem
from construct_records_bank import decode
from cursors_dual_search import expand, offers
from foundry_face import digest, require
from scipy import sparse


def price(folder, prefix, files, name, points):
    start = time.process_time()
    b, s, recipes, d = problem(folder, prefix)
    del s, recipes
    rows = offers(files)
    n = len(b.rhs)
    b = expand(b, rows)
    k = len(b.rhs)
    a = np.flatnonzero(b.rhs[n:] - b.rows[n:] @ d["x"] > 1e-6) + n
    active = np.r_[d["active"][d["y"] > 1e-9], a]
    v, x, y, act = restore(b, b.rows, b.rhs, active, trace=True)
    require(
        min(y) > -1e-6
        and np.max(b.rhs - b.rows @ x) < 1e-6
        and abs(v - b.base - b.rhs[act] @ y) < 1e-5,
        "fit",
    )
    output = folder / name
    sparse.save_npz(output.with_suffix(".csr.npz"), b.rows, compressed=False)
    np.savez(output.with_suffix(".npz"), active=act, y=y, x=x, B=b.rhs)
    used = act[(act >= n) & (y > 1e-9)] - n
    info = {
        "prefix": str(prefix),
        "files": {str(f): digest(f) for f in files},
        "rows": k,
        "prior": n,
        "violated": len(a),
        "paid": used.tolist(),
        "original": float(b.base + d["x"][:667].sum()),
        "added": float(v),
    }
    if points:
        pts = decode(points.read_bytes(), b"POINTS2")
        survivors = np.flatnonzero(np.min(b.evaluate(pts), axis=0) >= 0)
        info["surviving"] = survivors.tolist()
    info["cpu"] = time.process_time() - start
    print(info, flush=True)
    save(output.with_suffix(".info"), info)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("folder", type=Path)
    p.add_argument("prefix", type=Path)
    p.add_argument("name")
    p.add_argument("offers", type=Path, nargs="+")
    p.add_argument("--points", type=Path)
    a = p.parse_args()
    price(a.folder, a.prefix, a.offers, a.name, a.points)
