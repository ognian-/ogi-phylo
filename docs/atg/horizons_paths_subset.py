"""Audit all premise subsets for each path packing and choose certified slack charges."""

import argparse
import ctypes
import json
import time
from pathlib import Path

import numpy as np
from horizons_paths import Bank, read, require
from scipy.optimize import Bounds, LinearConstraint, milp


def quotas(bank, row):
    p = np.ascontiguousarray(row["paths"], np.int32)
    ids = np.ascontiguousarray(bank.support(row), np.int32)
    fun = bank.lib.quotas
    I, P = ctypes.c_int, ctypes.c_void_p
    fun.argtypes = [P, I, P, I, P, P]
    data = np.zeros(1 << len(ids), np.int32)
    ret = fun(
        bank.handle, len(p), p.ctypes.data, len(ids), ids.ctypes.data, data.ctypes.data
    )
    require(not ret and data[0] == len(p), "invalid full pack")
    floor = int(bank.raw[row["site"]].max())
    need = len(p) - np.maximum(data, floor)
    require(all(need[1 << i] for i in range(len(ids))), "superfluous premise")
    return need


def fit(need, width, cost):
    bits = (np.arange(1 << width)[:, None] >> np.arange(width)[None, :]) & 1
    base = need[1 << np.arange(width)]
    rem = need - bits @ base
    if np.max(rem) <= 0:
        return base
    positive = rem > 0
    A = bits[positive]
    r = rem[positive]
    res = milp(
        cost,
        integrality=np.ones(width),
        bounds=Bounds(0, np.inf),
        constraints=LinearConstraint(A, r, np.inf),
    )
    require(res.success, "subset fit")
    q = base + np.rint(res.x).astype(np.int32)
    require(np.all(bits @ q >= need), "integer fit")
    return q


def weighted(bank, row, mult):
    from collections import Counter

    rhs = len(row["paths"]) - int(bank.raw[row["site"]].max())
    terms = Counter([row["site"]])
    for key, c in zip(bank.support(row), mult.tolist(), strict=True):
        _, _, sites, b = bank.rows[key]
        for j in sites:
            terms[j] += c
        rhs += c * b
    return {**row, "terms": sorted(terms.items()), "rhs": rhs, "charges": mult.tolist()}


def solve(j, h, z):
    t = time.process_time()
    b = Bank(j / "branch/issued", z / "core.so")
    rows = read(z / "main.json")
    masked = read(h / "branch/masked.json")
    guide = np.vstack(
        [
            np.load(j / "branch/more.npz")["x"][:667],
            np.load(j / "branch/fresh.npz")["x"],
        ]
    )
    available = np.maximum(b.A @ guide.T - b.B[:, None], 0)
    variants = {"count": [], "price": []}
    allneed = []
    loss = 0
    for i, (q, r) in enumerate(zip(rows, masked, strict=True)):
        ids = b.support(q)
        n = len(ids)
        require(ids == b.support(r), "different premise set")
        need = quotas(b, q)
        allneed.append(need.tolist())
        bits = (np.arange(1 << n)[:, None] >> np.arange(n)[None, :]) & 1
        mask = np.minimum(np.array([int(m).bit_count() for m in r["masks"]]), need[-1])
        require(np.all(bits @ mask >= need), "mask too weak")
        count = fit(need, n, np.ones(n))
        price = fit(need, n, np.mean(available[ids], axis=1) + 1.0e-5)
        loss += sum(count) < sum(mask)
        for k, m in [("count", count), ("price", price)]:
            variants[k].append(weighted(b, q, m))
        print(
            i,
            n,
            len(need),
            int(sum(mask)),
            int(sum(count)),
            int(sum(price)),
            round(time.process_time() - t, 2),
            flush=True,
        )
    for k, jobs in variants.items():
        (z / (k + ".json")).write_text(json.dumps(jobs, sort_keys=True))
    (z / "charges.json").write_text(json.dumps(allneed))
    b.close()
    print("total improved", int(loss), "cpu", time.process_time() - t, flush=True)


if __name__ == "__main__":
    a = argparse.ArgumentParser(description=__doc__)
    for k in ("prior", "archive", "out"):
        a.add_argument(k, type=Path)
    p = a.parse_args()
    solve(p.prior, p.archive, p.out)
