"""Small exact regression fixtures for the d10 warm search."""

import io
import unittest
from contextlib import redirect_stdout
from itertools import combinations
from types import SimpleNamespace

import construct_records_bank as banks
import numpy as np
import preserve_branch as br
from preserve_branch_points import expand
from scipy import sparse


def bank(rows, rhs):
    return banks.Bank(
        len(rows[0]),
        0,
        sparse.csr_matrix(rows, dtype=np.int64),
        np.array(rhs, dtype=np.int64),
        {},
    )


def solver(b, count, target):
    params = SimpleNamespace(
        target=target,
        pivots=0,
        seconds=15,
        near=False,
        keep=5,
        batch=1,
        rounds=1,
        probes=3,
    )
    d = {"active": np.arange(count), "y": np.ones(count)}
    return br.Solver(b, d, np.zeros(b.columns, dtype=int), params)


class BranchProof(unittest.TestCase):
    def test_strong_trial_becomes_exact_leaf(self):
        # The fractional vertex cover of K4 has cost 2. Any integer cover
        # needs three units. One split at zero suffices on this instance.
        b = bank(
            [[int(i in edge) for i in range(4)] for edge in combinations(range(4), 2)],
            [1] * 6,
        )
        model = solver(b, 6, 2)
        with redirect_stdout(io.StringIO()):
            tree = model.visit("")
        leaves = br.bi.assess(b, 2, tree)
        self.assertEqual(len(leaves), 2)
        self.assertEqual(model.count["predicted"], 2)
        self.assertEqual([x["route"] for x in leaves], ["L", "R"])
        self.assertGreater(min(x["n"] for x in leaves), 2 * br.bi.UNIT)
        with self.assertRaises(ValueError):
            br.bi.assess(b, 2, [tree[0], tree[1], tree[3], tree[3]])

    def test_integer_solution_must_pay_omitted_rows(self):
        b = bank([[1, 1], [1, 0], [0, 1]], [1, 1, 1])
        restricted = solver(b, 1, 1)
        with redirect_stdout(io.StringIO()):
            tree = restricted.visit("")
        self.assertGreaterEqual(restricted.count["scans"], 2)
        self.assertEqual(len(br.bi.assess(b, 1, tree)), 1)
        full = solver(b, 1, 2)
        with redirect_stdout(io.StringIO()), self.assertRaises(br.bi.Survivor) as hit:
            full.visit("")
        self.assertEqual(hit.exception.args[0].tolist(), [1, 1])

    def test_tied_coordinates_are_not_always_substitutable(self):
        b = bank([[1, 1, 1], [2, 1, 2]], [1, 2])
        points = expand(b, np.array([[1, 0, 0]], dtype=np.int64), 4)
        self.assertEqual(points.tolist(), [[1, 0, 0], [0, 0, 1]])
        self.assertEqual(b.verify(points).tolist(), [1, 1])
        with self.assertRaises(ValueError):
            expand(b, points, 1)

    def test_unbalanced_split_loses_despite_one_easy_child(self):
        self.assertGreater(br.gain(0.5, 0.5, 0, 1), br.gain(0.1, 10, 0, 1))
        self.assertEqual(br.gain(0.5, 0.8, 0, 1), br.gain(0.8, 0.5, 0, 1))

    def test_no_proof_from_a_budget_stop(self):
        b = bank([[1, 1]], [1])
        model = solver(b, 1, 1)
        model.a.seconds = 0
        with self.assertRaises(br.Limit):
            model.visit("")


if __name__ == "__main__":
    unittest.main()
