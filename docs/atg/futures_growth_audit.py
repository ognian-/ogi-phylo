"""Verify obstructions and explicit trees for exact convex mixtures with integer arithmetic."""

import json
from argparse import ArgumentParser
from itertools import combinations
from pathlib import Path

import numpy as np
from construct_records import require
from stitches_growth_cuts import color, completions, parts, words
from stitches_growth_grade import chunks
from stitches_growth_signed import match


def audit(lib, raw, x, row):
    s = row["sites"]
    limits = row["limits"]
    require(
        0 < len(s) <= 32 and sorted(set(s)) == s and 0 <= min(s) <= max(s) < 667,
        "bad sites",
    )
    require(
        len(limits) == len(s) and all(type(i) is int and i >= 1 for i in limits),
        "bad budget",
    )
    require(
        row["ids"]
        and all(
            [int(raw[j].max()) + int(x[i, j]) for j in s] == limits for i in row["ids"]
        ),
        "different quotient",
    )
    obs = words(raw, s)
    require(sum(limits) == len(obs), "not tight")
    graphs = completions(obs, len(s), 1)
    masks = []
    for nodes, edges in graphs:
        ok, mask = match(lib, nodes, edges, limits)
        require(not ok, "realizable")
        masks.append(mask)

    def misses(graph, m):
        need = len(parts(*graph, m)) - 1
        return need - sum(q for j, q in enumerate(limits) if m >> j & 1)

    pairs = []
    candidates = sorted(set(masks) | {0})
    rays = [(x, y) for x in candidates for y in candidates if x and y & ~x == 0]
    gaps = {r: [sum(misses(g, m) for m in r) for g in graphs] for r in rays}
    for a, b in combinations(rays, 2):
        subset = [int(v <= 0) for v in gaps[a]]
        if all(gaps[(a, b)[j]][k] > 0 for k, j in enumerate(subset)):
            pairs.append([a, b, subset])
    mass = 0
    used = [0] * len(s)
    trees = []
    for n, i, vec in row["mixture"]:
        require(type(n) is int and n > 0 and 0 <= i < len(graphs), "invalid mixture")
        nodes, edges = graphs[i]
        require(
            len(vec) == len(s)
            and all(type(k) is int and k >= 0 for k in vec)
            and sum(vec) == len(nodes) - 1,
            "invalid tree budget",
        )
        ok, tree = match(lib, nodes, edges, vec)
        require(ok and all(color(u, v) == c for u, v, c in tree), "tree reconstruction")
        totals = [sum(c == j for u, v, c in tree) for j in range(len(s))]
        require(totals == vec, "tree counts")
        used = [a + n * b for a, b in zip(used, totals)]
        mass += n
        trees.append(tree)
    require(mass and used == [mass * q for q in limits], "unbalanced mixture")
    print(len(graphs), len(set(masks)), len(pairs), mass, len(trees), flush=True)
    return {
        "words": [nodes[-1] for nodes, _ in graphs],
        "masks": masks,
        "pairs": pairs,
        "trees": trees,
    }


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    for name in ["raw", "lib", "points", "mixture", "out"]:
        cli.add_argument(name, type=Path)
    a = cli.parse_args()
    raw = np.load(a.raw)["raw"]
    x = chunks(a.points)
    rows = json.loads(a.mixture.read_bytes())
    a.out.write_text(json.dumps([audit(a.lib, raw, x, row) for row in rows]))
