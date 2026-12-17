"""Consume a freshly computed E0–4 enumeration and test additional obstructions."""

import json
from argparse import ArgumentParser
from pathlib import Path

from construct_records import encode, require, sha
from reach_records import columns, data
from reversals_dual_verify import extract, find, join, reject


def partitions(raw, keys, X):
    # Every active support forces the paths between all equal words to be
    # constant at every coordinate of that support. Cache common equalities,
    # then union only the extra edges of the requested challenger's profile.
    singleton = {(s,): 0 for s, r in enumerate(raw) if max(r) > 0}
    universe = (1 << len(X)) - 1
    common = [list(range(len(raw[0]))) for r in raw]
    some = []
    for k, debit in {**singleton, **keys}.items():
        bit = 0
        for i, x in enumerate(X):
            a = sum(x[j] for j in k)
            require(a >= debit, "unpaid projection")
            if a == debit:
                bit |= 1 << i
        if not bit:
            continue
        rep = {}
        same = []
        for t, word in enumerate(zip(*(raw[s] for s in k), strict=True)):
            u = rep.setdefault(word, t)
            if t != u:
                same.append((u, t))
        if bit != universe:
            some.append((bit, k, same))
            continue
        for s in k:
            p = common[s]
            for u, v in same:
                if p[u] != p[v]:
                    join(p, u, v)
    for p in common:
        for i in range(len(p)):
            p[i] = find(p, i)
    conditional = {}
    for bit, k, same in some:
        for s in k:
            p = common[s]
            for u, v in same:
                a, b = p[u], p[v]
                if a != b:
                    edge = s, min(a, b), max(a, b)
                    conditional[edge] = conditional.get(edge, 0) | bit
    for i in range(len(X)):
        classes = [p.copy() for p in common]
        for (s, u, v), bits in conditional.items():
            if bits & (1 << i):
                join(classes[s], u, v)
        for p in classes:
            for j in range(len(p)):
                p[j] = find(p, j)
        yield classes


def read(path):
    return json.loads(path.read_bytes())


def run(a):
    s = a.receipt / "source.pb"
    p = a.receipt / "proof.txt"
    d = read(a.enumeration)
    require(
        d["proof"] == sha(p.read_bytes()) == d["replay"]["proof"]
        and d["source"] == sha(s.read_bytes())
        and d["anchor"] == sha(a.anchor.read_bytes())
        and d["replay"]["receipt"]["accepted"] == "1"
        and d["E01"] == d["E2"]["count"] == 0,
        "enumeration identity",
    )
    t = list(map(int, a.anchor.read_text().split()))
    raw = columns(*data(s))
    keys = extract([a.receipt])
    require(len(t) == len(raw) == 667 and min(t) >= 0 and sum(t) == 254, "anchor")
    X = []
    for k in (3, 4):
        moves = d[f"E{k}"]["moves"]
        require(len(moves) == d[f"E{k}"]["count"], "layer")
        for move in moves:
            x = t.copy()
            require(
                len(move) == 2 * k + 1 and min(move) >= 0 and max(move) < 667,
                "transfer",
            )
            for j, site in enumerate(move):
                x[site] += 1 if j < k else -1
            require(
                min(x) >= 0
                and sum(x) == 253
                and sum(max(v - w, 0) for v, w in zip(x, t, strict=True)) == k,
                "score",
            )
            X.append(x)
    n = d["E3"]["count"]
    require(len(set(map(tuple, X))) == len(X), "repeated assignment")
    paths = read(a.paths)
    require(len(paths) == n, "E3 witnesses")
    jobs = {i: [(542, p)] for i, p in enumerate(paths)}
    for file in a.e4:
        for key, row in read(file).items():
            i = int(key) + n
            require(n <= i < len(X) and isinstance(row, list) and row, "E4 assignment")
            if type(row[0]) is int:
                site, w = row
            else:
                site, w = 542, row
            require(0 <= site < 667 and w, "site")
            jobs.setdefault(i, []).append((site, w))
    results = []
    ids = sorted(jobs)
    for i, parts in zip(ids, partitions(raw, keys, [X[i] for i in ids]), strict=True):
        for site, w in jobs[i]:
            checks = reject(raw, X[i], parts, w, site)
            results.append(
                [3 if i < n else 4, i if i < n else i - n, site + 1, len(w), checks]
            )
    left = [i for i in range(len(X)) if i not in jobs]
    print(
        "paths verified",
        len(results),
        "unresolved E3",
        sum(i < n for i in left),
        "E4",
        sum(i >= n for i in left),
        flush=True,
    )
    cases = {}
    if a.cases:
        from reversals_growth_check import check

        for f in a.cases:
            valid = check(s, f)
            cases[f.name] = [i for i in left if valid(X[i])]
            left = [i for i in left if i not in cases[f.name]]
    require(not any(i < n for i in left), "unresolved lower layer")
    report = {
        "proof": d["proof"],
        "enumeration": sha(a.enumeration.read_bytes()),
        "paths": results,
        "cases": cases,
        "E4": [i - n for i in left],
        "unresolved": [d["E4"]["moves"][i - n] for i in left],
    }
    a.out.write_bytes(encode(report))
    print("no 628 at E<=3; E4 remaining", len(left), report["E4"])


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    for k in ("receipt", "enumeration", "anchor", "paths", "out"):
        cli.add_argument(k, type=Path)
    cli.add_argument("e4", nargs="*", type=Path)
    cli.add_argument("--cases", nargs="+", type=Path)
    run(cli.parse_args())
