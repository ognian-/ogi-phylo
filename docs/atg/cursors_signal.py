"""Finite operators on physical productions with a shared four-state Fitch cache."""

import heapq
from collections import defaultdict
from functools import cache

from directed_oracle import native, parse_tree
from frontier_actions import require

BASE = "atg-alternatives.IorJGfXi"


def join(x, y, full):
    z = (x[0] & y[0], x[1] & y[1], x[2] & y[2], x[3] & y[3])
    clash = full ^ (z[0] | z[1] | z[2] | z[3])
    if not clash:
        return z, 0
    return tuple(
        c | ((a | b) & clash) for a, b, c in zip(x, y, z, strict=True)
    ), clash.bit_count()


def gains(a, b, c, d):
    """Difference of savings relative to a four-way star, at every column."""
    ab = ac = ad = bc = bd = cd = triple = 0
    for w, x, y, z in zip(a, b, c, d, strict=True):
        wx = w & x
        yz = y & z
        triple |= (wx & (y | z)) | (yz & (w | x))
        ab |= wx
        cd |= yz
        ac |= w & y
        ad |= w & z
        bc |= x & y
        bd |= x & z
    cost = (ab & cd & ~triple).bit_count()
    return (ac & bd & ~triple).bit_count() - cost, (
        ad & bc & ~triple
    ).bit_count() - cost


def masks(dna, active):
    planes = [0] * 4
    for i, base in enumerate(dna):
        if i in active:
            planes[b"ACGT".index(base)] |= 1 << active[i]
    return tuple(planes)


class Forest:
    def __init__(self, path, fan=False):
        self.path = path
        self.graph = native(path / "source.pb")
        self.raw = native(path / "witness.pb")
        self.obs, ch, ua, self.literal, _ = parse_tree(self.raw, literal=True)
        self.names = sorted(self.obs)
        self.tips = {name: i for i, name in enumerate(self.names)}
        sites = sorted({k - 1 for values in self.obs.values() for k, _ in values})
        self.active = {k: i for i, k in enumerate(sites)}
        self.full = (1 << len(sites)) - 1
        self.reference = self.raw.reference
        self.ref = masks(self.reference, self.active)
        self.n = len(self.names)
        self.tax = [1 << i for i in range(self.n)]
        self.order = [(1, i) for i in range(self.n)]
        self.children = [None] * self.n
        self.profiles = []
        self.inside = []
        for name in self.names:
            p = list(self.ref)
            for k, base in self.obs[name]:
                flag = 1 << self.active[k - 1]
                p[b"ACGT".index(self.reference[k - 1])] &= ~flag
                p[base.bit_length() - 1] |= flag
            self.profiles.append(tuple(p))
            self.inside.append(0)
        self.intern = {}
        self.hits = 0
        self.audits = {}
        self.root = ch[ua][0]
        self.ch = ch
        self.witness = self.original(fan)
        self.start = self.score(self.witness)
        self.witness_clades = {
            self.tax[u] for u in self.nodes(self.witness) if u >= self.n
        }
        groups = defaultdict(lambda: defaultdict(list))
        incoming = set()
        for u, k, v, changes in self.graph.edges:
            groups[u][k].append((len(changes), v))
            incoming.add(v)
        self.groups = groups
        (self.ua,) = set(self.graph.names) - incoming
        require(self.start <= self.literal, "refinement increased price")
        self.value = cache(self._value)

    def combine(self, a, b):
        if self.order[a][1] > self.order[b][1]:
            a, b = b, a
        node = self.intern.get((a, b))
        if node is not None:
            self.hits += 1
            return node
        require(not self.tax[a] & self.tax[b], "crossing physical children")
        node = len(self.children)
        self.children.append((a, b))
        self.intern[a, b] = node
        self.tax.append(self.tax[a] | self.tax[b])
        self.order.append((self.order[a][0] + self.order[b][0], self.order[a][1]))
        self.profiles.append(None)
        self.inside.append(None)
        return node

    def msg(self, t):
        if self.profiles[t] is None:
            a, b = self.children[t]
            profile, cost = join(self.msg(a), self.msg(b), self.full)
            self.profiles[t] = profile
            self.inside[t] = self.inside[a] + self.inside[b] + cost
        return self.profiles[t]

    def score(self, t):
        return (
            self.inside[t] + join(self.ref, self.profiles[t], self.full)[1]
            if self.profiles[t] is not None
            else self._price(t)
        )

    def _price(self, t):
        edge = join(self.ref, self.msg(t), self.full)[1]
        return self.inside[t] + edge

    def nodes(self, t):
        yield t
        if t >= self.n:
            for c in self.children[t]:
                yield from self.nodes(c)

    def resolve(self, items, fan=False):
        if fan:
            items = sorted(items, key=self.order.__getitem__)
        while len(items) > 1:
            items = [self.combine(a, b) for a, b in zip(items[::2], items[1::2])] + (
                items[-1:] if len(items) % 2 else []
            )
        return items[0]

    def original(self, fan=False):
        def visit(u):
            if not self.ch[u]:
                return self.tips[self.raw.names[u]]
            return self.resolve([visit(v) for v in self.ch[u]], fan)

        return visit(self.root)

    def _value(self, t):
        if t < self.n:
            return 0
        return int(self.tax[t] not in self.witness_clades) + sum(
            self.value(c) for c in self.children[t]
        )

    def display(self, t):
        if t < self.n:
            return self.names[t].decode()
        return tuple(self.display(c) for c in self.children[t])

    def positions(self, t):
        """For each grandchild pair store children, outside and unchanged sibling path."""

        def visit(u, out, trail):
            if u < self.n:
                return
            pair = sorted(self.children[u], key=self.order.__getitem__)
            for p, c in (pair, pair[::-1]):
                if p < self.n:
                    continue
                a, b = sorted(self.children[p], key=self.order.__getitem__)
                yield a, b, c, out, trail, u
                outside, _ = join(out, self.msg(c), self.full)
                yield from visit(p, outside, (*trail, c))

        yield from visit(t, self.ref, ())

    def swap(self, record, side):
        a, b, c, _, trail, _ = record
        if side:
            a, b = b, a
        u = self.combine(self.combine(a, c), b)
        for sib in reversed(trail):
            u = self.combine(u, sib)
        return u


def cross(a, b, key, cap, merge):
    """K least pairs from two sorted lists with monotone additive key."""
    pool = [(key(x, b[0]), i, 0) for i, x in enumerate(a)]
    heapq.heapify(pool)
    result = []
    while pool and len(result) < cap:
        _, i, j = heapq.heappop(pool)
        result.append(merge(a[i], b[j]))
        if j + 1 < len(b):
            heapq.heappush(pool, (key(a[i], b[j + 1]), i, j + 1))
    return result


def catalogue(g, rule, cap, fan=False, unique=False):
    """Rank physical paths, retaining repeated physical choices and node pointers."""

    def weight(p):
        return (p[0], p[1]) if rule == "assigned" else (p[1], p[0])

    def pair_key(a, b):
        return weight((a[0] + b[0], a[1] + b[1]))

    def merge(a, b):
        t = g.combine(a[2], b[2])
        return a[0] + b[0], a[1] + b[1] + int(g.tax[t] not in g.witness_clades), t

    @cache
    def visit(u):
        if not g.groups[u]:
            return [(0, 0, g.tips[g.graph.names[u]])]
        slots = []
        for k in sorted(g.groups[u]):
            rows = []
            for charge, v in g.groups[u][k]:
                rows.extend((charge + cost, dist, t) for cost, dist, t in visit(v))
                if rule == "prefix" and len(rows) >= cap:
                    break
            if rule != "prefix":
                rows.sort(key=weight)
            if unique:
                keep = {}
                for row in rows:
                    keep.setdefault(row[2], row)
                rows = list(keep.values())
            group = rows[:cap]
            require(len({g.tax[r[2]] for r in group}) == 1, "changing slot clade")
            slots.append(group)
        if fan:
            slots.sort(key=lambda q: g.order[q[0][2]])
        while len(slots) > 1:
            new = []
            for a, b in zip(slots[::2], slots[1::2]):
                if rule == "prefix":
                    new.append(
                        [
                            merge(a[i // len(b)], b[i % len(b)])
                            for i in range(min(cap, len(a) * len(b)))
                        ]
                    )
                else:
                    new.append(cross(a, b, pair_key, cap, merge))
            slots = new + (slots[-1:] if len(slots) % 2 else [])
        return slots[0]

    result = visit(g.ua)
    if rule != "prefix":
        require(result == sorted(result, key=weight), "unsorted")
    require(all(g.value(t) == dist for _, dist, t in result), "wrong distance")
    return result


def cuts(g, cap):
    """Trace the nearest physical realization, change exactly one outgoing choice."""

    @cache
    def visit(u):
        if not g.groups[u]:
            return 0, g.tips[g.graph.names[u]], ()
        slots = []
        for k in sorted(g.groups[u]):
            choices = []
            for charge, v in g.groups[u][k]:
                cost, child, _ = visit(v)
                choices.append((g.value(child), cost + charge, child, v))
            choices.sort()
            slots.append(choices)
        return (
            sum(opts[0][1] for opts in slots),
            g.resolve([opts[0][2] for opts in slots]),
            slots,
        )

    _, anchor, _ = visit(g.ua)
    require(
        g.value(anchor) == catalogue(g, "near", 1)[0][1], "inconsistent nearest source"
    )

    @cache
    def perturb(u):
        price, _, groups = visit(u)
        variants = []
        for i, options in enumerate(groups):
            _, old, _, chosen = options[0]
            alternatives = [(cost, node) for _, cost, node, _ in options[1:]]
            offered = next(charge for charge, v in g.groups[u][i] if v == chosen)
            alternatives.extend(
                (offered + cost, node) for cost, node in perturb(chosen)
            )
            for cost, node in alternatives:
                parts = [opts[0][2] for opts in groups]
                parts[i] = node
                variants.append((price - old + cost, g.resolve(parts)))
        return variants

    proposals = [(price, g.value(t), t) for price, t in perturb(g.ua)]
    return sorted(proposals)[:cap]
