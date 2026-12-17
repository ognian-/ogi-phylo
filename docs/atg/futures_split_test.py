"""Small exhaustive and differential checks for the frozen split study."""

import itertools
import sys
import unittest
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory

import numpy as np
from construct_records_bank import Bank
from futures_split_bind import bind
from futures_split_clause import extract
from futures_split_fit import cap_value
from futures_split_local import solve
from futures_split_scan import scan
from preserve_branch import bi
from scipy import sparse

LIB = None


class SplitChecks(unittest.TestCase):
    def test_exact(self):
        # The fourth coordinate is a nonobjective occurrence count. Enumerate
        # all corners and all interior integers for an independent box check.
        rng = np.random.default_rng(59)
        box = [(0, 2, True), (1, 0, False), (1, 2, True), (3, 1, False)]
        for _ in range(24):
            rows = rng.integers(-2, 3, (8, 4))
            rhs = rng.integers(0, 5, 8)
            b = Bank(3, 7, sparse.csr_matrix(rows), rhs, {})
            y = rng.integers(0, 3 * bi.UNIT, 8)
            mass = [[i, int(c)] for i, c in enumerate(y) if c]
            for cap in (3, 4):
                want = min(
                    (7 + sum(x[:3])) * bi.UNIT + int((rhs - rows @ x) @ y)
                    for x in itertools.product(
                        range(3), range(1, 3), range(cap + 1), range(2, cap + 1)
                    )
                )
                self.assertEqual(cap_value(b, mass, box, cap), want)

    def test_clause(self):
        # 2x + y >= 3 and x + y <= 2 implies x >= 1. The y upper
        # bound in the input branch has no effect on the extracted rule.
        b = Bank(2, 0, sparse.csr_matrix([[2, 1]]), np.array([3]), {})
        rule = extract(b, [[0, bi.UNIT]], [(0, 0, True), (1, 1, True)], 2)
        self.assertEqual(rule["terms"], [(1, 0, bi.UNIT)])
        for x, y in itertools.product(range(3), repeat=2):
            if 2 * x + y >= 3 and x + y <= 2:
                self.assertGreaterEqual(bi.UNIT * x, rule["threshold"])

    def test_lp(self):
        b = Bank(
            3,
            0,
            sparse.csr_matrix([[1, 1, 0], [1, 0, 1], [0, 1, 1]]),
            np.ones(3, dtype=np.int64),
            {},
        )
        for box, n in [([], 3), ([(0, 0, True)], 4), ([(0, 0, False)], 4)]:
            m, _, _ = solve(b, np.arange(3), box)
            self.assertEqual(2 * cap_value(b, m, box, 252), n * bi.UNIT)

    def test_scan(self):
        lib = LIB
        if lib is None:
            tmp = TemporaryDirectory()
            self.addCleanup(tmp.cleanup)
            lib = Path(tmp.name) / "scan.so"
            source = Path(__file__).with_name("futures_split_scan.cpp")
            run(
                [
                    "g++",
                    "-std=c++20",
                    "-shared",
                    "-fPIC",
                    "-ffp-contract=off",
                    source,
                    "-o",
                    lib,
                ],
                check=True,
            )
        rng = np.random.default_rng(335)
        for width in (1, 9, 47):
            x = rng.integers(0, 7, (width, 10)) / 8
            A = rng.integers(0, 4, (35, 10))
            rhs = rng.integers(3, 6, 35)
            O = rng.integers(-1, 2, (35, 2))
            b = Bank(10, 8, sparse.csr_matrix(np.c_[A, O]), rhs, {})
            s = scan(lib, b, x, 4)
            g = np.maximum(0, rhs[:, None] - A @ x.T)
            g[np.any(O > 0, axis=1)] = 0
            ids = np.argsort(-g.T, axis=1, kind="stable")[:, :4]
            prices = np.take_along_axis(g.T, ids, axis=1)
            ids[prices == 0] = -1
            for key, expect in [
                ("counts", (g > 0).sum(axis=1)),
                ("misses", (g > 0).sum(axis=0)),
                ("total", g.sum(axis=1)),
                ("worst", g.max(axis=1)),
                ("choice", ids),
                ("price", prices),
            ]:
                np.testing.assert_array_equal(s[key], expect)

    def test_ordinal(self):
        weights = {2: ({1: 1, 2: 1}, 2), 3: ({3: 1}, 1)}
        text = "topology_certify_hybrid S ordinal=4 kind=r index=1 n=0 d=1 terms=2:3"
        claim = [[[0, 1], [2]], [2, 1], 1]
        self.assertEqual(bind(claim, text, weights, 4), "r")
        for mutation in (
            text.replace("index=1", "index=2"),
            text.replace("2:3", "2:2"),
        ):
            with self.assertRaises((ValueError, RuntimeError, AssertionError)):
                bind(claim, mutation, weights, 4)


if __name__ == "__main__":
    LIB = Path(sys.argv.pop(1))
    unittest.main()
