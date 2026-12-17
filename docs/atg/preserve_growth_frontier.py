"""Generate metric projections priced across branch assignments and the full LP."""

import ctypes as ct
import itertools
from collections import Counter
from time import monotonic

import memory_parity_merge as wire
import numpy as np
from active_parity_project import incidence, query
from foundry_parity import alias
from preserve_growth import add, base_cli, finalize, load, panel


def sparse(library, raw, keys):
    fn = ct.CDLL(str(library.resolve())).projected_sparse
    fn.argtypes = [ct.c_int, ct.c_int, ct.c_void_p, ct.c_int, ct.c_void_p, ct.c_void_p]
    fn.restype = ct.c_int
    raw = np.ascontiguousarray(raw, dtype=np.uint8)
    rows = np.zeros((len(keys), 33), dtype=np.int32)
    for i, r in enumerate(keys):
        rows[i, : len(r) + 1] = len(r), *r
    result = np.zeros((len(keys), 5), dtype=np.int32)
    wire.require(
        fn(
            raw.shape[1],
            raw.shape[0],
            raw.ctypes.data,
            len(keys),
            rows.ctypes.data,
            result.ctypes.data,
        ),
        "invalid metric batch",
    )
    return result


def estimate(s, keys, x, pts):
    result = sparse(s.q / "prices.so", s.raw, keys)
    A = incidence(keys, s.bank.sites)
    base = A @ s.single
    rhs = result[:, 0] - 1 + np.maximum(result[:, 2], result[:, 3]) - base
    prices = np.column_stack([x, *pts])[: s.bank.sites]
    gap = rhs[:, None] - A @ prices
    return base, rhs, gap, result[:, 4]


def priority(gap, weight, coef):
    if gap.shape[1] == 1:
        return gap[:, 0]
    # Maximum support among a set of currently feasible integer or fractional
    # challengers. Cap credit for already deep violations on a single point.
    scores = np.minimum(gap[:, 1:], 1.0)
    return (1 - weight) * gap[:, 0] + weight * (
        0.5 * scores.max(axis=1) + 0.5 * (scores @ coef)
    )


def representative(s, prices):
    choice = {}
    for i, c in enumerate(s.codes):
        if len(c) - max(Counter(c).values()) > max(c) and (
            c not in choice or prices[i] < prices[choice[c]]
        ):
            choice[c] = i
    return sorted(choice.values())


def sweep(s, seeds, pts, coef, weight, rng, jitter):
    prices = (1 - weight) * s.x + weight * (coef @ pts) if len(pts) else s.x
    choices = representative(s, prices)
    found = {}
    t = monotonic()
    for k in range(31):
        candidates = []
        ptr = [0]
        for c in seeds:
            if len(c) < 32:
                candidates.extend(tuple(sorted((*c, j))) for j in choices if j not in c)
            ptr.append(len(candidates))
        if not candidates:
            break
        _, _, gap, flags = estimate(s, candidates, s.x, pts)
        rank = priority(gap, weight, coef) + flags * 0.80
        for i in np.flatnonzero(np.max(gap, axis=1) + flags > 1e-6):
            found[candidates[i]] = float(rank[i])
        rank += rng.random(len(candidates)) * jitter
        seeds = [
            candidates[i + int(np.argmax(rank[i:j]))]
            for i, j in itertools.pairwise(ptr)
            if j > i
        ]
        if k % 8 == 0:
            print(
                "grow",
                k,
                len(candidates),
                len(found),
                round(monotonic() - t, 2),
                flush=True,
            )
    return found


def select(s, keys, pts, probe):
    if not keys:
        return {}
    t = monotonic()
    base, rhs, gap, flag = estimate(s, keys, s.x, pts)
    ids = np.flatnonzero(flag)
    ids = sorted(ids, key=lambda i: (-np.sum(gap[i, 1:] >= 0), -gap[i, 0], i))[:probe]
    if ids:
        out = query(
            s.original / "network", s.raw, [keys[i] for i in ids], work=5_000_000
        )
        up = np.maximum(out[:, 2] - base[ids] - rhs[ids], 0)
        rhs[ids] += up
        gap[ids] += up[:, None]
        print("probe", len(ids), int(sum(up > 0)), int(sum(out[:, 4] > 0)), flush=True)
    use = np.flatnonzero(np.max(gap, axis=1) > 1.0e-6)
    print(
        "broad",
        len(keys),
        len(use),
        list(map(int, np.sum(gap > 1e-6, axis=0))),
        int(np.max(np.sum(gap[:, 1:] > 1.0e-6, axis=1))),
        round(monotonic() - t, 2),
        flush=True,
    )
    return {keys[i]: int(rhs[i]) for i in use}


def run(a):
    s = load(a)
    pts = panel(s, a.points)
    rng = np.random.default_rng(a.seed)
    known = set(s.keys.values())
    if len(pts):
        s.pt = pts[0]
    for k in range(a.rounds):
        t = monotonic()
        paid = [s.keys[i] for i in s.act[s.y > 1.0e-9] if i in s.keys]
        frac = rng.uniform(0.52, 0.90)
        coef = np.ones(len(pts))
        if len(pts):
            misses = (s.A @ pts.T < s.B[:, None]).sum(axis=0)
            coef = 1 / np.sqrt(1 + misses)
            coef /= coef.sum()
            if k % 3 == 1:
                coef = np.eye(len(pts))[rng.choice(len(pts), p=coef)]
        seeds = [
            tuple(
                sorted(
                    rng.choice(
                        row, max(1, int(len(row) * frac)), replace=False
                    ).tolist()
                )
            )
            for row in paid
        ]
        weight = [0.0, 0.42, 0.82, 0.22][k % 4] if len(pts) else 0
        jitter = rng.uniform(0.2, 0.8)
        offers = sweep(s, seeds, pts, coef, weight, rng, jitter)
        keys = [key for key in offers if key not in known]
        if not keys:
            continue
        rows = select(s, keys, pts, a.probe)
        for row, v in alias(s, s.x).items():
            rows[row] = max(rows.get(row, 0), v)
        known.update(rows)
        val = add(s, a.name + str(k), rows, pts)
        print("step", k, val, round(monotonic() - t, 2), flush=True)
        if val and val > 624.00001:
            break
    finalize(s, a)


if __name__ == "__main__":
    cli = base_cli(__doc__)
    cli.add_argument("--seed", type=int, default=344)
    cli.add_argument("--rounds", type=int, default=7)
    cli.add_argument("--probe", type=int, default=125)
    run(cli.parse_args())
