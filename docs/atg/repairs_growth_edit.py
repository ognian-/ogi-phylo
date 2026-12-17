"""Adapt paid pair operands to the sites shared by surviving repair families."""

import argparse
import ctypes
import json
from collections import Counter
from pathlib import Path
from time import monotonic

import numpy as np
from construct_records import require
from construct_records_bank import decode
from cursors_growth_pairs import prices
from repairs_growth_check import evaluate, panel


def rank(raw, keys, indices, lib):
    require(raw.shape == (667, 298) and raw.min() >= 0 and raw.max() <= 3, "raw")
    raw = np.ascontiguousarray(raw, dtype=np.uint8)
    q = np.zeros((len(keys), 65), np.int32)
    for i, k in enumerate(keys):
        q[i, : 1 + len(k)] = [len(k), *k]
    target = np.ascontiguousarray(indices, dtype=np.int32)
    require(target.ndim == 2 and target.shape[1] == 2 and len(target) <= 2**30, "pairs")
    out = np.zeros(len(target), np.int32)
    fn = ctypes.CDLL(str(lib.resolve())).evaluate
    P, I = ctypes.c_void_p, ctypes.c_int
    fn.argtypes = [P, P, I, P, I, P]
    fn.restype = I
    ok = fn(
        raw.ctypes.data,
        q.ctypes.data,
        len(q),
        target.ctypes.data,
        len(target),
        out.ctypes.data,
    )
    require(ok, "rank differential")
    return out


def plan(raw, x):
    codes = {}
    single = np.zeros(len(raw), np.int64)
    for j, k in enumerate(raw):
        labels = {}
        row = tuple(labels.setdefault(i, len(labels)) for i in k)
        single[j] = len(labels) - 1
        if len(row) - max(Counter(row).values()) > max(row) and (
            row not in codes or x[j] < x[codes[row]]
        ):
            codes[row] = j
    return single, sorted(codes.values())


def adapt(operands, sites, choices, depth):
    variants = {}
    for row in operands:
        for j in sites:
            if j not in row:
                variants[row, j] = [row]
                continue
            base = tuple(k for k in row if k != j)
            cores = [base]
            if depth > 1:
                cores += [tuple(k for k in base if k != v) for v in base]
            pool = set(cores)
            for core in cores:
                for k in choices:
                    if k != j and k not in core:
                        pool.add(tuple(sorted((*core, k))))
            variants[row, j] = sorted(pool)
    return variants


def solve(a):
    t = monotonic()
    raw = np.load(a.raw)["raw"]
    x = np.load(a.lp)["x"]
    single, choices = plan(raw, x)
    roster, origins, sites = panel(a.root)
    old = json.loads(a.source.read_text())
    wins = evaluate(old, roster).max(axis=1) > 0
    anchors = [r for r, w in zip(old, wins, strict=True) if w and r[2] > 1]
    require(len(anchors) > 0, "paid responses")
    operands = sorted({tuple(v) for *_, l, r in anchors for v in (l, r)})
    sites = sorted(
        set(map(int, sites)) & set.intersection(*(set(l + r) for *_, l, r in anchors))
    )
    candidates = adapt(operands, sites, choices, a.depth)
    keys = sorted(set(operands) | {row for rows in candidates.values() for row in rows})
    order = {k: j for j, k in enumerate(keys)}
    print(
        "operands",
        len(anchors),
        len(operands),
        len(choices),
        sites,
        len(keys),
        flush=True,
    )
    debit = []
    for start in range(0, len(keys), 20000):
        row = keys[start : start + 20000]
        M, _, _, charge, _ = prices(a.prices, raw, row, single)
        debit.append(charge)
    charge = np.concatenate(debit)
    for _, _, _, L, R, X, Y in anchors:
        for b, c in [(tuple(X), L), (tuple(Y), R)]:
            j = order[b]
            charge[j] = max(charge[j], c)
    print("screen", len(keys), round(monotonic() - t, 2), flush=True)
    from active_parity_project import incidence

    M = incidence(keys, 667)
    gap = M @ origins[:, :667].T - charge[:, None]
    lp = M @ x[:667] - charge
    if a.points:
        fresh = np.vstack([decode(f.read_bytes(), b"POINTS2") for f in a.points])
        adjusted = M @ fresh[:, :667].T - charge[:, None]
        gap = np.column_stack([gap, adjusted])
    score = gap.min(axis=1) + 0.15 * gap.mean(axis=1) + 0.1 * lp
    menus = {}
    for key, rows in candidates.items():
        ids = np.array(
            [order[row] for row in rows if charge[order[row]] > 0], dtype=int
        )
        menus[key] = ids[np.argsort(score[ids], kind="stable")[: a.limit]]
    pairsets = []
    for *_, l, r in anchors:
        for j in sites:
            left = menus[tuple(l), j]
            right = menus[tuple(r), j]
            pairsets.append(
                np.column_stack(
                    [np.repeat(left, len(right)), np.tile(right, len(left))]
                )
            )
    edges = np.vstack(pairsets)
    mask = edges[:, 0] != edges[:, 1]
    edges = np.unique(edges[mask], axis=0)
    print("pairs", len(edges), round(monotonic() - t, 2), flush=True)
    value = rank(raw, keys, edges, a.lib)
    print("ranks", np.bincount(value).tolist(), round(monotonic() - t, 2), flush=True)
    proposals = []
    indicators = {}
    for start in range(0, len(edges), 8192):
        l, r = edges[start : start + 8192].T
        rhs = value[start : start + 8192]
        short = rhs[:, None] - gap[l] - gap[r]
        pressure = rhs - lp[l] - lp[r]
        good = (rhs > 0) & ((short.max(axis=1) > 0) | (pressure > 1.0e-6))
        for i in np.flatnonzero(good):
            u, v = l[i], r[i]
            rec = [
                -1 - int(u),
                -1 - int(v),
                int(rhs[i]),
                int(charge[u]),
                int(charge[v]),
                keys[u],
                keys[v],
            ]
            proposals.append(rec)
            indicators.setdefault((int(u), int(v)), pressure[i])
    print("responses", len(proposals), round(monotonic() - t, 2), flush=True)
    best = {}
    margins = np.array(list(indicators.values()))
    hit = np.zeros(len(roster), bool)
    bound = np.array(list(indicators), dtype=int).reshape(-1, 2)
    selected, which = np.unique(bound.reshape(-1), return_inverse=True)
    which = which.reshape(-1, 2)
    costs = np.empty((len(selected), len(roster)), np.int16)
    for start in range(0, len(selected), 2048):
        rows = selected[start : start + 2048]
        values = M[rows] @ roster[:, :667].T - charge[rows, None]
        require(values.max() < 32000 and values.min() > -32000, "scaled charges")
        costs[start : start + len(rows)] = values
    for start in range(0, len(proposals), 512):
        chunk = proposals[start : start + 512]
        u, v = which[start : start + len(chunk)].T
        win = (
            costs[u].astype(np.int32) + costs[v]
            < np.array([r[2] for r in chunk])[:, None]
        )
        hit |= win.any(axis=0)
        for i in np.flatnonzero(win.any(axis=1)):
            key = np.packbits(win[i]).tobytes()
            if key not in best or margins[start + i] > margins[best[key]]:
                best[key] = start + i
    top = np.argsort(-margins, kind="stable")
    tags = sorted(
        set(best.values()) | set(top[margins[top] > 1e-6][: a.price].tolist())
    )
    print(
        "winning",
        hit.sum(),
        len(best),
        "lp",
        (margins > 1.0e-6).sum(),
        float(margins.max(initial=0)),
        len(tags),
        round(monotonic() - t, 2),
        flush=True,
    )
    a.out.with_suffix(".extra").write_text(json.dumps([proposals[k] for k in tags]))
    a.out.with_suffix(".panel").write_text(
        json.dumps([proposals[k] for k in best.values()])
    )
    a.out.with_suffix(".pool").write_text(json.dumps(proposals))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    for name in ["root", "raw", "lp", "source", "prices", "lib", "out"]:
        cli.add_argument(name, type=Path)
    cli.add_argument("--depth", type=int, default=1)
    cli.add_argument("--limit", type=int, default=44)
    cli.add_argument("--price", type=int, default=4000)
    cli.add_argument("--points", type=Path, nargs="+")
    solve(cli.parse_args())
