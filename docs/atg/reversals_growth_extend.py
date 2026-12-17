"""Grow projected supports over refined rather than original genotype coordinates."""

import ctypes
import json
from argparse import ArgumentParser
from pathlib import Path
from time import monotonic

import numpy as np
from construct_records import require
from reversals_growth_closure import price
from stitches_growth_grade import chunks


def propose(lib, groups, prices, seed, loops):
    I, P = ctypes.c_int, ctypes.c_void_p
    fn = ctypes.CDLL(str(lib.resolve())).enlarge
    fn.argtypes = [P, P, P, I, I, I, P]
    fn.restype = I
    prices = np.ascontiguousarray(prices, np.int32)
    groups = np.ascontiguousarray(groups, np.int32)
    require(groups.shape == (667, 298) and 1 <= loops <= 128, "observations")
    require(prices.shape == (667,) and (prices >= 0).all(), "capacity")
    active = np.flatnonzero(prices).astype(np.int32)
    out = np.zeros((len(active) * loops * 32, 65), np.int32)
    q = fn(
        groups.ctypes.data,
        prices.ctypes.data,
        active.ctypes.data,
        len(active),
        seed,
        loops,
        out.ctypes.data,
    )
    require(q >= 0, "growth")
    return out[:q]


def run(a):
    t = monotonic()
    d = np.load(a.data)
    grade = json.loads((a.branch / "grade.json").read_text())
    ids = grade[a.phase]
    x = chunks(a.branch / a.phase)[ids, :667]
    costs = d["costs"] + x
    raw = d["raw"]
    groups = np.load(a.labels)
    for k, i in enumerate(ids[: a.limit]):
        hits = {}
        history = {}
        m = groups[k]
        seen = set()
        for z in range(a.passes):
            p = propose(a.lib, m, costs[k], z + 1, a.loops)
            rows = []
            for row in p:
                s = tuple(map(int, row[1 : 1 + row[0]]))
                if s in seen:
                    continue
                seen.add(s)
                rows.append(row)
            if not rows:
                continue
            f, why = price(a.lib, m, raw, rows, costs[k], 1)
            for r in np.flatnonzero(why):
                hits[tuple(map(int, rows[r][1 : 1 + rows[r][0]]))] = int(why[r])
            for r, j in zip(*np.nonzero(f)):
                s = int(rows[r][j + 1])
                history.setdefault(s, []).append(
                    list(map(int, rows[r][1 : 1 + rows[r][0]]))
                )
            print(
                i,
                z,
                len(seen),
                len(hits),
                len(history),
                round(monotonic() - t, 1),
                flush=True,
            )
            a.out.with_suffix(f".{i}.json").write_text(
                json.dumps({"bad": list(hits.items()), "all": history})
            )
        print(
            "end",
            i,
            len(hits),
            list(hits.items())[:4],
            list(history.keys())[:30],
            round(monotonic() - t, 1),
            flush=True,
        )


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    for name in ["data", "lib", "branch", "labels", "out"]:
        cli.add_argument(name, type=Path)
    cli.add_argument("--phase", default="d3")
    cli.add_argument("--limit", type=int, default=3)
    cli.add_argument("--passes", type=int, default=1)
    cli.add_argument("--loops", type=int, default=2)
    run(cli.parse_args())
