"""Brute-force TBR distances on every fully named unrooted six-tip topology."""

import os
import unittest
from collections import Counter, deque
from itertools import combinations
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory

from futures_signal_test import canon
from reversals_signal_dp import price, solve
from turns_signal_test import reconnect


def serialize(tree, names):
    joins = []

    def visit(t):
        if isinstance(t, str):
            return names.index(t)
        x, y = map(visit, t)
        joins.append((x, y))
        return len(names) + len(joins) - 1

    visit(tree)
    return joins


def labels(names):
    # Every bipartition with the reference on the other side. Its score is
    # one exactly on the binary topologies displaying it.
    splits = [s for k in range(2, len(names)) for s in combinations(names, k)]
    return [tuple(int(x in s) for s in splits) for x in names + "#"]


def ancestors(tree):
    d = {tree: 0}
    q = deque([tree])
    while q:
        t = q.popleft()
        for u, _ in reconnect(t):
            c = canon(u)
            if c in d:
                continue
            q.append(c)
            d[c] = 1 + d[t]
    return d


def independent(tree, names):
    # Unordered Fitch score without the postorder serializer.
    def score(split):
        def step(u):
            if isinstance(u, str):
                return 1 + int(u in split), 0
            (a, x), (b, y) = map(step, u)
            return a & b or a | b, x + y + int(not a & b)

        a, cost = step(tree)
        return cost + int(not a & 1)

    return tuple(score(s) for k in range(2, len(names)) for s in combinations(names, k))


class Agreement(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        if os.environ.get("REVERSALS_BIN"):
            cls.bin = Path(os.environ["REVERSALS_BIN"]).resolve()
            return
        work = TemporaryDirectory()
        cls.addClassCleanup(work.cleanup)
        cls.bin = Path(work.name)
        here = Path(__file__).resolve().parent
        for src, binary in [
            ("reversals_signal.cpp", "filter"),
            ("reversals_signal_join.cpp", "narrow"),
        ]:
            run(
                [
                    os.environ.get("CXX", "g++"),
                    "-std=c++20",
                    "-O2",
                    here / src,
                    "-o",
                    cls.bin / binary,
                ],
                check=True,
            )

    def examine(self, trees, d, maximum):
        names = "abcde"
        data = labels(names)
        start = serialize(trees[0], names)
        goals = [independent(t, names) for t in trees]
        self.assertEqual(len(set(goals)), 105)
        self.assertEqual(tuple(price(data, start)), goals[0])
        body = [f"5 {len(data[0])} 1 1 5 0 0 0 {len(goals)}"]
        body.extend("".join(map(str, row)) for row in [data[-1], *data[:-1]])
        body.append(" ".join(str(x) for pair in start for x in pair))
        body.extend(" ".join(map(str, q)) for q in goals)
        text = "\n".join(body) + "\n"
        folder = self.bin
        with TemporaryDirectory() as work:
            cuts = Path(work) / "cuts"
            with cuts.open("w") as stream:
                for i, q in enumerate(goals):
                    _, _, archive = solve(
                        data, start, q, list(range(0, len(q), 4)), maximum, True
                    )
                    self.assertEqual(len(archive), len(set(archive)))
                    for c in archive:
                        print(i, len(c), *sorted(c), file=stream)
            offered = run(
                [folder / "filter", cuts],
                input=text,
                text=True,
                capture_output=True,
                check=True,
            )
            file = Path(work) / "open"
            file.write_text(offered.stdout)
            answer = run(
                [folder / "narrow", file, *os.environ.get("CHOICE", "").split()],
                input=text,
                text=True,
                capture_output=True,
                check=True,
            )
            found = {}
            totals = Counter()
            for line in answer.stdout.splitlines():
                p = line.split()
                if p[0] == "paid":
                    i, k, _, _, n = map(int, p[1:])
                    if n:
                        found[i] = min(k, found.get(i, k))
                        totals[k] += n
            self.assertEqual(found, {i: d[t] for i, t in enumerate(trees)})
            self.assertGreater(totals[4], 0)
            print("distance", Counter(d.values()), "positive constructions", totals)

    def test_distance(self):
        for tree in [(("a", "b"), ("c", ("d", "e"))), (((("a", "b"), "c"), "d"), "e")]:
            dist = ancestors(canon(tree))
            self.assertEqual(len(dist), 105)
            self.examine(list(dist), dist, 4)


if __name__ == "__main__":
    unittest.main()
