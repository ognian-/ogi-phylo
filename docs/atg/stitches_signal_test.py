"""Small independent exhaustive tests of path counts, recombination and terminal budgets."""

import os
import unittest
from itertools import combinations
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory

import numpy as np
from cursors_signal import Forest
from cursors_signal_test import cost, fixture, merge
from stitches_signal import BANK, payload
from stitches_signal_chart import Chart
from stitches_signal_condition import prepare
from turns_signal_test import reconnect


def all_trees(seq):
    if len(seq) == 1:
        yield seq[0]
    else:
        for i in range(len(seq) - 1):
            for xs in combinations(seq[1:], i):
                left = (seq[0], *xs)
                right = tuple(z for z in seq if z not in left)
                for x in all_trees(left):
                    for y in all_trees(right):
                        yield x, y


def evaluate(tree, data):
    if isinstance(tree, int):
        return [(1 << int(x), 0) for x in data[tree]]
    a, b = tree
    return [
        merge(x, y) for x, y in zip(evaluate(a, data), evaluate(b, data), strict=True)
    ]


def subs(t):
    if isinstance(t, int):
        return [frozenset((t,))]
    a, b = t
    l, r = subs(a), subs(b)
    return [l[0] | r[0]] + l + r


class Checks(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        if "SIGNAL_BIN" in os.environ:
            cls.home = Path(os.environ["SIGNAL_BIN"])
            return
        folder = TemporaryDirectory()
        cls.addClassCleanup(folder.cleanup)
        cls.home = Path(folder.name)
        for driver in ("seek", "condition", "pair"):
            suffix = "" if driver == "seek" else "_" + driver
            src = Path(__file__).with_name(f"stitches_signal{suffix}.cpp")
            run(["g++", "-std=c++20", "-O1", src, "-o", cls.home / driver], check=True)

    def test_scaffold(self):
        rng = np.random.default_rng(515)
        data = rng.integers(0, 2, size=(6, 7))
        data[0, :] = 0
        data[-1, :] = 1
        data[:, 0] = [0, 1, 1, 0, 0, 0]
        data[:, 1] = [0, 1, 1, 1, 0, 0]
        data[:, 6] = [0, 1, 2, 1, 0, 2]
        home = np.full(7, 5)
        goals = np.array([[1, 1, 2, 2, 2, 2, 3]])
        text, dims, anchors = prepare(data, home, goals, np.arange(7))
        groups = [
            p
            for k in [2, 3, 4]
            for p in combinations(range(7), k)
            if np.prod(dims[list(p)]) <= 16
        ]
        text += f"{len(groups)} 1\n" + "".join(
            " ".join(map(str, [len(p), *p])) + "\n" for p in groups
        )
        result = run(
            [self.home / "condition"],
            input=text,
            text=True,
            capture_output=True,
            check=True,
        )
        allowed = []
        costs = []
        self.assertEqual(len(anchors), 2)
        for t in all_trees(tuple(range(1, 6))):
            sets = subs(t)
            allowed.append({1, 2} in sets and {1, 2, 3} in sets)
            costs.append([z for _, z in evaluate((0, t), data)])
        costs = np.array(costs)
        for row in result.stdout.splitlines():
            paid, base, _, _, *cols = map(int, row.split())
            self.assertEqual(base, costs[:, cols].sum(1).min())
            self.assertEqual(paid, costs[allowed][:, cols].sum(1).min())

    def test_pair(self):
        with TemporaryDirectory() as d:
            seqs = fixture(Path(d), 3)
            g = Forest(Path(d))
            data = payload(
                g, [np.ones(len(g.active), dtype=int)], 8, 2, 887, g.start, 1, 3
            )
            direct = [(cost(z, seqs), z) for z, _ in reconnect(g.display(g.witness))]
            candidates = [v for v in direct if v[0] <= g.start]
            result = run(
                [self.home / "seek"],
                input=data,
                text=True,
                capture_output=True,
                check=True,
            )
            bank = next(
                row for row in result.stdout.splitlines() if row.startswith("bank ")
            )
            stats = dict(zip(BANK, map(int, bank.split()[1:]), strict=True))
            self.assertEqual(len(direct), stats["moves"])
            self.assertEqual(len(candidates), stats["through"])
            self.assertEqual(min(candidates, key=lambda x: x[0])[0], stats["cheapest"])
            result = run(
                [self.home / "pair"],
                input=data,
                text=True,
                capture_output=True,
                check=True,
            )
            achieved = int(result.stdout.splitlines()[-1].split()[2])
            best = min(
                min(cost(z, seqs) for z, _ in reconnect(t)) for _, t in candidates
            )
            self.assertEqual(achieved, min(best, stats["cheapest"], g.start))

    def test_chart(self):
        with TemporaryDirectory() as d:
            seqs = fixture(Path(d), 5)
            g = Forest(Path(d))
            chart = Chart(g)
            for x in range(1, chart.all + 1):
                if x.bit_count() < 2:
                    continue
                l = (x - 1) & x
                while l:
                    chart.note(l, x ^ l, -1)
                    l = (l - 1) & x
            found = chart.solve("test", Path(d) / "tree.pb")["price"]
            # Exhaust the smaller seven-tip chart with an eighth-tip sister constraint.
            tips = tuple(map(chr, range(97, 105)))
            sample = Chart(g)
            for x in range(1, chart.all + 1):
                if x.bit_count() < 2 or (x & 3 in [1, 2]):
                    continue
                l = (x - 1) & x
                while l:
                    if x == 3 or l & 3 in [0, 3]:
                        sample.note(l, x ^ l, -1)
                    l = (l - 1) & x
            # Compute the same constraint directly from its legal splits.
            from functools import cache

            @cache
            def all_costs(x):
                if x.bit_count() == 1:
                    return [tips[x.bit_length() - 1]]
                return [
                    (p, q)
                    for y in sample.edges[x]
                    if x == 3 or (x & 3 in [0, 3] and y & 3 in [0, 3])
                    for p in all_costs(y)
                    for q in all_costs(x ^ y)
                ]

            # Keep only legal edges before solving.
            for x in list(sample.edges):
                if x & 3 in [1, 2]:
                    del sample.edges[x]
                elif x != 3:
                    sample.edges[x] = {y for y in sample.edges[x] if y & 3 in [0, 3]}
            minimum = min(cost(t, seqs) for t in all_costs(chart.all))
            self.assertEqual(
                sample.solve("test", Path(d) / "tree2.pb")["price"], minimum
            )
            self.assertLessEqual(found, minimum)


if __name__ == "__main__":
    unittest.main()
