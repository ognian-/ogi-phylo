"""Small exact controls for the joint projection proposal filter."""

import subprocess
import unittest
from itertools import combinations
from pathlib import Path
from tempfile import TemporaryDirectory

import numpy as np
from cursors_branch_audit import obstruction
from cursors_branch_price import price


class TestCycles(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        temp = TemporaryDirectory()
        cls.addClassCleanup(temp.cleanup)
        cls.lib = Path(temp.name) / "probe.so"
        subprocess.run(
            [
                "g++",
                "-std=c++20",
                "-O2",
                "-shared",
                "-fPIC",
                "-DDIFFERENTIAL_SCAN",
                str(Path(__file__).with_name("cursors_branch.cpp")),
                "-o",
                str(cls.lib),
            ],
            check=True,
        )

    def verify(self, raw, keys):
        q = np.zeros((len(keys), 65), dtype=np.int32)
        for i, k in enumerate(keys):
            q[i, : len(k) + 1] = len(k), *k
        hits, stats = price(
            self.lib,
            raw,
            q,
            np.zeros((len(keys), 61)),
            np.zeros(len(keys)),
            len(keys),
            True,
            len(keys) ** 2,
        )
        result = {(i, j): r for i, j, r, *_ in hits}
        self.assertEqual(stats[:, 0].sum(), len(keys) * (len(keys) - 1) // 2)
        for i, j in combinations(range(len(keys)), 2):
            witness = obstruction(raw, keys[i], keys[j])
            self.assertEqual(result.get((i, j), 0), len(witness["cycles"]))
        return result

    def test_long_cycle(self):
        # C6 with duplicated observations and no rectangle.
        words = np.array(
            [(0, 0), (0, 1), (1, 1), (1, 2), (2, 2), (2, 0)], dtype=np.uint8
        )
        raw = np.zeros((667, 298), dtype=np.uint8)
        raw[:2] = words[np.arange(298) % 6].T
        self.assertEqual(self.verify(raw, [(0,), (1,), (0, 1)]), {(0, 1): 1})

    def test_uneven(self):
        rng = np.random.default_rng(907)
        raw = rng.integers(0, 4, (667, 298), dtype=np.uint8)
        raw[1::2, 10:] = 0
        # A worst-case 149 classes repeated twice each.
        for j in range(4):
            raw[j] = ((np.arange(298) // 2) >> (2 * j)) & 3
        self.verify(
            raw,
            [
                (0, 1, 2, 3),
                (4,),
                (0,),
                (1, 4, 8),
                (2, 4, 9),
                (3, 10),
                (6, 7),
                (0, 1),
                (12, 13, 14),
            ],
        )


if __name__ == "__main__":
    unittest.main()
