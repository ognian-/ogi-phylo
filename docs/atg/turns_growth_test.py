"""Small checks of compressed corner recovery and repeated site charging."""

import itertools
import subprocess
import tempfile
import unittest
from pathlib import Path

import numpy as np
from turns_growth import screen
from turns_growth_check import append, grade
from turns_growth_picks import pick
from turns_growth_power import select


class Corners(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        cls.work = Path(tmp.name)
        for tag in ["index", "picks", "invert"]:
            src = Path(__file__).with_name(f"turns_growth_{tag}.cpp")
            subprocess.run(
                [
                    "g++",
                    "-std=c++20",
                    "-O1",
                    "-fPIC",
                    "-shared",
                    src,
                    "-o",
                    cls.work / (tag + ".so"),
                ],
                check=True,
            )

    def test_exact(self):
        rng = np.random.default_rng(108)
        raw = np.zeros((667, 298), np.uint8)
        raw[:6, :11] = rng.integers(0, 3, size=(6, 11))
        raw[6, :11] = 1
        data = np.array(list(itertools.combinations(range(6), 2)))
        q = np.zeros((len(data), 65), np.int32)
        q[:, 0] = 3
        q[:, 1:3] = data
        q[:, 3] = 6
        labels = [list(map(tuple, raw[row].T[:11])) for row in data]

        # All other tips form a single largest repeated class. The marker
        # site keeps it separate from every test tip.
        def possible(t, v, u, w):
            return any(a[t] == a[v] and a[u] == a[w] and a[t] != a[u] for a in labels)

        expected = {
            (t, u, v, w)
            for t, u, v, w in itertools.permutations(range(11), 4)
            if u < v and possible(t, v, u, w) and possible(t, u, v, w)
        }
        self.assertTrue(expected)
        _, corners = screen(raw, q, self.work / "index.so", cap=20000)
        self.assertEqual(expected, set(map(tuple, corners)))
        q = np.concatenate([q] * 10)
        a, c = pick(raw, q, corners, self.work / "picks.so", 7)
        b, d = pick(raw, q, corners, self.work / "invert.so", 7)
        np.testing.assert_array_equal(a, b)
        np.testing.assert_array_equal(d, np.minimum(c, 7))
        masks = rng.integers(0, 8, size=len(q), dtype=np.uint64)
        direct, _ = pick(raw, q, corners, self.work / "picks.so", len(q))
        ans, _ = pick(raw, q, corners, self.work / "invert.so", 4, masks)
        for k in range(4):
            good = (direct >= 0) & ((masks[direct] & (1 << k)) > 0)
            first = np.where(good, direct, len(q)).min(axis=2)
            np.testing.assert_array_equal(
                ans[:, :, k], np.where(first == len(q), -1, first)
            )

    def test_tamper(self):
        raw = np.zeros((667, 298), np.uint8)
        q = np.zeros((1, 65), np.int32)
        q[0, 0] = 33
        with self.assertRaises(ValueError):
            screen(raw, q, self.work / "index.so", cap=10)


class Pricing(unittest.TestCase):
    def test_overlap(self):
        labels = [[0, 1, 1, 1, 1, [1, 2], [2, 3]]]
        x = np.zeros((2, 1441), np.int64)
        x[:, 2] = 1
        x[0, 1] = 1
        x[:, 0] = 252 - x[:, 1:667].sum(axis=1)
        self.assertEqual(grade(labels, x).tolist(), [[False, True]])
        labels[0][6] = [1, 2]
        with self.assertRaises(ValueError):
            append(" weight_rows=3 ", labels)

    def test_second(self):
        hits = np.array([[0, 1, 1], [0, 2, 2], [0, 3, 2], [0, 4, 3]])
        gap = np.array([[0, 0], [1, 0], [1, 2], [0, 1], [2, 3]])
        chosen = select(hits, gap, np.array([0.0, 0.0, 0.2, 0.1, 2.1]))
        self.assertEqual(chosen, [1, 2])


if __name__ == "__main__":
    unittest.main()
