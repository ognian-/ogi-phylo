"""Exact enabled menus through k openings by dominance restricted to subsets of rights."""

from collections import Counter, defaultdict
from itertools import chain, combinations
from math import prod


def subsets(key):
    return chain.from_iterable(combinations(key, n) for n in range(len(key) + 1))


def degrees(pools, k):
    """Coefficients of the product of slot polynomials, truncated after k."""
    counts = [1] + [0] * k
    for pool in pools:
        if len(pool) == 1 and not pool[0][1]:
            continue
        degrees = Counter(len(s) for _, s, _ in pool)
        nxt = [0] * (k + 1)
        for i, c in enumerate(counts):
            if c:
                for d, n in degrees.items():
                    if i + d <= k:
                        nxt[i + d] += c * n
        counts = nxt
    return counts


def affordable(pools, k):
    """Traverse only affordable prefixes, retaining original sibling order.

    An explicit stack avoids recursion limits on wide multifurcations.
    Charge each slot minimum up front, then branch only on variable slots.
    """
    if any(not pool for pool in pools):
        return
    selected = [pool[0] for pool in pools]
    branches = []
    for i, pool in enumerate(pools):
        if len(pool) == 1:
            k -= len(pool[0][1])
        else:
            ordered = sorted(pool, key=lambda item: len(item[1]))
            floor = len(ordered[0][1])
            k -= floor
            branches.append((i, floor, ordered))
    if k < 0:
        return
    stack = [(0, 0, k)]
    while stack:
        depth, j, left = stack.pop()
        if depth == len(branches):
            yield tuple(selected)
            continue
        i, floor, ordered = branches[depth]
        if j == len(ordered):
            continue
        row = ordered[j]
        spare = left + floor - len(row[1])
        if spare >= 0:
            selected[i] = row
            stack.append((depth, j + 1, left))
            stack.append((depth + 1, 0, spare))


def reduce_pool(candidates, ref, weights):
    """Keep enough replies to minimize price for every enabled set.

    Compare only with subsets of the current rights. Any exterior pays
    at most one extra change at sites where the replacement mask loses a
    state. Unlike an exact-use frontier, this can drop traces on ties.
    """
    ordered = {}
    for mask, s, cost in candidates:
        key = mask, s
        if key not in ordered or ordered[key] > cost:
            ordered[key] = cost
    out = []
    by_key = defaultdict(list)
    for (mask, s), cost in sorted(ordered.items(), key=lambda x: (len(x[0][1]), x[1])):
        current = dict(mask)

        def dominates(earlier, price, cost=cost, current=current):
            if price > cost:
                return False
            loss = sum(
                weights[i]
                for i in earlier.keys() | current.keys()
                if current.get(i, ref[i]) & ~earlier.get(i, ref[i])
            )
            return price + loss <= cost

        if any(
            dominates(previous, value)
            for t in subsets(s)
            for previous, value in by_key.get(t, ())
        ):
            continue
        by_key[s].append((current, cost))
        out.append((mask, s, cost))
    return out


def stabilize(pools, ref, weights):
    """Compress votes only where one parent base always wins strictly.

    Charge each child for missing that base. A domination proof on the
    remaining sites then works unchanged for every sibling selection.
    Join the original messages of survivors so no cost is counted twice.
    """
    flex = {s for pool in pools if len(pool) > 1 for row, _, _ in pool for s, _ in row}
    maps = [[dict(row) for row, _, _ in pool] for pool in pools]
    possible = Counter(s for pool in maps for s in {s for d in pool for s in d})
    forced = {s: ref[s] for s in flex if possible[s] * 2 < len(pools)}
    bases = (1, 2, 4, 8)
    for s in flex - forced.keys():
        masks = [{d.get(s, ref[s]) for d in pool} for pool in maps]
        for b in bases:
            if all(
                sum(
                    min(int(bool(m & b)) - int(bool(m & a)) for m in choices)
                    for choices in masks
                )
                > 0
                for a in bases
                if a != b
            ):
                forced[s] = b
                break
    if not forced:
        return pools
    out = []
    for pool, ds in zip(pools, maps, strict=True):
        if len(pool) == 1:
            out.append(pool)
            continue
        choices = {}
        for candidate, d in zip(pool, ds, strict=True):
            row, bits, cost = candidate
            reduced = cost + sum(
                weights[s] for s, b in forced.items() if not d.get(s, ref[s]) & b
            )
            key = tuple((s, b) for s, b in row if s not in forced), bits, reduced
            choices[key] = candidate
        out.append([choices[t] for t in reduce_pool(choices, ref, weights)])
    return out


def frontier(menu, k):
    """Return inclusion-minimal root supports for each achievable threshold.

    The value of any menu of size at most k is the cheapest returned
    support it contains. The same marked parent cannot occur in two slots
    because sibling covers are disjoint and every split is strict.
    """
    from paired_clades import join

    weights = menu.weights(range(len(menu.ref)))
    data = {}
    joins = 0
    peak = 0
    maxcomb = 0
    peak_affordable = 0
    peak_degrees = []
    for p in menu.order:
        if p not in menu.slots:
            m = tuple(
                sorted((s, b) for s, b in menu.u.states[p].items() if s in weights)
            )
            data[p] = [(m, (), 0)]
            continue
        pools = []
        for slot in menu.slots[p]:
            candidates = []
            for c, mark in slot:
                for m, used, cost in data[c]:
                    if mark is not None:
                        if len(used) == k:
                            continue
                        used = tuple(sorted((*used, mark)))
                    candidates.append((m, used, cost))
            pools.append(reduce_pool(candidates, menu.ref, weights))
        count = prod(map(len, pools))
        if count > 128:
            pools = stabilize(pools, menu.ref, weights)
            count = prod(map(len, pools))
        profile = degrees(pools, k)
        affordable_count = sum(profile)
        if affordable_count > peak_affordable:
            peak_affordable = affordable_count
            peak_degrees = profile
        if count > maxcomb:
            maxcomb = count
            print(
                "products",
                len(menu.u.cover[p]),
                count,
                "by degree",
                profile,
                "pool widths",
                sorted([len(q) for q in pools], reverse=True)[:12],
                flush=True,
            )
        if affordable_count > 1_000_000 or joins + affordable_count > 2_000_000:
            raise RuntimeError("unresolved affordable product")
        messages = []
        for selection in affordable(pools, k):
            bits = tuple(sorted(i for _, s, _ in selection for i in s))
            assert len(set(bits)) == len(bits)
            joins += 1
            if joins > 2_000_000:
                raise RuntimeError("too many joins")
            masks, cost, *_ = join([(r, q) for r, _, q in selection], menu.ref, weights)
            messages.append((masks, bits, cost))
        assert len(messages) == affordable_count
        data[p] = reduce_pool(messages, menu.ref, weights)
        peak = max(peak, len(data[p]))
    result = reduce_pool(
        (
            ((), s, c + sum(weights[i] for i, b in m if not b & menu.ref[i]))
            for p in menu.tops
            for m, s, c in data[p]
        ),
        menu.ref,
        weights,
    )
    print("summary", len(result), joins, peak, maxcomb, flush=True)
    return {s: c for _, s, c in result}, {
        "products": joins,
        "peak": peak,
        "largest_raw_after_projection": maxcomb,
        "largest_affordable": peak_affordable,
        "degrees_at_largest_affordable": peak_degrees,
    }


def run():
    import argparse
    import json
    from pathlib import Path
    from time import process_time

    from d1_contacts import DIGESTS, Menu, digest, dump, load

    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("owner", type=Path)
    parser.add_argument("--k", type=int, default=3, choices=(1, 2, 3, 4))
    args = parser.parse_args()
    pilots = args.owner / "pilot"
    path = pilots / "nominations.json"
    nominations = json.loads(path.read_text())
    sealed = pilots / "sealed.json"
    assert digest(sealed) == nominations["pilots_sha256"]
    source = json.loads(sealed.read_text())
    assert tuple(source["inputs"]) == DIGESTS
    catalog = pilots / "catalog.json"
    assert digest(catalog) == source["catalog_sha256"]
    start = process_time()
    menu = Menu(load())
    assert list(menu.catalog()) == [
        (i, p, j, c, n, k, tuple(a), tuple(b))
        for i, p, j, c, n, k, a, b in json.loads(catalog.read_text())
    ]
    begin = process_time()
    scores, stats = frontier(menu, args.k)
    assert all(
        c < scores[t]
        for s, c in scores.items()
        for t in subsets(s)
        if t != s and t in scores
    )
    dump(
        args.owner / f"frontier-{args.k}.json",
        {
            "inputs": DIGESTS,
            "seal": digest(path),
            "k": args.k,
            "setup_cpu": begin - start,
            "solver_cpu": process_time() - begin,
            **stats,
            "rows": [{"used": u, "score": c} for u, c in sorted(scores.items())],
        },
    )


if __name__ == "__main__":
    run()
