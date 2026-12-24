"""Small complete worlds for S31. All clades are named, including repeated rows.

A score byte and a flag at its high bit belong to the same full topology.
No tree is sampled in the census. The bit lanes only accelerate sums,
equality tests and comparisons with every NNI neighbor.
"""
from collections import Counter, defaultdict
from functools import cache, lru_cache
from itertools import combinations
from math import prod

from optimal import check
from u29_region import nn, pair, productions

DNA = "ACGT"
EVENTS = ("tie", "clades", "pooled", "islands", "separate", "combined", "connected_pool",
          "island_pool", "pairs", "two_rules", "strict_trap", "unique_trap")


def trees(n):
    return prod(range(1, 2*n-2, 2))


def indices(x):
    while x:
        a = x & -x
        yield a.bit_length()-1
        x ^= a


def split(m):
    """One daughter contains the smallest bit."""
    rest = m & (m-1)
    b = rest
    while b:
        yield m ^ b, b
        b = (b-1) & rest


def all_named(n):
    @cache
    def visit(m):
        if not m & (m-1):
            return ((m,),)
        return tuple(pair(x, y) for a, b in split(m) for x in visit(a) for y in visit(b))
    result = sorted(visit((1 << n)-1))
    visit.cache_clear()
    return result


def normalized(col):
    names = {}
    return tuple(names.setdefault(x, len(names)) for x in col)


def alignment(cols):
    return tuple("".join(DNA[x] for x in s) for s in zip(*cols, strict=True))


def columns(rows):
    return tuple(normalized(x) for x in zip(*rows, strict=True))


def condition(rows):
    dup = len(set(rows[1:])) < len(rows)-1
    match = rows[0] in rows[1:]
    return ("distinct", "twins", "ancestor", "both")[dup+2*match]


def relation(equal, ua):
    return ("distinct", "twins", "ancestor", "both")[bool(equal)+2*bool(ua)]


def price(rows, tree):
    """Plain Fitch recurrence on a fully named tree, including its incoming edge."""
    def state(v, i):
        if len(v) == 1:
            return 1 << DNA.index(rows[v[0].bit_length()][i]), 0
        x, a = state(v[1], i)
        y, b = state(v[2], i)
        return (x & y) or (x | y), a+b+int(not x & y)

    total = 0
    for i, ua in enumerate(rows[0]):
        x, a = state(tree, i)
        total += a+int(not x & (1 << DNA.index(ua)))
    return total


def links(winners):
    """Connected components under *rooted* NNI via a one-clade deletion index."""
    signatures = defaultdict(list)
    for t in winners:
        interior = frozenset(m for m, a, b in productions(t) if m != t[0])
        for m in interior:
            signatures[interior-{m}].append(t)
    graph = {t:set() for t in winners}
    for triple in signatures.values():
        for u, v in combinations(triple, 2):
            graph[u].add(v)
            graph[v].add(u)
    remaining = set(graph)
    result = []
    while remaining:
        active = [min(remaining)]
        comp = set()
        while active:
            v = active.pop()
            if v not in comp:
                comp.add(v)
                active.extend(graph[v]-comp)
        result.append(frozenset(comp))
        remaining -= comp
    return result


def pooled(winners):
    """Admit each unordered pair wherever its parent set occurs."""
    rules = set().union(*(productions(t) for t in winners))
    total = Counter()
    for m, a, b in sorted(rules):
        total[m] += (total[a] or 1)*(total[b] or 1)
    return total[max(total)]


def ids(bits):
    while bits:
        low = bits & -bits
        yield (low.bit_length() >> 3)-1
        bits ^= low


class World:
    def __init__(self, n):
        self.n = n
        self.trees = all_named(n)
        self.count = len(self.trees)
        self.index = {t:i for i,t in enumerate(self.trees)}
        check(len(self.index) == self.count == trees(n), "universe")
        self.roots = (1 << n)-1
        self.clades = [tuple(k for k,a,b in productions(t) if k != self.roots) for t in self.trees]
        self.rules = [productions(t) for t in self.trees]
        self.flags = [128 << (8*i) for i in range(self.count)]
        self.hi = sum(self.flags)
        self.ones = self.hi >> 7
        self.adj = [tuple(sorted(self.index[v] for v in nn(t))) for t in self.trees]
        check(all(len(s) == len(set(s)) == 2*(n-2) for s in self.adj), "wrong NNI degree")
        self.near = [sum(self.flags[j] for j in js) for js in self.adj]
        self.opposite = list(zip(*self.adj, strict=True))
        self.vector = {}
        self.structure = lru_cache(maxsize=16384 if n <= 6 else 512)(self.classify)

    def close(self):
        self.structure.cache_clear()
        self.structure = None

    def single(self, col):
        """One unit-weight site, against all named topologies."""
        @cache
        def visit(t):
            if len(t) == 1:
                return 1 << col[t[0].bit_length()], 0
            x, a = visit(t[1])
            y, b = visit(t[2])
            return (x & y) or (x | y), a+b+int(not x & y)
        result = bytes(c+int(not m & (1 << col[0])) for m,c in map(visit, self.trees))
        visit.cache_clear()
        return result

    def vectors(self, col):
        if col not in self.vector:
            data = self.single(col)
            check(min(data) == len(set(col))-1, "wrong single-site minimum")
            self.vector[col] = (int.from_bytes(data, "little"),
                                *(int.from_bytes(bytes(data[k] for k in row), "little")
                                  for row in self.opposite))
        return self.vector[col]

    def search(self, entries):
        check(len(entries)*self.n < 127, "byte overflow")
        total = sum(v[0] for v in entries)
        minimum = min(total.to_bytes(self.count, "little"))
        # High bits mark exactly the minima and every nonminimum whose
        # entire neighborhood is strictly more expensive.
        good = self.hi & (self.hi+self.ones*minimum-total)
        sink = self.hi ^ good
        delta = self.hi-self.ones-total
        for slot in range(1, len(self.opposite)+1):
            sink &= delta+sum(v[slot] for v in entries)
            if not sink:
                break
        return minimum, good, sink

    def parts(self, mask):
        result = []
        while mask:
            group = wave = mask & -mask
            mask ^= wave
            while wave and mask:
                nxt = 0
                for j in ids(wave):
                    nxt |= self.near[j]
                wave = nxt & mask
                group |= wave
                mask ^= wave
            result.append(group)
        return result

    def combine(self, group):
        table = defaultdict(set)
        for k in ids(group):
            for m, a, b in self.rules[k]:
                table[m].add((a,b))
        scores = {1 << i:1 for i in range(self.n)}
        for m in sorted(table):
            scores[m] = sum(scores[a]*scores[b] for a,b in table[m])
        return table, scores[self.roots]

    def pair_hole(self, group, table):
        """Any pooled loser all of whose pairs of clades/rules co-occur?"""
        seen, allowed = set(), set()
        for i in ids(group):
            for line, target in ((self.clades[i], seen), (self.rules[i], allowed)):
                target.update(combinations(sorted(line), 2))

        @cache
        def visit(m):
            if m not in table:
                return ((m,),)
            return tuple(pair(x, y) for a,b in table[m] for x in visit(a) for y in visit(b))

        hole = stronger = False
        for tree in visit(self.roots):
            i = self.index[tree]
            if self.flags[i] & group:
                continue
            if all(p in seen for p in combinations(sorted(self.clades[i]), 2)):
                hole = True
                if all(p in allowed for p in combinations(sorted(self.rules[i]), 2)):
                    stronger = True
                    break
        visit.cache_clear()
        return hole, stronger

    def classify(self, good):
        count = good.bit_count()
        if count == 1:
            return 1, 1, 1, 1, ()
        if count == self.count:
            return 1, count, count, count, ()
        parts = self.parts(good)
        count_by = [p.bit_count() for p in parts]
        table, mixed = self.combine(good)
        clades = {1 << i:1 for i in range(self.n)}
        for m in sorted(table):
            clades[m] = sum(clades.get(a, 0)*clades.get(b, 0) for a,b in split(m))
        hints = clades[self.roots]
        check(count <= mixed <= hints <= self.count, "inconsistent closure")
        events = []
        if hints > count:
            events.append("clades")
        if len(parts) > 1:
            events.append("islands")
            if max(count_by) == 1:
                events.append("separate")
        if mixed > count:
            events.append("pooled")
            if len(parts) > 1:
                events.append("combined")
                if any(c > 1 and self.combine(p)[1] > c for p,c in zip(parts, count_by)):
                    events.append("island_pool")
            else:
                events.append("connected_pool")
            if self.n >= 5:
                hole, stronger = self.pair_hole(good, table)
                if hole:
                    events.append("pairs")
                if stronger:
                    events.append("two_rules")
        return len(parts), max(count_by), hints, mixed, tuple(events)

    def analyse(self, entries):
        minimum, best, sinks = self.search(entries)
        k = best.bit_count()
        components, largest, hints, mixed, flags = self.structure(best)
        events = set(flags)
        if k > 1:
            events.add("tie")
        if sinks:
            events.add("strict_trap")
            if k == 1:
                events.add("unique_trap")
        return minimum, best, sinks, components, largest, hints, mixed, events

    def from_rows(self, rows):
        check(len(rows) == self.n+1 and len(rows[0]) > 0, "missing names or columns")
        return self.analyse([self.vectors(c) for c in columns(rows)])
