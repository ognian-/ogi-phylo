"""Screen one projection conditional on another having no duplicate observed class."""

import argparse
import ctypes
from pathlib import Path
from time import monotonic

import numpy as np
from construct_records import encode, require
from repairs_branch import read, roster
from repairs_branch_pin import sets


def screen(a):
    t = monotonic()
    keys, debit, d = sets(a.root, a.prefix)
    x = d["x"][:667]
    raw = np.load(a.raw)["raw"]
    X = roster(a.root)[np.asarray(read(a.prefix.with_suffix(".hits"))) == 0, :667]
    single = raw.max(axis=1).astype(int)
    # A singleton has zero excess floor and delivers a free pin exactly at x_i=0.
    extra = [(i,) for i, c in enumerate(single) if c and np.min(X[:, i]) == 0]
    keys.extend(extra)
    debit = np.r_[debit, np.zeros(len(extra), dtype=int)]
    frac = np.array([x[list(s)].sum() for s in keys]) - debit
    delta = np.array([X[:, s].sum(1) for s in keys]) - debit[:, None]
    low = np.asarray([single[list(s)].sum() for s in keys]) + debit
    order = np.lexsort((np.arange(len(keys)), frac, -(delta == 0).sum(axis=1)))
    keys = [keys[i] for i in order]
    debit, frac, delta, low = (
        debit[order],
        frac[order],
        delta[order],
        np.ascontiguousarray(low[order], dtype=np.int32),
    )
    words = np.ascontiguousarray(
        [
            (
                raw[list(row)].astype(np.uint64)
                << (np.arange(len(row), dtype=np.uint64)[:, None] * 2)
            ).sum(axis=0)
            for row in keys
        ]
    )
    fn = ctypes.CDLL(str(a.so.resolve())).pinned
    fn.argtypes = [
        ctypes.c_int,
        ctypes.c_int,
        ctypes.c_void_p,
        ctypes.c_void_p,
        ctypes.c_int,
        ctypes.c_int,
        ctypes.c_void_p,
    ]
    hits = np.zeros(len(X), dtype=int)
    gain = 0.0
    rec = []
    count = 0
    from active_parity_project import incidence

    M = incidence(keys, 667)
    outside = np.ones((len(keys), 667), dtype=np.int64) - M.toarray()
    overlaps = M @ (single * (1 - outside)).T
    debit - low.astype(np.int64)
    lim = min(a.count, len(keys))
    matrix = np.zeros((lim, len(keys)), dtype=np.int32)
    for k in range(0, lim, 32):
        n = min(k + 32, lim)
        gap = np.zeros((n - k, len(keys)), dtype=np.int32)
        require(
            fn(
                words.shape[1],
                len(keys),
                words.ctypes.data,
                low.ctypes.data,
                k,
                n,
                gap.ctypes.data,
            ),
            "pin",
        )
        matrix[k:n] = gap
        if a.private:
            lower = gap + debit[None, :] + overlaps[:, k:n].T
            for b in range(k, n):
                possible = np.flatnonzero(lower[b - k] > 0)
                if not len(possible):
                    continue
                values = lower[b - k, possible]
                lhs = M[possible] @ (outside[b] * X).T
                miss = lhs + values[:, None] * delta[b] < values[:, None]
                margins = values * (1 - frac[b]) - M[possible] @ (outside[b] * x)
                count += len(possible)
                for j in np.flatnonzero(miss.any(axis=1) | (margins > 1e-6)):
                    v = possible[j]
                    z = int(values[j])
                    reduced = sorted(set(keys[v]) - set(keys[b]))
                    rec.append(
                        [
                            [reduced, keys[b]],
                            [0, int(debit[b])],
                            z,
                            int(miss[j].sum()),
                            float(margins[j]),
                        ]
                    )
                    hits += miss[j]
                    gain = max(gain, margins[j])
            gap.fill(0)
        for u, v in np.argwhere(gap > 0):
            p = k + u
            z = int(gap[u, v])
            h = delta[v] + z * delta[p] < z
            l = z - frac[v] - z * frac[p]
            count += 1
            if h.any() or l > 1e-6:
                rec.append(
                    [
                        [keys[v], keys[p]],
                        [int(debit[v]), int(debit[p])],
                        z,
                        int(h.sum()),
                        float(l),
                    ]
                )
                gain = max(gain, l)
                hits += h
        if k % 128 == 0:
            print(
                "pins",
                n,
                len(keys),
                count,
                len(rec),
                int(sum(hits > 0)),
                gain,
                round(monotonic() - t, 1),
                flush=True,
            )
    print(
        "final",
        lim,
        len(keys),
        count,
        len(rec),
        int(sum(hits > 0)),
        gain,
        round(monotonic() - t, 1),
        flush=True,
    )
    np.save(a.out.with_suffix(".npy"), matrix)
    a.out.with_suffix(".json").write_bytes(encode(rec))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    for key in ("root", "prefix", "raw", "so", "out"):
        cli.add_argument(key, type=Path)
    cli.add_argument("--private", action="store_true")
    cli.add_argument("--count", type=int, default=3000)
    screen(cli.parse_args())
