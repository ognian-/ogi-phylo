"""Generate candidate hidden completions and required exterior states."""

import ctypes
import json
from argparse import ArgumentParser
from pathlib import Path
from time import monotonic

import numpy as np
from active_parity_project import incidence
from construct_records import require
from stitches_growth_grade import chunks


def fast(lib, raw, packed, height, prices, strength):
    I, P = ctypes.c_int, ctypes.c_void_p
    fn = ctypes.CDLL(str(lib.resolve())).screen
    fn.argtypes = [P, P, P, I, P, I, I, P, P]
    fn.restype = I
    raw = np.ascontiguousarray(raw, np.uint8)
    packed = np.ascontiguousarray(packed, np.int32)
    prices = np.ascontiguousarray(prices, np.int32)
    height = np.ascontiguousarray(height, np.int32)
    require(raw.shape == (667, 298) and raw.max() <= 3, "observations")
    require(
        packed.shape == (len(height), 65) and 1 <= len(height) <= 100000, "supports"
    )
    require(prices.shape == (len(prices), 667) and (prices >= 0).all(), "capacity")
    f = np.zeros((len(height), len(prices)), np.uint8)
    stats = np.zeros(3, np.int64)
    require(
        fn(
            raw.ctypes.data,
            packed.ctypes.data,
            height.ctypes.data,
            len(height),
            prices.ctypes.data,
            len(prices),
            strength,
            f.ctypes.data,
            stats.ctypes.data,
        ),
        "search failed",
    )
    return f, stats


def run(a):
    t = monotonic()
    d = np.load(a.data)
    grade = json.loads((a.branch / "grade.json").read_text())
    ids = grade[a.phase]
    if a.limit:
        ids = ids[: a.limit]
    x = chunks(a.branch / a.phase)[ids, :667]
    rows = d["packed"]
    costs = d["costs"] + x
    raw = d["raw"]
    chosen = []
    for i in range(0, len(rows), 4096):
        mat = incidence([s[1 : 1 + s[0]] for s in rows[i : i + 4096]], 667)
        sl = mat @ x.T - d["debit"][i : i + 4096, None]
        chosen.extend(i + int(j) for j in np.flatnonzero((sl == 0).any(1)))
    print("chosen", len(chosen), len(ids), flush=True)
    stats = np.zeros(3, np.int64)
    hits = {}
    h = d["h"]
    for i in range(0, len(chosen), 1000):
        batch = chosen[i : i + 1000]
        f, k = fast(a.lib, raw, rows[batch], h[batch], costs, a.strength)
        stats += k
        for r in np.flatnonzero(f.any(axis=1)):
            hits[batch[r]] = [ids[j] for j in np.flatnonzero(f[r])]
        if i % 5000 == 0:
            print(i, stats.tolist(), len(hits), round(monotonic() - t, 1), flush=True)
            a.out.write_text(json.dumps(hits))
    print(
        "end",
        stats.tolist(),
        len(hits),
        len({k for kk in hits.values() for k in kk}),
        round(monotonic() - t, 1),
        flush=True,
    )
    a.out.write_text(json.dumps(hits))


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    for name in ["data", "lib", "branch", "out"]:
        cli.add_argument(name, type=Path)
    cli.add_argument("--phase", default="d3")
    cli.add_argument("--limit", type=int)
    cli.add_argument("--strength", type=int, default=0)
    run(cli.parse_args())
