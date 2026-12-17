"""Collect exact cap failures, then separate robust prices over common completions."""

import ctypes
import json
from argparse import ArgumentParser
from pathlib import Path
from time import monotonic

import numpy as np
from active_parity_project import incidence
from construct_records import require
from futures_growth_select import margins
from stitches_growth_cuts import completions, words
from stitches_growth_grade import chunks
from stitches_growth_lift import exact, split


def check(lib, raw, packed, rhs, cost, h):
    require(
        raw.shape == (667, 298) and raw.dtype == np.uint8 and raw.flags.c_contiguous,
        "genomes",
    )
    require(
        cost.shape[1:] == (667,) and cost.dtype == np.int32 and cost.flags.c_contiguous,
        "prices",
    )
    require(
        packed.shape == (len(rhs), 65)
        and packed.dtype == np.int32
        and packed.flags.c_contiguous,
        "packed",
    )
    I, P = ctypes.c_int, ctypes.c_void_p
    fn = ctypes.CDLL(str(lib.resolve())).check_all
    fn.argtypes = [P, P, P, I, P, I, P, P, I]
    fn.restype = I
    rhs = np.ascontiguousarray(rhs, dtype=np.int32)
    rows = []
    for j in range(0, len(cost), 240):
        block = cost[j : j + 240]
        out = np.zeros((len(rhs), 6), np.int32)
        f = np.zeros((len(rhs), len(block)), np.uint32)
        require(
            fn(
                raw.ctypes.data,
                packed.ctypes.data,
                rhs.ctypes.data,
                len(rhs),
                block.ctypes.data,
                len(block),
                out.ctypes.data,
                f.ctypes.data,
                h,
            ),
            "matroid",
        )
        require((out[:, 3] > 0).all() and (out[:, 1] == h).all(), "untested graph")
        rows.append(f)
    return np.hstack(rows)


def recover(raw, single, cost, packed, debit, fail):
    missing = 0
    claims = {}
    for i in np.flatnonzero(fail.any(axis=1)):
        s = tuple(map(int, packed[i, 1 : packed[i, 0] + 1]))
        b = int(debit[i])
        z = words(raw, s)
        g = completions(z, len(s), int(single[list(s)].sum() + b + 1 - len(z)))
        for m in sorted(set(map(int, fail[i])) - {0}):
            y = np.array([(m >> k) & 1 for k in range(len(s))], int)
            for caps in np.unique(cost[fail[i] == m][:, s], axis=0):
                gaps = caps - single[list(s)]
                levels = y
                W = exact(g, y, single[list(s)])
                if W <= int(y @ gaps):
                    levels = split(g, caps)
                    if levels is None:
                        missing += 1
                        continue
                    W = exact(g, levels, single[list(s)])
                if W <= int(levels @ gaps):
                    missing += 1
                    continue
                claims[s, tuple(levels)] = [s, b, np.repeat(s, levels).tolist(), int(W)]
    return list(claims.values()), missing


def run(a):
    t = monotonic()
    data = np.load(a.data)
    raw = np.ascontiguousarray(data["raw"], np.uint8)
    single = data["costs"]
    x = np.vstack([chunks(p) for p in a.points])[:, :667]
    require(np.all(x.sum(axis=1) == 253), "d10 score")
    cost = np.ascontiguousarray(x + single, np.int32)
    M = data["packed"]
    row = data["debit"]
    bound = data["absolute"]
    answers = []
    for h in a.heights:
        ids = np.flatnonzero(data["h"] == h)
        left = 0
        total = 0
        miss = 0
        v = np.zeros(len(x), bool)
        for k in range(0, len(ids), 4096):
            idx = ids[k : k + 4096]
            mat = incidence([m[1 : m[0] + 1] for m in M[idx]], 667)
            slack = mat @ x.T - row[idx, None]
            require(slack.min() >= 0, "infeasible premise")
            live = idx[np.flatnonzero((slack == 0).any(axis=1))]
            if not len(live):
                continue
            f = check(a.lib, raw, M[live], bound[live], cost, h)
            left += len(live)
            total += int(f.any(axis=1).sum())
            v |= f.any(axis=0)
            rows, count = recover(raw, single, cost, M[live], row[live], f)
            answers += rows
            miss += count
        print(
            "level",
            h,
            left,
            total,
            miss,
            len(answers),
            v.sum(),
            round(monotonic() - t, 2),
            flush=True,
        )
    if answers:
        _, net = margins(answers, x)
        print(
            "cuts",
            len(answers),
            "coverage",
            np.count_nonzero((net > 0).any(axis=0)),
            "indices",
            np.flatnonzero((net[:, :55] > 0).any(axis=0)).tolist(),
        )
    a.out.with_suffix(".cuts").write_text(json.dumps(answers))


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    for name in ["data", "lib", "out"]:
        cli.add_argument(name, type=Path)
    cli.add_argument("points", nargs="+", type=Path)
    cli.add_argument("--heights", nargs="+", type=int, default=[1, 0])
    run(cli.parse_args())
