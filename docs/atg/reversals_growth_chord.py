"""Look for partition-incidence obstructions in inferred terminal groups."""

import json
from argparse import ArgumentParser
from pathlib import Path

import numpy as np
from alternatives_branch_chordal import order
from stitches_growth_grade import chunks


def pair_rank(x, y):
    # Extant components in a single tree give an acyclic intersection graph.
    n = int(max(x) + 1)
    pairs = {(int(i), int(j) + n) for i, j in zip(x, y)}
    parent = list(range(n + int(max(y)) + 1))

    def root(k):
        while parent[k] != k:
            k = parent[k]
        return k

    rank = 0
    for i, j in pairs:
        u, v = root(i), root(j)
        if u == v:
            rank += 1
        else:
            parent[u] = v
    return rank


def pair_scan(groups, cost):
    size = groups.max(axis=1)
    slack = cost - size
    active = np.flatnonzero(size > 0)
    out = {}
    for i, k in enumerate(active):
        y = groups[active[:i]] * 300 + groups[k]
        y.sort(axis=1)
        n = 1 + (y[:, 1:] != y[:, :-1]).sum(axis=1)
        ids = np.flatnonzero(
            n > np.maximum(size[active[:i]], size[k]) + 1 + slack[k] + slack[active[:i]]
        )
        for j in active[ids]:
            deficit = pair_rank(groups[k], groups[j]) - int(slack[k] + slack[j])
            if deficit > 0:
                out[f"{k}-{j}"] = deficit
    return out


def run(a):
    d = np.load(a.data)
    grade = json.loads((a.branch / "grade.json").read_text())
    ids = grade[a.phase]
    x = chunks(a.branch / a.phase)[ids, :667]
    costs = d["costs"] + x
    groups = np.load(a.labels)
    for k, i in enumerate(ids[: a.limit]):
        row = groups[k]
        q = costs[k]
        deficits = pair_scan(row, q)
        print(i, deficits, flush=True)
        use = row[(q > 0) & (q == row.max(axis=1))]
        delta = np.cumsum(1 + use.max(axis=1))
        labels = np.concatenate([[0], delta[:-1]])
        owners = {
            j: k for k, (a1, a2) in enumerate(zip(labels, delta)) for j in range(a1, a2)
        }
        words = (use + labels[:, None]).T.tolist()
        try:
            print("greedy", i, len(order(owners, words)), flush=True)
        except ValueError:
            print("greedy failed", i, flush=True)


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    for name in ["data", "branch", "labels"]:
        cli.add_argument(name, type=Path)
    cli.add_argument("--phase", default="d3")
    cli.add_argument("--limit", type=int, default=3)
    run(cli.parse_args())
