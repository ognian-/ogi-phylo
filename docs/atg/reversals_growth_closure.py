"""Find new violations after terminal component refinement on tight projections."""

import ctypes
import json
from argparse import ArgumentParser
from pathlib import Path
from time import monotonic

import numpy as np
from active_parity_project import incidence
from construct_records import require
from stitches_growth_grade import chunks


def price(lib, groups, raw, packed, prices, enforce):
    I, P = ctypes.c_int, ctypes.c_void_p
    fn = ctypes.CDLL(str(lib.resolve())).harden
    fn.argtypes = [P, P, P, I, P, P, P, I]
    fn.restype = I
    raw = np.ascontiguousarray(raw, np.uint8)
    packed = np.ascontiguousarray(packed, np.int32)
    prices = np.ascontiguousarray(prices, np.int32)
    groups = np.ascontiguousarray(groups, np.int32)
    require(groups.shape == raw.shape == (667, 298) and raw.max() <= 3, "observations")
    require(
        packed.shape == (len(packed), 65) and 1 <= len(packed) <= 100000, "supports"
    )
    require(prices.shape == (667,) and (prices >= 0).all(), "capacity")
    f = np.zeros((len(packed), 32), np.int32)
    reject = np.zeros(len(packed), np.int32)
    require(
        fn(
            groups.ctypes.data,
            raw.ctypes.data,
            packed.ctypes.data,
            len(packed),
            prices.ctypes.data,
            f.ctypes.data,
            reject.ctypes.data,
            enforce,
        ),
        "search failed",
    )
    return f, reject


def run(a):
    t = monotonic()
    d = np.load(a.data)
    grade = json.loads((a.branch / "grade.json").read_text())
    ids = grade[a.phase]
    x = chunks(a.branch / a.phase)[ids, :667]
    rows = d["packed"]
    costs = d["costs"] + x
    raw = d["raw"]
    groups = np.load(a.labels)
    for k, i in enumerate(ids[: a.limit]):
        bad = {}
        history = {}
        for start in range(0, len(rows), 4096):
            sub = rows[start : start + 4096]
            chosen = np.arange(len(sub))
            if a.tight:
                mat = incidence([s[1 : 1 + s[0]] for s in sub], 667)
                chosen = np.flatnonzero(
                    mat @ x[k] == d["debit"][start : start + len(sub)]
                )
            if not len(chosen):
                continue
            f, why = price(a.lib, groups[k], raw, sub[chosen], costs[k], a.enforce)
            for r in np.flatnonzero(why):
                bad[int(start + chosen[r])] = int(why[r])
            for r, j in zip(*np.nonzero(f)):
                s = int(sub[chosen[r], j + 1])
                history.setdefault(s, []).append(int(start + chosen[r]))
            if start % 16384 == 0:
                print(
                    i,
                    start,
                    len(bad),
                    len(history),
                    round(monotonic() - t, 1),
                    flush=True,
                )
        a.out.with_suffix(f".{i}.json").write_text(
            json.dumps({"bad": bad, "all": history})
        )
        print(
            "end",
            i,
            len(bad),
            list(bad.items())[:4],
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
    cli.add_argument("--tight", action="store_true")
    cli.add_argument("--enforce", type=int, default=1)
    run(cli.parse_args())
