"""Price full nullity of a near-tight projection against paid operands."""

import argparse
import json
from pathlib import Path
from time import monotonic

import numpy as np
from construct_records import require
from construct_records_bank import decode
from cursors_branch_price import price
from cursors_dual_reprice import clean_rows, pack
from turns_branch import load
from turns_growth_picks import emit


def pillars(start, b, d, n):
    labels = json.loads(start.with_suffix(".extra").read_text())
    require(len(labels) + n == b.rows.shape[0], "starting labels")
    pivots = set()
    for i in d["active"][d["y"] > 1.0e-9]:
        if i < n:
            pivots.add(i)
        elif len(labels[i - n]) == 7:
            pivots.update(labels[i - n][:2])
    return np.array(sorted(pivots))


def main(a):
    t = monotonic()
    b, d = load(a.start)
    raw = np.load(a.raw)["raw"]
    pts = decode(a.points.read_bytes(), b"POINTS2")
    ids = clean_rows(b, a.extent)
    gap = b.rows[ids] @ pts.T - b.rhs[ids, None]
    slack = b.rows[ids] @ d["x"] - b.rhs[ids]
    require(len(pts) <= 61 and gap.min() >= 0 and gap.max() < 32000, "panel dimensions")
    pivots = pillars(a.start, b, d, a.prior)
    pay = np.isin(ids, pivots)
    piv = np.flatnonzero(pay)
    others = np.flatnonzero(~pay & (slack <= a.window))
    order = np.r_[piv, others]
    print("priced", len(piv), len(order), round(monotonic() - t, 2), flush=True)
    gap = gap[order]
    slack = slack[order]
    ids = ids[order]
    history = np.full((len(ids), 61), 1000, dtype=np.int16)
    history[:, : len(pts)] = gap
    if a.lp_only:
        history.fill(1000)
    q = pack(b.rows, ids)
    hits, stats = price(a.lib, raw, q, history, slack, len(piv), True, a.cap)
    print("hit", len(hits), stats.tolist(), round(monotonic() - t, 2), flush=True)
    require(len(hits) < a.cap, "hit cap")
    left, right, rank = hits[:, :3].T
    margin = rank - slack[left] - slack[right]
    paid = np.zeros(len(rank), bool)
    live = np.zeros(len(rank), bool)
    for k in range(len(pts)):
        distance = gap[left, k] + gap[right, k]
        live |= distance < rank
        paid |= (distance < rank) & (distance > 0)
    print(
        "margins",
        margin.max(initial=0),
        (margin > 1e-6).sum(),
        "response",
        live.sum(),
        "paid",
        paid.sum(),
        "ranks",
        np.bincount(rank).tolist(),
        flush=True,
    )
    chosen = np.argsort(-(margin + 2 * paid + 0.1 * live), kind="stable")[: a.limit]
    pairs = {
        tuple(sorted((int(ids[left[i]]), int(ids[right[i]])))): int(rank[i])
        for i in chosen
    }
    a.out.with_suffix(".extra").write_text(json.dumps(emit(pairs, b)))
    np.savez(
        a.out.with_suffix(".npz"),
        ids=ids,
        hits=hits,
        slack=slack,
        gap=gap,
        chosen=chosen,
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    for name in ["start", "raw", "points", "lib", "out"]:
        cli.add_argument(name, type=Path)
    cli.add_argument("--window", type=float, default=1.1)
    cli.add_argument("--cap", type=int, default=4000000)
    cli.add_argument("--limit", type=int, default=12000)
    cli.add_argument("--extent", type=int, default=876707)
    cli.add_argument("--prior", type=int, default=885591)
    cli.add_argument("--lp-only", action="store_true")
    main(cli.parse_args())
