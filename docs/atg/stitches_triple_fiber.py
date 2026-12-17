"""Look for incompatible choices of the sole repeated center genotype."""

import argparse
import json
from collections import Counter
from pathlib import Path

import numpy as np
from repairs_triple_data import Bank
from repairs_triple_scan import bits
from stitches_triple_fan import low


def compatible(labels, i, arms):
    common = -1
    for _, _, m, _, _ in arms:
        common &= m
    if not common:
        return False
    for x in low(common):
        ids = np.flatnonzero(labels[i] == x)
        parent = list(range(len(ids)))

        def root(v, parent=parent):
            while parent[v] != v:
                parent[v] = parent[parent[v]]
                v = parent[v]
            return v

        obligations = []
        for j, r, _, core, _ in arms:
            known = {}
            for v, word in enumerate(labels[j, ids].tolist()):
                if word in known:
                    parent[root(v)] = root(known[word])
                else:
                    known[word] = v
            ties = [v for u, v in known.items() if core >> u & 1]
            obligations.append(ties)
        if all(len({root(v) for v in group}) > 1 for group in obligations):
            return True
    return False


def chart(d):
    q = d["q"]
    edges, cores = d["edges"], d["witnesses"]
    out = [[] for _ in q]
    for (i, j, r), (u, v) in zip(edges.tolist(), cores, strict=True):
        for x, y, g, h in [(i, j, u, v), (j, i, v, u)]:
            active = bits(((q[x] == 1) & (q[y] == r - 1))[None, :])[0]
            if active:
                out[x].append(
                    (
                        y,
                        r,
                        int.from_bytes(g, "little"),
                        int.from_bytes(h, "little"),
                        active,
                    )
                )
    return out


def signatures(arms):
    parts = {}
    for k, item in enumerate(arms):
        live = item[-1]
        new = {}
        for mask, key in parts.items():
            shared = mask & live
            if shared:
                new[shared] = key + [k]
            if mask & ~live:
                new[mask & ~live] = key
            live &= ~mask
        if live:
            new[live] = [k]
        parts = new
    for mask, key in parts.items():
        yield mask, [arms[k] for k in key]


def stable(args):
    b = Bank(args.base)
    d = np.load(args.fan)
    adj = chart(d)
    zero = 0
    novel = 0
    counters = Counter()
    offers = {}
    for i, neighbors in enumerate(adj):
        if len(neighbors) < 2:
            continue
        for live, arms in signatures(neighbors):
            if len(arms) < 2:
                continue
            counters["tests"] += 1
            if compatible(b.labels, i, arms):
                continue
            counters["blocked"] += 1
            zero |= live
            if not any(r == 1 for j, r, c, v, mask in arms):
                continue
            if not live & ~novel and len(offers) > 2000:
                continue
            novel |= live
            arms.sort(key=lambda t: (t[1], t[0]))
            for k in reversed(range(1, len(arms))):
                candidate = arms[:k] + arms[k + 1 :]
                if not compatible(b.labels, i, candidate):
                    arms = candidate
            counters["arity", len(arms)] += 1
            k = tuple([i] + [row[0] for row in arms])
            offers[k] = [row[1] for row in arms]
        if i % 5000 == 0:
            print(
                i,
                counters,
                "all",
                zero.bit_count(),
                "anchored",
                novel.bit_count(),
                flush=True,
            )
    print(
        "final",
        counters,
        "all",
        zero.bit_count(),
        "anchored",
        novel.bit_count(),
        "rows",
        len(offers),
        flush=True,
    )
    args.out.write_text(json.dumps([[list(k), v] for k, v in offers.items()]))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("base", type=Path)
    cli.add_argument("fan", type=Path)
    cli.add_argument("out", type=Path)
    stable(cli.parse_args())
