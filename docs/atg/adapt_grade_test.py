"""Small analytic portfolios, including an action outside the simulator."""

import unittest
from copy import deepcopy
from unittest.mock import patch

import adapt_grade as grade
import adapt_grade_choice as choices
import adapt_run
from survive_predict import ALL

A, B = ALL[:2]


def toy(mixed=False, miss=False):
    """Two equally likely futures. A returns five or seven. B always returns six."""
    first = [[9, 8, 7, 6, 5]] + [[9, 8, 7, 6, 6]] * 11
    second = [[9, 8, 7, 7, 7]] + [[9, 8, 7, 6, 6]] * 11
    f = {
        "case": "demo",
        "forecast_ns": dict.fromkeys(choices.POLICIES, 80),
        "queue": {p: [A, B] for p in choices.POLICIES},
        "weights": [2] * 30 + [3] * 20,
        "scores": [first] * 30 + [second] * 20,
        "estimated_cost": dict.fromkeys(ALL, 6_000_000),
        "proof_order": [B, A, *ALL[2:]],
    }
    f["queue"]["full"] = ALL
    f["queue"]["single"] = [A]
    outcomes = {}
    for i, name in enumerate(ALL):
        row = first[i]
        if mixed:
            row = [row[0], row[2], row[4], 4, 3]
        outcomes[name] = dict(
            zip(
                ("arrival", "search1", "search2", "search3", "search4"),
                row,
                strict=True,
            )
        )
        outcomes[name].update(
            work=7_000_000,
            check_cpu=0.8,
            solve_cpu=0.3,
            literal=row[-1],
            floor=2 if name == B else None,
            proof_work=3,
            verify_work=2,
        )
    if miss:
        outcomes[A]["arrival"] = 10
    with patch.object(adapt_run, "thread_time_ns", side_effect=range(4096)):
        stream = adapt_run.dispatch(f, mixed, lambda a, _: outcomes[a])
    rows = {
        a: {k: "" if v is None else str(v) for k, v in x.items()}
        for a, x in outcomes.items()
    }
    return f, rows, stream


class GradeTests(unittest.TestCase):
    def test_posterior_removes_second_action_and_proof_restores_it(self):
        for mixed in (False, True):
            f, rows, stream = toy(mixed)
            decisions, audit = choices.check(f, rows, stream, 1 + mixed)
            self.assertEqual(decisions["adaptive"][0], [A])
            self.assertEqual(decisions["per_work"][0], [A, B])
            self.assertEqual(decisions["insured"][0], [A, B])
            self.assertEqual(decisions["full"][0], ALL[:3])
            self.assertEqual(sum(r["insurance"] for r in audit), 1)
            point = next(x for x in audit if x["policy"] == "adaptive")
            self.assertEqual(
                (point["retained"], point["mass"], point["support"]), (30, 60, 0)
            )
            before = grade.summarize(
                "demo",
                "adaptive",
                decisions["adaptive"][0],
                rows,
                decisions["adaptive"][1],
            )
            after = grade.summarize(
                "demo",
                "insured",
                decisions["insured"][0],
                rows,
                decisions["insured"][1],
            )
            self.assertEqual(
                (after["score"], after["floor"], before["floor"]),
                (3 if mixed else 5, 2, None),
            )
            self.assertEqual(after["charged"], 34_000_003)
            paired = grade.compare([before], [after])
            self.assertEqual(
                (paired["score_saved"], paired["calls_saved"], paired["gained_proof"]),
                (0, -1, 1),
            )

    def test_no_simulator_match_reverts_to_precommitted_queue(self):
        f, rows, stream = toy(miss=True)
        decisions, audit = choices.check(f, rows, stream, 1)
        self.assertEqual(decisions["adaptive"][0], [A, B])
        self.assertEqual(decisions["insured"][0], [A, B])
        self.assertTrue(
            all(x["remaining"] == -1 for x in audit if x["policy"] == "adaptive")
        )

    def test_mixed_policy_ignores_scores_beyond_forecast_horizon(self):
        f, rows, stream = toy(mixed=True)
        reference = choices.check(f, rows, stream, 2)
        rows[A].update(search3="2", search4="1", literal="1")
        self.assertEqual(choices.check(f, rows, stream, 2), reference)
        rows[A]["search2"] = "6"
        with self.assertRaisesRegex(ValueError, "unjustified stop"):
            choices.check(f, rows, stream, 2)

    def test_ledger_tampering(self):
        f, rows, stream = toy()
        for key in (
            "index",
            "before",
            "after",
            "bill",
            "insurance",
            "name",
            "budget",
            "think_ns",
        ):
            with self.subTest(key=key), self.assertRaises(ValueError):
                bad = deepcopy(stream)
                e = bad["events"][0]
                e[key] = (
                    B
                    if key in ("name", "budget")
                    else (True if key == "insurance" else e[key] + 80)
                )
                choices.check(f, rows, bad, 1)

    def test_early_stop_or_wrong_posterior(self):
        f, rows, stream = toy()
        bad = deepcopy(stream)
        bad["events"].pop(2)
        bad["requests"].remove(ALL[2])
        with self.assertRaisesRegex(ValueError, "unjustified stop"):
            choices.check(f, rows, bad, 1)
        rows[A]["search4"] = "7"
        with self.assertRaises(ValueError):
            choices.check(f, rows, stream, 1)

    def test_work_and_timing_limits(self):
        f, rows, stream = toy()
        rows[A]["check_cpu"] = "8.00001"
        with self.assertRaises(ValueError):
            choices.check(f, rows, stream, 1)
        f, rows, stream = toy()
        stream["stop_ns"]["single"] = 80_000_001
        with self.assertRaises(ValueError):
            choices.check(f, rows, stream, 1)
        self.assertEqual(choices.tariff(1_000_000_000), 12_500_000)

    def test_changed_frozen_pair(self):
        f, rows, stream = toy()
        f["queue"]["pair"] = [A]
        with self.assertRaisesRegex(ValueError, "ex ante"):
            choices.check(f, rows, stream, 1)


class SignalTests(unittest.TestCase):
    def test_informative_slot_masks(self):
        from adapt_grade_signals import signals
        from realize_geometry import rights

        context = {(0, b"AC"): rights(0)}
        first = signals(0, [6, 5], context, (0, 1, b"AC"))
        second = signals(0, [6, 5], context, (0, 2, b"AC"))
        new = signals(0, [6, 5], context, (0, 1, b"GT"))
        self.assertEqual(first["count"], (0, 1))
        self.assertEqual(first["count"], second["count"])
        self.assertNotEqual(first["slots"], second["slots"])
        self.assertEqual(new["count"], (0, 8))
        self.assertNotEqual(first["alias"], new["alias"])

    def test_optional_call_conditional_on_observation(self):
        import numpy as np

        from adapt_grade_signals import allocate

        weights = np.array([40, 40, 40])
        costs = np.array([[7, 6, 9], [7, 8, 4], [7, 7, 8]])
        blind = allocate(weights, costs, 0, [0, 1, 2], ["a", "a", "a"])
        informed = allocate(weights, costs, 0, [0, 1, 2], ["a", "b", "c"])
        self.assertEqual(blind[0].tolist(), [2, 2, 2])
        self.assertEqual(informed[0].tolist(), [1, 2, 0])
        self.assertEqual(blind[1:], (40, 120, 1))
        self.assertEqual(informed[1:], (0, 80, 3))


if __name__ == "__main__":
    unittest.main()
