"""Small independent controls for replacement-aware pair and compatibility probes."""

import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

import numpy as np
from repairs_growth_aho import conflicts
from repairs_growth_check import evaluate
from repairs_growth_edit import adapt, rank
from repairs_growth_paid import sample
from repairs_growth_paths import forces, support_masks, witness


class Controls(unittest.TestCase):
    def test_overlap_price(self):
        points = np.array([[1, 0, 1], [1, 1, 1], [1, 2, 1]], dtype=int)
        row = [-1, -2, 2, 1, 1, [0, 1], [1, 2]]
        self.assertEqual(evaluate([row], points).tolist(), [[2, 0, -2]])

    def test_panel_stable(self):
        x = np.zeros((4, 667), int)
        x[:, 0] = [0, 2, 3, 7]
        self.assertEqual(sample(x, 3)[:, 0].tolist(), [0, 7, 3])

    def test_omit_before_restoring(self):
        key = (0, 1, 2, 3)
        rows = adapt([key], [1, 8], [1, 4], 2)
        self.assertEqual(rows[key, 8], [key])
        self.assertIn((0, 2, 4), rows[key, 1])
        self.assertTrue(all(1 not in k for k in rows[key, 1]))

    def test_edge_disjoint(self):
        a = np.array([[0, 0, 1, 1, 2, 2], [0, 1, 0, 1, 0, 1]])
        paths = [(0, 1), (2, 3), (4, 5)]
        m = support_masks(a, [(0,)])
        self.assertEqual(witness(m, paths, 3, 20)[0], paths)
        self.assertEqual(forces(m, paths[0], (1, 2)), 0)
        self.assertIsNone(witness(m, paths, 4, 20)[0])


@unittest.skipUnless(shutil.which("g++"), "requires a C++20 compiler")
class Kernel(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(cls.temp.cleanup)
        cls.folder = Path(cls.temp.name)
        for tag in ("rank", "aho"):
            src = Path(__file__).with_name(f"repairs_growth_{tag}.cpp")
            subprocess.run(
                [
                    "g++",
                    "-std=c++20",
                    "-fPIC",
                    "-shared",
                    str(src),
                    "-o",
                    str(cls.folder / f"{tag}.so"),
                ],
                check=True,
            )

    def test_nullity(self):
        raw = np.zeros((667, 298), np.uint8)
        raw[0, :6] = [0, 0, 0, 1, 1, 1]
        raw[1, :6] = [0, 1, 2, 0, 1, 2]
        raw[2, :6] = [0, 0, 0, 0, 0, 1]
        ans = rank(
            raw, [(0,), (1,), (2,)], [(0, 1), (1, 0), (0, 2)], self.folder / "rank.so"
        )
        self.assertEqual(ans.tolist(), [2, 2, 0])

    def test_rooted_conflict(self):
        raw = np.zeros((667, 298), np.uint8)
        raw[0, :4] = [0, 0, 1, 1]
        raw[1, :4] = [0, 1, 0, 1]
        p = np.zeros((2, 65), np.int32)
        p[:, 0] = 1
        p[1, 1] = 1
        self.assertFalse(conflicts(self.folder / "aho.so", raw, p[:1])[0].any())
        v, _ = conflicts(self.folder / "aho.so", raw, p)
        self.assertTrue(v[:4].any(axis=1).all())


if __name__ == "__main__":
    unittest.main()
