"""Simultaneous two-site changes after removing a subset of a priced projection."""

import ctypes as ct
import itertools
import json
from time import monotonic

import memory_parity_merge as wire
import numpy as np
from active_parity_project import query
from bundles_connect_fit import publish
from preserve_growth import add, base_cli, load, panel
from preserve_growth_frontier import estimate, representative


def state(a):
    prev = a.work
    if a.source == "pair0":
        a.work = a.results / "atg-preserve.NpNf9xFy/growth"
    s = load(a)
    a.work = prev
    s.q = prev
    return s


def duos(binary, raw, cores, choices, cost, keep, seed, noise):
    fn = ct.CDLL(str(binary.resolve())).nominees
    I, P = ct.c_int, ct.c_void_p
    fn.argtypes = [I, I, P, I, P, P, I, P, I, ct.c_uint, ct.c_double, P]
    fn.restype = I
    raw = np.asarray(raw)
    wire.require(
        raw.ndim == 2
        and np.issubdtype(raw.dtype, np.integer)
        and raw.size
        and np.min(raw) >= 0
        and np.max(raw) <= 3,
        "expected raw genotype matrix with states zero through three",
    )
    raw = np.ascontiguousarray(raw, dtype=np.uint8)
    choices = np.ascontiguousarray(choices, dtype=np.int32)
    cost = np.ascontiguousarray(cost, dtype=np.float64)
    wire.require(
        raw.ndim == 2
        and choices.ndim == 1
        and cost.shape == (raw.shape[0],)
        and 1 <= keep <= 65536
        and np.all(np.isfinite(cost)),
        "incompatible proposal dimensions",
    )
    inp = np.zeros((len(cores), 31), dtype=np.int32)
    for i, c in enumerate(cores):
        wire.require(len(c) <= 30, "two additions exceed projection width")
        inp[i, : len(c) + 1] = len(c), *c
    out = np.full((len(cores), keep, 3), -1, dtype=np.int32)
    wire.require(
        fn(
            raw.shape[1],
            raw.shape[0],
            raw.ctypes.data,
            len(choices),
            choices.ctypes.data,
            cost.ctypes.data,
            len(cores),
            inp.ctypes.data,
            keep,
            seed,
            noise,
            out.ctypes.data,
        ),
        "invalid projection",
    )
    return out


def drop(paid, n, rng):
    for row in paid:
        if len(row) <= 2:
            continue
        ways = list(itertools.combinations(row, 2))
        if len(ways) > n:
            ways = [ways[int(i)] for i in rng.choice(len(ways), n, replace=False)]
        for a, b in ways:
            yield tuple(j for j in row if j != a and j != b)
        if len(row) < 32:
            for a in row:
                yield tuple(j for j in row if j != a)
        if len(row) < 31:
            yield row


def nominees(s, cores, cost, keep, seed, noise, known):
    t = monotonic()
    sites = representative(s, cost)
    result = duos(
        s.q / "duos.so",
        s.raw,
        cores,
        sites,
        cost[: s.bank.sites] + s.single,
        keep,
        seed,
        noise,
    )
    rows = {}
    for core, pairs in zip(cores, result, strict=True):
        for i, j, d in pairs.tolist():
            if d < 0:
                break
            key = tuple(sorted((*core, i, j)))
            if key not in known:
                rows[key] = d
    print(
        "screen",
        len(cores),
        len(sites),
        len(rows),
        round(monotonic() - t, 3),
        flush=True,
    )
    return rows


def metrics(s, rows, pts, probe):
    t = monotonic()
    keys = list(rows)
    base, rhs, gap, flag = estimate(s, keys, s.x, pts)
    # Probe close rows with a disconnected minimum cover first, then any
    # apparently tight projection; a positive answer must survive replay.
    panel_gap = gap[:, 1:]
    wire.require(panel_gap.size, "missing challengers")
    order = np.lexsort(
        (
            -gap[:, 0],
            -np.sum(panel_gap >= 0, axis=1),
            -(gap.max(axis=1) > -1 + 1.0e-6).astype(int),
            -flag,
        )
    )
    ids = order[:probe]
    if len(ids):
        out = query(
            s.original / "network", s.raw, [keys[i] for i in ids], work=5_000_000
        )
        up = np.maximum(out[:, 2] - base[ids] - rhs[ids], 0)
        rhs[ids] += up
        gap[ids] += up[:, None]
        print("probe", len(ids), int(sum(up > 0)), int(sum(out[:, 4] > 0)), flush=True)
    keep = np.max(gap, axis=1) > 1.0e-6
    print(
        "metric",
        len(keys),
        int(keep.sum()),
        int((gap[:, 0] > 1.0e-6).sum()),
        list(map(int, np.sum(panel_gap > 0, axis=0))),
        int(np.max(np.sum(panel_gap > 0, axis=1))),
        round(monotonic() - t, 3),
        flush=True,
    )
    offers = {keys[i]: int(rhs[i]) for i in np.flatnonzero(keep)}
    full = {key: int(b) for key, b in zip(keys, rhs, strict=True) if b > 0}
    return offers, full


def apply(s, a, pts, offers, full):
    print("menus", len(offers), len(full), flush=True)
    (s.q / f"{a.name}-pool.json").write_text(json.dumps(list(full.items())))
    if not offers:
        (s.q / f"{a.name}-offers.json").write_text("[]")
        return
    s.pt = pts[0]
    value = add(s, a.name, offers, pts)
    if value > 625.00001 or a.publish:
        publish(s, s.act, s.y, s.extent, s.cuts, a.name + "-" + str(int(value) + 1))
    return value


def run(a):
    s = state(a)
    pts = panel(s, a.points)
    wire.require(len(pts) > 0, "no pricing point")
    rng = np.random.default_rng(a.seed)
    paid = [s.keys[i] for i in s.act[s.y > 1.0e-9] if i in s.keys]
    cores = list(dict.fromkeys(drop(paid, a.trials, rng)))
    cost = (1 - a.alpha) * s.x + a.alpha * np.mean(pts, axis=0)
    rows = nominees(s, cores, cost, a.keep, a.seed, a.noise, set(s.keys.values()))
    offers, full = metrics(s, rows, pts, a.probe)
    return apply(s, a, pts, offers, full)


if __name__ == "__main__":
    cli = base_cli(__doc__)
    cli.add_argument("--trials", type=int, default=20)
    cli.add_argument("--keep", type=int, default=40)
    cli.add_argument("--seed", type=int, default=466)
    cli.add_argument("--alpha", type=float, default=0.65)
    cli.add_argument("--noise", type=float, default=0.6)
    cli.add_argument("--probe", type=int, default=700)
    run(cli.parse_args())
