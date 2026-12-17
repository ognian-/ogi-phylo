"""Reconstruct paired rows and quantify integer and fractional exclusions."""

import argparse
import ctypes
import itertools
import json
from pathlib import Path

import numpy as np
from construct_records import require
from cursors_dual_reprice import pack
from turns_growth import data


def pick(raw, rows, corners, lib, keep, roster=None):
    require(
        raw.shape == (667, 298)
        and raw.min() >= 0
        and raw.max() < 4
        and rows.shape[1:] == (65,)
        and len(rows) > 0
        and corners.shape[1:] == (4,)
        and keep > 0,
        "shape",
    )
    raw = np.ascontiguousarray(raw, dtype=np.uint8)
    rows = np.ascontiguousarray(rows, dtype=np.int32)
    corners = np.ascontiguousarray(corners, dtype=np.int32)
    result = np.full((len(corners), 2, keep), -1, np.int32)
    lengths = np.zeros((len(corners), 2), np.int32)
    binary = ctypes.CDLL(str(lib.resolve()))
    args = []
    if roster is None:
        fn = binary.nominees
    else:
        fn = binary.assess
        roster = np.ascontiguousarray(roster, dtype=np.uint64)
        require(roster.shape == (len(rows),) and 1 <= keep <= 64, "assignment roster")
        args = [roster.ctypes.data]
    P, I = ctypes.c_void_p, ctypes.c_int
    fn.argtypes = [P] * len(args) + [I, P, I, P, P, I, P, P]
    fn.restype = I
    ok = fn(
        *args,
        len(rows),
        rows.ctypes.data,
        len(corners),
        raw.ctypes.data,
        corners.ctypes.data,
        keep,
        result.ctypes.data,
        lengths.ctypes.data,
    )
    require(
        ok and (roster is not None or np.all(lengths > 0)), "failed square recovery"
    )
    return result, lengths


def emit(pairs, b):
    return [
        [
            l,
            r,
            rank,
            int(b.rhs[l]),
            int(b.rhs[r]),
            b.rows.indices[b.rows.indptr[l] : b.rows.indptr[l + 1]].tolist(),
            b.rows.indices[b.rows.indptr[r] : b.rows.indptr[r + 1]].tolist(),
        ]
        for (l, r), rank in pairs.items()
    ]


def score(pairs, gap, slack):
    left, right = map(np.array, zip(*pairs, strict=True))
    rhs = np.array(list(pairs.values()))
    short = rhs[:, None] - gap[left] - gap[right]
    margin = rhs - slack[left] - slack[right]
    return short, margin


def main(a):
    b, pts, x = data(a.start, a.points)
    raw = np.load(a.raw)["raw"]
    slack = b.rows @ x - b.rhs
    gap = b.rows @ pts.T - b.rhs[:, None]
    pairs = {}
    for file in a.files:
        d = np.load(file)
        rows = d["ids"]
        if not len(d["corners"]):
            print("empty", file.stem)
            continue
        order = rows[np.argsort(slack[rows], kind="stable")]
        pivots, lengths = pick(raw, pack(b.rows, order), d["corners"], a.lib, a.keep)
        print(
            "pick",
            file.name,
            len(lengths),
            len(rows),
            lengths.max(axis=0).tolist(),
            int(np.sum(lengths.prod(axis=1))),
            flush=True,
        )
        for left, right in pivots:
            for i, j in itertools.product(
                order[left[left >= 0]].tolist(), order[right[right >= 0]].tolist()
            ):
                pairs[min(i, j), max(i, j)] = 1
    if not pairs:
        return
    short, margin = score(pairs, gap, slack)
    hit = short > 0
    print(
        "rows",
        len(pairs),
        "total",
        hit.any(axis=0).sum(),
        "margins",
        margin.max(),
        (margin > 1e-6).sum(),
        "hits",
        hit.sum(axis=0).tolist(),
        flush=True,
    )
    masks = np.packbits(hit, axis=1)
    best = {}
    for i, mask in enumerate(masks):
        key = mask.tobytes()
        if key not in best or margin[i] > margin[best[key]]:
            best[key] = i
    pairlist = list(pairs)
    minimal = {pairlist[j]: 1 for j in best.values() if hit[j].any()}
    print("profiles", len(minimal), flush=True)
    a.out.with_suffix(".extra").write_text(json.dumps(emit(minimal, b)))
    a.out.with_suffix(".pool").write_text(json.dumps(emit(pairs, b)))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    for name in ["start", "raw", "points", "lib", "out"]:
        cli.add_argument(name, type=Path)
    cli.add_argument("files", nargs="+", type=Path)
    cli.add_argument("--keep", type=int, default=12)
    main(cli.parse_args())
