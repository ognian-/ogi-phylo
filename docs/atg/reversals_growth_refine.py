"""Refine site components by tight projected graph connectivity."""

import ctypes
import json
from argparse import ArgumentParser
from pathlib import Path
from time import monotonic

import numpy as np
from active_parity_project import incidence
from construct_records import require
from stitches_growth_grade import chunks


def price(lib, raw, packed, height, prices):
    I, P = ctypes.c_int, ctypes.c_void_p
    fn = ctypes.CDLL(str(lib.resolve())).join_graphs
    fn.argtypes = [P, P, P, I, P, I, P, P]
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
    f = np.zeros((len(height), len(prices), 32), np.int32)
    final = np.zeros((len(prices), 667, 298), np.int32)
    require(
        fn(
            raw.ctypes.data,
            packed.ctypes.data,
            height.ctypes.data,
            len(height),
            prices.ctypes.data,
            len(prices),
            f.ctypes.data,
            final.ctypes.data,
        ),
        "search failed",
    )
    return f, final


def run(a):
    start = monotonic()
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
    records = []
    parts = []
    for i in range(0, len(ids), 10):
        f, final = price(a.lib, raw, rows[chosen], d["h"][chosen], costs[i : i + 10])
        parts.extend(final)
        for t in range(len(final)):
            histories = {}
            for r, j in zip(*np.nonzero(f[:, t, :])):
                k = int(rows[chosen[r], j + 1])
                histories.setdefault(k, []).append(chosen[r])
            bad = {}
            for k, history in histories.items():
                m = max(final[t, k])
                if m > costs[t + i, k]:
                    bad[k] = [int(m), history]
            records.append({"bad": bad, "all": histories})
            print(
                ids[t + i],
                len(histories),
                bad,
                len(np.flatnonzero(final[t].max(axis=1) < costs[t + i])),
                round(monotonic() - start, 1),
                flush=True,
            )
        a.out.with_suffix(".json").write_text(json.dumps(records))
        np.save(a.out.with_suffix(".npy"), parts)


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    for name in ["data", "lib", "branch", "out"]:
        cli.add_argument(name, type=Path)
    cli.add_argument("--phase", default="d3")
    cli.add_argument("--limit", type=int)
    run(cli.parse_args())
