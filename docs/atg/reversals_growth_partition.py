"""Reproduce the forced terminal partition from actual sequences and site costs."""

import json
from argparse import ArgumentParser
from pathlib import Path

import numpy as np
from reversals_growth_check import domain, need, observe, project
from stitches_growth_grade import chunks


def labels(keys):
    ids = {}
    return [ids.setdefault(k, len(ids)) for k in keys]


def parts(words, skip):
    # Build edges without the C++ packed word order. A wildcard at one
    # position links exactly the strings differing in that coordinate.
    parents = {w: w for w in words}

    def root(k):
        while parents[k] != k:
            k = parents[k]
        return k

    for j in range(len(words[0])):
        if j == skip:
            continue
        buckets = {}
        for w in words:
            key = w[:j] + w[j + 1 :]
            q = buckets.setdefault(key, w)
            parents[root(w)] = root(q)
    return [root(w) for w in words]


def forced(obs, sites, cost, target):
    # A true tree uses at most one hidden word here. Taking all of them
    # and allowing their mutual edges would be safe but needlessly weak.
    need(len(sites) >= 2 and len(set(sites)) == len(sites) and target in sites, "sites")
    seq = project(obs, sites)
    words = sorted(set(seq))
    h = sum(int(cost[j]) for j in sites) + 1 - len(words)
    need(h in (0, 1), "not tight")
    components = len(set(parts(words, -1)))
    need((components > 1) == bool(h), "incorrect hidden count")
    candidates = domain(set(words)) if h else []
    need(h == 0 or candidates, "no connecting label")
    roots = parts(words, sites.index(target))
    reps = dict(zip(words, roots))

    def root(k):
        while reps[k] != k:
            k = reps[k]
        return k

    for w in candidates:
        links = parts([*words, w], sites.index(target))
        touch = [a for a, r in zip(words, links) if r == links[-1]]
        for x in touch[1:]:
            reps[root(x)] = root(touch[0])
    return [root(w) for w in seq]


def run(a):
    obs = observe(a.source)
    data = np.load(a.data)
    rows = data["packed"]
    costs = [len(set(row)) - 1 for row in zip(*obs)]
    expected = np.load(a.refine.with_suffix(".npy"))
    advice = json.loads(a.refine.with_suffix(".json").read_text())
    x = chunks(a.branch / "d3")[:, :667]
    ids = json.loads((a.branch / "grade.json").read_text())["d3"]
    results = []
    for i, k in enumerate(ids):
        prices = x[k] + costs
        inferred = [labels(q) for q in zip(*obs)]
        record = {}
        for site, ids0 in advice[i]["all"].items():
            j = int(site)
            record[site] = []
            # The discovered supports are only hints. Recompute the tight
            # labels from the source sequence and the fixed candidate.
            for index in ids0:
                row = rows[index]
                sites = row[1 : 1 + row[0]].tolist()
                part = forced(obs, sites, prices, j)
                inferred[j] = labels(zip(inferred[j], part))
                record[site].append(sites)
        got = np.array(inferred)
        need(np.array_equal(got, expected[i]), "different terminal partitions")
        slack = prices - got.max(axis=1)
        need(min(slack) >= 0, "infeasible component count")
        results.append({"id": k, "costs": prices.tolist(), "supports": record})
        print(
            k,
            int(((prices > 0) & (slack == 0)).sum()),
            int((slack > 0).sum()),
            int(slack.sum()),
            flush=True,
        )
    a.out.write_text(json.dumps(results))


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    for name in ["source", "data", "branch", "refine", "out"]:
        cli.add_argument(name, type=Path)
    run(cli.parse_args())
