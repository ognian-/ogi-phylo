"""Incremental winner chart and exact minimal blockers after monotone grants."""
from collections import Counter, defaultdict
from itertools import product
from math import prod
from types import SimpleNamespace

from a15_founder import check
from b26_block import Factor, antichain, factor, lowbits, projection
from t18_policy import CAP, viable
from t25_response_scale import Winning, blocks, chart

METERS = ("rules activated dirty changed products joins states max_states fanout cuts "
          "cut_birth cut_death retained repinned new grown rebuilt retired reused generated "
          "projected inserted direct_projects direct_duals direct_joins")


def enlarge(previous, winners, past, stats):
    """Refine the incidence partition and continue dualization on inserted edges."""
    n = len(winners)
    incidence = defaultdict(int)
    for i, t in enumerate(winners):
        for r in t:
            incidence[r] |= 1 << i
    by = defaultdict(list)
    for r, code in incidence.items():
        if code.bit_count() != n:
            by[code].append(r)
    types = {1 << j: (c, sorted(by[c])) for j, c in enumerate(sorted(by))}
    bits = {r: bit for bit, (_, labels) in types.items() for r in labels}
    edges = [sum(x for x, (c, _) in types.items() if c >> i & 1) for i in range(n)]
    # An old incidence class may split. Different old codes remain different.
    refinement = {bit: {bits[r] for r in labels}
                  for bit, (_, labels) in previous.classes.items()}
    active = {sum(choice) for b in previous.minimal
              for choice in product(*(refinement[x] for x in lowbits(b)))}
    # A formerly mandatory label becoming optional was a singleton cover.
    active.update(bits[r] for r in frozenset.intersection(*past) if r in bits)
    for t, edge in zip(winners, edges, strict=True):
        if t in past:
            continue
        stats["inserted"] += 1
        pending = set()
        for b in active:
            if b & edge:
                pending.add(b)
            else:
                pending.update(b | bit for bit in lowbits(edge))
        active = antichain(pending)
    return Factor(previous.root, n, types, edges, active)


def direct(e, active, stats):
    def join(x, y):
        stats["direct_joins"] += 1
        return e.fitch.join(x, y)
    wrapped = SimpleNamespace(tips=e.tips, full=e.full,
                              fitch=SimpleNamespace(leaves=e.fitch.leaves, join=join))
    t = chart(wrapped, active)
    cuts = set(t.mass)
    parent = {m: min(p for p in cuts if m != p and m & p == m)
              for m in cuts if m != e.full}
    size, arcs = blocks(e, t, cuts, parent)
    outlets = defaultdict(dict)
    for m, p in parent.items():
        outlets[p][m] = min(r[1] for r in arcs[m] if r[0] == m)
    stats["direct_projects"] = sum(n for n in size.values() if n > 1)
    stats["direct_duals"] = sum(n > 1 for n in size.values())
    return t, [factor(m, projection(arcs[m], outlets[m], m, size[m]))
               for m in sorted(cuts) if size[m] > 1]


class Stream:
    def __init__(self, e):
        self.e = e
        self.dp = {m: {x.profile: (0, 1, ())} for m, x in e.tips.items()}
        self.rules = defaultdict(set)
        self.parents = defaultdict(set)
        self.active = self.cuts = frozenset()
        self.blocks = {}
        self.memo = {}

    def join(self, x, y):
        k = (x, y) if x <= y else (y, x)
        if k not in self.memo:
            self.stats["joins"] += 1
            self.memo[k] = self.e.fitch.join(x, y)
        return self.memo[k]

    def inside(self, active):
        dp, c = self.dp, self.stats
        check(active >= self.active, "nonmonotone grammar")
        dirty = set()
        for m, (a, b) in active-self.active:
            dirty.add(m)
            self.parents[a].add(m)
            self.parents[b].add(m)
            self.rules[m].add((a, b))
        c.update(rules=len(active), activated=len(active-self.active))
        self.active = active
        for m in sorted(self.rules):
            if m not in dirty:
                continue
            c["dirty"] += 1
            row = {}
            for a, b in sorted(self.rules[m]):
                c["products"] += len(dp[a])*len(dp[b])
                check(c["products"] <= CAP, "chart rebuild budget")
                for x, (p, n, _) in dp[a].items():
                    for y, (q, k, _) in dp[b].items():
                        z, d = self.join(x, y)
                        v = p+q+d
                        if z not in row or v < row[z][0]:
                            row[z] = [v, 0, []]
                        if v == row[z][0]:
                            row[z][1] += n*k
                            row[z][2].append((a, x, b, y))
            # The arcs refer to child profile IDs, never a copied subtree.
            if dp.get(m) != row:
                c["changed"] += 1
                dirty.update(self.parents[m])
                dp[m] = row

    def exterior(self):
        """Classify each named exterior by the inside profiles it accepts."""
        dp, stats, e = self.dp, self.stats, self.e
        costs = {z: p+self.join(z, e.fitch.leaves[0])[1]
                 for z, (p, _, _) in dp[e.full].items()}
        best = min(costs.values())
        roots = frozenset(z for z, p in costs.items() if p == best)
        total = sum(dp[e.full][z][1] for z in roots)
        accept = defaultdict(Counter)
        accept[e.full][roots] = 1
        mass, fixed, arcs = {}, {}, []
        for m in sorted(self.rules, reverse=True):
            if m not in accept:
                continue
            contexts = accept[m]
            stats["states"] += len(contexts)
            stats["max_states"] = max(stats["max_states"], len(contexts))
            hits = 0
            live = set()
            for states, count in contexts.items():
                live.update(states)
                children = defaultdict(set)
                for z in states:
                    _, n, edges = dp[m][z]
                    hits += n*count
                    stats["fanout"] += len(edges)
                    for a, x, b, y in edges:
                        if a in self.rules:
                            children[a, b, y].add(x)
                        if b in self.rules:
                            children[b, a, x].add(y)
                for (a, b, y), choices in children.items():
                    accept[a][frozenset(choices)] += count*dp[b][y][1]
            check(hits <= total, "exterior double count")
            if hits == total and len(contexts) == 1:
                mass[m] = sum(dp[m][z][1] for z in live)
                if len(live) == 1:
                    fixed[m] = next(iter(live))
            arcs.extend((m, z, *edge) for z in live for edge in dp[m][z][2])
        return Winning(best, total, mass, fixed, tuple(arcs))

    def factors(self, t):
        e, s = self.e, self.stats
        cuts = set(t.mass)
        s.update(cuts=len(cuts), cut_birth=len(cuts-self.cuts), cut_death=len(self.cuts-cuts))
        self.cuts = cuts
        # Winner clades can have multiple parents but their nearest
        # containing Cartesian cut is unique.
        owner = {e.full: e.full}
        parent = {}
        for m, _, a, _, b, _ in t.arcs:
            for child in (a, b):
                if child in cuts:
                    parent[child] = owner[m]
                    owner[child] = child
                else:
                    owner[child] = owner[m]
        size, arcs = blocks(e, t, cuts, parent)
        outlets = defaultdict(dict)
        for m, p in parent.items():
            outlets[p][m] = min(r[1] for r in arcs[m] if r[0] == m)
        updated = {}
        for m in sorted(cuts):
            if size[m] == 1:
                continue
            signature = size[m], outlets[m], arcs[m]
            old = self.blocks.get(m)
            if old and signature == old[0]:
                s["retained"] += 1
                updated[m] = old
                continue
            winners = projection(arcs[m], outlets[m], m, size[m])
            s["projected"] += len(winners)
            language = frozenset(winners)
            if old and old[1] == language:
                s["repinned"] += 1
                updated[m] = (signature, language, old[2], old[3])
                continue
            if old and old[1] < language:
                s["grown"] += 1
                f = enlarge(old[2], winners, old[1], s)
            else:
                s["rebuilt" if old else "new"] += 1
                f = factor(m, winners)
            names = tuple(f.named())
            s["generated"] += len(names)
            updated[m] = (signature, language, f, names)
        s["retired"] = len(self.blocks.keys()-updated.keys())
        self.blocks = updated
        factors = [v[2] for v in updated.values()]
        names = sorted(b for _, _, _, labels in updated.values() for b in labels)
        s["reused"] = len(names)-s["generated"]
        return factors, names

    def advance(self, menu):
        active = viable(self.e, menu)
        self.stats = Counter()
        self.inside(active)
        t = self.exterior()
        factors, names = self.factors(t)
        full, baseline = direct(self.e, active, self.stats)
        check((t.price, t.count, t.mass, t.profiles, set(t.arcs)) ==
              (full.price, full.count, full.mass, full.profiles, set(full.arcs)),
              "incremental winner chart mismatch")
        check(factors == baseline and names == sorted(b for f in baseline for b in f.named())
              and len(names) == len(set(names)) and prod(f.mass for f in factors) == t.count,
              "incremental family mismatch")
        return t.price, t.count, factors, names
