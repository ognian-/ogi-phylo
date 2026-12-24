"""An offline checker with no scheduler imports.

Enumerate by leaf insertion. Use four independent state bitsets rather than
packed nibbles. Index named clades and rules for independent intersections
with an arbitrary committed chart or partial domain.
"""
from collections import defaultdict
from functools import lru_cache

from optimal import check
from u29_region import N, pair, productions


def insert(t, leaf):
    yield pair(t, leaf)
    if len(t) == 3:
        for i in (1, 2):
            for subtree in insert(t[i], leaf):
                yield pair(subtree, t[3-i])


def catalogue(n):
    if n == 1:
        yield (1,)
        return
    for t in catalogue(n-1):
        yield from insert(t, (1 << (n-1),))


def bitset(ids, length):
    data = bytearray((length+7)//8)
    for i in ids:
        data[i//8] |= 1 << (i % 8)
    return int.from_bytes(data, "little")


def first(x):
    return (x & -x).bit_length()-1


class Universe:
    def __init__(self):
        self.trees = list(catalogue(N))
        self.n = len(self.trees)
        check(self.n == len(set(self.trees)) == 135135, "repeated or missing resolution")
        self.all = (1 << self.n)-1
        ids = defaultdict(list)
        for j, t in enumerate(self.trees):
            for rule in productions(t):
                ids[rule].append(j)
        self.rules = {k: bitset(x, self.n) for k, x in ids.items()}
        self.nodes = defaultdict(int)
        for k, x in self.rules.items():
            self.nodes[k[0]] |= x

    def domain(self, t):
        keep = self.all
        for rule in productions(t):
            keep &= self.rules[rule]
        return keep

    def grammar(self, rules):
        accepts = defaultdict(int)
        for rule in rules:
            accepts[rule[0]] |= self.rules[rule]
        missing = 0
        for m, occurrences in self.nodes.items():
            missing |= occurrences ^ accepts[m]
        return self.all ^ missing


class Oracle:
    def __init__(self, u, r):
        self.u = u
        width = len(r.columns)
        active = (1 << width)-1
        profiles = {}
        for j in range(N+1):
            profiles[0 if not j else 1 << (j-1)] = (
                tuple(sum(1 << i for i, col in enumerate(r.columns) if col[j] & (1 << z))
                      for z in range(4)), 0)

        def merge(x, y):
            a, b = x[0], y[0]
            m, n, p, q = (a[0] & b[0], a[1] & b[1], a[2] & b[2], a[3] & b[3])
            add = active ^ (m | n | p | q)
            return ((m | ((a[0] | b[0]) & add), n | ((a[1] | b[1]) & add),
                     p | ((a[2] | b[2]) & add), q | ((a[3] | b[3]) & add)),
                    add.bit_count()+x[1]+y[1])

        @lru_cache(maxsize=16384)
        def price(t):
            if len(t) == 1:
                return profiles[t[0]]
            return merge(price(t[1]), price(t[2]))

        by_score = defaultdict(list)
        for j, (_, a, b) in enumerate(u.trees):
            value = merge(merge(price(a), price(b)), profiles[0])[1]+r.offset
            by_score[value].append(j)
        price.cache_clear()
        self.by_score = {k: bitset(x, u.n) for k, x in by_score.items()}
        self.best = min(self.by_score)
        self.count = len(by_score[self.best])
        check(r.full(u.trees[first(self.by_score[self.best])]) == self.best, "exterior score")
        self.scanned = set()

    def audit(self, w):
        y = w.read()
        u = self.u
        eligible, strict = 0, 0
        for k, xs in self.by_score.items():
            if k <= y.score:
                eligible |= xs
            if k < y.score:
                strict |= xs
        check(y.lower <= self.best <= y.score and y.upper >= eligible.bit_count()
              and y.strict >= strict.bit_count(), "invalid domain result")
        c = w.chart
        accepted = u.grammar(c.active)
        check(accepted and min(k for k, x in self.by_score.items() if accepted & x) == c.score,
              "wrong grammar minimum")
        winners = accepted & self.by_score[c.score]
        check(winners.bit_count() == c.count and winners & u.domain(c.donor), "wrong grammar winners")
        reported = winners if c.score == y.score else 0
        for b in w.boards.values():
            if b.score == y.score:
                for t in b.trees:
                    mask = u.domain(t)
                    check(mask.bit_count() == 1 and mask & self.by_score[y.score], "unverified proposal")
                    reported |= mask
        check(reported.bit_count() == y.known, "named intersection mismatch")
        if y.known == y.upper:
            check(y.score == self.best and y.known == self.count, "false completion")
        # At a given proof version all schedules have the identical ordered
        # prefix. Inspect every surviving domain once, including its volume.
        for lb, neg, t in w.proof.queue:
            if (t, lb, neg) in self.scanned:
                continue
            self.scanned.add((t, lb, neg))
            group = u.domain(t)
            check(group.bit_count() == -neg and not any(group & x for k, x in self.by_score.items() if k < lb),
                  "invalid live proof domain")
