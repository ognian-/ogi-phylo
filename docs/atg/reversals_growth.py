"""Generate hidden-word cost alternatives using rank cuts on projected graphs."""

import json
from argparse import ArgumentParser
from hashlib import sha256
from itertools import combinations
from pathlib import Path

import numpy as np
from construct_records import require
from incidence import native, parse_tree
from stitches_growth_cuts import completions, parts, words
from stitches_growth_signed import match


def observations(path):
    graph = native(path)
    mutations = parse_tree(graph)[0]
    dna = np.tile(
        [b"ACGT".index(q) for q in graph.reference.upper()], (1 + len(mutations), 1)
    )
    for k, target in enumerate(sorted(mutations), 1):
        for j, state in mutations[target]:
            dna[k, j - 1] = state.bit_length() - 1
    return dna.T


def rule(raw, lib, sites, limits):
    observed = words(raw, sites)
    require(len(observed) == sum(limits), "support slack")
    graphs = completions(observed, len(sites), 1)
    masks = {0}
    for graph in graphs:
        ok, mask = match(lib, *graph, limits)
        require(not ok, "attainable profile")
        masks.add(mask)

    def terms(ray):
        return sorted(j for k, j in enumerate(sites) for m in ray if m >> k & 1)

    def price(g, ray):
        return sum(len(parts(*g, m)) - 1 for m in ray)

    def spelling(z):
        return "".join("ACGT"[(z >> (2 * j)) & 3] for j in range(len(sites)))

    pool = []
    for a in sorted(masks):
        for b in sorted(masks):
            if not a or b & ~a:
                continue
            ray = (a, b)
            cuts = terms(ray)
            need = sum(limits[sites.index(s)] for s in cuts)
            charges = [price(g, ray) for g in graphs]
            flags = {j for j, c in enumerate(charges) if c > need}
            if flags:
                pool.append((flags, cuts, charges))
    require(pool and len(pool) <= 32, "candidate budget")
    # Search for a short partition. Singleton hidden cases always suffice.
    for depth in range(1, len(masks)):
        for chosen in combinations(pool, depth):
            if len(set.union(*(a for a, _, _ in chosen))) < len(graphs):
                continue
            seen = set()
            branches = []
            for ids, scores, values in chosen:
                free = ids - seen
                seen.update(free)
                branches.append(
                    {
                        "words": sorted(spelling(graphs[i][0][-1]) for i in free),
                        "terms": scores,
                        "minimum": min(values[i] for i in free),
                    }
                )
            return {"sites": sites, "bound": len(observed), "branches": branches}
    raise ValueError("no cover")


def run(a):
    rows = json.loads(a.mix.read_text())
    raw = observations(a.source)
    seen = {}
    for row in rows:
        result = rule(raw, a.lib, row["sites"], row["limits"])
        seen[json.dumps(result, sort_keys=True)] = result
    data = {
        "schema": "fixed-ua-cost-v1",
        "source": sha256(a.source.read_bytes()).hexdigest(),
        "rules": list(seen.values()),
    }
    a.out.write_text(json.dumps(data, sort_keys=True, indent=2) + "\n")
    print(len(rows), len(seen), flush=True)


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    for k in ["source", "lib", "mix", "out"]:
        cli.add_argument(k, type=Path)
    run(cli.parse_args())
