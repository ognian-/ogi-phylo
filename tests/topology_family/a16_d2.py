#!/usr/bin/env python3
"""Independent audit of native shared sweeps and conditional optimum languages.

python3 -B tests/topology_family/a16_d2.py DATA A16_RUN/all
The verified A15 interface ledger is the premise. Rebuild the five focused
conditions and rescore substitutions by complete forward Fitch folds.
"""
import argparse
import json
from collections import Counter
from functools import reduce
from itertools import combinations
from operator import or_
from pathlib import Path
import sys

import a15_d2 as d
from implications import family
from independent import dataset
from joint import read
from optimal import check
from projections import records
from resumed import terminals
from signals import measurements


def sweeps(branch, units, winners):
    n = len(units)
    offset = 88 - n
    # Slot 226 joins its first two original tips on a positive answer.
    def adapt(tree):
        if isinstance(tree, int):
            return tree-offset
        return tuple(adapt(x) for x in tree)
    triples = ((11, 51, 64), (26, 70, 73), (31, 14, 71), (32, 33, 39),
               (35, 53, 46), (12, 44, 52), (42, 21, 55), (38, 3, 4))
    a = [adapt(((x, y), z)) for x, y, z in triples] + [((5-offset, 0), 1)]
    b = [adapt(((((11, 76), (61, 33)), 46), 53)),
         adapt(((((26, 31), (32, 64)), 34), 36)), ((38-offset, 0), 1),
         adapt(((5, 41), 45)), adapt(((42, 6), 7))]
    return [(a, {}), (b, {32-offset: 3})]


def replay_baselines(branch, buckets, answers, winners, bans):
    n = len(buckets)
    out = []
    units = [list(bucket) for bucket in buckets]
    addr = min(winners)
    for mode, (fixed, choice) in enumerate(sweeps(branch, units, winners)):
        def union(t):
            if isinstance(t, int):
                return 1 << t
            x, y = map(union, t)
            check(not x & y and x | y not in bans, "overlap or forbidden union")
            return x | y
        used = sum(union(x) for x in fixed)
        tree = reduce(lambda a, b: (a, b), fixed + [i for i in range(n) if not used >> i & 1])
        check(union(tree) == (1 << n)-1, "incomplete baseline")

        def redo(t, slot, row):
            if isinstance(t, int):
                return units[t][row if t == slot else choice.get(t, 0)]
            a, x = redo(t[0], slot, row)
            b, y = redo(t[1], slot, row)
            v, z = d.fitch.join(x, y)
            return a+b+z, v

        def value(slot, row):
            cost, v = redo(tree, slot, row)
            p, w, _ = winners[addr]
            return cost+p+d.fitch.join(v, w)[1]

        sites = {}
        for j, unit in enumerate(units):
            if len(unit) > 1:
                sites[j] = [value(j, k) for k in range(len(unit))]
                for k, x in enumerate(sites[j]):
                    scores.append([branch, mode, j, k, x])
        summary = (n, addr, value(-1, 0), len(sites), sum(map(len, sites.values())))
        base.append([branch, mode, *summary])
        out.append(sites)

    for slot in out[0]:
        bounds = d.bounds(units[slot], answers[slot])
        effects = [set(), set()]
        for x, y in combinations(range(len(units[slot])), 2):
            gaps = [r[slot][x]-r[slot][y] for r in out]
            lo, hi = bounds[x][y], -bounds[y][x]
            check(all(lo <= gap <= hi for gap in gaps), "outside product bounds")
            sq = sum(v*v for v in gaps)
            check(bool(lo or hi) == bool(sq), "missing separator")
            moments.append([branch, "baseline", slot, x, y, sum(gaps), sq,
                            None, None, None, None, None, None])
            audit["tests"] += 1
            audit["separated" if sq else "equal"] += 1
            audit["cancellations"] += bool(sq and not sum(gaps))
            for k, value in enumerate(gaps):
                if value:
                    effects[k].add((x, y))
        audit["retained"] += bool(any(effects)) + int(not (effects[0] <= effects[1] or effects[1] <= effects[0]))
    slot = 11-(88-n)
    bounds = d.bounds(units[slot], answers[slot])
    for i, j in combinations([0, 2, 3, 4], 2):
        check(-1 <= bounds[i][j] <= -bounds[j][i] <= 1 and
              any(r[slot][i] != r[slot][j] for r in out), "one-question obstruction")
    audit["branches"] += 1


def project_source(data, details=False):
    src = data/"larch3-r21.e5SIe8JE/candidate/panels/validation/cold/d2/solution/witness.pb"
    plan = data/"larch3-A13-B13.Qmik1IPg/run/plan-d2"
    names, cols, _, _, identity = dataset(src, plan)
    cost, _, shown, _ = measurements(src, {s.encode(): i for i, s in enumerate(names)}, identity, cols)
    seeds = {j: family(len(names), row) for j, row in terminals(plan).items()}
    check(cost == 493 and [i for i, (a, b, _) in seeds.items() if a <= shown and not b & shown] == [52],
          "reference controls")
    questions = {r["site"]+"/"+r["states"]: int(r["mask"], 16) for r in records(plan/"common.tsv")}
    added = {int(r["mask"], 16) for r in records(prior/"block-required.tsv")}
    tags, = [r["added"] for r in records(prior/"block-closure.tsv") if r["box"] == "107"]
    need = seeds[107][0] | added | {questions[t] for t in tags.split(",")}
    tree = d.parts(len(names), need)
    wide = max(tree, key=lambda x: len(tree[x]))
    units = tree[wide]
    check(need <= shown and set(units) <= shown, "witness does not project")
    projected = {sum(1 << j for j, c in enumerate(units) if c & m == c)
                 for m in shown if m & wide == m and not any(m & c == m for c in units)}
    if details:
        return units, projected, d.project(tree, seeds[107][1])[wide]
    return projected


class Entry:
    __slots__ = ("price", "cost", "raw", "count", "outside")

    def __init__(self, price, cost, raw, count):
        self.price = price
        self.cost, self.raw, self.count = cost, raw, count
        self.outside = Counter()


def restricted(name, requirements, banned, units, winners, dominance=False, shared=None):
    """Independently recover optimal outside messages in reverse subset order.

    No native links or choice of canonical representative are premises.
    Generate all split pairs again when an outside context reaches a state.
    """
    n = len(units)
    full = (1 << n)-1
    if name in ("relaxed", "released"):
        for x in sorted(requirements-{full}):
            candidate = requirements-{x}
            if max(map(len, d.parts(n, candidate).values())) <= 10:
                requirements = candidate
    tree = d.parts(n, requirements)
    # Pack only varying coordinates for the second solver. All omitted
    # joins have identical masks and therefore cost zero.
    all_masks = [m for u in units for _, m in u] + [m for _, m, _ in winners.values()]
    positions = d.difference(tuple(all_masks))
    packed = {m: int("".join(format(d.unpack(m)[j], "x") for j in positions), 16)
              for m in set(all_masks)}
    units = [{(a, packed[m]): c for (a, m), c in u.items()} for u in units]
    check(all(sum(u.values()) > 0 for u in units), "lost child")
    winners = {k: (a, packed[m], w) for k, (a, m, w) in winners.items()}
    one = ((1 << (4*len(positions)))-1)//15

    def misses(x):
        return (x | (x >> 1) | (x >> 2) | (x >> 3)) & one ^ one

    def join(x, y):
        return x & y | (x | y) & (15*misses(x & y))

    def norm(a, x, p):
        common = x & p
        gap = misses(common)
        return common | p & (15*gap), a + gap.bit_count()

    def insert(dst, p, a, x, w):
        k, price = norm(a, x, p)
        if k not in dst or price < dst[k].price:
            dst[k] = Entry(price, a, x, w)
        elif dst[k].price == price:
            dst[k].count += w

    def split(g):
        # Opposite child order to the native implementation.
        u = g & -g
        k = g ^ u
        i = k
        while i:
            yield i, g ^ i
            i = (i-1) & k

    palette, changes, chart, address = {}, {}, {}, {}
    tips = [reduce(or_, (v for _, v in u)) for u in units]
    external = reduce(or_, (v for _, v, _ in winners.values()))

    def outside(mask):
        return reduce(or_, (x for j, x in enumerate(tips) if not mask >> j & 1), external)

    for i, rows in enumerate(units):
        x = 1 << i
        p = palette[x] = outside(x)
        dst = chart[x] = {}
        first = next(iter(rows))[1]
        changes[x] = 15 * (one ^ misses(reduce(or_, (m ^ first for a, m in rows))))
        for (a, v), freq in rows.items():
            insert(dst, p, a, v, freq)
    transitions = 0
    peak = 0
    for node, children in tree.items():
        # Optional reuse across experiments with identical raw units and
        # exteriors. A node is the same problem only with its entire local
        # hierarchy and all of its prohibitions unchanged.
        if shared is not None:
            cache_key = (node, frozenset(x for x in requirements if x & node == x),
                         frozenset(y for y in banned if y & node == y))
            stored, cached_peak, cached_joins = shared.get(cache_key, ({}, 0, 0))
            prior_joins = transitions
            transitions += cached_joins
            peak = max(peak, cached_peak)
            node_peak = 0
            added = {}
        local = [0]
        for c in children:
            local.extend([z | c for z in local])
        for g, x in enumerate(local):
            if not g or x in chart:
                continue
            dst = chart[x] = {}
            address[x] = g, local
            p = palette[x] = outside(x)
            changes[x] = reduce(or_, (changes[c] for c in children if c & x))
            if x in banned:
                continue
            if shared is not None and x in stored:
                for k, row in stored[x].items():
                    dst[k] = Entry(row.price, row.cost, row.raw, row.count)
                continue
            for i, j in split(g):
                for left in chart[local[i]].values():
                    for right in chart[local[j]].values():
                        transitions += 1
                        s, t = left.raw, right.raw
                        common = s & t
                        step = misses(common)
                        price = left.cost + right.cost + step.bit_count()
                        insert(dst, p, price, common | (s | t) & (15 * step), left.count * right.count)
            if dominance and dst:
                # Optional A17 strict substitution. A rival can lose at
                # most once per site where the expensive row offers an extra letter.
                peak = max(peak, len(dst))
                if shared is not None:
                    node_peak = max(node_peak, len(dst))
                low = min(row.price for row in dst.values())
                rivals = [k for k, row in dst.items() if row.price == low]
                for k, row in list(dst.items()):
                    if row.price == low:
                        continue
                    if any((one ^ misses(k & ~t)).bit_count() < row.price - low for t in rivals):
                        del dst[k]
            if shared is not None:
                added[x] = dst
        if shared is not None and not stored:
            shared[cache_key] = added, node_peak, transitions - prior_joins

    all_min = {}
    for key, (a, m, c) in winners.items():
        hist = Counter()
        for v in chart[full].values():
            hist[v.cost+a+misses(v.raw & m).bit_count()] += c*v.count
        score = min(hist)
        all_min[key] = score, hist[score]
        check(score >= 493, "lower than unconditional optimum")
    best = min(v for v, _ in all_min.values())
    total = sum(v for a, v in all_min.values() if a == best)
    for key, (a, m, c) in winners.items():
        for v in chart[full].values():
            if v.cost+a+misses(v.raw & m).bit_count() == best:
                v.outside[m & changes[full]] += c

    for x, (g, local) in reversed(address.items()):
        dst = chart[x]
        if not any(t.outside for t in dst.values()):
            continue
        for i, j in split(g):
            for left in chart[local[i]].values():
                for right in chart[local[j]].values():
                    s, t = left.raw, right.raw
                    price = left.cost + right.cost + misses(s & t).bit_count()
                    k, v = norm(price, join(s, t), palette[x])
                    if (dominance and k not in dst) or dst[k].price != v:
                        continue
                    for ctx, count in dst[k].outside.items():
                        if changes[local[i]]:
                            left.outside[join(ctx, t) & changes[local[i]]] += count * right.count
                        if changes[local[j]]:
                            right.outside[join(ctx, s) & changes[local[j]]] += count * left.count
    for key, (score, freq) in all_min.items():
        charts.append([name, key, len(requirements), len(banned), max(map(len, tree.values())),
                       sum(1 << len(c) for c in tree.values()), sum(map(len, chart.values())),
                       max(peak, max(map(len, chart.values()))), transitions, score, freq])

    for i, u in enumerate(units):
        if len(u) == 1:
            continue
        x = 1 << i
        counts, stats = [], {}
        for j, (a, m) in enumerate(u):
            key, price = norm(a, m, palette[x])
            t = chart[x][key]
            contexts = t.outside if t.price == price else {}
            counts.append(sum(contexts.values()))
            for k, (b, v) in enumerate(u):
                weight = squares = 0
                for state, mult in contexts.items():
                    delta = b-a+misses(v & state).bit_count()-misses(m & state).bit_count()
                    check(delta >= 0, "negative directed loss")
                    weight += mult*delta
                    squares += mult*delta*delta
                stats[j, k] = weight, squares
        check(sum(m*w for m, w in zip(counts, u.values(), strict=True)) == total, "outside mass")
        for j, k in combinations(range(len(u)), 2):
            fields = (None, None, counts[j], *stats[j, k], counts[k], *stats[k, j])
            moments.append(["root", name, i, j, k, *fields])
    print(name, best, total, "verified", flush=True)


def oracle(data):
    global scores, base, charts, audit, moments
    scores, base, charts, moments, audit = [], [], [], [], Counter()
    skeleton = project_source(data)
    original = d.verify_pairs

    def visit(receipts, units, answers, winners, bans):
        branch = next(iter(receipts.values()))["branch"]
        replay_baselines(branch, units, answers, winners, bans)
        if branch == "root":
            for domain in ("source", "repair", "relaxed", "released"):
                forbidden = bans if domain in ("repair", "released") else set()
                restricted(domain, skeleton - forbidden, forbidden, units, winners)
                audit["charts"] += 1
        return original(receipts, units, answers, winners, bans)

    d.verify_pairs = visit
    sys.argv = ["audit", str(data), str(prior), "--focus-only"]
    d.main()
    return dict(baselines=base, scores=scores, moments=moments, exteriors=charts, metadata=dict(audit))


def verify(path, expected):
    for name in ("interfaces.tsv", "interfaces-prices.tsv", "interfaces-pairs.tsv", "interfaces.json",
                 "block-closure.tsv", "block-required.tsv"):
        check((path/name).read_bytes() == (prior/name).read_bytes(), "changed A15 premise " + name)
    for name in ("baselines", "scores", "moments", "exteriors"):
        actual = []
        for raw in records(path/("witness-"+name+".tsv")):
            if "box" in raw:
                check(raw.pop("box") == "107", "wrong focus")
            if name == "exteriors":
                # Split and message allocation counts depend on the representation.
                del raw["links"], raw["contexts"]
            actual.append([v if k in {"branch", "domain"} else None if v == "-" else int(v)
                           for k, v in raw.items()])
        check(sorted(actual) == sorted(expected[name]), "incorrect "+name+" ledger")
    meta = read(path/"witnesses.json")
    for key, value in expected["metadata"].items():
        check(meta[key] == value, "wrong "+key)
    check(meta["branches"] == 5 and meta["tests"] == 505 and meta["charts"] == 4, "incomplete experiment")
    print("verified shared contexts and directed losses", expected["metadata"])


def main():
    global prior
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("data", type=Path)
    parser.add_argument("out", type=Path, nargs="?")
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--emit", type=Path)
    mode.add_argument("--read", type=Path)
    args = parser.parse_args()
    prior = args.data/"larch3-A15-B15.PsYgo0iE/d2/new/all"
    expected = json.loads(args.read.read_text()) if args.read else oracle(args.data)
    if args.emit:
        args.emit.write_text(json.dumps(expected, separators=(",", ":"), sort_keys=True)+"\n")
    if args.out:
        verify(args.out, expected)


if __name__ == "__main__":
    main()
