"""Audit the incremental terminal-partition history on refined alphabets."""

import json
from argparse import ArgumentParser
from itertools import combinations
from pathlib import Path

import numpy as np
from reversals_growth_check import need, observe
from reversals_growth_partition import forced, labels
from stitches_growth_cuts import parts
from stitches_growth_grade import chunks
from stitches_growth_signed import match


def update(groups, obs, sites, hints, prices, lib):
    need(
        sorted(set(sites)) == sites
        and 2 <= len(sites) <= 32
        and 0 <= sites[0] <= sites[-1] < 667,
        "support",
    )
    seq = list(zip(*(groups[s] for s in sites), strict=True))
    words = sorted(set(seq))
    h = sum(prices[s] for s in sites) + 1 - len(words)
    need(h in (0, 1), "incorrect slack")
    letters = [dict(zip(groups[s], (v[s] for v in obs))) for s in sites]
    for j, s in enumerate(sites):
        need(all(letters[j][k] == v[s] for k, v in zip(groups[s], obs)), "mixed state")

    def edge(a, b):
        changed = [j for j in range(len(sites)) if a[j] != b[j]]
        if len(changed) != 1:
            return None
        j = changed[0]
        if letters[j][a[j]] == letters[j][b[j]]:
            return None
        return a, b, j

    links = [e for a, b in combinations(words, 2) if (e := edge(a, b))]
    components = parts(words, links)
    need((len(components) == 1) == (h == 0), "incorrect tightness")
    added = [None]
    if h:
        added = sorted(
            {
                w[:j] + (v,) + w[j + 1 :]
                for w in min(components, key=len)
                for j, d in enumerate(letters)
                for v in d
                if d[v] != d[w[j]]
            }
            - set(words)
        )
    graphs = []
    for z in added:
        graph = [*links]
        nodes = [*words]
        if z is not None:
            nodes.append(z)
            graph.extend(e for w in words if (e := edge(w, z)))
        if len(parts(nodes, graph)) > 1:
            continue
        # The oracle returns a spanning tree or a violated deletion mask.
        # match checks the entire supplied witness with integer operations.
        if match(lib, nodes, graph, [int(prices[j]) for j in sites])[0]:
            graphs.append((nodes, graph))
    need(graphs, "no viable completion")
    for s in hints:
        mask = 1 << sites.index(s)
        support = []
        for nodes, graph in graphs:
            for c in parts(nodes, graph, mask):
                visible = [v for v in c if v in words]
                support.extend((visible[0], v, 0) for v in visible[1:])
        mapping = {w: i for i, block in enumerate(parts(words, support)) for w in block}
        new = labels(zip(groups[s], (mapping[v] for v in seq)))
        need(max(new) > max(groups[s]) and max(new) <= prices[s], "invalid update")
        groups[s] = new


def run(a):
    obs = observe(a.source)
    x = chunks(a.branch / "d3")
    logs = json.loads(a.supports.read_bytes())
    expected = np.load(a.history.with_suffix(".npy"))
    for i, entry in enumerate(logs):
        k = entry["id"]
        groups = [labels(g) for g in zip(*obs)]
        prices = [int(p) + max(g) for g, p in zip(groups, x[k])]
        need(prices == entry["costs"], "price mismatch")
        for s, rows in entry["supports"].items():
            j = int(s)
            for sites in rows:
                groups[j] = labels(zip(groups[j], forced(obs, sites, prices, j)))
        rows = json.loads(a.history.with_suffix(f".{k}.json").read_bytes())
        for sites, changed, flag in rows:
            need(flag == 0, "unexpected rejection")
            update(groups, obs, sites, changed, prices, a.lib)
        need(np.array_equal(groups, expected[i]), "mismatched refinement")
        slack = np.array(prices) - np.max(groups, axis=1)
        print(
            k,
            len(rows),
            int(((np.array(prices) > 0) & (slack == 0)).sum()),
            int((slack > 0).sum()),
            int(slack.sum()),
            flush=True,
        )


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    for name in ["source", "lib", "branch", "supports", "history"]:
        cli.add_argument(name, type=Path)
    run(cli.parse_args())
