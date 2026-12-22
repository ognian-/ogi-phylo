#!/usr/bin/env python3
"""Supplemental certificate counts with compatibility and a split-size degree cap."""
import argparse
from collections import Counter
from functools import cache
from itertools import combinations
import json
from pathlib import Path
from random import Random

from a15_d2_report import table
from a18_d2 import at_most_three, check, residual, trees


def certificates(children, events):
    n = len(children)+1
    cuts = list(events)
    banned = [sum(1 << j for j, y in enumerate(cuts) if x & y not in (0, x, y)) for x in cuts]
    sizes = []
    for x in cuts:
        incident = [v for v in children if x & v]
        check(sum(incident) == x and 2 <= len(incident) <= n-2, "partial branch")
        sizes.append(min(len(incident), n-len(incident)))

    @cache
    def solve(mask):
        # Sparse polynomial by cardinality, weight and maximum smaller
        # side. Multiply independent components, then branch on a cut.
        if not mask:
            return Counter({(0, 0, 1): 1})
        component = front = mask & -mask
        while front:
            v = front & -front
            adjacent = banned[v.bit_length()-1] & mask & ~component
            component |= adjacent
            front = (front ^ v) | adjacent
        if component != mask:
            joined = Counter()
            for (a, b, c), u in solve(component).items():
                for (d, e, f), v in solve(mask ^ component).items():
                    joined[a+d, b+e, max(c, f)] += u*v
            return joined
        i = max((i for i in range(len(cuts)) if mask >> i & 1),
                key=lambda j: (mask & banned[j]).bit_count())
        others = mask ^ (1 << i)
        without = solve(others).copy()
        for (k, t, s), v in solve(others & ~banned[i]).items():
            without[k+1, t+events[cuts[i]], max(s, sizes[i])] += v
        return without

    counts = solve((1 << len(cuts))-1)
    solve.cache_clear()
    return counts


@cache
def capped(n, k, a, b, s):
    # A vertex on one side of a mandatory split has at most one branch
    # crossing to the other side. Its degree cannot exceed n-s+1.
    excess = n-k-3
    best = 0
    for d in range((excess+k)//(k+1), min(excess, n-2-s)+1):
        outside = residual(excess-d, k, d)
        drop = n-(3+d)
        if min(a, b) <= 3+drop:
            local = trees(2+d)
        else:
            exceptional = max(at_most_three(a-j, b-drop+j) for j in range(drop+1))
            local = trees(2+d)//trees(a+b-drop-1)*exceptional
        best = max(best, local*outside)
    return best


def price(parts, events, factor, target, mark):
    total = Counter({0: factor})
    for x, ch in parts.items():
        local = Counter()
        for (k, t, s), v in certificates(ch, events[x]).items():
            if k > target:
                continue
            a, b = mark[1:3] if x == mark[0] else (0, 0)
            local[t] += v*capped(len(ch)+1, k, a, b, s)
        old, total = total, Counter()
        for q, w in old.items():
            for t, v in local.items():
                total[q+t] += v*w
    return sum(v for t, v in total.items() if t >= target)


def literal():
    rng = Random(107)
    for n in range(5, 10):
        branches = [1 << i for i in range(n-1)]
        choices = [x for x in range(1 << (n-1)) if 2 <= x.bit_count() <= n-2]
        for _ in range(5):
            events = {x: rng.randrange(1, 4) for x in rng.sample(choices, min(len(choices), 12))}
            expected = Counter()
            for k in range(len(events)+1):
                for cuts in combinations(events, k):
                    if any(x & y not in (0, x, y) for x, y in combinations(cuts, 2)):
                        continue
                    s = max((min(x.bit_count(), n-x.bit_count()) for x in cuts), default=1)
                    expected[k, sum(events[v] for v in cuts), s] += 1
                    # Literal product of unresolved local tree counts.
                    total = 1
                    for v in (*cuts, (1 << (n-1))-1):
                        rest, children = v, 0
                        for z in sorted(cuts, reverse=True):
                            if z != v and z & rest == z:
                                rest ^= z
                                children += 1
                        total *= trees(children+rest.bit_count())
                    check(total <= capped(n, k, 0, 0, s), "invalid split cap")
            check(expected == certificates(branches, events), "wrong compatible sets")
    print("verified 25 literal compatibility panels")


def probe(path):
    data = json.loads((path/"anchors.json").read_text())
    oracle = json.loads((path/"oracle.json").read_text())
    marks = oracle["sites"]
    caps = {box: row[-1] for box, arm, *row in oracle["bounds"] if arm == "conditional"}
    check(len(caps) == 97, "missing caps")
    rows = []
    for box in (3, 107):
        row = data[str(box)]
        parts = dict(row["parts"])
        events = {x: Counter(dict(v)) for x, v in row["events"]}
        target = row["target"]
        opts = {s: cuts for s, m, cuts in row["probes"]}
        low = 0
        stages = set()
        for focus, arm, site, color, node, a, b, x, y, k, cost, stage in sorted(marks, key=lambda x: x[-1]):
            if focus != box or arm != "conditional":
                continue
            check(k == 3, "wrong conditional limit")
            if stage not in stages:
                z = price(parts, events, row["factor"], target, (node, a, b))
                check(z <= cost, "low branch estimate increased")
                low += z
                stages.add(stage)
            target += k-1
            for cut in opts[site]:
                owner = min((z for z in parts if z & cut == cut), key=int.bit_count)
                events[owner][cut] -= 1
                if not events[owner][cut]:
                    del events[owner][cut]
        high = price(parts, events, row["factor"], target, (0, 0, 0))
        check(low+high <= caps[box], "combined estimate increased")
        maximum = sum(max(t for k, t, s in certificates(ch, events[x])) for x, ch in parts.items())
        check(maximum >= target or not high, "nonzero unreachable branch")
        rows.append((box, caps[box], low, target, maximum, high, low+high))
    untouched = sum(v for i, v in caps.items() if i not in (3, 107))
    rows.append(("all", sum(caps.values()), "-", "-", "-", "-", untouched + sum(r[-1] for r in rows)))
    table(path/"d2-compatible.tsv", "box native low target max_credit high supplemental", rows)
    print("supplemental bound", rows[-1][-1])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("run", type=Path)
    args = parser.parse_args()
    literal()
    probe(args.run)
