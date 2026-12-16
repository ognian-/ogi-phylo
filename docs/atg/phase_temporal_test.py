"""Small temporal lock, batch and intervention invariants."""

import unittest
from unittest.mock import patch

import numpy as np

import phase_temporal as phase
from phase_temporal_batch import encode
from phase_temporal_challenge import select
from phase_temporal_native import quote


class TemporalTests(unittest.TestCase):
    def test_order_and_basis(self):
        basis = {"reference": "C", "leaves": {"c": "G", "a": "T", "b": "A"}}
        self.assertEqual(
            encode(basis, [(("b", "c"), "a"), ("a", ("c", "b"))]),
            b"forecast1 3 1 2\nC\nT\nA\nG\n1 2 3 0\n2 1 0 3\n",
        )
        for t in (("a", "c"), (("a", "b"), "a"), ("X", ("b", "a"))):
            with self.assertRaises(ValueError):
                encode(basis, [t])

    def test_only_stalled_distinct_words(self):
        codes = np.array([[1, 1, 2, 3]])
        prices = np.array([[[5, 5], [5, 5], [5, 4], [-1, -1]]])
        with patch.object(phase.deeper, "quote", return_value=3) as mock:
            gain = phase.depth({}, codes, prices)
        mock.assert_called_once_with({}, 1)
        np.testing.assert_array_equal(gain, [[3, 3, 0, 0]])

    def test_unresolved_and_stalled(self):
        shape = (1, 1, 12)
        values = np.full((*shape, 7), 8.0)
        values[0, 0, 0, :] = -1
        values[..., 6] = 0
        out = {
            "law_path": np.full((*shape, 5), 8.0),
            "pure": np.full((*shape, 5), 8.0),
            "codes": np.arange(12).reshape(shape),
        }
        out["law_path"][0, 0, 0, 3:] = [7, 6]
        gain = np.zeros(shape, dtype=int)
        gain[0, 0, 1] = 3
        phase.add_forecasts(out, values, gain)
        self.assertEqual(out["nonbinary"].sum(), 1)
        np.testing.assert_array_equal(out["depth"][0, 0, :3], [6, 5, 8])
        np.testing.assert_array_equal(out["quartet"][0, 0, :3], [6, 8, 8])
        self.assertEqual(len(list(select(out))), 11)

    def test_tampered_replies(self):
        candidate = {
            "start": 10,
            "sixth": 10,
            "terminal": 10,
            "low": 10,
            "high": 10,
            "sum": 10,
            "ties": 0,
            "deep_gain": 1,
        }
        good = (
            b"forecast_tree index=0 start=10 sixth=10 terminal=9 low=9 high=9 sum=9 ties=0 deep_gain=1 cached=0 work=12\n"
            b"forecast_stop trees=1 unique=1 work=32 setup_work=20\n"
        )
        with patch("subprocess.check_output", return_value=good):
            self.assertEqual(quote("x", "y", [candidate], True)[2]["trees"], 1)
        for bad in (
            good.replace(b"work=32", b"work=31"),
            good.replace(b"low=9", b"low=8"),
            good + good,
        ):
            with (
                patch("subprocess.check_output", return_value=bad),
                self.assertRaises(ValueError),
            ):
                quote("x", "y", [candidate], True)
