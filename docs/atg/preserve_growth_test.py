"""Small regression cases for branch-aware growth and soft parity prices."""

import subprocess
import unittest
from pathlib import Path
from tempfile import TemporaryDirectory
from types import SimpleNamespace

import construct_records_bank as banks
import numpy as np
from active_parity_project import incidence
from bundles_connect import metric
from foundry_parity_round import round_pairs
from preserve_growth_cuts import bits, dependencies
from preserve_growth_frontier import priority, sparse
from preserve_growth_profile import profile
from scipy.sparse import csr_matrix


class Checks(unittest.TestCase):
    def test_exact_contact_recurrence(self):
        with TemporaryDirectory() as d:
            binary = Path(d) / "price.so"
            subprocess.run(
                [
                    "g++",
                    "-std=c++20",
                    "-shared",
                    "-fPIC",
                    Path(__file__).with_name("preserve_growth_metric.cpp"),
                    "-o",
                    binary,
                ],
                check=True,
            )
            rng = np.random.default_rng(42)
            # The fast recurrence must agree with the dense subset DP even
            # when the minimizing cover contains overlapping contact masks.
            for names in [6, 10, 16, 24, 64]:
                raw = rng.integers(0, 2, size=(14, names), dtype=np.uint8)
                for _ in range(2):
                    rows = [
                        tuple(sorted(rng.choice(14, n, replace=False)))
                        for n in range(2, 14)
                    ]
                    np.testing.assert_array_equal(
                        sparse(binary, raw, rows), metric(binary, raw, rows)
                    )
            with self.assertRaises(ValueError):
                sparse(binary, raw, [(1, 1)])

    def test_menu_cross_check(self):
        with TemporaryDirectory() as d:
            root = Path(d)
            points = np.zeros((2, 1441), dtype=np.int64)
            points[:, 0] = [1, 2]
            points[:, 2] = 248
            # Introducing a violated support once or several times has the
            # same effect. Occurrence columns pass through unchanged.
            points[1, 800] = 2
            args = SimpleNamespace(
                points=root / "p", menus=[root / "a", root / "b"], output=root / "out"
            )
            args.points.write_bytes(banks.wire(points))
            args.menus[0].write_text("[[[0,1],1],[[0,1],2]]")
            args.menus[1].write_text("[[[0,1],2]]")
            np.testing.assert_array_equal(profile(args), [1, 0])
            np.testing.assert_array_equal(
                banks.decode(args.output.read_bytes(), b"POINTS2"), points[1:]
            )
            args.output = None
            args.menus[1].write_text("[[[0,1],2.5]]")
            with self.assertRaises(ValueError):
                profile(args)
            args.menus[1].write_text("[[[0,0],2]]")
            with self.assertRaises(ValueError):
                profile(args)

    def test_priority(self):
        # At equal LP violation, pricing more alternative branches matters.
        gaps = np.array([[0.2, 1, -1], [0.2, 1, 1], [0.2, 5, -1]])
        weights = np.array([0.5, 0.5])
        np.testing.assert_allclose(priority(gaps, 0.0, weights), 0.2)
        score = priority(gaps, 0.5, weights)
        self.assertGreater(score[1], score[0])
        self.assertEqual(score[0], score[2])

    def test_odd_low_coordinate(self):
        A = csr_matrix([[1, 1, 0, -1], [0, 1, 1, 0], [1, 0, 1, 0]], dtype=np.int64)
        x = np.array([0.6, 0.6, 0.4, 0.2])
        rhs = np.ones(3, dtype=np.int64)
        loss = A @ x - rhs
        codes = {0: 1 + 2 + 4 + 16, 1: 1 + 4 + 8, 2: 1 + 2 + 8}
        self.assertEqual(list(dependencies(codes, [0, 1, 2], 31, loss, x, 5)), [])
        occ = list(dependencies(codes, [0, 1, 2], 15, loss, x, 5))
        self.assertEqual(len(occ), 1)
        row, v = occ[0]
        self.assertAlmostEqual(v, 0.4)
        matrix, b = round_pairs(A, rhs, incidence([row], 3))
        self.assertAlmostEqual(v, (b - matrix @ x)[0])

    def test_residual_penalty(self):
        codes = {0: 3}
        self.assertEqual(list(dependencies(codes, [0], 1, [0.4], [0.7], 2)), [])
        self.assertEqual(list(bits((1 << 67) + (1 << 16) + 1)), [0, 16, 67])
