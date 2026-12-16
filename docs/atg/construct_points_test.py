"""Small regressions for iterative integer repair, row identity and exact repricing."""

import unittest
from fractions import Fraction
from types import SimpleNamespace
from unittest.mock import patch

import construct_points as c
import construct_points_check as checker
import construct_points_retry as retry


class RepairTest(unittest.TestCase):
    def test_face_switch(self):
        rows = {0: ({1: 1, 2: 1, 3: 1}, 2), 1: ({1: 1, 2: 1}, 1)}
        points = c.faces(rows, {1: 2}, 73, 8)
        self.assertEqual(points, [{1: 2}, {1: 1, 3: 1}])
        for p in points:
            c.check(rows, 2, p)
        self.assertEqual(c.faces(rows, {1: 1, 3: 1}, 73, 1), [{1: 1, 3: 1}])

    def test_domain_and_scale(self):
        rows = {0: ({1: Fraction(1, 2), (0, 0): -1}, Fraction(1, 2))}
        bank = c.scaled(rows)
        self.assertEqual(bank, {0: ({1: 1, (0, 0): -2}, 1)})
        c.check(bank, 3, {1: 3, (0, 0): 1})
        for p in ({2: 3}, {1: 3.0}, {1: 3, (0, 0): 2}, {1: 2}):
            with self.assertRaises(ValueError):
                c.check(bank, 3, p)

    def test_repair_and_survival(self):
        extra = {1: ({2: 1}, 1)}
        rows = {0: ({1: 1, 2: 1}, 1)} | extra
        panel, stats = c.regenerate(rows, extra, 1, [{1: 1}], 1, 3, 5)
        self.assertEqual(panel, [{2: 1}])
        self.assertEqual(stats["attempts"][0][2], "checked")
        more, stats = c.regenerate(rows, extra, 1, [{1: 1}, {2: 1}], 1, 3, 5)
        self.assertEqual(more, panel)
        self.assertEqual(stats, {"carried": 1, "attempts": [], "count": 1})

    def test_timeout_is_not_proof(self):
        rows = {0: ({1: 1, 2: 1}, 1), 1: ({2: 1}, 1)}
        with patch.object(c, "milp", return_value=SimpleNamespace(x=None, status=1)):
            panel, stats = c.regenerate(rows, {1: rows[1]}, 1, [{1: 1}], 1, 3, 5)
        self.assertFalse(panel)
        self.assertEqual([x[2] for x in stats["attempts"]], ["timeout"] * 3)
        with (
            patch.object(c, "milp", return_value=SimpleNamespace(x=[0, 0], status=0)),
            self.assertRaises(ValueError),
        ):
            c.repair(rows, 1, {1: 1}, {1, 2}, 1)

    def test_mixed_recipe(self):
        labels = ("m", (((1, 10), (1, 20), (3, 12)), 1))
        shape = ("q", ((0, 1, 2, 3), ((1, 1), (4, 1))))
        cut = ("g", (3, ((labels, 2), (shape, 1))))
        self.assertEqual(checker.unkey(*checker.canonical(c.describe(cut))), cut)
        self.assertEqual(
            c.recipe({"kind": "g", "index": 3, "terms": "0:2,1:1"}, [labels, shape]),
            cut,
        )
        self.assertEqual(
            c.recipe({"kind": "q", "index": 4, "terms": "0:0,0:1,0:2,0:3,1:1,4:1"}, []),
            shape,
        )
        with self.assertRaises(ValueError):
            checker.add({}, [c.describe(labels)], [], [], {})

    def test_exact_charge(self):
        rows = {("w", i): ({i: 1, (i + 1) % 3: 1}, 1) for i in range(3)}
        m = dict.fromkeys(rows, Fraction(1, 2))
        obj = c.charge(rows, 0, m)
        self.assertEqual(c.score(obj), 2)
        self.assertEqual(obj["total"], "3/2")
        self.assertEqual(obj["bonus"], "1/2")
        self.assertEqual(obj["prime"], 2)
        self.assertEqual(obj["endpoint"], 2)
        self.assertEqual(c.pack_lp(rows, 0)[0], Fraction(3, 2))
        result = retry.solve(rows, 0, 2, m, 3)
        self.assertEqual(result["status"], "checked")
        checker.check_panel(c.scaled(rows), 2, result["points"])

    def test_zero_room(self):
        rows = {0: ({1: 1, 2: 1}, 2), 1: ({1: 1, 3: 1}, 1)}
        keys, constraints, _, _ = retry.reduce(rows, 0, 2, {0: Fraction(1)})
        self.assertEqual(set(keys), {1, 2})
        self.assertEqual(constraints[0].ub[0], 2)


if __name__ == "__main__":
    unittest.main()
