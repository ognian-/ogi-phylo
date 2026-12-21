"""Count displays with one, two or at least three routes in the B1 fixtures.

python3 -B tests/topology_family/b14_moments_histogram.py LARCH_DATA NEW.tsv
"""

import argparse
import csv
import json
import random
from collections import Counter, defaultdict
from pathlib import Path

from count import ORACLES
from strassen_moments import CASES, enumerate_at, fixture, fold, read


def histogram(g):
    """Truncate each coordinate at three while keeping exact display counts."""
    groups = defaultdict(list)
    for node, rows in g.slots.items():
        groups[g.cover[node], node == g.root, tuple(rows)].append(node)
    by_span = defaultdict(list)
    width = states = products = 0
    for (span, ua, slots), owners in sorted(groups.items()):
        prefixes = {(1,) * len(owners): 1}
        for slot in slots:
            options = Counter()
            for counts, trees in by_span[slot]:
                vector = tuple(min(3, sum(counts.get(c, 0) for c in g.slots[v][slot])) for v in owners)
                if any(vector):
                    options[vector] += trees
            joined = Counter()
            for x, left in prefixes.items():
                for y, right in options.items():
                    vector = tuple(min(3, a * b) for a, b in zip(x, y, strict=True))
                    if any(vector):
                        joined[vector] += left * right
            products += len(prefixes) * len(options)
            width = max(width, len(joined))
            prefixes = joined
        states += len(prefixes)
        for vector, trees in prefixes.items():
            by_span[span].append((dict(zip(owners, vector, strict=True)), trees))
    assert ua and owners == [g.root]
    return Counter({m: trees for (m,), trees in prefixes.items()}), (states, products, width)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("data", type=Path)
    parser.add_argument("out", type=Path)
    args = parser.parse_args()
    if not __debug__:
        parser.error("checks require assertions")
    rng = random.Random(20261221)
    for _ in range(64):
        slots = rng.randrange(2, 5)
        raw = fixture([[tuple(rng.sample(range(5), rng.randrange(1, 5))) for _ in range(slots)]
                       for _ in range(rng.randrange(1, 6))])
        for graph in raw, fold(raw):
            literal = Counter(min(3, n) for n in enumerate_at(graph, graph.root).values())
            assert histogram(graph)[0] == literal

    expected = json.loads((ORACLES / "counts.json").read_bytes())
    rows = []
    for case, (filename, pin, mode) in CASES.items():
        raw, _ = read(args.data / filename, pin, mode)
        for stage, graph in (("raw", raw), ("signature_fold", fold(raw))):
            counts, cost = histogram(graph)
            ref = expected[case]
            assert sum(counts.values()) == ref["distinct_topologies"]
            minimum = sum(k * n for k, n in counts.items())
            routes = ref[stage]["routes"]
            assert minimum <= routes and (counts[3] or minimum == routes)
            rows.append((case, stage, counts[1], counts[2], counts[3], *cost))
            print(case, stage, counts[3] / sum(counts.values()), cost, flush=True)
    with args.out.open("x") as stream:
        writer = csv.writer(stream, delimiter="\t", lineterminator="\n")
        writer.writerow("case graph one two three_or_more states products max_prefix".split())
        writer.writerows(rows)


if __name__ == "__main__":
    main()
