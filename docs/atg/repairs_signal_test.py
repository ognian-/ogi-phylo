"""Small independent checks for envelope pruning and the path operator."""

import unittest
from itertools import combinations
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory

from cursors_signal import Forest, catalogue
from cursors_signal_attach import serialize
from cursors_signal_test import cost, fixture, walk
from repairs_signal import report
from repairs_signal_cross import parse
from turns_signal_test import reconnect


def swapped(tree):
    edges = [(None, tree)]
    for v in walk(tree):
        if isinstance(v, tuple):
            edges.extend((v, x) for x in v)
    for first, second in combinations(edges, 2):
        if len(set(first + second)) != 4:
            continue
        graph = {v: set() for v in [None, *walk(tree)]}

        def add(a, b, graph=graph):
            graph[a].add(b)
            graph[b].add(a)

        for e in edges:
            if e not in (first, second):
                add(*e)

        def connected(a, b, graph=graph):
            stack = [a]
            seen = {a}
            while stack:
                x = stack.pop()
                if x == b:
                    return True
                new = graph[x] - seen
                stack.extend(new)
                seen.update(new)
            return False

        for a, b in (first, first[::-1]):
            for c, d in (second, second[::-1]):
                if connected(a, c):
                    central = (a, b, c, d)
        a, b, c, d = central
        add(a, d)
        add(c, b)

        def rooted(x, p, graph=graph):
            if isinstance(x, str):
                return x
            return tuple(rooted(y, x) for y in graph[x] if y != p)

        yield rooted(next(iter(graph[None])), None)


class Endpoints(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temp = TemporaryDirectory()
        cls.folder = Path(cls.temp.name)
        for name, src in (
            ("tbr", "repairs_signal.cpp"),
            ("swap", "repairs_signal_swap.cpp"),
        ):
            run(
                [
                    "g++",
                    "-std=c++20",
                    "-O1",
                    "-Wall",
                    "-Wextra",
                    "-Werror",
                    Path(__file__).with_name(src),
                    "-o",
                    cls.folder / name,
                ],
                check=True,
            )

    @classmethod
    def tearDownClass(cls):
        cls.temp.cleanup()

    def test_exact(self):
        for sites in (1, 67, 133):
            seqs = fixture(self.folder, sites)
            g = Forest(self.folder)
            trees = [t for _, _, t in catalogue(g, "near", 7, False, True)]
            data = serialize(g, trees, 1, 7)
            raw = run(
                [self.folder / "swap"],
                input=data,
                text=True,
                capture_output=True,
                check=True,
            )
            rows, _ = parse(g, raw.stdout)
            for t, r in zip(trees, rows, strict=True):
                values = [cost(u, seqs) for u in swapped(g.display(t))]
                start = g.score(t)
                self.assertEqual(len(values), r["tested"])
                self.assertEqual(min(start, min(values)), r["best"])
                self.assertEqual(sum(p < start for p in values), r["strict"])
                self.assertEqual(values.count(start), r["equal"])
            q = [0] * len(g.active)
            lines = data.splitlines()
            payload = lines[: -len(trees)]
            for line in lines[-len(trees) :]:
                payload.extend([line, " ".join(str(i) for i in q)])
            raw = run(
                [self.folder / "tbr", "0"],
                input="\n".join(payload) + "\n",
                text=True,
                capture_output=True,
                check=True,
            )
            rows, wins, final = report(
                g, raw.stdout, [(0, q)] * len(trees), [g.score(t) for t in trees]
            )
            for i, (t, r, u) in enumerate(zip(trees, rows, final, strict=True)):
                vals = [(cost(z, seqs), flag) for z, flag in reconnect(g.display(t))]
                before = g.score(t)
                self.assertEqual(len(vals), r["pairs"])
                self.assertEqual(
                    sorted(p for p, _ in vals if p < before),
                    sorted(x["price"] for x in wins if x["idx"] == i),
                )
                self.assertEqual(sum(f and p < before for p, f in vals), r["both"])
                self.assertEqual(min(before, min(v for v, _ in vals)), g.score(u))

    def test_repair(self):
        fixture(self.folder, 76)
        g = Forest(self.folder)
        targets = [(i, [(v + i) % 3 for v in g.active]) for i in range(3)]
        data = serialize(g, [g.witness] * 3, 8, 7).splitlines()
        payload = data[:-3]
        for (_, q), line in zip(targets, data[-3:], strict=True):
            payload.extend([line, " ".join(str(i) for i in q)])
        for mode in [1, 2, 5]:
            raw = run(
                [self.folder / "tbr", str(mode)],
                input="\n".join(payload) + "\n",
                text=True,
                capture_output=True,
                check=True,
            )
            rows, _, final = report(g, raw.stdout, targets)
            self.assertTrue(all(g.score(t) <= g.start for t in final))
            self.assertTrue(all(r["excess"] >= 0 for r in rows))


if __name__ == "__main__":
    unittest.main()
