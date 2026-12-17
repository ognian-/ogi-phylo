"""Small exact controls for the d10 pricing and transfer screens."""

import subprocess
import tempfile
import unittest
from pathlib import Path

import numpy as np
from repairs_branch import claim, key
from repairs_branch_moves import moves
from scipy import sparse


class Controls(unittest.TestCase):
    def test_duplicates(self):
        ordinary = [[[1, 2], [2, 4], [4, 5]], [3, 4, 5], 2]
        self.assertEqual(claim(ordinary), ([1, 2, 2, 4, 4, 5], 14))
        swapped = [[ordinary[0][1], ordinary[0][0], ordinary[0][2]], [4, 3, 5], 2]
        self.assertEqual(key(ordinary), key(swapped))
        self.assertNotEqual(key([*ordinary, "u"]), key([*swapped, "u"]))
        self.assertNotEqual(key([*ordinary, "u"]), key(ordinary))

    def test_moves(self):
        with tempfile.TemporaryDirectory() as tmp:
            lib = Path(tmp) / "moves.so"
            subprocess.run(
                [
                    "g++",
                    "-std=c++20",
                    "-fPIC",
                    "-shared",
                    str(Path(__file__).with_name("repairs_branch_moves.cpp")),
                    "-o",
                    str(lib),
                ],
                check=True,
            )
            rng = np.random.default_rng(74471)
            a = rng.integers(0, 4, (18, 667))
            m = sparse.csr_matrix(a)
            x = rng.integers(0, 3, 667)
            for minimum in [0, -1]:
                slack = rng.integers(minimum, 4, len(a))
                got = moves(lib, m, slack, x)
                for i in range(len(x)):
                    expected = (slack[:, None] - a[:, i, None] + a >= 0).all(axis=0) & (
                        x[i] > 0
                    )
                    self.assertTrue(np.array_equal(got[i], expected))


if __name__ == "__main__":
    unittest.main()
