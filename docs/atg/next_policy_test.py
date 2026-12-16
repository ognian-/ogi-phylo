"""Small independent checks for projected value, conditioning and replay."""

import unittest
from pathlib import Path
from tempfile import TemporaryDirectory

import numpy as np

from next_policy import ALL, model
from next_policy_choice import Panel, decide, fixed, parse, pilot, posterior
from next_policy_feedback import payload


def menu(signal):
    # Safe, probe, three specialists. No price before the terminal
    # estimate reveals the arrival. Only the probe identifies the donor.
    scores = np.full((3, len(ALL), 5), 30, dtype=np.int64)
    scores[:, 0, -1] = 10
    scores[:, 1, -1] = 12
    for i in range(3):
        scores[i, 2 + i, -1] = 1
    slots = np.zeros((3, len(ALL)), dtype=np.uint64)
    if signal:
        slots[:, 1] = [1, 2, 3]
    return Panel(
        scores,
        np.array([1, 1, 1]),
        slots,
        [1] * len(ALL),
        list(range(1, 13)),
        3,
        [[] for _ in ALL],
    )


class TestForecast(unittest.TestCase):
    def test_pure_information_action(self):
        self.assertEqual(pilot(menu(False)), (21, 6, 0))
        v = menu(True)
        self.assertEqual(pilot(v), (3, 6, 1))
        self.assertEqual(fixed(v), ((0,), (0, 2)))
        observed = v.prices[1]
        decisions = decide(v, observed, v.slots[1], [False] * 12, 1, "bellman3i")
        self.assertEqual([e["action"] for e in decisions], [1, 3, 0])
        self.assertEqual([e["insurance"] for e in decisions], [0, 0, 1])
        self.assertEqual(decisions[0]["support"], 2)

    def test_prefix_restores_earlier_possible_donor(self):
        v = menu(False)
        v.prices[:, 0, 2] = [12, 14, 16]
        observed = v.prices[0].copy()
        observed[1, 2] = 99
        mask, depth, stall = posterior(v, observed, v.slots[0], [0])
        self.assertEqual(mask.tolist(), [True, False, False])
        self.assertEqual((depth, stall), (3, 0))
        mask, depth, stall = posterior(v, observed, v.slots[0], [0, 1])
        self.assertEqual(mask.tolist(), [True] * 3)
        self.assertEqual((depth, stall), (2, 1))

    def test_paid_actual_can_override_projected_second_gain(self):
        v = menu(True)
        observed = v.prices[1].copy()
        observed[1, -1] = 1
        decisions = decide(v, observed, v.slots[1], [False] * 12, 1, "bellman2")
        self.assertEqual([r["action"] for r in decisions], [1])

    def test_unavailable_slot_drops_only_slot(self):
        v = menu(True)
        v.prices[:, 1, 0] = [0, 1, 2]
        observed = v.slots[0].copy()
        observed[1] = 99
        keep, depth, stall = posterior(v, v.prices[2], observed, [1])
        self.assertEqual(keep.tolist(), [False, False, True])
        self.assertEqual((depth, stall), (3, 1))

    def test_uint64_round_trip(self):
        slots = np.full((50, 12), 2**64 - 5, dtype=np.uint64)
        scores = np.full((50, 12, 5), 123, dtype=np.int64)
        raw = model(scores, [1] * 50, [(2, 3)] * 12, [[]] * 12, slots)
        with TemporaryDirectory() as d:
            f = Path(d) / "input"
            f.write_bytes(raw)
            panel = parse(f)
        np.testing.assert_array_equal(panel.slots, slots)
        line = payload([False] * 12, slots[0], scores[0]).splitlines()[0]
        self.assertEqual(line, "0 18446744073709551611 123 123 123 123 123")


if __name__ == "__main__":
    unittest.main()
