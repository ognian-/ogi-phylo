"""Coherent DNA messages over endpoint-compatible partitions with full UA costs."""

from collections import Counter, defaultdict
from functools import cache
from time import process_time_ns

import numpy as np

from cursors_rights_bridge import arc
from cursors_rights_relax import collapse
from preserve_signal_delta import Delta
from preserve_signal_quotient import language
from repairs_rights import require
from turns_rights_chart import keep

SETUPS = ((2, True), (2, False), (1, True), (8, True))


def lifted(m):
    return np.minimum(m, m.min(axis=-1, keepdims=True) + 1)


class DNA:
    def __init__(self, x):
        self.tips = {k: 1 << i for i, k in enumerate(sorted(x["leaves"]))}
        alignment = [x["reference"], *(x["leaves"][v] for v in self.tips)]
        patterns = Counter(zip(*alignment, strict=True))
        self.alleles = max(len(set(f)) for f in patterns)
        self.weights = np.array(list(patterns.values()), np.int64)
        observations = np.array(
            [[b"ACGT".index(ord(v)) for v in p] for p in patterns], np.int32
        )
        mismatch = (observations.T[..., None] != np.arange(4)[None, None, :]).astype(
            np.int32
        )
        self.root = mismatch[0] * (1 << 24)
        self.zero = np.zeros_like(self.root)
        self.leaves = dict(zip(self.tips.values(), mismatch[1:], strict=True))

    def price(self, m):
        return int(m.min(axis=1) @ self.weights)

    def verify(self, edges, baseline):
        """Independent small-language audit uses a four-base Sankoff traceback."""

        @cache
        def exact(t):
            if isinstance(t, int):
                return self.leaves[t]
            values = sum(exact(u) for u in t)
            return np.minimum.reduce(
                [np.roll(values, i, axis=1) + int(i != 0) for i in range(4)]
            )

        def rate(e):
            if Delta(e, e).total > 100000:
                return None, None
            names = language(e)
            return len(names), min(self.price(exact(t) + self.root) for t in names)

        actual, original = rate(edges)
        require(original in (None, baseline), "physical minimum")
        size, best = rate(collapse(edges))
        return {"actual": actual, "collapsed": size, "exact": best}


class Envelope:
    """One shared inside-outside pass for all the coherent candidate beams."""

    def __init__(self, dna, edges):
        self.dna = dna
        self.slots = defaultdict(lambda: defaultdict(set))
        parents = defaultdict(set)
        for e in edges:
            u, k, v = arc(e)
            self.slots[u][k].add(v)
            parents[v].add((u, k))
        self.order = sorted(
            [u for u in self.slots if u is not None],
            key=lambda t: (sum(t).bit_count(), t),
        ) + [None]
        inside = dna.leaves.copy()
        self.sums = {}
        self.last = {}
        for u in self.order:
            for k, options in self.slots[u].items():
                self.last[u, k] = np.minimum.reduce([inside[v] for v in options])
            self.sums[u] = sum(self.last[u, k] for k in self.slots[u])
            inside[u] = lifted(self.sums[u]) if u is not None else self.sums[u]
        self.relaxed = dna.price(inside[None] + dna.root)
        self.outside = {None: dna.root}
        for u in reversed(self.order[:-1]):
            self.outside[u] = lifted(
                np.minimum.reduce(
                    [
                        self.outside[p] + self.sums[p] - self.last[p, k]
                        for p, k in parents[u]
                    ]
                )
            )

    def scan(self, width, context):
        require(width >= 1, "width")
        start = process_time_ns()
        pool = {k: [(k, v)] for k, v in self.dna.leaves.items()}
        count = 0

        def trim(rows, complement):
            nonlocal count
            count += len(rows)
            if len(rows) == 1:
                return rows
            prices = (np.stack([v for _, v in rows]) + complement).min(
                axis=2
            ) @ self.dna.weights
            return keep(prices, rows, width)

        for u in self.order:
            cond = self.outside[u] if u is None or context else self.dna.zero
            bank = [((), self.dna.zero)]
            future = self.sums[u]
            for k in sorted(self.slots[u]):
                rows = [p for v in sorted(self.slots[u][k], key=repr) for p in pool[v]]
                if len(rows) > width:
                    rows = trim(rows, cond + self.sums[u] - self.last[u, k])
                future = future - self.last[u, k]
                bank = trim(
                    [((*t, v), m + x) for t, m in bank for v, x in rows], cond + future
                )
            if u is None:
                shape, matrix = bank[0]
                cost = self.dna.price(matrix + self.dna.root)
                require(len(shape) == 1 and cost >= self.relaxed, "traceback")
                return (
                    shape[0],
                    {
                        "width": width,
                        "context": int(context),
                        "columns": len(self.dna.weights),
                        "alleles": self.dna.alleles,
                        "proposals": count,
                        "sitewise": self.relaxed,
                        "price": cost,
                    },
                    process_time_ns() - start,
                )
            pool[u] = [(t, lifted(v)) for t, v in bank]
        raise ValueError("absent universal ancestor")
