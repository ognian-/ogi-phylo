#!/usr/bin/env python3
"""Independent signed event transform with a score-refined binary Fitch distribution."""
import argparse
from collections import Counter
from functools import cache
import json
from pathlib import Path

from a18_d2 import check, histogram, trees
from pairs import crosses


@cache
def root(n, a, b):
    if min(a, b) == 0:
        return [(0, 1 if a else 2 if b else 3, trees(n))]
    total = a+b
    factor = trees(n)//trees(total)
    u = v = 0
    out = []
    for k in range(1, 4):
        count = (2*total-3)*histogram(a, b, k)
        u += count - histogram(a, b+1, k)
        v += count - histogram(a+1, b, k)
        check(0 <= u and 0 <= v and u+v <= count, "invalid root profile")
        for state, w in enumerate((u, v, count-u-v), 1):
            if w:
                out.append((k, state, w*factor))
    return out


def solve(ch, events, colors, threshold, must, separate=False):
    left, right = colors
    n = len(ch)

    def cut(x):
        return sum(1 << j for j, y in enumerate(ch) if y & x)

    local = {cut(x): v for x, v in events.items() if not any(crosses(x, c) for c in must)}
    compulsory = {cut(x) for x in must}
    for x in compulsory:
        local.setdefault(x, 0)
    # Strict subsets first. Different tie order and pivots from native.
    row = sorted(local, key=int.bit_count)
    adj = [sum(1 << j for j, y in enumerate(row) if x & y) for x in row]
    weights = []
    obligations = sum(1 << j for j, y in enumerate(row) if y in compulsory)

    def times(f, g):
        out = Counter()
        for (u, a, b, s, t), v in f.items():
            for (du, da, db, ds, dt), w in g.items():
                if s+ds <= 3:
                    out[u+du, a+da, b+db, s+ds, min(t+dt, threshold)] += v*w
        return {k: v for k, v in out.items() if v}

    @cache
    def subsets(mask):
        if not mask:
            return {(0, 0, 0, 0, 0): 1}
        component = front = mask & -mask
        while front:
            v = front & -front
            x = mask & adj[v.bit_length()-1] & ~component
            component |= x
            front = (front ^ v) | x
        if component != mask:
            return times(subsets(component), subsets(mask ^ component))
        if mask & obligations:
            required = row[(mask & obligations).bit_length()-1]
            out = Counter()
            for i, x in enumerate(row):
                if mask >> i & 1 and x & required == required:
                    out.update(times(weights[i], subsets(mask & ~adj[i])))
        else:
            i = max((i for i in range(len(row)) if mask >> i & 1), key=lambda j: (mask & adj[j]).bit_count())
            out = Counter(subsets(mask ^ (1 << i)))
            out.update(times(weights[i], subsets(mask & ~adj[i])))
        return {k: v for k, v in out.items() if v}

    for x in row + [(1 << n)-1]:
        a, b, r = (left & x).bit_count(), (right & x).bit_count(), x.bit_count()
        bits = sum(1 << j for j, y in enumerate(row) if y != x and y & x == y)
        value = Counter()
        for (u, i, j, c, t), v in subsets(bits).items():
            for s, m, w in root(r-u, a-i, b-j):
                if s+c <= 3:
                    value[s+c, m, t] += v*w
        check(all(z >= 0 for z in value.values()), "negative count")
        if r == n:
            valid = Counter()
            ext = 1 if left >> n & 1 else 2 if right >> n & 1 else 3
            for (s, m, t), v in value.items():
                score = s+(not ext & m)
                if score <= 3:
                    valid[(t, score) if separate else t] += v
            subsets.cache_clear()
            return valid
        correction = Counter()
        for (s, m, t), v in value.items():
            if v:
                key = r-1, a-(m == 1), b-(m == 2), s
                if x not in compulsory:
                    correction[*key, t] -= v
                correction[*key, min(threshold, t+local[x])] += v
        weights.append({k: v for k, v in correction.items() if v})


def price(row, events, target, owner, left, right, must):
    total = Counter({0: row["factor"]})
    for x, ch in row["parts"]:
        local = solve(ch, events[x], (left, right) if x == owner else (0, 0), target,
                      {y for y in must if y & x == y and y != x and not any(y & c == y for c in ch)})
        old, total = total, Counter()
        for q, w in old.items():
            for t, v in local.items():
                total[min(q+t, target)] += v*w
    return total[target]


def audit(path):
    data = json.loads((path/"anchors.json").read_text())
    output = []
    for name in ("3", "107", "4"):
        row = data[name]
        parts = dict(row["parts"])
        events = {x: Counter(dict(v)) for x, v in row["events"]}
        opts = {s: cuts for s, m, cuts in row["probes"]}
        label = json.loads((path/"oracle"/(name+".json")).read_text())
        for item in label["stages"]:
            box, stage, site, target = item["row"][:4]
            mandatory = {c for i, j, c, w, low, high in label["decisions"] if j == stage and low < target}
            mandatory.update(item["extra"])
            if item["row"][-1] or any(crosses(x, y) for x in mandatory for y in mandatory):
                result = 0
            else:
                result = price(row, events, target, *item["mark"], mandatory)
            print(box, stage, result, flush=True)
            output.append([box, stage, result])
            for s in item["remove"]:
                for cut in opts[s]:
                    owner = min((z for z in parts if z & cut == cut), key=int.bit_count)
                    events[owner][cut] -= 1
                    if not events[owner][cut]:
                        del events[owner][cut]
    (path/"signed.json").write_text(json.dumps(output, separators=(",", ":"))+"\n")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("run", type=Path)
    args = parser.parse_args()
    audit(args.run)
