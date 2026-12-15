"""Small binary incompatibility relaxations. No solver outcomes or certificates."""

import argparse
from itertools import combinations, permutations, product
from pathlib import Path

import flow_panel
import geo_panel
import geo_residue as arithmetic
import geometry_design
import geometry_forecast as geom
import numpy as np
from directed_geometry import check

N = 7
ORDERS = list(permutations(range(N)))
IDS = {p: i for i, p in enumerate(ORDERS)}
CUTS = np.column_stack(
    (np.zeros(len(ORDERS), int), np.cumsum(1 << np.array(ORDERS), axis=1))
)
PAIRS = list(combinations(range(N), 2))
MOD = (2, 4)
VALUES = {
    (n, q): np.array(list(product(range(q), repeat=n)), np.int16)
    for n in (5, 6, 7)
    for q in MOD
}


def columns(x):
    labels = [x["leaves"][k] for k in sorted(x["leaves"])]
    ids = []
    patterns = []
    for i, base in enumerate(x["reference"]):
        states = [base] + [s[i] for s in labels]
        if len(set(states)) != 2:
            continue
        row = tuple(int(c != base) for c in states)
        if row not in patterns:
            patterns.append(row)
            ids.append(i)
        if len(ids) == N:
            break
    check(len(ids) == N, "insufficient binary columns")
    return ids, np.array(patterns)


def conflicts(p):
    return [
        (i, j)
        for i, j in combinations(range(len(p)), 2)
        if len(set(zip(p[i], p[j], strict=True))) == 4
    ]


def degrees(n, edges):
    d = np.bincount([v for e in edges for v in e], minlength=n)
    return d, max(1, int(d.max()))


def brute(n, edges, q):
    d, D = degrees(n, edges)
    x = VALUES[n, q]
    z = x @ (D - d)
    for i, j in edges:
        z += (x[:, i] + x[:, j] - 1) % q
    return int(z.min())


def cover(n, edges):
    # The complement of a cover is independent.
    v = VALUES[n, 2]
    good = np.ones(len(v), bool)
    for i, j in edges:
        good &= v[:, i] + v[:, j] >= 1
    return int(v[good].sum(1).min())


def obstruction(n, edges, q):
    d, D = degrees(n, edges)
    free = [
        {i: 1 for i, e in enumerate(edges) if v in e} for v in range(n) if d[v] == D
    ]
    form = arithmetic.smith(len(edges), free)
    return bool(arithmetic.obstruction(form, dict.fromkeys(range(len(edges)), 1), q))


def trellis(edges, order, q):
    """Eliminate each edge slack when its second endpoint is assigned."""
    n = len(order)
    d, D = degrees(n, edges)
    left = set(order)
    check(left == set(range(n)) and q >= 2, "order and modulus")
    near = [{b for e in edges if a in e for b in e if b != a} for a in range(n)]
    table = np.array(0, dtype=np.int64)
    boundary = []
    widths = [1]
    work = 0
    ticks = np.arange(q)
    for v in order:
        work += table.size * q
        left.remove(v)
        expanded = table[..., None] + ticks * (D - d[v])
        for j, u in enumerate(boundary):
            if u in near[v]:
                entries = ticks.reshape((q,) + (1,) * (len(boundary) - j))
                expanded += (entries + ticks - 1) % q
        boundary.append(v)
        closed = tuple(i for i, u in enumerate(boundary) if not near[u] & left)
        table = expanded.min(axis=closed)
        boundary = [u for u in boundary if near[u] & left]
        widths.append(table.size)
    check(not boundary, "final cut")
    return int(table), widths, work


def profiles(edges):
    adjacent = [
        sum(1 << v for e in edges if i in e for v in e if v != i) for i in range(N)
    ]
    rank = np.array(
        [
            sum(int(bool(i >> v & 1) and bool(adjacent[v] & ~i)) for v in range(N))
            for i in range(1 << N)
        ]
    )
    return rank, rank[CUTS]


def direct(edges, rank):
    graph = [{b for e in edges if a in e for b in e if b != a} for a in range(N)]
    queue = []
    order = []
    while len(order) < N:
        if not queue:
            queue.append(min(set(range(N)) - set(order)))
        z = queue.pop(0)
        order.append(z)
        queue.extend(sorted(graph[z] - set(order) - set(queue)))
    yield "walk", tuple(order)
    remaining = set(range(N))
    order = []
    before = 0
    while remaining:
        v = min(
            remaining,
            key=lambda z: (rank[before | (1 << z)], len(graph[z] & remaining), z),
        )
        order.append(v)
        remaining.remove(v)
        before |= 1 << v
    yield "rank", tuple(order)
    order = []
    remaining = set(range(N))
    while remaining:

        def score(z):
            nb = graph[z] & remaining
            return sum(j not in graph[i] for i, j in combinations(nb, 2)), len(nb), z

        v = min(remaining, key=score)
        for i, j in combinations(graph[v] & remaining, 2):
            graph[i].add(j)
            graph[j].add(i)
        remaining.remove(v)
        order.append(v)
    yield "minfill", tuple(order)


def placement(record, ids, patterns, edges):
    row, x, prefix, offers = geo_panel.decode(record)
    x = dict(x)

    def sub(v):
        return "".join(v[i] for i in ids)

    x["reference"] = sub(x["reference"])
    x["leaves"] = {k: sub(v) for k, v in x["leaves"].items()}
    prices = geom.site_costs(x) - 1
    d, D = degrees(N, edges)
    incidence = np.zeros((N, len(PAIRS) + 1))
    for e in edges:
        incidence[list(e), PAIRS.index(e)] = 1
    incidence[:, -1] = D - d
    out = {"proof": incidence, "site": patterns.astype(float)}
    for view, fold in [("grammar", True), ("physical", False)]:
        group = []
        for stage in row["stages"]:
            current = [prefix[i] for i in stage["input"]]
            cols = []
            for a in geom.forecast.ALL:
                supported = geom.support(current + offers[a], fold)
                for r in range(2):
                    z = prices[supported[supported // 256 == r]]
                    cols.extend([z.min(0), z.mean(0)])
            group.append(np.column_stack(cols))
        out[view] = np.stack(group)
    return out


def embedding(block, clock):
    if block.ndim == 3:
        if clock == "current":
            block = block[-1]
        else:
            block = np.hstack([*block, *np.diff(block, axis=0)])
    z = block - block.mean(0)
    return z / max(1e-12, np.linalg.norm(z))


def descriptors(block, edges):
    # Pair distances are invariant to a permutation of the selected sites.
    g = block @ block.T
    z = g.diagonal()
    dist = np.maximum(0, z[:, None] + z[None, :] - 2 * g)
    return np.r_[
        np.sort(z),
        np.sort([dist[e] for e in PAIRS]),
        np.sort([dist[e] if e in edges else 0 for e in PAIRS]),
    ]


def process(record):
    uid = record["uid"]
    ids, bits = columns(record["data"])
    screen = []
    for n in (5, 6, 7):
        edges = conflicts(bits[:n])
        d, D = degrees(n, edges)
        integer = cover(n, edges)
        for q in MOD:
            charge = brute(n, edges, q)
            blocked = obstruction(n, edges, q)
            check(blocked == (charge > 0), "Smith obstruction")
            rounded = (len(edges) + charge + D - 1) // D
            check(rounded <= integer, "invalid relaxation")
            screen.append(
                {
                    "uid": uid,
                    "role": record["role"],
                    "n": n,
                    "q": q,
                    "sites": ",".join(str(k + 1) for k in ids[:n]),
                    "edges": ",".join(f"{i}{j}" for i, j in edges),
                    "m": len(edges),
                    "D": D,
                    "zero_obstructed": int(blocked),
                    "cost": charge,
                    "rounded": rounded,
                    "cover": integer,
                }
            )
    rank, w = profiles(edges)
    direct_orders = dict(direct(edges, rank))
    raw = placement(record, ids, bits, edges)
    axes = [
        (r[0], r[4])
        for r in geometry_design.rows()
        if r[1:4] == ("residue", "prime", "bottleneck")
    ]
    fixed = {}
    desc = {}
    vector = {}
    for clock in ("current", "lags"):
        for channel in geometry_design.CHANNELS:
            z = embedding(raw[channel], clock)
            # Same eight probes for each occurrence of this view.
            seed = 92410 + geometry_design.CHANNELS.index(channel)
            vector[channel, clock] = z @ np.random.default_rng(seed).standard_normal(
                (z.shape[1], 8)
            )
            desc[channel, clock] = descriptors(z, edges)
    rng = np.random.default_rng(81571)
    fixed["random"] = rng.integers(len(ORDERS), size=8)
    for key, p in direct_orders.items():
        fixed[key] = [IDS[p]]
    fixed["optimal"] = np.arange(len(ORDERS))
    base = np.r_[
        len(edges),
        D,
        np.sort(d),
        np.sort(
            [sum(d[j] for e in edges if i in e for j in e if j != i) for i in range(N)]
        ),
    ]
    designs = {}
    for name, clock in axes:
        parts = name.split("+")
        p = sum(vector[v, clock] for v in parts)
        fixed[name, clock] = [
            IDS[tuple(t)] for t in np.argsort(p.T, axis=1, kind="stable")
        ]
        designs[name, clock] = np.concatenate([base] + [desc[v, clock] for v in parts])
    rows = []
    for q, s in zip(MOD, screen[-2:], strict=True):
        widths = q**w
        work = q * widths[:, :-1].sum(1)
        peak = widths.max(1)
        area = w.sum(1)
        cache = {}
        for key, candidates in fixed.items():
            idx = min(candidates, key=lambda i: (peak[i], work[i], area[i], i))
            if idx not in cache:
                fee, sizes, steps = trellis(edges, ORDERS[idx], q)
                check(
                    fee == s["cost"]
                    and np.array_equal(sizes, widths[idx])
                    and steps == work[idx],
                    "direct replay",
                )
                cache[idx] = fee
            name, clock = key if isinstance(key, tuple) else (key, "fixed")
            rows.append(
                {
                    "uid": uid,
                    "role": record["role"],
                    "q": q,
                    "views": name,
                    "clock": clock,
                    "order": "".join(map(str, ORDERS[idx])),
                    "peak": int(peak[idx]),
                    "transitions": int(work[idx]),
                    "area": int(area[idx]) * (1 if q == 2 else 2),
                }
            )
    return screen, rows, designs


def predict(x, y, n):
    scale = x[:n].std(0)
    z = np.clip((x - x[:n].mean(0)) / np.where(scale < 1e-8, 1, scale), -4, 4)
    center = y[:n].mean()
    w = np.linalg.solve(
        z[:n].T @ z[:n] + 0.1 * n * np.eye(z.shape[1]), z[:n].T @ (y[:n] - center)
    )
    return np.maximum(0, z @ w + center)


def grade(screen, rows, designs, n):
    output = []
    predictions = []
    for q in MOD:
        costs = [r for r in screen if r["n"] == N and r["q"] == q]
        truth = np.array([r["cost"] / r["D"] for r in costs])
        blocked = np.array([r["zero_obstructed"] for r in costs])
        group = [r for r in rows if r["q"] == q]
        mode = "prime" if q == 2 else "prime_power"
        fits = {"divisibility": np.where(blocked, truth[:n][blocked[:n] > 0].mean(), 0)}
        for key in designs[0]:
            x = np.stack([m[key] for m in designs])
            fits[key] = predict(np.column_stack((x, blocked)), truth, n)
        for key, v in fits.items():
            views, clock = key if isinstance(key, tuple) else (key, "fixed")
            for r, y, z in zip(costs, truth, v, strict=True):
                predictions.append(
                    {
                        "uid": r["uid"],
                        "q": q,
                        "views": views,
                        "clock": clock,
                        "truth": y,
                        "estimate": float(z),
                    }
                )
            if isinstance(key, tuple):
                output.append(
                    {
                        "views": views,
                        "carrier": "residue",
                        "operator": mode,
                        "readout": "deficit",
                        "clock": clock,
                        "train": float(np.mean(abs(v[:n] - truth[:n]))),
                        "held": float(np.mean(abs(v[n:] - truth[n:]))),
                        "control": float(
                            np.mean(abs(fits["divisibility"][n:] - truth[n:]))
                        ),
                    }
                )
                selection = [r for r in group if (r["views"], r["clock"]) == key]
                check(len(selection) == len(costs), "coverage")

                def metric(a):
                    return float(np.mean([r["transitions"] for r in a]))

                output.append(
                    {
                        "views": views,
                        "carrier": "residue",
                        "operator": mode,
                        "readout": "bottleneck",
                        "clock": clock,
                        "train": metric(selection[:n]),
                        "held": metric(selection[n:]),
                        "control": metric(
                            [r for r in group if r["views"] == "random"][n:]
                        ),
                    }
                )
    keyed = {tuple(r[k] for k in geometry_design.HEADER): r for r in output}
    plan = [r for r in geometry_design.rows() if r[1] == "residue"]
    check(set(keyed) == set(plan) and len(plan) == len(output) == 64, "grid coverage")
    return [keyed[k] for k in plan], predictions


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--verify", action="store_true")
    args = parser.parse_args()
    records = flow_panel.records(args.archive)
    data = [process(r) for r in records]
    screen = [r for s, _, _ in data for r in s]
    order = [r for _, m, _ in data for r in m]
    index, forecasts = grade(screen, order, [d for _, _, d in data], flow_panel.TRAIN)
    files = {
        k + ".tsv": geo_panel.tsv(v)
        for k, v in [
            ("screen", screen),
            ("orders", order),
            ("grid", index),
            ("forecasts", forecasts),
        ]
    }
    files["manifest.json"] = geo_panel.encode(
        {
            "files": {k: geo_panel.sha(v) for k, v in files.items()},
            "source": geo_panel.sha(Path(__file__).read_bytes()),
            "prefix": geo_panel.sha((args.archive / "panel/prefix.jsonl").read_bytes()),
            "training": flow_panel.TRAIN,
            "test": flow_panel.TEST,
        }
    )
    geo_panel.publish(args.out, files, args.verify)
    print(
        "verified" if args.verify else "saved",
        len(screen),
        len(order),
        len(index),
        len(forecasts),
    )


if __name__ == "__main__":
    main()
