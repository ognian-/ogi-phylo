"""Generate rank-one integer cuts from split-guided primitive LPs on d10."""

import argparse
import itertools
import json
import time
from pathlib import Path

import numpy as np
from bundles_cap import add, setup, solve
from bundles_cap_pool import FOUND
from foundry_face import require
from scipy.sparse import load_npz

D = 10**9
P = 114195
OLD = 117560


def rounded(A, B, ids, y):
    # All selected rows are primitives. The rounding is valid for any
    # nonnegative multiplier. Upward rounding preserves a lower inequality.
    weights = np.floor(np.maximum(y, 0) * D).astype(np.int64)
    nz = np.flatnonzero(weights)
    ids = ids[nz]
    w = weights[nz]
    require(len(w) and len(ids) == len(set(ids.tolist())), "empty charge")
    # Ensure no spurious positive occurrence coefficient due to flooring
    # of signed bridge supplies. A decrease in a demand is always valid.
    Q = A[ids]
    require(
        int(w.max()) * len(w) * max(int(abs(Q.data).max()), int(B[ids].max())) < 2**63,
        "dot product",
    )
    load = Q.T @ w
    debt = np.flatnonzero(load[667:] > 0) + 667
    if len(debt):
        Q = Q.tocsc()
        for j in debt:
            for k in range(Q.indptr[j], Q.indptr[j + 1]):
                a, i = Q.data[k], Q.indices[k]
                if a > 0 and w[i] > 0:
                    take = min(w[i], (load[j] + a - 1) // a)
                    w[i] -= take
                    row = A.getrow(ids[i])
                    load[row.indices] -= row.data * take
                    if load[j] <= 0:
                        break
        require(not (load[667:] > 0).any(), "unpaid demand")
    w = w % D
    a = -(-(Q.T @ w) // D)
    b = -(-int(B[ids] @ w) // D)
    return a, b, [(int(j), int(v)) for j, v in zip(ids, w, strict=True) if v]


def motions(variables, mode):
    if mode == "single":
        for k in [1, 2, 4, 8]:
            for i in variables:
                for s in (-1, 1):
                    yield k, ((i, s),)
        return
    split = [327, 494, 16, 419, 497]
    for k in [1, 2, 3, 5]:
        for n in range(1, 5):
            for ids in itertools.combinations(split, n):
                for v in itertools.product((-1, 1), repeat=n):
                    yield k, tuple(zip(ids, v, strict=True))


def trial(out, archive, mode, limit=51):
    t = time.process_time()
    f = archive / FOUND / "parity"
    d = np.load(f / "join-round.npz")
    root = out.parent / "integer"
    A = load_npz(root / "A.npz")
    B = d["B"]
    n = len(B)
    norig = n - 250
    h = setup((np.arange(A.shape[1]) < 667).astype(float))
    un = np.load(out / "union.npz")
    x0 = un["x"]
    active = np.unique(
        np.r_[d["active"], np.load(root / "probe.npy"), un["active"]]
    ).astype(int)
    primitive = np.r_[np.arange(P), np.arange(OLD, norig)]
    allowed = np.zeros(n, bool)
    allowed[primitive] = True
    active = active[active < n]
    active = active[allowed[active]]
    add(h, A[active], B[active])
    labels = np.arange(A.shape[1])
    c = (labels < 667).astype(float)
    cols = np.flatnonzero(abs(x0[:667] - x0[:667].round()) > 1e-6)
    cols = cols[np.argsort(abs((x0[cols] % 1) - 0.5))]
    found = {}
    for i, (k, mods) in enumerate(itertools.islice(motions(cols, mode), limit)):
        normal = c * k
        for j, v in mods:
            normal[j] += v
        h.changeColsCost(len(c), labels, normal)
        for it in range(6):
            x, y, _ = solve(h)
            if np.ceil(normal @ x - 1e-7) > normal @ x0 + 1e-5 or it == 5:
                break
            slack = A @ x - B
            ids = np.flatnonzero(allowed & (slack < -1e-6))
            if not len(ids):
                break
            ids = ids[np.argsort(slack[ids])[:64]]
            active = np.r_[active, ids]
            add(h, A[ids], B[ids])
        if np.ceil(normal @ x - 1e-7) > normal @ x0 + 1e-5:
            a, b, recipe = rounded(A, B, active, y)
            if b - a @ x0 > 1e-6:
                found[(a.tobytes(), b)] = recipe
                if len(found) <= 10:
                    print(
                        k,
                        mods,
                        round(b - a @ x0, 6),
                        len(recipe),
                        round(time.process_time() - t, 3),
                        flush=True,
                    )
        if i % 50 == 0:
            print(
                "ci",
                i,
                len(active),
                len(found),
                round(time.process_time() - t, 3),
                flush=True,
            )
            (out / (mode + ".json")).write_text(json.dumps(list(found.values())))
    (out / (mode + ".json")).write_text(json.dumps(list(found.values())))
    print("done", i, len(found), time.process_time() - t, flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("out", type=Path)
    cli.add_argument("mode", choices=["single", "branch"])
    cli.add_argument("--archive", type=Path, default=Path("../ogi-phylo-results"))
    cli.add_argument("--limit", type=int, default=51)
    a = cli.parse_args()
    trial(a.out, a.archive, a.mode, a.limit)
