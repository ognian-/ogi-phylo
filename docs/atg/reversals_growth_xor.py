"""One remaining component split must solve all forced alternating colors."""

import json
from argparse import ArgumentParser
from pathlib import Path

import numpy as np
from stitches_growth_grade import chunks


def core(left, right):
    adj = {}
    for i, j in set(zip(left.tolist(), right.tolist())):
        adj.setdefault(i, set()).add(j + 1000)
        adj.setdefault(j + 1000, set()).add(i)
    queue = [k for k in adj if len(adj[k]) <= 1]
    while queue:
        v = queue.pop()
        for u in adj.pop(v, []):
            adj[u].remove(v)
            if len(adj[u]) <= 1:
                queue.append(u)
    return {i: sorted(k - 1000 for k in ns) for i, ns in adj.items() if i < 1000}


def parity(arms, words):
    if not arms:
        return [None]
    viable = []
    for s in set.intersection(*(set(c) for _, c in arms)):
        adj = {}
        for j, c in arms:
            lo, hi = c[s]
            a = np.flatnonzero((words[-1] == s) & (words[j] == lo))
            b = np.flatnonzero((words[-1] == s) & (words[j] == hi))
            for u in a:
                for v in b:
                    adj.setdefault(u, set()).add(v)
                    adj.setdefault(v, set()).add(u)
        color = {}
        ok = True
        for v in adj:
            if v in color:
                continue
            stack = [v]
            color[v] = 0
            while stack:
                x = stack.pop()
                for y in adj[x]:
                    if y in color:
                        if color[x] == color[y]:
                            ok = False
                    else:
                        color[y] = 1 - color[x]
                        stack.append(y)
        if ok:
            viable.append(s)
    return viable


def test(groups, cost):
    size = groups.max(axis=1)
    slack = cost - size
    active = np.flatnonzero((size > 0) & (slack == 0))
    records = []
    for k in np.flatnonzero(slack == 1):
        arms = [(j, c) for j in active if (c := core(groups[k], groups[j]))]
        if not arms:
            continue
        outcome = parity(arms, {-1: groups[k], **{j: groups[j] for j, c in arms}})
        records.append([int(k), len(arms), outcome])
    return records


def run(a):
    d = np.load(a.data)
    grade = json.loads((a.branch / "grade.json").read_text())
    ids = grade[a.phase]
    x = chunks(a.branch / a.phase)[ids, :667]
    costs = d["costs"] + x
    groups = np.load(a.labels)
    for k, i in enumerate(ids[: a.limit]):
        records = test(groups[k], costs[k])
        print(i, records, flush=True)


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    for name in ["data", "branch", "labels"]:
        cli.add_argument(name, type=Path)
    cli.add_argument("--phase", default="d3")
    cli.add_argument("--limit", type=int, default=3)
    run(cli.parse_args())
