"""One physical choice on either fan and a local split forecast before admission."""

import argparse
import gc
from collections import defaultdict
from concurrent.futures import ProcessPoolExecutor
from functools import cache
from hashlib import sha256
from pathlib import Path
from time import process_time_ns

from construct_panel_donors import seal
from cursors_signal import BASE, Forest, catalogue, gains, require
from cursors_signal_native import encode
from frontier_actions import digest, table
from memory_temporal_physical import rights

W = "atg-cursors.dIplKHsI"
ORDER = ["d3", "d4", "d1", "d10", "d6", "d2", "d5", "d7", "d8", "d9"]
CAP = 128


def nearby(g, fan, cap=CAP):
    """Trace the cheapest minimum-distance choice then perturb one selected edge."""

    def resolve(groups, override=None):
        items = [c[0][2] for c in groups]
        if override is not None:
            i, t = override
            items[i] = t
        return g.resolve(items, fan)

    @cache
    def best(u):
        if not g.groups[u]:
            return (0, g.tips[g.graph.names[u]], ())
        groups = []
        for k in sorted(g.groups[u]):
            choices = []
            for charge, v in g.groups[u][k]:
                cost, child, _ = best(v)
                choices.append((g.value(child), cost + charge, child, v, charge))
            choices.sort(key=lambda c: c[:2])
            groups.append(choices)
        return sum(c[0][1] for c in groups), resolve(groups), groups

    @cache
    def alternatives(u):
        score, _, groups = best(u)
        offers = []
        for i, opts in enumerate(groups):
            _, old, _, chosen, price = opts[0]
            options = [(value, t) for _, value, t, _, _ in opts[1:]]
            options += [(value + price, t) for value, t in alternatives(chosen)]
            for value, t in options:
                offers.append((score + value - old, resolve(groups, (i, t))))
        offers.sort(key=lambda z: (z[0], g.value(z[1])))
        return offers[:cap]

    cost, t, _ = best(g.ua)
    require((cost, g.value(t)) == catalogue(g, "near", 1, fan)[0][:2], "nearest")
    return [(cost, t), *alternatives(g.ua)]


def local(g, t, base=None):
    """All exact split gains, optionally scored with a borrowed exterior too."""
    for i, rec in enumerate(g.positions(t)):
        a, b, c, d, _, u = rec
        triple = g.msg(a), g.msg(b), g.msg(c)
        actual = gains(*triple, d)
        forecast = actual
        if base:
            bypos, byname = base
            out = byname.get(g.tax[u], bypos[i])
            if out != d:
                forecast = gains(*triple, out)
        for side in range(2):
            split = g.tax[(a, b)[side]] | g.tax[c]
            yield forecast[side], actual[side], split, rec, side, 2 * i + side


def split_gains(g, t):
    result = defaultdict(int)
    for _, gain, split, *_ in local(g, t):
        if gain > 0:
            result[split] = max(result[split], gain)
    return dict(result)


def named(g, t):
    return sha256(repr(g.display(t)).encode()).hexdigest()


def generate(src, case, fan):
    g = Forest(src, fan)
    base = list(g.positions(g.witness))
    borrow = ([p[3] for p in base], {g.tax[p[5]]: p[3] for p in base})
    raw = nearby(g, fan)
    eligible = 0
    visited = set()
    offers = {}
    for index, (assigned, t) in enumerate([(g.literal, g.witness), *raw], -1):
        p = g.score(t)
        if p > g.start + 4 or (t, index > 0) in visited:
            continue
        visited.add((t, index > 0))
        eligible += 1
        moves = sorted(local(g, t, borrow), key=lambda q: (-q[0], q[-1]))
        options = [(p, -1, t, 0, 0)]
        for predicted, gain, split, rec, side, j in moves[:2]:
            if gain > 0:
                u = g.swap(rec, side)
                require(g.score(u) == p - gain, "wrong local price")
                options.append((p - gain, j, u, predicted, gain))
        for cost, j, u, predicted, gain in options:
            key = (cost, int(index <= 0), p, index, j)
            if u not in offers or key < offers[u][0]:
                offers[u] = (
                    key,
                    {
                        "case": case,
                        "fan": int(fan),
                        "start": g.start,
                        "literal": g.literal,
                        "index": index,
                        "assigned": assigned,
                        "distance": g.value(t),
                        "source": p,
                        "position": j,
                        "forecast": predicted,
                        "gain": gain,
                        "price": cost,
                    },
                )
    candidates = []
    for u, (key, row) in sorted(offers.items(), key=lambda x: x[1][0]):
        candidates.append(
            (u, dict(**row, topology=named(g, u), scanned=len(raw), eligible=eligible))
        )
    return g, candidates


def pair_chart(g, paths, limit=4096):
    """Coherent Fitch-state DP over the two literal donor edge sets."""
    from directed_oracle import native

    tips = {v.decode(): 1 << i for i, v in enumerate(g.names)}
    slots = defaultdict(lambda: defaultdict(set))
    for path in paths:
        for u, k, v in rights(native(path), tips):
            slots[u][k].add(v)
    checked = 0

    @cache
    def visit(u):
        nonlocal checked
        if isinstance(u, int):
            return [u.bit_length() - 1], 1
        rows = []
        count = 1
        for k in sorted(slots[u]):
            vals = []
            n = 0
            for v in sorted(slots[u][k], key=repr):
                items, c = visit(v)
                vals.extend(items)
                n += c
            count *= n
            rows.append(vals)
        if u is None:
            require(len(rows) == 1, "UA")
            return rows[0], count
        require(len(rows) == 2, "binary")
        active = {}
        for a in rows[0]:
            for b in rows[1]:
                h = g.combine(a, b)
                p = g.msg(h)
                if p not in active or g.inside[h] < g.inside[active[p]]:
                    active[p] = h
                checked += 1
                if checked > limit * len(g.names) or len(active) > limit:
                    raise RuntimeError("chart cap")
        return list(active.values()), count

    pool, count = visit(None)
    t = min(pool, key=g.score)
    return t, count, checked


def savings(gains):
    return sorted(gains.values(), reverse=True)


def predict(gains, other):
    ordered = savings(gains)
    unique = [g for k, g in gains.items() if k not in other]
    return {
        "strict": len(ordered),
        "novel": len(unique),
        "total": sum(ordered),
        "top2": sum(ordered[:2]),
        "top4": sum(ordered[:4]),
        "residual": sum(ordered[2:6]),
        "exclusive": sum(sorted(unique, reverse=True)[:4]),
    }


def worker(args):
    root, case, check = args
    b = root / "signal" / "offers" / case
    src = root.parent / BASE / "integrated" / case / "run/grammar-000002"
    start = process_time_ns()
    menus = [generate(src, case, fan) for fan in (False, True)]
    first = min(range(2), key=lambda i: (menus[i][1][0][1]["price"], i))
    h = menus[first][1][0][1]["topology"]
    opposite = menus[1 - first][1]
    second = next(
        ((u, r) for u, r in opposite if r["topology"] != h and r["index"] > 0), None
    )
    if second is None:
        second = next(((u, r) for u, r in opposite if r["topology"] != h), opposite[0])
    rows = []
    profiles = []
    for order, (fan, (u, r)) in enumerate(
        [(first, menus[first][1][0]), (1 - first, second)]
    ):
        g = menus[fan][0]
        path = b / (str(order) + ".pb")
        value, ua = encode(g, u, path, check)
        require(value == r["price"], "offer")
        rows.append(dict(**r, slot=order, ua=ua, donor=str(path), sha256=digest(path)))
        profiles.append(split_gains(g, u))
    cost = process_time_ns() - start
    g = menus[first][0]
    t, n, checked = pair_chart(g, [Path(r["donor"]) for r in rows])
    merged = split_gains(g, t)
    pair = g.score(t)
    require(pair <= min(r["price"] for r in rows), "chart")
    report = []
    for i, r in enumerate(rows):
        info = predict(profiles[i], profiles[1 - i])
        report.append(
            dict(
                **r,
                **info,
                paths=n,
                checks=checked,
                pair=pair,
                pair_strict=len(merged),
                pair_top2=sum(savings(merged)[:2]),
                pair_top4=sum(savings(merged)[:4]),
                pair_topology=named(g, t),
            )
        )
    clock = {
        "case": case,
        "menu_ns": cost,
        "forecast_ns": process_time_ns() - start - cost,
    }
    print(
        case,
        [(r["fan"], r["index"], r["source"], r["price"], r["strict"]) for r in report],
        pair,
        n,
        clock,
        flush=True,
    )
    gc.collect()
    return report, clock


def run(root, check):
    folder = root / "signal"
    tasks = [(root, c, check) for c in ORDER]
    with ProcessPoolExecutor(2) as pool:
        out = list(pool.map(worker, tasks))
    rows = [r for pair, _ in out for r in pair]
    path = folder / "offers.tsv"
    table(path, rows, check=check or path.exists())
    timings = folder / "cost.tsv"
    if not timings.exists() and not check:
        table(timings, [k for _, k in out])
    frozen = folder / "offers.json"
    seal(
        frozen,
        [
            Path(__file__).resolve(),
            folder / "plan.json",
            path,
            *(Path(r["donor"]) for r in rows),
        ],
        check or frozen.exists(),
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.check)
