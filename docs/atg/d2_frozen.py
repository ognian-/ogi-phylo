"""Startmat contact discovery from singleton and pair messages. No higher-order grades."""

import argparse
import json
from itertools import combinations
from math import prod
from pathlib import Path
from time import process_time

from d1_contacts import DIGESTS, Menu, digest, dump, load
from d1_frontier import affordable, reduce_pool, stabilize
from paired_clades import join


def local(menu, paid, degree=1):
    """Retain locally strict singletons and optionally pairs per root partition."""
    weights = menu.weights(paid)
    data = {}
    joins = 0
    peak = 0
    ref = menu.ref
    for p in menu.order:
        if p not in menu.slots:
            m = tuple(
                sorted((s, b) for s, b in menu.u.states[p].items() if s in weights)
            )
            data[p] = {(m, (), 0): (p, m, ())}
            continue
        pools = []
        recipients = []
        for slot in menu.slots[p]:
            choices = {}
            for child, mark in slot:
                for (m, used, cost), trace in data[child].items():
                    if mark is not None and len(used) == degree:
                        continue
                    key = (
                        m,
                        used if mark is None else tuple(sorted((*used, mark))),
                        cost,
                    )
                    choices.setdefault(key, trace)
            pool = reduce_pool(choices, ref, weights)
            recipients.append(choices)
            pools.append(pool)
        if prod(map(len, pools)) > 128:
            pools = stabilize(pools, ref, weights)
        messages = {}
        for selection in affordable(pools, degree):
            rights = tuple(sorted(a for _, used, _ in selection for a in used))
            assert len(set(rights)) == len(rights)
            mask, cost, *_ = join([(r, q) for r, _, q in selection], ref, weights)
            key = mask, rights, cost
            if key not in messages:
                kids = tuple(
                    d[row] for d, row in zip(recipients, selection, strict=True)
                )
                messages[key] = (p, mask, kids)
            joins += 1
        data[p] = {k: messages[k] for k in reduce_pool(messages, ref, weights)}
        peak = max(peak, len(data[p]))
    roots = []
    for p in menu.tops:
        prices = {}
        for (m, used, cost), trace in data[p].items():
            value = cost + sum(weights[s] for s, b in m if not b & ref[s])
            if used not in prices or value < prices[used][0]:
                prices[used] = value, trace
        roots.append((p, prices))
    return roots, {"joins": joins, "peak": peak}


def edits(menu, old, new):
    """Diff whole subtrees at the first changed slot down each root path."""
    stack = [(old, new, ())]
    patches = []
    footprints = set()
    while stack:
        (p, _, before), (q, _, after), path = stack.pop()
        assert p == q
        for j, (x, y) in enumerate(zip(before, after, strict=True)):
            if x is y:
                continue
            u, m, _ = x
            v, n, _ = y
            address = path + (j,)
            if u != v:
                assert menu.u.cover[u] == menu.u.cover[v]
                patches.append((address, y))
            else:
                stack.append((x, y, address))
            if m != n:
                a, b = dict(m), dict(n)
                for i in a.keys() | b.keys():
                    if a.get(i, menu.ref[i]) != b.get(i, menu.ref[i]):
                        footprints.add((p, i))
    return patches, footprints


def compatible(x, y):
    # Every affected site has changed inputs from at most one patch family
    # at each common join. Equal masks can still carry additive cost shifts.
    a, s = x
    b, t = y
    if not s.isdisjoint(t):
        return False
    return all(u[: len(v)] != v and v[: len(u)] != u for u, _ in a for v, _ in b)


def route(root, path):
    for j in path:
        root = root[2][j]
    return root


def reattachable(baseline, changes):
    """Check that the parent of a nested edit survives the outer replacement.
    This only admits a proposal for actual re-evaluation.
    """
    required = {
        route(baseline, path[:-1])[0]
        for patches, _ in changes.values()
        for path, _ in patches
    }
    rank = {p: i for i, p in enumerate(sorted(required))}
    cache = {}

    def reach(tree):
        p, _, kids = tree
        if id(tree) not in cache:
            seen = 1 << rank[p] if p in rank else 0
            for child in kids:
                seen |= reach(child)
            cache[id(tree)] = seen
        return cache[id(tree)]

    def within(outer, inner):
        for path, tree in outer:
            for loc, _ in inner:
                if path == loc:
                    return False
                if loc[: len(path)] == path:
                    p = route(baseline, loc[:-1])[0]
                    if not reach(tree) & (1 << rank[p]):
                        return False
        return True

    pairs = []
    for a, b in combinations(sorted(changes), 2):
        pa = changes[a][0]
        pb = changes[b][0]
        if within(pa, pb) and within(pb, pa):
            pairs.append((a, b))
    return pairs


def contexts(menu, roots):
    result = []
    realizations = {}
    for p, prices in roots:
        original, baseline = prices[()]
        positives = {}
        gains = {}
        for ids, (price, tree) in prices.items():
            if not ids or price >= original:
                continue
            if len(ids) > 1 and any(
                (v,) in prices and prices[(v,)][0] <= price for v in ids
            ):
                continue
            a = ",".join(map(str, ids))
            change = edits(menu, baseline, tree)
            assert change[0]
            positives[a] = change
            gains[a] = original - price
        rank = menu.rank[p]
        realizations[rank] = baseline, positives
        result.append(
            {
                "root": rank,
                "base": original,
                "gains": gains,
                "reattach": reattachable(baseline, positives),
                "compatible": [
                    (a, b)
                    for a, b in combinations(sorted(positives), 2)
                    if compatible(positives[a], positives[b])
                ],
                "patches": {
                    a: {"addresses": [z[0] for z in patches], "affected": len(fp)}
                    for a, (patches, fp) in positives.items()
                },
            }
        )
    return result, realizations


def build(base, out, degree, paid=None):
    start = process_time()
    source = base / "pilot/catalog.json"
    menu = Menu(load())
    assert json.loads(source.read_text()) == json.loads(
        json.dumps(list(menu.catalog()))
    )
    t = process_time()
    roots, stats = local(menu, range(len(menu.ref)) if paid is None else paid, degree)
    mid = process_time()
    result, _ = contexts(menu, roots)
    elapsed = process_time() - mid
    record = dict(
        inputs=DIGESTS,
        catalog_sha256=digest(source),
        compile_cpu=t - start,
        solver_cpu=mid - t,
        scan_cpu=elapsed,
        contexts=result,
        **stats,
    )
    dump(out / f"context-{degree}.json", record)
    print(stats, t - start, mid - t, elapsed, flush=True)
    for r in result:
        print(r["root"], r["base"], len(r["gains"]), len(r["compatible"]), flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("base", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--degree", type=int, choices=(1, 2), default=1)
    args = parser.parse_args()
    args.out.mkdir(exist_ok=True, parents=True)
    build(args.base, args.out, args.degree)


if __name__ == "__main__":
    main()
