"""Small signed games with independently known optima."""

import tempfile
import unittest
from pathlib import Path

import numpy as np
from construct_records_bank import Bank
from foundry_face import Game, digest, read_index
from foundry_face_circuit import exact_slack
from foundry_face_exact import verify
from foundry_face_grade import reprice
from foundry_face_native import hint
from scipy.sparse import csr_matrix


def example():
    return Game(
        Bank(
            2,
            7,
            csr_matrix([[1, 1], [1, 0], [0, 2], [0, 1]]),
            np.array([2, 1, 4, 1]),
            {},
        )
    )


class Face(unittest.TestCase):
    def test_strictly_joint(self):
        game = example()
        before, x, mass = game.solve([0])
        self.assertAlmostEqual(before, 9)
        for subset in ([1], [2]):
            self.assertAlmostEqual(game.solve([0, *subset])[0], before)
            self.assertEqual(game.face([0], before, subset)[1].size, 0)
        margin, bundle, adverse = game.face([0], before, [2, 1])
        self.assertAlmostEqual(margin, 0.5, places=6)
        np.testing.assert_array_equal(bundle, [1, 2])
        np.testing.assert_allclose(game.weights, [0.5, 0.5])
        np.testing.assert_allclose(adverse, [0.5, 1.5], atol=2e-7)
        frame = {"before": before, "x": x, "mass": mass, "active": np.array([0])}
        result = reprice(game, frame, np.array([2, 1]))
        self.assertEqual(result["gain"], 1.0)
        self.assertEqual(
            int(sum((game.b - game.bank.rows @ x)[result["support"]] <= 1e-7)), 1
        )
        self.assertEqual(result["support"], result["after_paid"])

    def test_one_point_violation_need_not_pay(self):
        game = example()
        before, x, mass = game.solve([0])
        self.assertEqual(int(min(x)), 0)
        frame = {"before": before, "x": x, "mass": mass, "active": np.array([0])}
        result = reprice(game, frame, np.array([1, 3]))
        self.assertEqual(result["gain"], 0)
        self.assertEqual(result["support"], [])
        self.assertEqual(result["refit_cpu"], 0.0)

    def test_zero_candidate(self):
        game = example()
        self.assertEqual(game.solve([])[0], 7.0)
        self.assertEqual(game.face([], 7, [])[0], 0.0)
        self.assertEqual(game.face([], 7, [0])[1].tolist(), [0])

    def test_signed_occurrence_columns(self):
        # x-u >= 0, u>=1. Only x is priced. The never-positive third
        # column v may safely be set to zero.
        game = Game(
            Bank(1, 0, csr_matrix([[1, -1, -1], [0, 1, 0]]), np.array([0, 1]), {})
        )
        self.assertEqual(game.reps.tolist(), [0, 1])
        margin, bundle, _ = game.face([], 0.0, [0, 1])
        self.assertAlmostEqual(margin, 0.5, places=6)
        self.assertEqual(bundle.tolist(), [0, 1])
        self.assertEqual(game.solve(bundle)[0], 1.0)
        self.assertEqual(game.solve([1])[0], 0.0)

    def test_grouping_preserves_the_full_bank(self):
        game = Game(
            Bank(3, 0, csr_matrix([[1, 1, 1], [0, 0, 1]]), np.array([2, 3]), {})
        )
        self.assertEqual(game.reps.tolist(), [0, 2])
        margin, bundle, _ = game.face([0], 2, [1])
        self.assertAlmostEqual(margin, 1.0, places=6)
        objective, x, _ = game.solve([0, *bundle])
        self.assertEqual(objective, 3.0)
        self.assertTrue(np.all(game.bank.rows @ x >= game.b))

    def test_bad_ids_and_target(self):
        game = example()
        for bad in ([-1], [4], [0, 0], [1.2], [[1]]):
            with self.assertRaises(ValueError):
                game.solve(bad)
        with self.assertRaises(ValueError):
            game.face([0], 9, [0, 1])
        with self.assertRaises(ValueError):
            game.face([0], np.nan, [1])

    def test_integer_replacement_and_tampering(self):
        game = example()
        sl = exact_slack(game, np.array([1, 1]), 1, [0, 1, 3], 9)
        self.assertEqual(sl.tolist(), [0, 0, -2, 0])
        for bad in ([0, 1], [1, 0], [0, 2]):
            with self.assertRaises(ValueError):
                exact_slack(game, np.array(bad), 1, [0, 1, 3], 9)

    def test_exact_dual_uses_signed_price(self):
        # A quarter-unit minimal slack, normalized by infinity norm.
        game = Game(
            Bank(2, 4244, csr_matrix([[1, 1], [1, 0], [0, 2]]), np.array([2, 1, 3]), {})
        )
        frame = {"active": np.array([0]), "bundle": np.array([1, 2])}
        weights = {"-1": "1/2", "1": "1/2", "2": "1/4"}
        self.assertEqual(verify(game, frame, {"0": "1"}, False), 0)
        self.assertEqual(verify(game, frame, weights, True), 0.25)
        for bad in ({"-1": "1/3"}, {"1": "1"}, {"2": "-1"}, {"1": "1/3"}):
            with self.assertRaises(ValueError):
                verify(game, frame, {**weights, **bad}, True)

    def test_hint_divisor_and_eligibility(self):
        game = example()
        with tempfile.TemporaryDirectory() as tmp:
            p = Path(tmp) / "bank.txt"
            p.write_text("BANK1 2 2 7 4 0\nR 2 1\nR 1 1\nR 4 2\nR 1 1\n")
            _, _, m = game.solve([0, 1, 2])
            text, total, rows = hint(game, m, [0, 1, 2], p)
            self.assertEqual(rows, [1, 2])
            self.assertEqual(total, 10)
            self.assertTrue(text.endswith("M 2 1 1\n"))
            with self.assertRaises(ValueError):
                hint(game, m, [0, 2], p)

    def test_shifted_cut_pin(self):
        with tempfile.TemporaryDirectory() as tmp:
            old = Path(tmp) / "old"
            new = Path(tmp) / "new"
            idx = Path(tmp) / "idx"
            old.write_text("BANK1 1 1 0 1 1\nA\nB\nP\nK\n")
            new.write_text("BANK1 1 1 0 2 1\nA\nC\nB\nP\nP\nK\n")
            idx.write_text(f"ACTIVE1 {digest(old)} 2 2\nI 0\nI 1\n")
            self.assertEqual(read_index(idx, old, new).tolist(), [0, 2])
            new.write_text(new.read_text().replace("\nK", "\nX"))
            with self.assertRaises(ValueError):
                read_index(idx, old, new)
            old.write_text(old.read_text() + "\n")
            with self.assertRaises(ValueError):
                read_index(idx, old, new)
