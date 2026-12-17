"""Soft unresolved stars and paid laminar refinements."""

import json
from argparse import ArgumentParser
from pathlib import Path

import numpy as np


class NonLaminar(ValueError):
    pass


def hierarchy(masks, n):
    full = (1 << n) - 2
    tree = {full: []}
    up = [full] * n
    for m in sorted(set(masks), key=lambda t: (-t.bit_count(), t)):
        if m == full or m.bit_count() < 2:
            continue
        p = up[(m & -m).bit_length() - 1]
        tree[p].append(m)
        tree[m] = []
        x = m
        while x:
            t = (x & -x).bit_length() - 1
            if up[t] != p:
                raise NonLaminar("non-laminar")
            up[t] = m
            x &= x - 1
    for i in range(1, n):
        tree[up[i]].append(1 << i)
    return dict(reversed(list(tree.items())))


def soft(tree, raw):
    columns = raw.shape[0]
    table = {
        1 << i: np.not_equal(raw[:, i, None], np.arange(4)[None, :]).astype(np.int16)
        for i in range(1, raw.shape[1])
    }
    for v, ch in tree.items():
        C = [table[i] for i in ch]
        if len(C) == 2:
            D = C[0] + C[1]
        else:
            D = np.full((columns, 4), 999, dtype=np.int16)
            for k in range(1, 16):
                sub = [i for i in range(4) if (k >> i) & 1]
                vec = (
                    sum(np.minimum.reduce([t[:, i] for i in sub]) for t in C)
                    + len(sub)
                    - 1
                )
                for i in sub:
                    D[:, i] = np.minimum(D[:, i], vec)
        table[v] = np.minimum(D, D.min(1)[:, None] + 1)
    return table[v][np.arange(columns), raw[:, 0]], table


def greedy(tree, raw):
    n = raw.shape[1]
    states = {1 << i: (1 << raw[:, i]) for i in range(1, n)}
    paid = np.zeros(raw.shape[0], int)
    joins = {}
    for v, ch in tree.items():
        c = list(ch)
        while len(c) > 1:
            i, j = min(
                ((i, j) for i, x in enumerate(c) for j in range(i)),
                key=lambda t: int(np.count_nonzero(states[c[t[0]]] ^ states[c[t[1]]])),
            )
            a = c.pop(i)
            b = c.pop(j)
            un = states[a] | states[b]
            shared = states[a] & states[b]
            paid += shared == 0
            states[a | b] = np.where(shared, shared, un)
            joins[a | b] = [a, b]
            c.append(a | b)
        assert c == [v]
    paid += (states[v] & (1 << raw[:, 0])) == 0
    return paid, joins


def pilot(root, idx):
    values = np.loadtxt(root / f"{idx}.in", dtype=int)
    raw = values[:, -298:]
    caps = values[:, 0]
    M = json.loads((root / f"{idx}.menus.json").read_text())
    fixed = {
        a
        for f in M.values()
        for a in set.intersection(*map(set, f))
        if a.bit_count() > 1
    }
    S = json.loads((root / f"{idx}.sol.json").read_text())["solution"]
    if S is None:
        return
    for clades in [fixed, {a for f in S.values() for a in f if a.bit_count() > 1}]:
        tree = hierarchy(clades, len(raw[0]))
        v, _t = soft(tree, raw)
        estimate, _joins = greedy(tree, raw)
        if not (estimate >= v).all():
            raise ValueError("soft bound")
        print(
            idx,
            len(tree),
            max(map(len, tree.values())),
            v.sum(),
            "excess",
            [(int(i + 1), int(v[i] - caps[i])) for i in np.flatnonzero(caps < v)],
            "greedy",
            estimate.sum(),
            flush=True,
        )


if __name__ == "__main__":
    cli = ArgumentParser()
    cli.add_argument("root", type=Path)
    cli.add_argument("ids", nargs="+", type=str)
    a = cli.parse_args()
    for i in a.ids:
        pilot(a.root, i)
