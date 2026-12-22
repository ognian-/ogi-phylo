#!/usr/bin/env python3
"""Independent audit of compatible d2 event credits and the paid projection test."""
import argparse
from collections import Counter, defaultdict
from functools import cache
from itertools import combinations
import json
from math import comb
from pathlib import Path

from a18_d2_compatible import price
from a18_transfer import assignments
from pairs import crosses
from projections import records
from residuals import reprice, dataset, replay, check


def spanning(cols, floors, sites):
    labels = list(zip(*(cols[s-1] for s in sites)))
    vertices = sorted(set(labels))
    edges = [(x, y) for x, y in combinations(vertices, 2) if sum(a != b for a, b in zip(x, y)) == 1]
    if comb(len(edges), len(vertices)-1) > 5000:
        return None
    leaves = {v: sum(1 << j for j, x in enumerate(labels[1:]) if x == v) for v in vertices}
    alternatives = set()
    for subset in combinations(edges, len(vertices)-1):
        adj = {v: [] for v in vertices}
        for x, y in subset:
            adj[x].append(y)
            adj[y].append(x)
        order = [labels[0]]
        parent = {labels[0]: None}
        for x in order:
            for y in adj[x]:
                if y not in parent:
                    parent[y] = x
                    order.append(y)
        if len(order) != len(vertices):
            continue
        groups, need = dict(leaves), set()
        excess = [-floors[s] for s in sites]
        for y in reversed(order[1:]):
            m = groups[y]
            if 1 < m.bit_count() < len(labels)-1:
                need.add(m)
            groups[parent[y]] |= m
            for j, (z, t) in enumerate(zip(y, parent[y])):
                if z != t:
                    excess[j] += 1
        alternatives.add((frozenset(need), tuple(excess)))
    return alternatives


def pricing(data):
    plan = data/"larch3-A13-B13.Qmik1IPg/run/plan-d2"
    source = data/"larch3-r21.e5SIe8JE/candidate/panels/validation/cold/d2/solution"
    header, raw = replay.receipt((source/"certificate/proof.txt").read_text())
    rows = {k.removeprefix("topology_certify_"): v for k, v in raw.items()}
    names, cols, _, score, identity = dataset(source/"witness.pb", plan)
    check((header["reference_sha256"], header["observations_sha256"]) == identity and
          score == header["lower_bound"] == 493, "changed d2 premise")
    num, den, residual, paid = reprice(rows, cols, header)
    budget = 493*den - num
    floors = {i: len(set(c))-1 for i, c in enumerate(cols, 1)}
    states = {}
    for s, col in enumerate(cols, 1):
        if floors[s]:
            pattern = tuple(sorted(sum(1 << i for i, y in enumerate(col) if x == y) for x in set(col)))
            states[s] = assignments(pattern)
    blocks = []
    for factors, rhs, weight in paid:
        sites = tuple(sorted(factors))
        if (len(sites) <= 1 or set(factors.values()) != {1} or
                len(set(zip(*(cols[s-1] for s in sites)))) != rhs+sum(floors[s] for s in sites)+1):
            continue
        choices = spanning(cols, floors, sites)
        if choices is not None:
            blocks.append((sites, rhs, weight, choices))
    check(len(blocks) == 58 and len(paid) == 150 and budget == 92039285, "paid ledger mismatch")

    def start(names):
        required, banned = set(names["required"]), set(names["banned"])

        @cache
        def possible(x):
            return x not in banned and not any(crosses(x, z) for z in required)

        initial = {s: int(not any(all(map(possible, t)) for t in options)) for s, options in states.items()}
        active = [(sites, v, w, [(solution, ex) for solution, ex in choices if all(map(possible, solution))])
                  for sites, v, w, choices in blocks]

        def assess(high, unreachable, extra=None):
            levels = initial.copy()
            for s, score in (extra or {}).items():
                levels[s] = max(levels.get(s, 0), score-floors[s])
            for s in high:
                levels[s] = max(levels.get(s, 0), 4-floors[s])
            cost = sum(residual[s]*n for s, n in levels.items())
            cost += sum(w*max(0, sum(c*levels.get(s, 0) for s, c in a.items())-r) for a, r, w in paid)
            alive = []
            for sites, rhs, w, choices in active:
                if sum(levels[s] for s in sites) > rhs:
                    continue
                live = [q for q, ex in choices if all(levels[s] <= v for s, v in zip(sites, ex))]
                if live:
                    alive.append((w, live))
                else:
                    cost += w
            left = budget-cost
            force = [] if unreachable or left < 0 else [
                frozenset.intersection(*choices) for w, choices in alive if w > left]
            added = set().union(*force)-required
            contradiction = unreachable or left < 0 or any(crosses(x, y) for x, y in combinations(added, 2))
            units = names["units"]
            projected = []
            for m in added:
                ids = [i for i, t in enumerate(units) if t & m == t]
                if len(ids) >= 2 and sum(units[j] for j in ids) == m:
                    projected.append(sum(1 << j for j in ids))
            return [len(force), len(added), cost, budget, len(blocks), int(contradiction)], sorted(projected)

        return assess

    return start


def search(events):
    # Compute each literal's best score directly, using a common memo for
    # scalar maxima. Connected components of the crossing graph are independent.
    cuts = [(x, w) for counts in events.values() for x, w in counts.items()]
    adjacent = [sum(1 << j for j, (y, _) in enumerate(cuts) if crosses(x, y)) for x, w in cuts]

    @cache
    def best(mask):
        if not mask:
            return 0
        component = front = mask & -mask
        while front:
            v = front & -front
            x = mask & adjacent[v.bit_length()-1] & ~component
            component |= x
            front = (front ^ v) | x
        if component != mask:
            return best(component) + best(mask ^ component)
        i = max((i for i in range(len(cuts)) if mask >> i & 1), key=lambda j: (mask & adjacent[j]).bit_count())
        others = mask ^ (1 << i)
        return max(best(others), cuts[i][1] + best(others & ~adjacent[i]))

    full = (1 << len(cuts))-1
    maximum = best(full)
    decisions = []
    # Only recalculate affected components. A positive answer excludes all
    # crossing cuts. A negative answer merely deletes this vertex.
    for i, (x, w) in enumerate(cuts):
        left = full ^ (1 << i)
        decisions.append([x, w, best(left), w+best(left & ~adjacent[i])])
    best.cache_clear()
    return maximum, decisions


def oracle(run, data):
    start = pricing(data)
    prior = data/"larch3-A18-B18.gDtsiCTc/d2"
    inputs = json.loads((run/"anchors.json").read_text())
    names = json.loads((run/"names.json").read_text())
    groups = defaultdict(lambda: defaultdict(list))
    for box, arm, site, color, node, a, b, x, y, limit, mass, stage in json.loads(
            (prior/"oracle.json").read_text())["sites"]:
        if arm == "conditional":
            groups[box][stage].append((site, node, a, b, x, y))
    for name in sorted(inputs, key=lambda x: (int(x) not in (3, 107), int(x))):
        box, row = int(name), inputs[name]
        parts = dict(row["parts"])
        events = {x: Counter(dict(v)) for x, v in row["events"]}
        target = row["target"]
        opts = {s: cuts for s, m, cuts in row["probes"]}
        assess = start(names[name])
        high, stages, decisions = [], [], []
        for stage in range(1, len(groups[box])+2):
            current = groups[box].get(stage, [(0, 0, 0, 0, 0, 0)])
            site, node, a, b, x, y = current[0]
            maximum, literals = search(events)
            forced = sum(m < target <= maximum for _, _, m, _ in literals)
            decisions.extend([[box, stage, *s] for s in literals])
            payment, added = assess(high, maximum < target)
            value = price(parts, events, row["factor"], target, (node, a, b))
            summary = [box, stage, site, target, maximum, forced, *payment]
            stages.append(dict(row=summary, extra=added, cover=value, mark=[node, x, y],
                               remove=[s for s, *_ in current if s]))
            for s, *_ in current:
                if not s:
                    continue
                high.append(s)
                target += 2
                for cut in opts[s]:
                    owner = min((z for z in parts if z & cut == cut), key=int.bit_count)
                    events[owner][cut] -= 1
                    if not events[owner][cut]:
                        del events[owner][cut]
        result = dict(stages=stages, decisions=decisions)
        (run/"oracle"/(name+".json")).write_text(json.dumps(result, separators=(",", ":"), sort_keys=True)+"\n")
        print(box, len(stages), len(decisions), sum(q["cover"] for q in stages), flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("data", type=Path)
    parser.add_argument("run", type=Path)
    args = parser.parse_args()
    (args.run/"oracle").mkdir(exist_ok=True)
    oracle(args.run, args.data)
