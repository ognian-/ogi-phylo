"""Small signed parity checks and contact-network controls."""

import itertools
import subprocess
import tempfile
import unittest
from pathlib import Path
from types import SimpleNamespace

import numpy as np
from construct_records_bank import Bank
from foundry_parity import alias
from foundry_parity_control import screen
from foundry_parity_repair import project
from foundry_parity_round import parity, round_pairs
from scipy.sparse import csr_matrix


class Checks(unittest.TestCase):
    def test_project_signed(self):
        # The occurrence increment can spoil an initially feasible row.
        # Distinct fixed columns can leave identical reduced rows.
        rows = csr_matrix([[1, 0, -1], [1, 2, -1], [1, 0, 0], [1, 2, 0]])
        full = Bank(2, 0, rows, np.array([0, 2, 1, 1]), {})
        lo = np.array([0, 1, 0])
        free, count, raw = project(full, lo, lo + np.array([1, 0, 1]))
        self.assertEqual(free.tolist(), [0, 2])
        self.assertEqual(count, 3)
        self.assertEqual(len(raw), 2)
        for z in itertools.product(range(2), repeat=2):
            x = lo.copy()
            x[free] += z
            self.assertEqual(
                (raw[:, :-1] @ z >= raw[:, -1]).all(),
                (full.evaluate(x[None, :]) >= 0).all(),
            )

    def test_signed_triangle(self):
        # The zero-priced occurrence has odd negative load before rounding.
        A = csr_matrix([[1, 1, 0, -1], [0, 1, 1, 0], [1, 0, 1, 0]], dtype=np.int64)
        B = np.ones(3, dtype=np.int64)
        x = np.array([0.5, 0.5, 0.5, 0])
        s = SimpleNamespace(A=A, B=B)
        self.assertEqual(parity(s, x, np.ones(3), 3, 3, 3, passes=1), [(0, 1, 2)])
        W = csr_matrix([[1, 1, 1]], dtype=np.int64)
        mat, rhs = round_pairs(A, B, W)
        self.assertEqual(mat.toarray().tolist(), [[1, 1, 1, 0]])
        self.assertEqual(rhs.tolist(), [2])
        for z in itertools.product(range(3), repeat=4):
            if (A @ z >= B).all():
                self.assertTrue((mat @ z >= rhs).all())

    def test_old_cuts_are_excluded(self):
        s = SimpleNamespace(
            A=csr_matrix([[2]], dtype=np.int64), B=np.ones(1, dtype=np.int64)
        )
        self.assertEqual(parity(s, np.array([0.5]), np.ones(1), 1, 1, 0, passes=1), [])

    def test_invalid_cut(self):
        for A, B, W in [
            ([[1], [2]], [1, 1], [[1, 1]]),
            ([[1], [2]], [1, 1], [[2, 1]]),
            ([[-(2**63)]], [1], [[1]]),
            ([[2**62], [2**62]], [1, 2], [[1, 1]]),
        ]:
            with self.assertRaises(ValueError):
                round_pairs(
                    csr_matrix(A, dtype=np.int64),
                    np.array(B, dtype=np.int64),
                    csr_matrix(W, dtype=np.int64),
                )

    def test_alias_distinct(self):
        s = SimpleNamespace(
            codes=[(0, 0, 1), (0, 0, 1), (0, 1, 1)],
            keys={0: (0, 2), 1: (0, 1, 2)},
            B=[1, 2],
        )
        self.assertEqual(alias(s, np.array([1.0, 0.0, 0.0])), {(1, 2): 1})
        self.assertEqual(alias(s, np.array([1.0, 1.0, 0.0])), {})

    def test_disconnected_minimum_cover(self):
        with tempfile.TemporaryDirectory() as d:
            lib = Path(d) / "screen.so"
            subprocess.run(
                [
                    "g++",
                    "-std=c++20",
                    "-shared",
                    "-fPIC",
                    str(Path(__file__).with_name("foundry_parity_contact.cpp")),
                    "-o",
                    lib,
                ],
                check=True,
            )
            words = [68, 81, 256, 261, 272, 273, 325]
            raw = np.array(
                [[(w >> (2 * j)) & 3 for w in words] for j in range(5)], dtype=np.uint8
            )
            self.assertEqual(
                screen(lib, [(0, 1, 2, 3, 4)], raw).tolist(), [[7, 4, 2, 1]]
            )
            with self.assertRaises(ValueError):
                screen(lib, [(0, 0)], raw)
            # Exhaust the remaining binary cube to check that two new
            # vertices never connect all seven observations.
            cube = {
                sum(b << (2 * j) for j, b in enumerate(bits))
                for bits in itertools.product(range(2), repeat=5)
            }
            for pair in itertools.combinations(cube - set(words), 2):
                unreached = set(words) | set(pair)
                pending = [unreached.pop()]
                while pending:
                    w = pending.pop()
                    reached = {v for v in unreached if (v ^ w).bit_count() == 1}
                    pending.extend(reached)
                    unreached -= reached
                self.assertTrue(unreached)


if __name__ == "__main__":
    unittest.main()
