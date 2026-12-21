"""Synchronized route moments on B1 inputs. See docs/topology-count/strassen-moments.md."""

import argparse
import json
import sys
from collections import defaultdict
from functools import cache
from itertools import product
from math import comb
from pathlib import Path

from count import ORACLES, boxes

sys.path.insert(0, str(ORACLES))
from experiment import CASES, fold, read, validate
from oracle import enumerate_at


def synchronize(*graphs):
    """Count ordered tuples of routes displaying the same named tree.

    All arguments must use the same tip ranks. Physical IDs are local to
    each graph. Match by actual partition, including the unary UA slot.
    """
    def index(g):
        labels = {v: (g.cover[v], tuple(parts)) for v, parts in g.slots.items()}
        grouped = {}
        for v, parts in g.slots.items():
            grouped[v] = []
            for choices in parts.values():
                by_label = defaultdict(list)
                for child in choices:
                    by_label[labels[child]].append(child)
                grouped[v].append(by_label)
        return grouped

    # Share the incident lists for repeated copies of one graph.
    tables = {}
    for g in graphs:
        if id(g) not in tables:
            tables[id(g)] = index(g)

    @cache
    def visit(nodes):
        count = 1
        rows = [tables[id(g)][v] for g, v in zip(graphs, nodes, strict=True)]
        for slots in zip(*rows, strict=True):
            common = set(slots[0]).intersection(*slots[1:])
            count *= sum(visit(children) for label in common
                         for children in product(*(slot[label] for slot in slots)))
            if not count:
                break
        return count

    assert graphs and len({g.cover[g.root] for g in graphs}) == 1
    result = visit(tuple(g.root for g in graphs))
    visit.cache_clear()
    return result


def moments(g, order):
    return tuple(synchronize(*([g] * k)) for k in range(1, order + 1))


def check_small(g):
    histogram = enumerate_at(g, g.root)
    values = moments(g, 3)
    assert values == tuple(sum(m**k for m in histogram.values()) for k in range(1, 4))
    return histogram, values


def fixture(parents):
    tips, nodes = boxes(parents)
    return validate({**dict.fromkeys(tips, ()), **nodes}, tips)


def controls():
    # Same six routes and 18 ordered collisions. Two and three distinct trees.
    def repeated(sizes):
        return fixture([[(i,), (0,)] for i, n in enumerate(sizes) for _ in range(n)])

    a, b = repeated((3, 3)), repeated((4, 1, 1))
    left, x = check_small(a)
    right, y = check_small(b)
    assert (len(left), len(right)) == (2, 3) and x[:2] == y[:2] == (6, 18)
    assert x[2] != y[2] and synchronize(a, b) == 15
    # One extra topology in the receiving grammar escapes the coverage test.
    clean = fold(b)
    assert synchronize(a, clean) == x[0] and synchronize(clean, clean) == 3
    # A star and a binary resolution share no display.
    assert synchronize(repeated((1,)), repeated((0, 1))) == 0
    # Each slot has two physical stars and only one topology.
    duplicates = fixture([[(0, 4)] * 64])
    assert moments(duplicates, 3) == (2**64, 2**128, 2**192)
    # B2 prefix-n. A tree with k stars can be produced by precisely k parents.
    n = 16
    prefix = fixture([[(0,) if i == j else (0, 1) for i in range(n)] for j in range(n)])
    assert moments(prefix, 3) == tuple(sum(comb(n, k) * k**r for k in range(1, n + 1))
                                       for r in range(1, 4))


def measure(g, case, stage, reference):
    if case == "full":
        seen, values = check_small(g)
        assert len(seen) == reference["distinct_topologies"]
    else:
        values = moments(g, 3 if case == "merged" else 2)
    routes, pairs = values[:2]
    distinct = reference["distinct_topologies"]
    assert routes == reference[stage]["routes"]
    assert routes >= distinct >= (routes**2 + pairs - 1) // pairs
    assert (pairs - routes) % 2 == 0
    pair_collisions = (pairs - routes) // 2
    result = dict(case=case, stage=stage, nodes=len(g.slots), moments=values,
                  distinct_reference=distinct, effective_fraction=routes**2 / (pairs * distinct))
    if len(values) == 3:
        third = values[2] - 3 * pairs + 2 * routes
        assert third >= 0 and third % 6 == 0
        result["unordered_triples"] = third // 6
        if third == 0:
            result["distinct_recovered"] = routes - pair_collisions
            assert routes - pair_collisions == distinct
        if case == "merged":
            assert third == 0 and 7 * pair_collisions == distinct
    assert (pairs == routes) == (routes == distinct)
    return result


def main():
    if not __debug__:
        raise RuntimeError("Run without -O so graph and result checks are active")
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("data", type=Path, nargs="?", default=Path.home() / "matsen/larch/data")
    parser.add_argument("--self-test", action="store_true", help="run only the synthetic checks")
    args = parser.parse_args()
    controls()
    if args.self_test:
        print("Route moment controls passed")
        return
    references = json.loads((ORACLES / "counts.json").read_text())
    for case, (filename, digest, mode) in CASES.items():
        ref = references[case]
        assert (filename, digest, mode) == (ref["file"], ref["sha256"], ref["tips_by"])
        raw, _ = read(args.data / filename, digest, mode)
        folded = fold(raw)
        if case == "full":
            assert synchronize(raw, folded) == ref["raw"]["routes"]
        for stage, graph in (("raw", raw), ("signature_fold", folded)):
            print(json.dumps(measure(graph, case, stage, ref), sort_keys=True))


if __name__ == "__main__":
    main()
