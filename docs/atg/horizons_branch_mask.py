"""Charge a premise only for the paths needed to cover its separation obligations."""

import itertools
from argparse import ArgumentParser
from collections import Counter
from functools import lru_cache
from pathlib import Path

from construct_records import encode, require
from reach_records import columns, data
from stitches_branch import read


class Trace:
    """A union forest retaining an OR of all premises used along each parent edge."""

    def __init__(self, n):
        self.parent = list(range(n))
        self.why = [0] * n
        self.size = [1] * n

    def root(self, v):
        b = 0
        while self.parent[v] != v:
            b |= self.why[v]
            v = self.parent[v]
        return v, b

    def connect(self, i, j, b):
        u, cu = self.root(i)
        v, cv = self.root(j)
        if u == v:
            return
        if self.size[u] > self.size[v]:
            u, v = v, u
        self.size[v] += self.size[u]
        self.parent[u] = v
        self.why[u] = b | cu | cv

    def reason(self, i, j):
        u, cu = self.root(i)
        v, cv = self.root(j)
        return cu | cv if u == v else None


def ownership(raw, paths, sets, order=None):
    """Dependency masks. For each path pair choose the shorter directional proof."""
    T = len(raw[0])
    owners = {}
    if order is None:
        order = range(len(sets))
    for k in order:
        owners_k = {}
        pairs = []
        for i, word in enumerate(zip(*(raw[s] for s in sets[k]), strict=True)):
            j = owners_k.setdefault(word, i)
            if j != i:
                pairs.append((j, i))
        bit = 1 << k
        for s in sets[k]:
            if s not in owners:
                owners[s] = Trace(T)
            ds = owners[s]
            for a, b in pairs:
                ds.connect(a, b, bit)
    avoid = []
    for a, b in paths:
        joined = Trace(T)
        for s, ds in owners.items():
            w = ds.reason(a, b)
            if w is None:
                continue
            val = raw[s][a]
            for t, code in enumerate(raw[s]):
                if code != val:
                    u, why = ds.root(t)
                    if u != t:
                        joined.connect(t, u, w | why)
        avoid.append(joined)
    parts = []
    for i, j in itertools.combinations(range(len(paths)), 2):
        a, b = avoid[i].reason(*paths[j]), avoid[j].reason(*paths[i])
        used = [k for k in (a, b) if k is not None]
        require(used, "unproved path pair")
        parts.append((i, j, min(used, key=int.bit_count)))
    return parts


def covers(n, claims, count):
    edges = [[] for _ in range(count)]
    for i, j, m in claims:
        while m:
            v = m & -m
            edges[v.bit_length() - 1].append((1 << i) | (1 << j))
            m -= v
    return [cover(tuple(e)) for e in edges]


@lru_cache(maxsize=16384)
def cover(edges):
    """Minimum vertex cover, exact by splitting on a single edge."""
    if not edges:
        return 0
    e = edges[0]
    u = e & -e
    v = e - u
    return min(
        (q | cover(tuple(x for x in edges if not x & q)) for q in (u, v)),
        key=lambda m: (m.bit_count(), m),
    )


def weights(file):
    costs = {}
    ids = {}
    with file.open() as stream:
        for line in stream:
            if line.startswith("topology_certify_weight_row "):
                d = dict(pair.split("=") for pair in line.split()[2:])
                if d["kind"] == "0" and d["denominator"] == "1":
                    j = int(d["ordinal"])
                    costs[j] = int(d["numerator"]), int(d["count"])
                    ids[j] = []
            if line.startswith("topology_certify_weight_site "):
                d = dict(pair.split("=") for pair in line.split()[2:])
                j = int(d["row"])
                if j in ids:
                    if int(d["numerator"]) == int(d["denominator"]) > 0:
                        ids[j].append(int(d["site"]) - 1)
                    else:
                        del ids[j]
    return {
        j: (tuple(a), costs[j][0])
        for j, a in ids.items()
        if len(a) == costs[j][1] and a == sorted(set(a)) and 2 <= len(a) <= 32
    }


def price(raw, table, r, masks=None):
    paths = r["paths"]
    site = r["site"]
    size = len(paths)
    need = size - len(set(raw[site])) + 1
    require(
        need >= 1
        and size <= 64
        and len({j for pair in paths for j in pair}) == 2 * size
        and all(raw[site][u] != raw[site][v] for u, v in paths),
        "paths",
    )
    premises = [table[j] for j in r["supports"]] + [((j,), 0) for j in r["single"]]
    if masks is None:
        masks = [(1 << size) - 1] * len(premises)
    cost = Counter({site: 1})
    rhs = need
    for (a, b), m in zip(premises, masks, strict=True):
        require(0 <= m < 1 << size, "path mask")
        k = min(m.bit_count(), need)
        rhs += k * b
        for j in a:
            cost[j] += k
    return [[j, v] for j, v in sorted(cost.items()) if v], rhs, need


def masked(raw, table, r):
    base, debit, need = price(raw, table, r)
    require(base == r["terms"] and debit == r["rhs"], "unmatched parent price")
    sets = [table[j][0] for j in r["supports"]] + [(j,) for j in r["single"]]
    claims = ownership(raw, r["paths"], sets)
    masks = covers(len(r["paths"]), claims, len(sets))
    powers = [m for m in masks if m]
    size = len(r["supports"])
    new = {
        **r,
        "masks": powers,
        "supports": [s for j, s in enumerate(r["supports"]) if masks[j]],
        "single": [s for j, s in enumerate(r["single"], size) if masks[j]],
    }
    for i, j, m in claims:
        for t in range(len(masks)):
            require(
                not (m >> t) & 1 or masks[t] & ((1 << i) | (1 << j)),
                "uncovered dependency",
            )
    new["terms"], new["rhs"], _ = price(raw, table, new, powers)
    return new, need


def wire(r):
    labels = [(0, j) for j in r["supports"]] + [(1, j + 1) for j in r["single"]]
    paths = [(2 + u, v) for u, v in r["paths"]]
    masks = [(0, m) for m in r["masks"]]
    terms = ",".join(f"{a}:{b}" for a, b in labels + paths + masks)
    return f"kind=p index={r['site'] + 1} n=0 d=1 terms={terms}"


def run(a):
    table = weights(a.receipt / "proof.txt")
    raw = columns(*data(a.receipt / "source.pb"))
    inputs = read(a.menu)
    res = []
    dist = Counter()
    for i, p in enumerate(inputs):
        q, need = masked(raw, table, p)
        res.append(q)
        dist.update(min(m.bit_count(), need) for m in q["masks"])
        print(i, need, len(q["masks"]), p["rhs"], q["rhs"], flush=True)
    a.out.with_suffix(".json").write_bytes(encode(res))
    a.out.with_suffix(".txt").write_text(
        "".join(
            f"topology_certify_hybrid S ordinal={i + a.ordinal} " + wire(r) + "\n"
            for i, r in enumerate(res)
        )
    )
    print(dist)


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    for k in ("receipt", "menu", "out"):
        cli.add_argument(k, type=Path)
    cli.add_argument("--ordinal", type=int, default=4950)
    run(cli.parse_args())
