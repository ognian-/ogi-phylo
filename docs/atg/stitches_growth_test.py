"""Small exhaustive controls for joint projection capacity and two-level prices."""

import itertools
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

import numpy as np
from stitches_growth_cuts import completions, edges, parts
from stitches_growth_lift import exact
from stitches_growth_signed import match, solve


def cube(words, width):
    return [sum(((u >> j) & 1) << (2 * j) for j in range(width)) for u in words]


class Controls(unittest.TestCase):
    def test_same_completion(self):
        graphs = completions(cube([0, 1, 2, 5, 10, 12], 4), 4, 1)
        self.assertEqual(len(graphs), 4)
        prices = [
            [len(parts(g, e, i)) - 1 - i.bit_count() for g, e in graphs]
            for i in [13, 4]
        ]
        self.assertEqual(sum(map(min, prices)), 1)
        self.assertEqual(exact(graphs, np.array([1, 0, 2, 1]), np.ones(4, int)), 2)


@unittest.skipUnless(shutil.which("g++"), "C++ compiler unavailable")
class NativeKernel(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(cls.temp.cleanup)
        cls.lib = Path(cls.temp.name) / "matroid.so"
        src = Path(__file__).with_name("stitches_growth.cpp")
        subprocess.run(
            ["g++", "-std=c++20", "-fPIC", "-shared", str(src), "-o", str(cls.lib)],
            check=True,
        )

    def test_all_small_capacities(self):
        # Exhaustive spanning tree oracle independent of the augmenting path order.
        rng = np.random.default_rng(16)
        for words in ([0, 1, 2, 3, 5, 7], [0, 1, 2, 3, 4, 5, 6, 7], [1, 2, 3, 4, 5, 6]):
            v = cube(words, 3)
            e = edges(v)
            costs = []
            for tree in itertools.combinations(e, len(v) - 1):
                if len(parts(v, tree)) == 1:
                    costs.append(np.bincount([c for _, _, c in tree], minlength=3))
            self.assertTrue(costs)
            for caps in itertools.product(range(1, 5), repeat=3):
                rng.shuffle(e)
                ans = match(self.lib, v, e, caps)[0]
                self.assertEqual(
                    ans, bool((np.asarray(costs) <= caps).all(axis=1).any())
                )

    def test_hidden(self):
        obs = cube([0, 1, 2, 5, 10, 12], 4)
        actual = np.ones(4, int)
        self.assertTrue(solve(self.lib, obs, actual + 1)["feasible"])
        self.assertFalse(solve(self.lib, obs, actual)["feasible"])


if __name__ == "__main__":
    unittest.main()
