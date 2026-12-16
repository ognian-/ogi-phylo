"""Grow and refit all-terminal genotype partitions on the merged d1 bank."""

import argparse
import ctypes
from collections import Counter, defaultdict
from pathlib import Path
from time import monotonic

import construct_points_check as checker
import construct_records_bank as banks
import numpy as np
from construct_records import encode, require
from scipy.optimize._highspy._core import _Highs


def patterns(name):
    obs, ref = checker.observations(name)
    groups = defaultdict(list)
    for i, r in enumerate(ref):
        table = {}
        code = bytes(
            table.setdefault(a, len(table))
            for a in [r, *(x.get(i + 1, r) for x in obs)]
        )
        # Only splits with two nonsingleton states can subdivide more
        # classes than the unconditional single-site charge.
        if sum(v > 1 for v in Counter(code).values()) >= 2:
            groups[code].append(i)
    keys = {i: c for c, sites in groups.items() for i in sites}
    return groups, keys


def excess(keys, sites):
    return (
        len(set(zip(*(keys[i] for i in sites), strict=True)))
        - 1
        - sum(max(keys[i]) for i in sites)
    )


def engine(lib, groups, keys, starts, width):
    g = ctypes.CDLL(str(lib)).partition_offers
    g.argtypes = [
        ctypes.c_int,
        ctypes.c_int,
        ctypes.c_void_p,
        ctypes.c_void_p,
        ctypes.c_uint,
        ctypes.c_int,
        ctypes.c_void_p,
    ]
    g.restype = ctypes.c_int
    names = len(next(iter(groups)))
    codes = np.frombuffer(b"".join(groups), dtype=np.uint8)
    starts = min(starts, len(groups))
    out = np.zeros((starts, 33), dtype=np.int32)
    singles = np.array([max(k) for k in groups], dtype=float)

    def generate(prices, seed):
        cols = np.array(
            [min(sites, key=lambda j: prices[j]) for sites in groups.values()]
        )
        costs = prices[cols] + singles
        count = g(
            names,
            len(cols),
            codes.ctypes.data,
            costs.ctypes.data,
            seed,
            starts,
            out.ctypes.data,
        )
        require(0 <= count <= starts, "panel dimensions")
        for entry in out[:count]:
            n = int(entry[0])
            require(2 <= n <= 32, "partition length")
            sites = tuple(sorted(map(int, cols[entry[1 : 1 + n]])))
            require(len(set(sites)) == n, "repeated site")
            debit = excess(keys, sites)
            require(debit > sum(prices[i] for i in sites) + 1e-8, "proposal mismatch")
            if width < n:
                sites = tuple(sorted(map(int, cols[entry[1 : 1 + width]])))
                debit = excess(keys, sites)
                if debit <= sum(prices[i] for i in sites) + 1e-8:
                    continue
            yield sites, debit

    return generate


def run(args):
    groups, keys = patterns("d1")
    generate = engine(args.library, groups, keys, args.starts, args.width)
    args.out.mkdir(parents=True)
    b = banks.load(args.bank)
    t = monotonic()
    hs = _Highs()
    hs.setOptionValue("threads", 1)
    hs.setOptionValue("time_limit", 55.0)
    hs.setOptionValue("output_flag", False)
    hs.addCols(
        b.columns,
        (np.arange(b.columns) < b.sites).astype(float),
        np.zeros(b.columns),
        np.full(b.columns, np.inf),
        0,
        [],
        [],
        [],
    )
    hs.addRows(
        len(b.rhs),
        b.rhs,
        np.full(len(b.rhs), np.inf),
        b.rows.nnz,
        b.rows.indptr,
        b.rows.indices,
        b.rows.data,
    )
    rows = {}
    print("patterns", len(groups), "sites", len(keys), flush=True)
    for step in range(args.rounds + 1):
        hs.run()
        if int(hs.getModelStatus()) != 7:
            print("unresolved", step, hs.getModelStatus(), flush=True)
            return
        sol = hs.getSolution()
        prices = np.array(sol.col_value)
        score = b.base + float(sum(prices[: b.sites]))
        active = np.flatnonzero(np.array(sol.row_dual[len(b.rhs) :]) > 1e-9)
        print(
            step, score, len(rows), len(active), round(monotonic() - t, 2), flush=True
        )
        if rows:
            (args.out / "pool.json").write_bytes(encode(list(rows.items())))
            np.savez(args.out / "last.npz", y=sol.row_dual, x=prices)
        if step == args.rounds:
            break
        candidates = {k: v for k, v in generate(prices, step + 731051) if k not in rows}
        if not candidates:
            if step >= 3:
                break
            continue
        indices = []
        starts = []
        rhs = []
        for k, v in candidates.items():
            starts.append(len(indices))
            indices.extend(k)
            rhs.append(v)
        hs.addRows(
            len(candidates),
            rhs,
            np.full(len(candidates), np.inf),
            len(indices),
            starts,
            indices,
            np.ones(len(indices)),
        )
        rows.update(candidates)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("bank", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("library", type=Path)
    cli.add_argument("--rounds", type=int, default=10)
    cli.add_argument("--starts", type=int, default=512)
    cli.add_argument("--width", type=int, choices=range(2, 33), default=32)
    run(cli.parse_args())
