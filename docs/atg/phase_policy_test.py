"""Small exact checks for arbitration and posterior-based refusal to buy."""

import unittest
from pathlib import Path
from tempfile import TemporaryDirectory

import numpy as np

from phase_policy import model
from phase_policy_choice import Advice, decide, parse
from phase_policy_fit import predict


class Steering(unittest.TestCase):
    def setUp(self):
        # The first three actions are tied on expected cost and expected calls.
        # The fourth offers a higher proof score at higher cost.
        self.p = Advice(
            np.array([[[8], [8], [8], [9]], [[7], [7], [7], [9]]]),
            np.array([2, 1]),
            np.zeros((2, 4), int),
            [1, 2, 3, 4],
            [1, 2, 3, 4],
            1,
            [[]] * 4,
            np.array([[0, 1, 1, 9], [1, 1, 1, 9]]),
            np.array([[0, 1, 2, 3], [0, 9, 1, 3]]),
            True,
        )

    def go(self, policy, proof):
        return decide(
            self.p, self.p.prices[0], self.p.slots[0], np.full(4, proof), policy
        )[0]

    def test_calendar(self):
        for policy in ("greedy2", "bellman2"):
            events = self.go(policy, False)
            self.assertEqual([e["action"] for e in events], [2])
            self.assertEqual(events[0]["support"], 1)

    def test_insurance(self):
        events = self.go("bellman3i", False)
        self.assertEqual([e["action"] for e in events], [2, 3])
        self.assertEqual([e["insurance"] for e in events], [0, 1])
        self.assertEqual(len(self.go("bellman3i", True)), 1)

    def test_conditional(self):
        # Surprise high observed cost. After the first proof, ignore proof
        # utility while pricing the two tied replies.
        actual = self.p.prices[0].copy()
        actual[2] = 10
        choices = []
        for proof in (False, True):
            events, _ = decide(
                self.p, actual, self.p.slots[0], np.full(4, proof), "bellman2"
            )
            choices.append([e["action"] for e in events])
        self.assertEqual(choices, [[2, 1], [2, 0]])

    def test_codec(self):
        n = (50, 12)
        prices = np.full((*n, 5), 17)
        slot = np.full(n, 2**64 - 1, dtype=np.uint64)
        with TemporaryDirectory() as d:
            path = Path(d) / "model"
            for proof in (None, np.full(n, 4)):
                path.write_bytes(
                    model(
                        prices,
                        np.array([2] * 30 + [3] * 20),
                        [(1, 0)] * 12,
                        [[]] * 12,
                        slot,
                        proof,
                        np.full(n, 7),
                    )
                )
                p = parse(path)
                self.assertEqual(p.joint, proof is not None)
                np.testing.assert_array_equal(p.prices, prices)
                np.testing.assert_array_equal(p.slots, slot)
                self.assertEqual(int(p.risk[0, 0]), 7 if p.joint else 0)

    def test_constant_data(self):
        x = np.ones((5, 4, 3))
        y = np.tile([0, 2, 0, 2], (5, 1))
        p, gain, rate = predict(x, y, x[:, None])
        np.testing.assert_allclose(p, 0.5)
        np.testing.assert_allclose(gain, 0.5)
        np.testing.assert_array_equal(rate[0, 0], [0, 1, 0, 1])
