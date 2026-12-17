"""Price suffix pairs of minimum spanning tree cost across all completions."""

import argparse
import ctypes
import json
from pathlib import Path
from time import monotonic

import numpy as np
from active_parity_project import incidence
from construct_records import require
from construct_records_bank import decode
from stitches_growth_cuts import completions, words
from stitches_growth_lift import exact


def prices(lib, raw, packed, debits, base, points, panel, iterations, levels):
    raw = np.ascontiguousarray(raw, dtype=np.uint8)
    base = np.ascontiguousarray(base, dtype=np.int32)
    packed = np.ascontiguousarray(packed, dtype=np.int32)
    debits = np.ascontiguousarray(debits, dtype=np.int32)
    points = np.ascontiguousarray(points[:, :667], dtype=np.float64)
    panel = np.ascontiguousarray(panel, dtype=np.int32)
    require(
        raw.shape == (667, 298)
        and raw.max() <= 3
        and base.shape == (667,)
        and points.shape == (len(points), 667)
        and np.isfinite(points).all(),
        "input shape",
    )
    require(
        packed.shape == (len(debits), 65)
        and panel.shape[0] == len(debits)
        and panel.ndim == 2
        and panel.size < 2**28,
        "panel shape",
    )
    result = np.zeros((*panel.shape, 3), np.uint32)
    stats = np.zeros(4, np.int64)
    fn = ctypes.CDLL(str(lib.resolve())).reprice
    I, P = ctypes.c_int, ctypes.c_void_p
    fn.argtypes = [P, P, P, P, I, P, I, P, I, I, I, P, P]
    fn.restype = I
    ok = fn(
        raw.ctypes.data,
        packed.ctypes.data,
        debits.ctypes.data,
        base.ctypes.data,
        len(debits),
        points.ctypes.data,
        len(points),
        panel.ctypes.data,
        panel.shape[1],
        iterations,
        levels,
        result.ctypes.data,
        stats.ctypes.data,
    )
    require(ok, "pricing kernel")
    return result, stats


def selected(data, points, ply, threshold, budget, rng):
    packed = data["packed"]
    ids = np.arange(len(packed))
    if budget and len(ids) > budget:
        ids = np.sort(rng.choice(ids, size=budget, replace=False))
    rows = packed[ids]
    terms = [r[1 : r[0] + 1] for r in rows]
    debit = data["debit"][ids]
    k = min(len(points), ply)
    out = np.full((len(ids), k), -1, np.int32)
    for begin in range(0, len(ids), 2048):
        end = min(len(ids), begin + 2048)
        m = incidence(terms[begin:end], 667)
        slack = m @ points[:, :667].T - debit[begin:end, None]
        # Absolute proximity keeps infeasible leaf prices as independent diagnostics.
        fit = np.abs(slack)
        order = np.argsort(fit, axis=1, kind="stable")[:, :k]
        values = np.take_along_axis(fit, order, axis=1)
        out[begin:end] = np.where(values < threshold, order, -1)
    good = out[:, 0] >= 0
    return ids[good], out[good]


def collect(rows, debits, quotes):
    records = {}
    for i, j in zip(*np.nonzero(quotes[:, :, 2])):
        one, two, W = map(int, quotes[i, j])
        sites = tuple(map(int, rows[i, 1 : 1 + rows[i, 0]]))
        mult = tuple(v for k, v in enumerate(sites) for m in (one, two) if (m >> k) & 1)
        require(not (two & ~one) and mult and W > 0, "noncanonical prices")
        records[sites, mult] = (sites, int(debits[i]), mult, W)
    return list(records.values())


def audit(menu, raw, single, points):
    hits = np.zeros(len(points), int)
    best = np.zeros(len(points))
    for sites, b, subset, W in menu:
        obs = words(raw, sites)
        graphs = completions(
            obs, len(sites), int(b + single[list(sites)].sum() + 1 - len(obs))
        )
        weights = np.array([subset.count(i) for i in sites], int)
        require(
            exact(graphs, weights, single[list(sites)]) == W,
            "independent spanning tree check",
        )
        vals = W * (1 + b - points[:, sites].sum(axis=1)) - points[:, subset].sum(
            axis=1
        )
        hits += vals > 1.0e-7
        best = np.maximum(vals, best)
    return hits, best


def run(a):
    t = monotonic()
    data = np.load(a.data)
    raw = data["raw"]
    single = data["costs"]
    if not a.panel:
        points = data["x"][None, :]
    elif a.panel.suffix in (".points", ".point"):
        points = decode(a.panel.read_bytes(), b"POINTS2")[:, :667]
    else:
        with np.load(a.panel) as f:
            points = f["x" if "x" in f else "points"][:, :667]
    ids, panel = selected(
        data, points, a.ply, a.threshold, a.limit, np.random.default_rng(a.seed)
    )
    print(
        "start",
        len(ids),
        len(points),
        panel.shape,
        np.sum(panel >= 0),
        round(monotonic() - t, 2),
        flush=True,
    )
    packed = data["packed"][ids]
    debit = data["debit"][ids]
    menu = []
    total = np.zeros(4, np.int64)
    for i in range(0, len(ids), 10000):
        block = slice(i, i + 10000)
        q, stats = prices(
            a.lib,
            raw,
            packed[block],
            debit[block],
            single,
            points,
            panel[block],
            a.iter,
            a.levels,
        )
        total += stats
        menu.extend(collect(packed[block], debit[block], q))
        print(
            "chunk", i, total.tolist(), len(menu), round(monotonic() - t, 2), flush=True
        )
    menu = list(dict.fromkeys(menu))
    a.out.with_suffix(".raw").write_text(json.dumps(menu))
    np.savez(a.out.with_suffix(".panel.npz"), points=points, ids=ids, panel=panel)
    if a.defer:
        print("Raw proposals only. Audit selected rows separately.")
        return
    hits, best = audit(menu, raw, single, points)
    print(
        "end",
        len(menu),
        np.count_nonzero(hits),
        float(best.max(initial=0)),
        round(monotonic() - t, 2),
        flush=True,
    )
    a.out.with_suffix(".cuts").write_text(json.dumps(menu))
    a.out.with_suffix(".diagnostic").write_text(
        json.dumps(
            {"hits": hits.tolist(), "best": best.tolist(), "stats": total.tolist()}
        )
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    for name in ["data", "lib", "out"]:
        cli.add_argument(name, type=Path)
    cli.add_argument("--panel", type=Path)
    cli.add_argument(
        "--defer",
        action="store_true",
        help="Only save proposals for futures_growth_select",
    )
    cli.add_argument("--seed", type=int, default=5)
    cli.add_argument("--threshold", type=float, default=1.0)
    cli.add_argument("--ply", type=int, default=4)
    cli.add_argument("--iter", type=int, default=12)
    cli.add_argument("--levels", type=int, default=2)
    cli.add_argument("--limit", type=int, default=0)
    run(cli.parse_args())
