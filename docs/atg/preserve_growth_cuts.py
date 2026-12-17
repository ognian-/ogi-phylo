"""Generate signed parity cuts by permitting low-cost odd coordinates."""

from time import monotonic

import active_parity as ap
import memory_parity_merge as wire
import numpy as np
from active_parity_project import incidence
from bundles_connect_fit import save
from foundry_parity_round import round_pairs
from preserve_growth import base_cli, finalize, load
from scipy.sparse import vstack


def bits(mask):
    while mask:
        pivot = mask & -mask
        yield pivot.bit_length() - 1
        mask ^= pivot


def dependencies(vectors, order, forced, slack, prices, budget):
    """Eliminate only selected columns, then charge every unselected residual."""
    basis = {}
    support = []
    count = 0
    for j in order:
        parity = vectors[j]
        key = parity & forced
        used = 0
        while key > 1:
            pivot = key.bit_length()
            if pivot not in basis:
                used |= 1 << len(support)
                support.append(j)
                basis[pivot] = parity, used
                break
            v, terms = basis[pivot]
            used ^= terms
            parity ^= v
            key = parity & forced
        if key != 1:
            continue
        row = [j] + [support[i] for i in bits(used)]
        left = 1 - sum(slack[i] for i in row)
        if left <= 1.0e-6:
            continue
        loss = sum(prices[i] for i in bits(parity >> 1))
        if left > loss + 1.0e-6:
            yield tuple(sorted(row)), 0.5 * (left - loss)
            count += 1
            if count >= budget:
                return


def separate(s, npr, nold, rng, limit=384):
    n = s.extent
    A = s.A[:n]
    B = s.B[:n]
    slack = np.maximum(0, A @ s.x - B)
    price = np.maximum(0, s.x)
    mass = np.zeros(len(s.B))
    mass[s.act] = s.y
    valid = slack < 0.99999
    valid[npr:nold] = False
    ids = np.flatnonzero(valid)
    tight = np.flatnonzero(valid & (slack < 1.0e-6))
    paid = np.flatnonzero(valid & (mass[:n] > 1.0e-9))
    pools = []
    for i in range(18):
        sample = rng.choice(ids, min(len(ids), 1350), replace=False)
        extra = rng.choice(tight, min(len(tight), 700), replace=False)
        pool = np.unique(np.r_[paid, sample, extra])
        z = slack[pool] + rng.random(len(pool)) ** 3 * [0.000001, 0.04, 0.16][i % 3]
        if i % 2 == 0:
            z -= mass[pool] * rng.uniform(0.1, 2, len(pool))
        pools.append(pool[np.argsort(z, kind="stable")].tolist())
    columns = [1 << (i + 1) if p > 1.0e-8 else 0 for i, p in enumerate(price)]
    mask = sum(columns) | 1
    cache = {}
    for j in set().union(*pools):
        lo, hi = A.indptr[j : j + 2]
        row = int(B[j]) & 1
        for c, v in zip(A.indices[lo:hi], A.data[lo:hi], strict=True):
            if v % 2:
                row ^= columns[c]
        cache[j] = row
    old = set(map(tuple, s.cuts))
    offers = {}
    for i, order in enumerate(pools):
        threshold = [0, 0.03, 0.09, 0.16, 0.27, 0.39][i % 6]
        forced = (
            mask
            if not threshold
            else 1
            + sum(c for c, p in zip(columns, price, strict=True) if p > threshold)
        )
        for row, v in dependencies(cache, order, forced, slack, price, 100):
            if row not in old:
                offers[row] = v
    ranked = sorted(offers, key=lambda r: (-offers[r], len(r), r))
    if len(ranked) > limit:
        first = ranked[: limit // 2]
        remain = rng.choice(len(ranked) - len(first), limit - len(first), replace=False)
        ranked = first + [ranked[len(first) + i] for i in remain]
    print(
        "separate",
        len(ids),
        len(tight),
        len(paid),
        len(cache),
        len(offers),
        len(ranked),
        flush=True,
    )
    if not ranked:
        return []
    matrix, rhs = round_pairs(A, B, incidence(ranked, n))
    gap = rhs - matrix @ s.x
    wire.require(
        np.allclose(gap, [offers[r] for r in ranked], atol=1.0e-5),
        "parity price mismatch",
    )
    print("cuts", float(gap.max()), float(gap.min()), flush=True)
    s.A = vstack([s.A, matrix], format="csr")
    s.B = np.r_[s.B, rhs]
    s.cuts.extend(ranked)
    return ranked


def run(a):
    s = load(a)
    _, prim, cuts = wire.parse(s.path)
    rng = np.random.default_rng(a.seed)
    for k in range(a.rounds):
        t = monotonic()
        old = len(s.B)
        if not separate(s, len(prim), len(prim) + len(cuts), rng):
            break
        active = np.r_[s.act[s.y > 1.0e-9], np.arange(old, len(s.B))]
        val, s.x, s.y, s.act = ap.restore(s.bank, s.A, s.B, active)
        print(
            "round",
            k,
            round(val, 10),
            int(sum(s.y[s.act >= old] > 1.0e-9)),
            round(monotonic() - t, 2),
            flush=True,
        )
        if k % 3 == 2 or k == a.rounds - 1 or val > 624.00001:
            save(s, a.name + str(k))
        if val > 624.00001:
            break
    finalize(s, a)


if __name__ == "__main__":
    cli = base_cli(__doc__)
    cli.add_argument("--seed", type=int, default=809)
    cli.add_argument("--rounds", type=int, default=12)
    run(cli.parse_args())
