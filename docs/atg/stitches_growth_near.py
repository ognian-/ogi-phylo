"""Reopen the color-capacity search after single insertions and deletions."""

import argparse
import ctypes
import json
from pathlib import Path
from time import monotonic

import numpy as np
from active_parity_project import incidence
from construct_records import require
from construct_records_bank import decode
from stitches_growth import validate


def proposals(src, parents):
    for p in parents:
        sites = tuple(map(int, p[1 : p[0] + 1]))
        if len(sites) < 32:
            for j in src:
                if j not in sites:
                    yield tuple(sorted((*sites, j)))
        if len(sites) > 2:
            for j in range(len(sites)):
                sub = sites[:j] + sites[j + 1 :]
                if any(c in sub for c in src):
                    yield sub


def run(a):
    t = monotonic()
    raw = np.ascontiguousarray(np.load(a.raw)["raw"], dtype=np.uint8)
    d = np.load(a.start)
    x = decode(a.points.read_bytes(), b"POINTS2")[:, :667]
    validate(raw, x)
    owner = np.loadtxt(a.owner, dtype=np.int64)
    src = np.flatnonzero((x < owner).any(axis=0)).tolist()
    M = d["M"]
    h = d["out"][:, 1]
    bank = M[h <= a.gap]
    touched = np.isin(bank[:, 1:33], src).any(axis=1)
    rng = np.random.default_rng(a.seed)
    take = np.unique(
        np.r_[
            np.flatnonzero(touched),
            rng.choice(len(bank), size=min(a.parents, len(bank)), replace=False),
        ]
    )
    cost = np.ascontiguousarray(x + raw.max(axis=1), dtype=np.int32)
    print("start", src, len(bank), int(touched.sum()), len(take), flush=True)
    fn = ctypes.CDLL(str(a.lib)).check_all
    I, P = ctypes.c_int, ctypes.c_void_p
    fn.argtypes = [P, P, P, I, P, I, P, P, I]
    fn.restype = I
    answers = []
    standalone = {}
    used = set()
    stats = np.zeros(6, int)
    for z in range(0, len(take), 2000):
        batch = []
        for k in proposals(src, bank[take[z : z + 2000]]):
            if k not in used:
                batch.append(k)
                used.add(k)
        if not batch:
            continue
        mat = incidence(batch, 667)
        rhs = np.ascontiguousarray((mat @ cost.T).min(axis=1), dtype=np.int32)
        floor = mat @ raw.max(axis=1).astype(int)
        packed = np.zeros((len(batch), 65), np.int32)
        for k, v in enumerate(batch):
            packed[k, : len(v) + 1] = [len(v), *v]
        out = np.zeros((len(batch), 6), np.int32)
        f = np.zeros((len(batch), len(cost)), np.uint32)

        def price(m, c, modes, tgt, mode):
            require(
                fn(
                    raw.ctypes.data,
                    m.ctypes.data,
                    c.ctypes.data,
                    len(m),
                    cost.ctypes.data,
                    len(cost),
                    modes.ctypes.data,
                    tgt.ctypes.data,
                    mode,
                ),
                "scan",
            )

        price(packed, rhs, out, f, 0)
        ids = np.flatnonzero(out[:, 1] == 1)
        if len(ids):
            out1 = out[ids]
            f1 = f[ids]
            price(packed[ids], rhs[ids], out1, f1, 1)
            out[ids] = out1
            f[ids] = f1
        found = np.flatnonzero(f.any(axis=1) & (rhs > floor))
        if len(found):
            answers.append((packed[found], rhs[found], out[found], f[found]))
        for i in np.flatnonzero((out[:, 1] < 0) | ((out[:, 1] == 0) & (out[:, 2] > 1))):
            b = int(out[i, 0] - 1 + int(out[i, 2] > 1) - floor[i])
            if b > 0:
                standalone[batch[i]] = b
        stats += [
            len(batch),
            int((out[:, 1] == 0).sum()),
            len(ids),
            len(found),
            int(f.astype(bool).sum()),
            int(((out[:, 1] == 1) & (out[:, 3] == 0) & (out[:, 2] > 1)).sum()),
        ]
        if z % 10000 == 0:
            print(
                "step",
                z,
                stats.tolist(),
                len(standalone),
                round(monotonic() - t, 1),
                flush=True,
            )
    print(
        "result", stats.tolist(), len(standalone), round(monotonic() - t, 2), flush=True
    )
    a.out.with_suffix(".proposals").write_text(
        json.dumps([[[s], [b], 0] for s, b in standalone.items()])
    )
    if answers:
        mat, charge, out, f = [
            np.concatenate(col) for col in zip(*answers, strict=True)
        ]
        np.savez(
            a.out.with_suffix(".npz"), M=mat, rhs=charge, out=out, failure=f, cost=cost
        )
        print("indices", np.flatnonzero(f.any(axis=0)).tolist())


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    for name in ["raw", "start", "points", "owner", "lib", "out"]:
        cli.add_argument(name, type=Path)
    cli.add_argument("--parents", type=int, default=20000)
    cli.add_argument("--gap", type=int, default=2)
    cli.add_argument("--seed", type=int, default=44)
    run(cli.parse_args())
