#!/usr/bin/env python3
"""Supplemental exact one-credit-per-site histogram on the native selected orders."""
import argparse
from collections import Counter
from functools import cache
from itertools import combinations
import json
from pathlib import Path

from a15_d2_report import table
from a19_d2_signed import root
from a19_d2_adaptive import suffix
from a20_d2 import check, ledger


def setup(row):
    """Orient every site at a common outgroup. Alternative grants must intersect."""
    owners = {x: part for part, events in row["events"] for x, w in events}
    claims = {x: 0 for x in owners}
    check(len(set(s for s, m, c in row["probes"])) == len(row["probes"]), "repeated probe")
    for j, (site, mark, cuts) in enumerate(row["probes"]):
        check(len({owners[x] for x in cuts}) <= 1, "site credits span junctions")
        for x in cuts:
            claims[x] |= 1 << j
    for part, events in row["events"]:
        for x, w in events:
            check(claims[x].bit_count() == w, "unidentified initial credits")
    answer = {}
    for part, children in row["parts"]:
        n = len(children)
        all_bits = (1 << (n+1))-1
        local = {}
        for x, k in owners.items():
            if k != part:
                continue
            slots = [j for j, y in enumerate(children) if y & x]
            check(sum(children[j] for j in slots) == x, "partial terminal credit")
            local[sum(1 << j for j in slots)] = claims[x]
        def possible(i):
            oriented = {x if not x >> i & 1 else all_bits ^ x: sites for x, sites in local.items()}
            return all(x & y or not a & b for (x, a), (y, b) in combinations(oriented.items(), 2))
        valid = [i for i in range(n+1) if possible(i)]
        check(valid, "no common outgroup")
        # Prefer smaller clades to keep the intersection graph sparse.
        pivot = min(valid, key=lambda i: sum((all_bits ^ x if x >> i & 1 else x).bit_count() for x in local))
        answer[part] = (n, pivot, local)
    return answer


def orient(bits, n, pivot):
    if (bits >> pivot ^ bits >> n) & 1:
        bits ^= (1 << n) ^ (1 << pivot)
    return bits


def forbids(n, left, right):
    """Exactly the clades yielding score one on this induced mark."""
    all_bits = (1 << (n+1))-1
    free = all_bits ^ (left | right)
    check(free.bit_count() <= 8, "wide uncolored projection")
    out = set()
    sub = free
    while True:
        x = left | sub
        if x >> n:
            x ^= all_bits
        check(2 <= x.bit_count() < n, "trivial score-one edge")
        out.add(x)
        if not sub:
            return out
        sub = (sub-1) & free


def solve(junction, colors, threshold, absent):
    n, pivot, initial = junction
    all_bits = (1 << (n+1))-1
    left, right = (orient(x, n, pivot) for x in colors)

    def cut(x):
        local = orient(x, n, pivot)
        return all_bits ^ local if local >> n else local

    events = {cut(x): v for x, v in initial.items()}
    banned = {cut(x) for x in absent}
    for x in banned:
        events[x] = 0
    row = sorted(events, key=lambda x: (x.bit_count(), x))
    adjacency = [sum(1 << j for j, y in enumerate(row) if x & y) for x in row]
    weights = []

    # No disjoint component can claim the same bit. Once an enclosing
    # cut has been selected, only credits at that cut or above can be
    # repeated. Finalize every other bit as a scalar now.
    def reduce_mask(t, q, keep):
        return min(threshold, t+(q & ~keep).bit_count()), q & keep

    @cache
    def child(i, keep):
        out = Counter()
        for (u, a, b, s, t, q), v in weights[i].items():
            out[u, a, b, s, *reduce_mask(t, q, keep)] += v
        return {k: v for k, v in out.items() if v}

    def times(f, g):
        out = Counter()
        for (u, a, b, s, t, q), v in f.items():
            for (du, da, db, ds, dt, dq), w in g.items():
                if s+ds <= 3:
                    check(not q & dq, "shared sibling credit")
                    out[u+du, a+da, b+db, s+ds, min(t+dt, threshold), q | dq] += v*w
        return {k: v for k, v in out.items() if v}

    @cache
    def subsets(mask, keep):
        if not mask:
            return {(0, 0, 0, 0, 0, 0): 1}
        component = front = mask & -mask
        while front:
            v = front & -front
            x = mask & adjacency[v.bit_length()-1] & ~component
            component |= x
            front = (front ^ v) | x
        if component != mask:
            return times(subsets(component, keep), subsets(mask ^ component, keep))
        i = max((i for i in range(len(row)) if mask >> i & 1),
                key=lambda j: (mask & adjacency[j]).bit_count())
        out = Counter(subsets(mask ^ (1 << i), keep))
        out.update(times(child(i, keep), subsets(mask & ~adjacency[i], keep)))
        return {k: v for k, v in out.items() if v}

    for x in row + [(1 << n)-1]:
        a, b, r = (left & x).bit_count(), (right & x).bit_count(), x.bit_count()
        inner = sum(1 << j for j, y in enumerate(row) if y != x and y & x == y)
        above = 0
        for y in row:
            if x != y and x & y == x:
                above |= events[y]
        grant = events.get(x, 0)
        values = Counter()
        for (u, i, j, c, t, q), v in subsets(inner, above | grant).items():
            for s, m, w in root(r-u, a-i, b-j):
                if s+c <= 3:
                    values[s+c, m, t, q] += v*w
        check(all(z >= 0 for z in values.values()), "negative count")
        if r == n:
            total = Counter()
            ext = 1 if left >> n & 1 else 2 if right >> n & 1 else 3
            for (s, m, t, q), v in values.items():
                check(not q, "unclosed site grant")
                score = s+(not ext & m)
                if score <= 3:
                    total[t, score] += v
            subsets.cache_clear()
            child.cache_clear()
            return total
        correction = Counter()
        for (s, m, t, q), v in values.items():
            key = r-1, a-(m == 1), b-(m == 2), s
            correction[*key, *reduce_mask(t, q, above)] -= v
            if x not in banned:
                correction[*key, *reduce_mask(t, q | grant, above)] += v
        weights.append({k: v for k, v in correction.items() if v})


def transfers(row, stages, order, mode="once"):
    junctions = setup(row)
    if mode == "absent":
        # Separate bit per credit incidence, reinstating the native
        # multiplicity before the prefix exclusions are applied.
        for n, pivot, events in junctions.values():
            start = 0
            for cut, sites in events.items():
                k = sites.bit_count()
                events[cut] = ((1 << k)-1) << start
                start += k
    banned = {owner: set() for owner in junctions}
    cap = base = row["target"]
    mask = 0
    for i in (*order, 0):
        stage = stages[i-1]
        m = len(stage["remove"])
        owner, left, right = stage["mark"]
        total = Counter({(0, 0): row["factor"]})
        for x, junction in junctions.items():
            local = solve(junction, (left, right) if x == owner else (0, 0), cap+m, banned[x])
            old, total = total, Counter()
            for (q, a), w in old.items():
                for (t, b), v in local.items():
                    total[min(q+t, cap+m), a+b] += v*w
        for t in range(base, cap+1):
            values = [sum(v for (u, k), v in total.items() if k == j and u >= t+m*(j == 3))
                      for j in range(4)]
            yield mask, i, t, *values
        if i:
            n = junctions[owner][0]
            if mode != "sites":
                banned[owner].update(forbids(n, left, right))
            else:
                removed = sum(1 << j for j, (s, _, _) in enumerate(row["probes"]) if s in stage["remove"])
                for _, _, events in junctions.values():
                    for x in list(events):
                        events[x] &= ~removed
                        if not events[x]:
                            del events[x]
            cap += 2*m
            mask |= 1 << (i-1)


def audit(run, prior, mode):
    controls = ledger(run/"all/thresholds-paths.tsv", ["box", "prefix", "stage", "target"])
    inputs = json.loads((prior/"anchors.json").read_text())
    winners = ledger(run/"all/thresholds-schedules.tsv", ["box", "reorder"])
    output, plans = [], []
    for b in (3, 5):
        row = inputs[str(b)]
        stages = json.loads((prior/"oracle"/(str(b)+".json")).read_text())["stages"]
        name = winners[b, 1]["order"]
        order = tuple(map(int, name))
        tail = Counter()
        masses = {i: {} for i in order}
        for mask, i, t, *bins in transfers(row, stages, order, mode):
            key = b, mask, i, t
            old = list(map(int, controls[key].values()))[4:]
            check(all(0 <= v <= w for v, w in zip(bins, old)), "invalid subset")
            output.append([*key, *bins])
            if i:
                masses[i][t] = bins[1:]
            else:
                tail[t, 0] = bins[0]
            print(b, mask, i, t, *bins, flush=True)
        arms = [(len(stages[i-1]["remove"]), masses[i]) for i in order]
        choices = suffix(arms, row["target"], tail)
        v, h = min(choices)
        plans.append((b, name, h, v))
    table(run/("d2-"+mode+".tsv"), "box prefix stage target tail one two three", output)
    table(run/("d2-"+mode+"-winners.tsv"), "box order high_thresholds upper", plans)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("data", type=Path)
    parser.add_argument("run", type=Path)
    parser.add_argument("--mode", choices=("once", "sites", "absent"), default="once")
    args = parser.parse_args()
    audit(args.run, args.data/"larch3-A19-B19.eMcgLgLA/d2", args.mode)
