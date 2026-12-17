"""Install minimum-cost path masks across all proofs from a fixed minimal support set."""

import argparse
import ctypes
import json
import time
from pathlib import Path

import numpy as np
from horizons_branch_mask import wire
from horizons_paths import Bank, read, require
from horizons_paths_subset import weighted
from scipy.optimize import Bounds, LinearConstraint, milp


def graphs(bank, row):
    p = np.ascontiguousarray(row["paths"], np.int32)
    ids = np.ascontiguousarray(bank.support(row), np.int32)
    require(0 < len(ids) <= 18 and len(p) <= 20, "exhaustive mask budget")
    fun = bank.lib.graphs
    I, P = ctypes.c_int, ctypes.c_void_p
    fun.argtypes = [P, I, P, I, P, P]
    data = np.zeros((1 << len(ids), len(p)), np.uint32)
    ret = fun(
        bank.handle, len(p), p.ctypes.data, len(ids), ids.ctypes.data, data.ctypes.data
    )
    require(
        not ret
        and all(
            (int(q) | (1 << i)) == (1 << len(p)) - 1 for i, q in enumerate(data[0])
        ),
        "invalid pack",
    )
    return data


def obligations(data):
    n, _k = len(data).bit_length() - 1, data.shape[1]
    require(len(data) == 1 << n, "subset axis")
    masks = np.arange(1 << n)
    lost = np.bitwise_not(data)
    for i in range(n):
        include = masks[(masks >> i) & 1 != 0]
        lost[include] &= data[include ^ (1 << i)]
    lost[0] = 0
    obligations = []
    for z, i in zip(*np.nonzero(lost), strict=True):
        missing = int(lost[z, i]) & ((1 << int(i)) - 1)
        while missing:
            bit = missing & -missing
            obligations.append((int(z), int(i), bit.bit_length() - 1))
            missing ^= bit
    return obligations


def solve(data, cap, cost):
    n, k = len(data).bit_length() - 1, data.shape[1]
    work = obligations(data)
    rows = np.zeros((len(work), n, k + 1))
    for z, (failed, i, j) in enumerate(work):
        for s in range(n):
            if (failed >> s) & 1:
                rows[z, s, [i, j, k]] = 1
    c = np.outer(cost, [1] * k + [cap]).reshape(-1)
    constraints = LinearConstraint(rows.reshape(len(rows), -1), 1, np.inf)
    result = milp(
        c,
        integrality=np.ones_like(c),
        bounds=Bounds(0, 1),
        options={"mip_rel_gap": 0.0, "time_limit": 4},
        constraints=constraints,
    )
    require(result.x is not None, "integer mask fit")
    y = np.rint(result.x).reshape(n, k + 1).astype(int)
    masks = [(1 << k) - 1 if v[k] else int(v[:k] @ (1 << np.arange(k))) for v in y]
    require(all(masks), "nonminimal input")
    for i in range(k):
        for j in range(i):
            absent = sum(
                1 << s for s, v in enumerate(masks) if not v & ((1 << i) | (1 << j))
            )
            require((data[absent, i] >> j) & 1, "mask release")
    return masks, result.success, len(work)


def main(j, z, tag):
    t = time.process_time()
    b = Bank(j / "branch/issued", z / "core.so")
    out = []
    total = 0
    for i, q in enumerate(read(z / (tag + ".json"))):
        n = len(b.support(q))
        cap = len(q["paths"]) - int(b.raw[q["site"]].max())
        masks, optimal, m = solve(graphs(b, q), cap, np.ones(n))
        mult = np.array([min(cap, s.bit_count()) for s in masks])
        new = weighted(b, q, mult)
        new.pop("charges")
        new["masks"] = masks
        out.append(new)
        total += int(sum(mult))
        print(
            i,
            n,
            m,
            cap,
            int(sum(mult)),
            optimal,
            total,
            round(time.process_time() - t, 2),
            flush=True,
        )
    (z / (tag + "-min.json")).write_text(json.dumps(out, sort_keys=True))
    (z / (tag + "-min.txt")).write_text(
        "".join(
            f"topology_certify_hybrid S ordinal={i + b.index} " + wire(r) + "\n"
            for i, r in enumerate(out)
        )
    )
    b.close()


if __name__ == "__main__":
    a = argparse.ArgumentParser(description=__doc__)
    a.add_argument("prior", type=Path)
    a.add_argument("out", type=Path)
    a.add_argument("tag")
    p = a.parse_args()
    main(p.prior, p.out, p.tag)
