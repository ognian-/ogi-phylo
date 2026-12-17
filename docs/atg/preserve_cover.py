"""Enumerate exact small site transfers near checked integer assignments."""

import argparse
import ctypes as ct
from pathlib import Path
from time import monotonic

import numpy as np
from construct_records import require
from construct_records_bank import decode, wire
from scipy.sparse import load_npz, save_npz


def build(directory, path):
    from bundles_integer import problem

    b, _, _, _ = problem(directory, path)
    save_npz(directory / (path.name + ".npz"), b.rows, compressed=False)
    np.savez(directory / (path.name + "-model.npz"), B=b.rhs)


def load(directory, label):
    A = load_npz(directory / (label + ".npz"))
    B = np.load(directory / (label + "-model.npz"))["B"]
    require(
        A.shape == (len(B), 1441) and B.dtype == A.dtype == np.int64,
        "invalid d10 matrix",
    )
    return A, B


class Engine:
    def __init__(self, lib, A, B):
        self.A, self.B = A, B
        require(
            A.shape == (len(B), 1441) and A.dtype == B.dtype == np.int64, "wrong model"
        )
        require(
            A.shape[0] < 2**31
            and np.all(abs(B.astype(float)) < 10**7)
            and np.all(abs(A.data.astype(float)) <= 255),
            "outside arithmetic bounds",
        )
        M = A[:, :667].tocsr()
        M.sum_duplicates()
        require(np.all((M.data >= 0) & (M.data <= 255)), "unsupported site coefficient")
        self.rows = np.ascontiguousarray(M.astype(np.uint8).toarray())
        self.maximum = self.rows.max(axis=1).astype(np.int64)
        self.fn = ct.CDLL(str(lib.resolve())).transfers
        self.fn.argtypes = (
            [ct.c_void_p] * 3
            + [ct.c_int, ct.c_void_p]
            + [ct.c_int] * 3
            + [ct.c_void_p] * 2
        )
        self.fn.restype = ct.c_int

    def search(self, seed, drop, goal, limit):
        require(
            seed.shape == (1441,)
            and seed.dtype == np.int64
            and np.all((seed >= 0) & (seed <= 250)),
            "invalid origin",
        )
        seed = np.ascontiguousarray(seed)
        need = int(goal - 375 - seed[:667].sum() + drop)
        require(
            0 <= drop <= 2 and 0 <= need <= 3 and 0 < limit <= 100000, "transfer extent"
        )
        slack = self.A @ seed - self.B
        require(abs(slack).max() < 2**30, "slack overflow")
        use = np.flatnonzero(slack < drop * self.maximum)
        index = np.ascontiguousarray(
            use[np.argsort(slack[use], kind="stable")], dtype=np.int32
        )
        slack = slack.astype(np.int32)
        moves = np.full((limit, 5), -1, dtype=np.int32)
        stats = np.zeros(4, dtype=np.int64)
        n = self.fn(
            self.rows.ctypes.data,
            slack.ctypes.data,
            index.ctypes.data,
            len(index),
            seed.ctypes.data,
            drop,
            need,
            limit,
            moves.ctypes.data,
            stats.ctypes.data,
        )
        require(0 <= n <= limit, "transfer failure")
        result = []
        for move in moves[:n]:
            v = seed.copy()
            for i in move[:drop]:
                v[i] -= 1
            for i in move[2 : 2 + need]:
                v[i] += 1
            require((v >= 0).all() and int(v[:667].sum()) == goal - 375, "bad move")
            require((self.A @ v >= self.B).all(), "failed exact scan")
            result.append(v)
        return result, stats


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("directory", type=Path)
    p.add_argument("label", type=Path)
    p.add_argument("source", type=Path)
    p.add_argument("out", type=Path)
    p.add_argument("--library", type=Path)
    p.add_argument("--cached", action="store_true")
    p.add_argument("--goal", type=int, default=625)
    p.add_argument("--limit", type=int, default=256)
    p.add_argument("--drops", type=int, nargs="+", default=[0, 1])
    p.add_argument("--starts", type=int, default=64)
    p.add_argument(
        "--deep-starts",
        type=int,
        default=64,
        help="Limit only two-deletion enumeration to this many origins",
    )
    a = p.parse_args()
    begin = monotonic()
    if not a.cached:
        build(a.directory, a.label)
    A, B = load(a.directory, a.label.name)
    seeds = decode(a.source.read_bytes(), b"POINTS2")
    search = Engine(a.library or a.directory / "fast.so", A, B)
    print("model", A.shape, round(monotonic() - begin, 3), flush=True)
    found = {}
    for drop in a.drops:
        count = min(a.starts, a.deep_starts) if drop == 2 else a.starts
        for i, seed in enumerate(seeds[:count]):
            result, stats = search.search(seed, drop, a.goal, a.limit)
            for x in result:
                found[x.tobytes()] = x
            print(
                "row",
                i,
                "drop",
                drop,
                "count",
                len(result),
                "truncated",
                int(len(result) == a.limit),
                "total",
                len(found),
                "visits",
                stats.tolist(),
                "seconds",
                round(monotonic() - begin, 3),
                flush=True,
            )
    if found:
        with a.out.open("xb") as out:
            out.write(wire(np.stack(list(found.values())[:64])))
