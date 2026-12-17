"""Enumerate a restricted d10 cost envelope and certify every returned assignment."""

import argparse
import ctypes
from pathlib import Path
from time import monotonic

import numpy as np
from construct_records import encode, require
from stitches_branch import output, panel


def enumerate_box(lib, A, w, budget, cap):
    require(
        A.ndim == 2
        and A.shape[1] == len(w) + 1
        and 0 < len(w) <= 64
        and 0 <= budget <= 253
        and 1 <= cap <= 2_000_000
        and np.min(w) > 0
        and np.max(w) <= 253
        and np.min(A, initial=0) >= 0
        and np.max(A, initial=0) < 255,
        "box domain",
    )
    require(len(A) * (len(w) + 1) * (budget + 1) <= 250_000_000, "suffix table memory")
    fn = ctypes.CDLL(str(lib.resolve())).enumerate_box
    fn.argtypes = [ctypes.c_int] * 4 + [ctypes.c_void_p] * 4
    fn.restype = ctypes.c_int
    width = np.ascontiguousarray(w, dtype=np.uint8)
    data = np.ascontiguousarray(A, dtype=np.uint8)
    answers = np.empty((cap, len(w)), dtype=np.uint8)
    log = np.zeros(67, dtype=np.uint64)
    k = fn(
        len(data),
        len(w),
        budget,
        cap,
        *[v.ctypes.data for v in (data, width, answers, log)],
    )
    require(0 <= k <= cap, "bad result")
    return answers[:k].astype(np.int64), {
        "calls": int(log[:65].sum()),
        "full": int(log[65]),
        "active": int(log[66]),
        "found": k,
        "complete": k < cap,
    }


def solve(a):
    t = monotonic()
    p = np.load(a.base.with_suffix(".box.npz"))
    low, high, ids, red = [p[k] for k in ("low", "high", "ids", "red")]
    width = high[ids] - low[ids]
    required = 253 - int(low[:667].sum())
    score = np.minimum(red[:, :-1], 1).sum(axis=0) * np.sqrt(width)
    order = np.argsort(-score, kind="stable")
    data = red[:, np.r_[order, len(ids)]]
    increments, stat = enumerate_box(a.lib, data, width[order], required, a.cap)
    print(stat, "time", round(monotonic() - t, 3), flush=True)
    require(stat["complete"] and len(increments) > 0, "incomplete")
    increments = increments[:, np.argsort(order)]
    aux, bound = p["aux"], p["debit"]
    require((aux @ increments.T >= bound[:, None]).all(), "incomplete fixed lift")
    # Every unchanged or slack row was omitted using a nonnegative site
    # floor. Recheck all nontrivial rows exactly, including mixed ones.
    require(
        (increments.sum(axis=1) == required).all() and (increments <= width).all(),
        "budget",
    )
    for start in range(0, len(increments), 64):
        require(
            (red[:, :-1] @ increments[start : start + 64].T >= red[:, -1, None]).all(),
            "row mismatch",
        )
    pts = np.tile(low, (len(increments), 1))
    pts[:, ids] += increments
    seen = {
        q[:667].tobytes()
        for q in panel(sorted(a.base.parent.glob(a.base.name + "*.points")))
    }
    recovered = {q[:667].tobytes() for q in pts}
    require(len(recovered) == len(pts) and seen <= recovered, "incomplete recovery")
    output(a.out, pts)
    a.out.with_suffix(".info").write_bytes(
        encode(
            {
                **stat,
                "columns": ids.tolist(),
                "required": required,
                "recovered": len(seen),
            }
        )
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    for key in ("lib", "base", "out"):
        cli.add_argument(key, type=Path)
    cli.add_argument("--cap", type=int, default=30000)
    solve(cli.parse_args())
