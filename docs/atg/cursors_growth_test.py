"""Small deterministic pricing, witness cover and receipt tests."""

import unittest
from types import SimpleNamespace

import numpy as np
from cursors_growth_corner import recover
from cursors_growth_cover import minimum
from cursors_growth_frontier import signatures
from cursors_growth_mutate import mutate, operands
from cursors_growth_pairs import arm_scores
from cursors_growth_rank import cap
from cursors_growth_receipt import attach, dependencies
from scipy import sparse


class Pricing(unittest.TestCase):
    def test_matched_noise(self):
        cost = np.array([[4.0, 6.0], [4.0, 6.0]])
        noise = np.array([0.25, 0.25])
        v = np.array([5, 4])
        scores = arm_scores(v, v, v + np.array([0, 2]), cost, 0.5, noise)
        np.testing.assert_array_equal(scores["diversity"], scores["contact"])
        self.assertEqual(scores["diversity"].argmax(), 0)
        self.assertEqual(scores["attachment"].argmax(), 1)
        np.testing.assert_array_equal(scores["shuffle"], noise)

    def test_cover(self):
        self.assertEqual(minimum([3, 5, 8, 7], 15), (7, 8))
        with self.assertRaises(ValueError):
            minimum([1, 2], 7)

    def test_profile(self):
        pts = np.zeros((2, 667), np.int64)
        pts[0, 1] = 1
        pts[1, 2] = 1
        x = np.zeros(667)
        x[3] = 0.5
        choices = signatures({(1, 3): 1, (1, 4): 1, (2, 4): 1}, pts, x)
        self.assertEqual(set(choices.values()), {(1, 4), (2, 4)})

    def test_mutation(self):
        rng = np.random.default_rng(99)
        panel = mutate([0, 1, 2, 3], [(0, 1, 2)], rng, 3)
        self.assertTrue(all(tuple(sorted(set(x))) == x for x in panel))
        self.assertIn((0, 1, 3), panel)
        self.assertIn((0, 1), panel)
        self.assertIn((0, 1, 2, 3), panel)
        d = {"active": np.array([0, 3, 4]), "y": np.array([0.0, 0.5, 0.25])}
        self.assertEqual(operands(d, [[0, 2, 1]], 4, {0, 1, 2, 3}), [0, 2, 3])


class Receipt(unittest.TestCase):
    def test_square(self):
        raw = np.array([[0, 1, 0, 1], [0, 0, 1, 1], [1, 1, 1, 1]])
        m = sparse.csr_matrix(
            [[1, 0, 1], [0, 1, 1], [1, 1, 0], [0, 0, 1]], dtype=np.int64
        )
        self.assertEqual(recover(m, raw, 0, 1, 2, 3).tolist(), [0])
        self.assertEqual(recover(m, raw, 0, 2, 1, 3).tolist(), [1])

    def test_overlap(self):
        b = SimpleNamespace(
            rows=sparse.csr_matrix([[1, 1, 0], [0, 1, 1], [1, 2, 1]]),
            rhs=np.array([1, 1, 3]),
        )
        proof = [[0, 1, 1, 1, 1, [0, 1], [1, 2]]]
        self.assertEqual(dependencies(b, [2], proof, 2), ({0, 1}, {2: (1, 0, 1)}))
        b.rows[2, 1] = 1
        with self.assertRaises(ValueError):
            dependencies(b, [2], proof, 2)

    def test_cut_index(self):
        prior = "topology_certify S proof_version=3 lower_available=1 structural_rows=1 lower_bound=9 upper_available=1 upper_bound=13\ntopology_certify_end S work=0\n"
        fit = {
            "total": "11",
            "terms": [["w", 4, 1, 2], ["g", [2, [["w", 4, 1]]], 1, 2]],
        }
        text = attach(prior, fit, [[1, 8, 9, 1, 3]])
        self.assertIn("hybrid_rows=3 ", text)
        limited, loss, charge = cap(text.replace("kind=r index=1", "kind=r index=2"))
        self.assertEqual(str(loss), "1/3")
        self.assertEqual(str(charge), "32/3")
        self.assertIn("kind=r index=1", limited)
        self.assertIn("ordinal=1 kind=r index=1 n=1 d=3 terms=8:9", text)
        self.assertIn("ordinal=2 kind=g index=2 n=1 d=2 terms=0:1", text)
        with self.assertRaises(ValueError):
            attach(prior, fit, [[1, 9, 8, 1, 3]])


if __name__ == "__main__":
    unittest.main()
