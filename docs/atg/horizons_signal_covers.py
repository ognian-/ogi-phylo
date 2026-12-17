"""Laminar mutation-edge menus on d10."""

import json
from argparse import ArgumentParser
from functools import lru_cache
from pathlib import Path
from time import process_time


class Limit(Exception):
    pass


def menu(row, splits, worklimit=250000, capacity=3500):
    fee = row[0]
    n = (len(row) - 1) // 3
    labels = row[1 : n + 1]
    raw = row[-n:]
    groups = {}
    block = []
    colors = [0] * 4
    for i, cl in enumerate(labels):
        g = groups.setdefault(cl, len(groups))
        if g == len(block):
            block.append(0)
        block[g] |= 1 << i
        colors[raw[i]] |= 1 << g
    full = (1 << len(block)) - 1
    cells = [[mask for mask in splits if mask >> i & 1] for i in range(len(block))]
    spent = 0

    @lru_cache(None)
    def walk(U, a, k):
        nonlocal spent
        left = U & ~colors[a]
        if not (U & colors[a]) or k >= U.bit_count():
            return ()
        if not left:
            return ((),) if not k else ()
        if k < sum(1 for c in colors if U & c) - 1:
            return ()
        x = (left & -left).bit_length() - 1
        covers = []
        for clade in cells[x]:
            spent += 1
            if spent > worklimit:
                raise Limit()
            if clade & ~U or not ((U ^ clade) & colors[a]):
                continue
            for b, c in enumerate(colors):
                if a == b or not c & clade:
                    continue
                for m in range(k):
                    sub = walk(clade, b, m)
                    if sub:
                        siblings = walk(U ^ clade, a, k - 1 - m)
                        if len(covers) + len(sub) * len(siblings) > capacity:
                            raise Limit()
                        covers.extend((clade,) + p + q for p in sub for q in siblings)
        return tuple(covers)

    @lru_cache(None)
    def expand(c):
        return sum(t for i, t in enumerate(block) if (c >> i) & 1)

    try:
        return sorted(
            {tuple(sorted(map(expand, f))) for f in walk(full, raw[0], fee)}
        ), spent
    finally:
        walk.cache_clear()


def compatible(p, q):
    return all((x & y) in (0, x, y) for x in p for y in q)


def satisfy(menus, budget=100000):
    explored = 0

    def search(options, choices):
        nonlocal explored
        explored += 1
        if explored > budget:
            raise Limit()
        if not options:
            return choices
        i = min(options, key=lambda j: len(options[j]))
        for f in options[i]:
            rest = {}
            for j, menu in options.items():
                if j != i:
                    compatible_values = [s for s in menu if compatible(f, s)]
                    if not compatible_values:
                        break
                    rest[j] = compatible_values
            else:
                result = search(rest, {**choices, i: f})
                if result is not None:
                    return result
        return None

    return search(menus, {}), explored


def run(root, idx):
    tic = process_time()
    rows = [
        list(map(int, r.split())) for r in (root / f"{idx}.in").read_text().splitlines()
    ]
    result = {}
    omitted = []
    spent = 0
    for line in (root / f"{idx}.out").read_text().splitlines():
        toks = line.split()
        if toks[0] == "cover":
            j, *m = map(int, toks[1:])
            try:
                result[j], w = menu(rows[j - 1], m)
                spent += w
            except Limit:
                omitted.append(j)
    remaining = [j for j, row in enumerate(rows, 1) if row[0] and j not in result]
    print(
        idx,
        "menus",
        len(result),
        sum(map(len, result.values())),
        "empty",
        [j for j, v in result.items() if not v],
        "omitted",
        remaining,
        "cpu",
        round(process_time() - tic, 3),
        flush=True,
    )
    (root / f"{idx}.menus.json").write_text(json.dumps(result))
    sol = None
    status = "limit"
    nodes = 0
    try:
        sol, nodes = satisfy(result, 3000)
        status = "sat" if sol else "unsat"
    except Limit:
        pass
    summary = {
        "omitted": remaining,
        "cap": omitted,
        "status": status,
        "nodes": nodes,
        "solution": sol,
        "work": spent,
    }
    print(idx, status, nodes, round(process_time() - tic, 3), flush=True)
    (root / f"{idx}.sol.json").write_text(json.dumps(summary))


if __name__ == "__main__":
    cli = ArgumentParser()
    cli.add_argument("root", type=Path)
    cli.add_argument("ids", nargs="+", type=str)
    a = cli.parse_args()
    for i in a.ids:
        run(a.root, i)
