"""Small certificate and regression checks for projection imports and pricing."""

import unittest
from contextlib import redirect_stdout
from io import StringIO
from types import SimpleNamespace
from unittest.mock import patch

import numpy as np
import shift_points as study
import shift_points_learn as learn
from construct_records_bank import Bank
from scipy.sparse import csr_matrix


class CounterexampleTest(unittest.TestCase):
    def setUp(self):
        # Either column can buy the initial unit, but both must be paid after
        # imposing the two independent singleton inequalities.
        self.bank = Bank(
            2,
            11005,
            csr_matrix(np.array([[1, 1]], dtype=np.int64)),
            np.array([1], dtype=np.int64),
            {},
        )
        self.rows = {0: ({1: 1}, 1), 1: ({2: 1}, 1)}
        self.eye = np.eye(2, dtype=np.int64)

    def test_wire(self):
        key = "q", ((0, 3, 7, 9), ((2, 1), (5, 2)))
        self.assertEqual(
            study.wire({key: ({2: 1, 5: 2}, 3)}, 6),
            b"PROJECTIONS1 6 1\nQ 4 2 3 0 3 7 9 2 1 5 2\n",
        )
        with self.assertRaises(ValueError):
            study.wire({key: ({2: 1, 5: 1}, 3)}, 6)

    def test_disjoint(self):
        np.testing.assert_array_equal(study.evaluate(self.rows, self.eye), self.eye - 1)
        self.assertEqual(learn.panels(self.bank, self.rows, self.eye), [(1,), (0,)])
        for p in (self.eye * 2, np.tile(self.eye[0], (2, 1)), self.eye * 0):
            with self.assertRaises(ValueError):
                learn.panels(self.bank, self.rows, p)
        with self.assertRaises(ValueError):
            learn.panels(self.bank, {0: ({1: 1}, 1)}, self.eye)

    def test_recover(self):
        with redirect_stdout(StringIO()):
            panel, stats = learn.regenerate(self.bank, self.rows, 5)
        self.assertEqual(set(learn.panels(self.bank, self.rows, panel)), {(0,), (1,)})
        self.assertEqual(len(stats), 2)
        stop, _ = learn.upper(self.bank, self.rows, 5)
        np.testing.assert_array_equal(stop, [[1, 1]])

    def test_disjoint_replacement_cost(self):
        full = learn.matrices(self.bank, self.rows)
        fixed = learn.reduced(full, 2, 1)
        p, stats = learn.solve(full, 2, 11006, *fixed, {0}, 5, 0)
        np.testing.assert_array_equal(p, [1, 0])
        self.assertEqual(stats["violated"], [1])
        np.testing.assert_array_equal(stats["tight"], [0])

    def test_timeout_and_bad_output(self):
        full = learn.matrices(self.bank, self.rows)
        args = full, 2, 11006, *learn.reduced(full, 2, 1), set(), 5, 0
        with patch.object(
            learn, "milp", return_value=SimpleNamespace(x=None, status=1)
        ):
            p, stats = learn.solve(*args)
            self.assertIsNone(p)
            self.assertEqual(stats["status"], 1)
        with (
            patch.object(
                learn, "milp", return_value=SimpleNamespace(x=np.ones(4), status=0)
            ),
            self.assertRaises(ValueError),
        ):
            learn.solve(*args)


if __name__ == "__main__":
    unittest.main()
