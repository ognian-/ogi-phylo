"""Small deterministic tests. No archived branch or outcome is required."""

import itertools
import unittest

import numpy as np

import diverge_spectrum as spectra
import frontier_trials as ft
import response_intervene as model
import response_intervene_bits as packed
import response_intervene_probe as probe
import response_intervene_pure as dense
import survive_predict as sp


class Refinement(unittest.TestCase):
    def test_vote_thresholds(self):
        for seq in itertools.product(range(8), repeat=4):
            layers = packed.thresholds(seq)
            for bit in (1, 2, 4):
                votes = sum(bool(v & bit) for v in seq)
                self.assertEqual(
                    [bool(v & bit) for v in layers],
                    [i < votes for i in range(len(layers))],
                )
        self.assertEqual(list(packed.priority([7, 3, 7], [2])), [1, 2, 4])
        with self.assertRaises(ValueError):
            list(packed.priority([7], [1, 1]))

    def test_packed_matches_dense(self):
        rng = np.random.default_rng(907344)
        for k in range(3):
            x = ft.data(f"preview-test/{k}")
            codes = rng.integers(512, size=(3, 8))
            codes[:, 2] = codes[:, 5]
            prices = np.ravel(ft.scores(x))
            predicted = packed.predict(x, codes)
            self.assertTrue(np.array_equal(predicted, dense.predict(x, codes, prices)))
            self.assertTrue(np.array_equal(predicted[:, :, 0], prices[codes]))
            self.assertTrue((np.diff(predicted, axis=2) <= 0).all())

    def test_invariant_and_triallelic(self):
        x = ft.data("preview-invariant")
        x["reference"] = "A" * 129
        x["leaves"] = {k: x["reference"] for k in x["leaves"]}
        codes = np.array([[0, 511, 2]])
        self.assertFalse(packed.predict(x, codes).any())
        self.assertFalse(dense.predict(x, codes, np.zeros(512)).any())
        a, b, *_ = x["leaves"]
        x["leaves"][a] = "C" * 129
        x["leaves"][b] = "G" * 129
        for f in (dense.binary, packed.packed):
            with self.assertRaises(ValueError):
                f(x)

    def test_empty_majority_and_inherited_base(self):
        # Three ref children, two alternate, one ambiguous. Splitting
        # compulsory alternates improves the hard star by one change.
        base = {
            1 << i: state
            for i, state in enumerate([(1, 0)] * 3 + [(0, 1)] * 2 + [(0, 0)])
        }
        cost, groups = packed.refine(base, set())
        self.assertEqual(cost, 2)
        self.assertEqual(groups, {24, 39})
        self.assertEqual(packed.refine(base, groups), (1, set()))


class Temporal(unittest.TestCase):
    def panel(self, keys, probes):
        n = len(sp.ALL)
        m = np.zeros((5, n, len(keys)))
        for action, key, price in probes:
            m[1, action, keys.index(key)] = price
        m[0] = m[1] - m[1, -1:]
        return spectra.Panel(tuple(keys), m, np.zeros(n))

    def test_missing_and_inactive_distinct(self):
        # Old partner a present with zero gain. b appears only today.
        # Both currently respond by one, under different offers.
        past = self.panel(["a"], [])
        today = self.panel(["a", "b"], [(0, "a", 1), (1, "b", 1)])
        seen, activity, _, _ = model.memory([past, past, today])
        self.assertFalse(np.array_equal(seen[0], seen[1]))
        self.assertEqual(seen[1, 0], 1)
        self.assertEqual(seen[0, 12], 1)
        self.assertEqual(activity[1, 17], 0)
        self.assertEqual(activity[0, 17], 1)

    def test_previous_identity_and_permutation(self):
        first = self.panel(["a", "b"], [(3, "b", 1)])
        prior = self.panel(["a", "b"], [])
        current = self.panel(["a", "b"], [(0, "a", 1), (1, "b", 1)])
        seen, activity, raw, filtered = model.memory([first, prior, current])
        self.assertTrue(np.array_equal(seen[0], seen[1]))
        self.assertFalse(np.array_equal(activity[0], activity[1]))
        self.assertFalse(np.array_equal(raw[0], raw[1]))
        self.assertFalse(np.array_equal(filtered[0], filtered[1]))
        reordered = self.panel(["b", "a"], [(3, "b", 1)])
        for k, v in zip(
            model.memory([reordered, prior, current]),
            (seen, activity, raw, filtered),
            strict=True,
        ):
            np.testing.assert_allclose(k, v)

    def test_no_shared_keys(self):
        x = self.panel(["a"], [])
        y = self.panel(["b"], [(8, "b", 2)])
        for block in model.memory([x, x, y]):
            self.assertTrue(np.isfinite(block).all())


class Query(unittest.TestCase):
    def test_exact_choice_under_every_cost_vector(self):
        rng = np.random.default_rng(5150)
        weights = probe.integer_masses([0.5, 0.25, 0.25])
        codes = rng.integers(3, size=(3, len(sp.ALL)))
        cells = (codes[:, :, None] == np.arange(3)[None, None, :]).astype(np.int64)
        mass = np.einsum("s,sak->ak", weights, cells)
        low = np.array([0, 1, 1])
        high = low + 2
        for parts in itertools.product(range(3), repeat=3):
            values = low + np.array(parts)
            total = mass @ values
            best = sp.H if total[-1] == total.min() else int(total.argmin())
            for rule in probe.RULES:
                path = probe.probe(
                    rule, mass, weights, cells, low, high, values.__getitem__
                )
                self.assertEqual(path[-1], (best, 1, None))
                self.assertLessEqual(len(path), 4)

    def test_constant_columns_and_exact_ties(self):
        counts = np.ones((len(sp.ALL), 2), int)
        winner = probe.remaining(counts, np.zeros(2, int), np.full(2, 200))
        np.testing.assert_array_equal(winner, [sp.H])

    def test_independent_minimum(self):
        x = ft.data("preview-limits")
        words = np.arange(0, 512, 17)
        low, high = probe.intervals(x, words)
        path = packed.predict(x, words)
        np.testing.assert_array_equal(high, path[:, 0])
        self.assertTrue((low <= path[:, -1]).all())


if __name__ == "__main__":
    unittest.main()
