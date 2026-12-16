"""Small independent exhaustive policy trees and feedback invariants."""

import random
import unittest
from itertools import permutations

import numpy as np
from adapt_value import Portfolio, dispatch
from adapt_value_cover import screened
from adapt_value_grade import apply
from adapt_value_guard import reserve
from adapt_value_prune import retained


def exhaustive(weights, rows, calls, terminal):
    """No memoization, no quotient. Keep every distinct action and row."""

    def solve(scenarios, used):
        mass = sum(weights[s] for s in scenarios)
        choices = []
        if used:
            loss = sum(
                weights[s] * min(rows[s][j][-1] for j in used) for s in scenarios
            )
            choices.append((loss, 0))
        if len(used) < calls:
            for j in range(len(rows[0])):
                if j in used:
                    continue
                groups = {}
                for s in scenarios:
                    x = rows[s][j]
                    groups.setdefault(x[-1:] if terminal else x, []).append(s)
                after = [solve(ids, used + [j]) for ids in groups.values()]
                choices.append(
                    (sum(x for x, _ in after), mass + sum(y for _, y in after))
                )
        return min(choices)

    return solve(list(range(len(rows))), [])


class ValueTest(unittest.TestCase):
    def test_strictly_dominated_probe(self):
        # The safe action costs 20. The probe always ends at 30, but its
        # first step identifies the unique specialist that will score zero.
        # With terminal feedback a failed specialist leaves three possibilities.
        rows = [
            [(20, 20), (50 + s, 30)]
            + [(0, 0) if j == s else (40, 40) for j in range(4)]
            for s in range(4)
        ]
        x = Portfolio([1] * 4, rows)
        self.assertNotIn(1, retained(x, False))
        self.assertIn(1, retained(x))
        self.assertEqual(x.fixed(2)[:2], (60, 8))
        self.assertEqual(x.fixed(2, greedy=True)[:2], (60, 8))
        self.assertEqual(x.adaptive(2, greedy=True)[0].loss, 60)
        self.assertEqual(x.adaptive(2, terminal=True)[0].loss, 60)
        plan, _ = x.adaptive(2)
        self.assertEqual((plan.loss, plan.calls, plan.action), (0, 8, 1))
        for s, row in enumerate(rows):
            self.assertEqual(dispatch(plan, row.__getitem__), (1, s + 2))
        with self.assertRaisesRegex(ValueError, "off-support"):
            dispatch(plan, lambda _: (100, 30))

    def test_explicit_forests(self):
        rng = random.Random(614700)
        for _ in range(50):
            w = [rng.randint(1, 5) for _ in range(6)]
            rows = [
                [(rng.randint(5, 7), rng.randint(1, 4)) for _ in range(4)] for _ in w
            ]
            rows[1] = rows[0]
            x = Portfolio(w, rows)
            for cap in (1, 2, 3):
                fixed = min(
                    (
                        sum(
                            ws * min(r[j][-1] for j in seq)
                            for ws, r in zip(w, rows, strict=True)
                        ),
                        sum(w) * n,
                        seq,
                    )
                    for n in range(1, cap + 1)
                    for seq in permutations(range(4), n)
                )
                self.assertEqual(x.fixed(cap), fixed)
                for terminal in (True, False):
                    expected = exhaustive(w, rows, cap, terminal)
                    plan, _ = x.adaptive(cap, terminal=terminal)
                    self.assertEqual((plan.loss, plan.calls), expected)
                    self.assertEqual(screened(x, cap, terminal)[0], plan)
                    realized = [
                        dispatch(plan, r.__getitem__, terminal=terminal) for r in rows
                    ]
                    self.assertEqual(
                        sum(a * len(seq) for a, seq in zip(w, realized, strict=True)),
                        plan.calls,
                    )

    def test_duplicates_and_nonuniform_weights(self):
        # Exact trajectory duplicates have no information value. Repeated
        # rows contribute their entire probability mass after compression.
        rows = [[(7,), (7,), (3,)], [(7,), (7,), (3,)], [(1,), (1,), (4,)]]
        a = Portfolio([2, 4, 11], rows)
        b = Portfolio([6, 11], rows[1:])
        self.assertEqual(a.mass, 17)
        self.assertEqual(a.actions, (0, 2))
        self.assertEqual(a.adaptive(3), b.adaptive(3))
        self.assertEqual(a.adaptive(1)[0].action, 0)
        self.assertEqual(a.adaptive(2)[0].loss, 29)
        self.assertEqual(a.adaptive(2)[0].calls, 23)

    def test_score_tie_stop(self):
        p = Portfolio([2], [[(3,), (3,), (5,)]])
        self.assertEqual(p.fixed(3), (6, 2, (0,)))
        plan, _ = p.adaptive(3)
        self.assertEqual(dispatch(plan, lambda _: (3,)), (0,))
        self.assertEqual(plan.calls, 2)

    def test_only_selected_feedback(self):
        asked = []
        tree = {
            "tree": ["a", [[[6], ["b", [[[5], None]]]], [[8], ["c", [[[3], None]]]]]]
        }

        def fetch(label):
            asked.append(label)
            return {"a": [9, 6], "b": [8, 5]}[label]

        self.assertEqual(apply(tree, fetch, True), (["a", "b"], False))
        self.assertEqual(asked, ["a", "b"])
        self.assertEqual(apply(tree, fetch), (["a"], True))
        self.assertEqual(asked, ["a", "b", "a"])
        self.assertEqual(apply({"fixed": ["c"]}, fetch), (["c"], False))

    def test_guard_prefix(self):
        # Both latent trajectories miss the actual last step. The first
        # observation still tells which remaining action would pay off.
        preview = np.array([[[12, 8], [6, 6], [9, 9]], [[11, 9], [9, 9], [2, 2]]])
        actions = ["0-packed", "0-split", "0-graft"]
        args = (actions, actions, preview, np.array([1, 1]), lambda _: [12, 7])
        self.assertEqual(reserve(actions[:1], 2, "prefix", *args), actions[:2])
        self.assertEqual(reserve(actions[:1], 2, "clipped", *args), actions[::2])

    def test_invalid(self):
        for weights, rows in [
            ([], []),
            ([1, 0], [[(1,)], [(2,)]]),
            ([1], [[(1,)], [(2,)]]),
            ([1], [[]]),
            ([1], [[()]]),
            ([1], [[(1,), (1, 2)]]),
        ]:
            with self.assertRaises(ValueError):
                Portfolio(weights, rows)
        x = Portfolio([1], [[(1,)]])
        for method in (x.fixed, x.adaptive):
            with self.assertRaises(ValueError):
                method(0)


if __name__ == "__main__":
    unittest.main()
