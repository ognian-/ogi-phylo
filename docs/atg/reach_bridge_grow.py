"""Generate all-terminal d7 unit projections with bounded greedy width and warm LP pricing."""

import argparse
import ctypes as ct
import json
from collections import Counter, defaultdict
from pathlib import Path

import construct_points_check as checker
import construct_records_bank as banks
import numpy as np
from frontier_actions import require
from scipy.optimize._highspy._core import _Highs
from scipy.sparse import csr_matrix


def make_generator(path, width):
    obs, ref = checker.observations("d7")
    groups = defaultdict(list)
    for j, u in enumerate(ref):
        table = {}
        code = tuple(
            table.setdefault(a, len(table))
            for a in [u, *(o.get(j + 1, u) for o in obs)]
        )
        groups[code].append(j)
    patterns = [
        (s, ids)
        for s, ids in groups.items()
        if len(s) - max(Counter(s).values()) >= max(2, 1 + max(s))
    ]
    cells = bytearray()
    for s, ids in patterns:
        for i in range(4):
            value = sum(int(label == i) << r for r, label in enumerate(s))
            cells += value.to_bytes(16, "little")
    masks = np.frombuffer(cells, np.uint64).reshape(-1, 4, 2).copy()
    require(len(masks) == len(patterns) and masks.ctypes.data % 16 == 0, "mask layout")
    out = np.zeros((len(patterns), 33), np.int32)
    fn = ct.CDLL(str(path.resolve())).grow128_limit
    fn.argtypes = [
        ct.c_int,
        ct.c_int,
        ct.c_void_p,
        ct.c_void_p,
        ct.c_uint,
        ct.c_void_p,
        ct.c_int,
    ]
    floors = np.array([max(s) for s, _ in patterns])

    def generate(prices, seed):
        sites = np.array([min(ids, key=lambda j: prices[j]) for _, ids in patterns])
        costs = np.array(prices[sites] + floors, dtype=np.float64)
        n = fn(
            len(obs) + 1,
            len(patterns),
            masks.ctypes.data,
            costs.ctypes.data,
            seed,
            out.ctypes.data,
            width,
        )
        require(0 <= n <= len(out), "proposal count")
        for r in out[:n]:
            ids = r[1 : 1 + r[0]]
            key = tuple(sorted(map(int, sites[ids])))
            words = zip(*(patterns[i][0] for i in ids), strict=True)
            h = len(set(words)) - 1 - int(floors[ids].sum())
            require(
                2 <= len(key) <= width and h > prices[list(key)].sum() + 1e-8,
                "proposal debit",
            )
            yield key, h

    return generate


def run(args):
    q = args.archive.resolve()
    folder = q / "bridge"
    bank = banks.load(folder / "d7fromstar/bank.txt")
    old = q.parent / "atg-resume.GAZBbePV/bridge/d7-cap.txt"
    clipped = banks.decode(old.read_bytes(), b"POINTS2")[0]
    generate = make_generator(args.library, args.width)
    hs = _Highs()
    for k, v in [("output_flag", False), ("threads", 1), ("time_limit", 180.0)]:
        hs.setOptionValue(k, v)
    n = bank.columns
    hs.addCols(
        n,
        (np.arange(n) < bank.sites).astype(float),
        np.zeros(n),
        np.full(n, np.inf),
        0,
        [],
        [],
        [],
    )

    def add(a, b):
        hs.addRows(
            a.shape[0],
            b,
            np.full(a.shape[0], np.inf),
            a.nnz,
            a.indptr,
            a.indices,
            a.data,
        )

    add(bank.rows, bank.rhs)
    pool = {}

    def append(extra):
        if not extra:
            return
        cols = [j for key in extra for j in key]
        ptr = np.r_[0, np.cumsum([len(k) for k in extra])]
        a = csr_matrix(
            (np.ones(len(cols), dtype=np.int64), cols, ptr), shape=(len(extra), n)
        )
        add(a, np.array(list(extra.values())))
        pool.update(extra)

    if args.warm:
        old = json.loads(args.warm.read_bytes())
        append({tuple(k): h for k, h, _ in old["extra"]})
    for step in range(args.steps + 1):
        hs.run()
        require(int(hs.getModelStatus()) == 7, "pricing limit")
        sol = hs.getSolution()
        prices = np.array(sol.col_value)
        score = bank.base + prices[: bank.sites].sum()
        w = np.array(sol.row_dual)
        start = len(bank.rhs)
        items = [
            (k, v, p)
            for (k, v), p in zip(pool.items(), w[start:], strict=True)
            if p > 1e-10
        ]
        print(step, score, len(pool), len(items), flush=True)
        args.output.write_text(
            json.dumps(
                {
                    "step": step,
                    "score": score,
                    "extra": items,
                    "weights": w[:start].tolist(),
                }
            )
        )
        if step == args.steps:
            break
        extra = dict(generate(prices, step + args.seed))
        if step == 0 and not args.warm:
            extra.update(dict(generate(clipped, 123)))
        append({k: h for k, h in extra.items() if k not in pool})


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("library", type=Path)
    cli.add_argument("output", type=Path)
    cli.add_argument("width", type=int)
    cli.add_argument("seed", type=int)
    cli.add_argument("steps", type=int)
    cli.add_argument("--warm", type=Path)
    run(cli.parse_args())
