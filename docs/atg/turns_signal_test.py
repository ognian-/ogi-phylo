"""Brute-force checks on small phylogenies and cursor decisions."""

import unittest
from collections import defaultdict
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory

from cursors_signal import Forest, catalogue
from cursors_signal_attach import serialize
from cursors_signal_native import encode
from cursors_signal_test import cost, fixture, walk
from turns_signal import nearby, pair_chart, predict
from turns_signal_cut import parse
from turns_signal_grade import choose, limit


def reconnect(t):
    """Enumerate all repetitions of cut and double-attachment on literal joins."""
    graph = defaultdict(set)
    cuts = []

    def add(a, b):
        graph[a].add(b)
        graph[b].add(a)
        cuts.append((a, b))

    add(None, t)
    for p in walk(t):
        if isinstance(p, tuple):
            for x in p:
                add(p, x)

    def rooted(g, x, p):
        if isinstance(x, str):
            return x
        return tuple(rooted(g, y, x) for y in g[x] if y != p)

    def slots(g, x):
        if len(g[x]) == 0:
            return [None]
        u, v = g[x]

        def all_edges(a, b):
            for c in g[a] - {b}:
                yield (a, c)
                yield from all_edges(c, a)

        return [None, *all_edges(u, x), *all_edges(v, x)]

    for a, b in cuts:
        rest = {x: set(z) for x, z in graph.items()}
        rest[a].remove(b)
        rest[b].remove(a)
        for e in slots(rest, a):
            for f in slots(rest, b):
                if e is None and f is None:
                    continue
                new = {x: set(z) for x, z in rest.items()}
                for x, edge in ((a, e), (b, f)):
                    if edge is None:
                        continue
                    u, v = new[x]
                    new[u].remove(x)
                    new[v].remove(x)
                    new[u].add(v)
                    new[v].add(u)
                    i, j = edge
                    new[x] = {i, j}
                    new[i].remove(j)
                    new[j].remove(i)
                    new[i].add(x)
                    new[j].add(x)
                new[a].add(b)
                new[b].add(a)
                yield (
                    rooted(new, next(iter(new[None])), None),
                    e is not None and f is not None,
                )


class Transfer(unittest.TestCase):
    def test_positions(self):
        self.assertEqual(choose("gain", 2, [8, 10], [1, 4]), 1)
        self.assertEqual(choose("race", 2, [8, 10], [1, 4]), 0)
        self.assertEqual(choose("gain", 2, [3, 7], [6, 9]), 0)
        self.assertEqual(choose("0111", 3, [3, 7], [6, 9]), 1)
        self.assertEqual(limit([{"work": 4}, {"work": 6}], 5)["work"], 4)
        scores = predict({1: 5, 3: 6, 7: 4}, {3: 3})
        self.assertEqual(
            (scores["top2"], scores["residual"], scores["exclusive"]), (11, 4, 9)
        )

    def test_nearby(self):
        with TemporaryDirectory() as work:
            folder = Path(work)
            fixture(folder, 67)
            for fan in (False, True):
                g = Forest(folder, fan)
                altered = nearby(g, fan)
                expected = catalogue(g, "prefix", 128, fan)
                self.assertEqual(
                    sorted(altered), sorted((v, t) for v, _, t in expected)
                )
                paths = [folder / f"donor-{i}.pb" for i in [0, 1]]
                values = [
                    encode(g, t, p, False)[0]
                    for (_, _, t), p in zip(expected[:2], paths, strict=True)
                ]
                best, count, _ = pair_chart(g, paths)
                self.assertGreaterEqual(count, 2)
                self.assertLessEqual(g.score(best), min(values))

    def test_bisection(self):
        with TemporaryDirectory() as work:
            folder = Path(work)
            exe = folder / "test"
            source = Path(__file__).with_name("turns_signal_tbr.cpp")
            run(["g++", "-std=c++20", "-O2", source, "-o", exe], check=True)
            for length in (1, 67, 133):
                data = fixture(folder, length)
                g = Forest(folder)
                trees = [t for _, _, t in catalogue(g, "near", 4, False, True)]
                raw = run(
                    [exe],
                    input=serialize(g, trees, 1, 7),
                    capture_output=True,
                    check=True,
                    text=True,
                )
                rows, _ = parse(g, trees, raw.stdout)
                for t, r in zip(trees, rows, strict=True):
                    price = g.score(t)
                    result = [
                        (cost(z, data), two) for z, two in reconnect(g.display(t))
                    ]
                    self.assertEqual(len(result), r["tests"])
                    self.assertEqual(sum(f for _, f in result), r["two_sided"])
                    self.assertEqual(min(price, min(p for p, _ in result)), r["best"])
                    self.assertEqual(sum(p == price for p, _ in result), r["equal"])
                    self.assertEqual(sum(p < price for p, _ in result), r["strict"])
                    self.assertEqual(
                        sum(p < price and f for p, f in result), r["double_strict"]
                    )
                repeat = run(
                    [exe, "--tabu"],
                    input=serialize(g, trees, 10, 7),
                    capture_output=True,
                    check=True,
                    text=True,
                )
                parse(g, trees, repeat.stdout)


if __name__ == "__main__":
    unittest.main()
