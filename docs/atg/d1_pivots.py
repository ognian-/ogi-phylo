"""Post-hoc control. Nominate from pair-only prices, then grade against triples."""

import argparse
import json
from collections import defaultdict
from itertools import combinations, product
from pathlib import Path
from time import process_time

from d1_contacts import DIGESTS, Menu, digest, dump, load
from d1_grade import price_subsets, value


def nominations(pair):
    """Drop a productive center to look for combinations of complementary rights."""
    base = pair[()]
    assert all(len(s) <= 2 for s in pair)
    neighbors = defaultdict(set)
    for s, cost in pair.items():
        # A dropped pair cannot have positive mixed gain. Its value would
        # equal the better singleton, and enabling a right is optional.
        if len(s) != 2:
            continue
        i, j = s
        residual = value(pair, (i,)) + value(pair, (j,)) - base - cost
        if residual > 0:
            neighbors[i].add(j)
            neighbors[j].add(i)
    choices = {}
    for center, partners in neighbors.items():
        for triple in combinations(sorted(partners), 3):
            if all(value(pair, u) == base for u in combinations(triple, 2)):
                choices.setdefault(triple, []).append(center)
    return [{"open": t, "release": p} for t, p in sorted(choices.items())]


def twin_classes(winners):
    """Detect interchangeable rights by their entire set of winning partner pairs."""
    links = defaultdict(list)
    for t in winners:
        for i in t:
            links[i].append(tuple(j for j in t if j != i))
    groups = defaultdict(list)
    for i, link in sorted(links.items()):
        groups[tuple(sorted(link))].append(i)
    return list(groups.values())


def read(path, k):
    obj = json.loads(path.read_text())
    assert tuple(obj["inputs"]) == DIGESTS and obj["k"] == k
    return {tuple(row["used"]): row["score"] for row in obj["rows"]}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("owner", type=Path)
    folder = parser.parse_args().owner
    path = folder / "frontier-2.json"
    pair = read(path, 2)
    proposals = nominations(pair)
    dump(folder / "pivots.json", {"pairs_sha256": digest(path), "proposals": proposals})
    # This is hypothesis generation, after the historical outcome was known.
    # Generating proposals above used only a separate k=2 run.
    triple = read(folder / "frontier-3.json", 3)
    assert pair == {s: c for s, c in triple.items() if len(s) < 3}
    outcome = json.loads((folder / "grade.json").read_text())
    winners = {tuple(s) for s in outcome["effects"][2]["flat_proper"]}
    recovered = sorted(winners.intersection(tuple(p["open"]) for p in proposals))
    first, second, _, last = outcome["historical"]
    assert tuple(sorted((first, second, last))) in recovered
    assert len(proposals) == 20 and len(recovered) == 8
    groups = twin_classes(winners)
    generated = {
        tuple(sorted(s)) for parts in combinations(groups, 3) for s in product(*parts)
    }
    assert sorted(map(len, groups)) == [2, 2, 2, 5]
    assert generated == winners and len(winners) == 68
    print(
        len(recovered),
        "flat-pair wins in",
        len(proposals),
        "post-hoc pair-only nominations",
    )
    print(
        "All",
        len(winners),
        "wins are exactly the transversals of three different parts of",
        groups,
    )
    # Cross-check every proposal by direct deletion and reoptimization.
    # The six selected leaves are small enough to grade all 64 menus.
    leaves = tuple(sorted(set().union(*(p["open"] for p in proposals))))
    assert len(leaves) == 6
    menu = Menu(load())
    start = process_time()
    direct, work = price_subsets(menu, leaves, triple)
    elapsed = process_time() - start
    assert (
        sorted(s for s, c in direct.items() if len(s) == 3 and c < direct[()])
        == recovered
    )
    print(
        "All",
        len(direct),
        "menus among the six leaves. Best",
        min(direct.values()),
        work,
    )
    dump(
        folder / "pivots-grade.json",
        {
            "parts": groups,
            "recovered": recovered,
            "work": work,
            "solver_cpu": elapsed,
            "direct": [{"opened": s, "score": c} for s, c in sorted(direct.items())],
        },
    )


if __name__ == "__main__":
    main()
