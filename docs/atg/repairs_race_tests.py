"""Small unpriced controls on the prospective leases, choices and paired estimators."""

import itertools
import unittest
from unittest.mock import patch

import numpy as np
from alternatives_race_test import corpus, observation
from repairs_race_cost import score
from repairs_race_expand import gate
from repairs_race_grade import admitted, interval
from repairs_race_late import MODELS as LATE_METHODS
from repairs_race_late import (
    designs,
    measures,
    outcomes,
    proposal,
)
from repairs_race_model import (
    ARMS,
    METHODS,
    estimate,
    fallback,
    forecast,
    observations,
    projected,
    select,
)
from repairs_race_model import UNIT as M
from repairs_race_predict import LEARNED, energy, ranks, reversals
from turns_race_model import choose


def bid(arm, rank, price, opening=False, horizon=8):
    return {
        "parent": arm,
        "linear": price,
        "strict": rank,
        "gap": 1,
        "room": 24 * M,
        "eligible": int(opening),
        "horizon": horizon,
        "owner": 1,
        "temporal": -rank,
        "spectral": -price,
        "shuffle": price,
    }


def prefix(n):
    return {
        **observation(n),
        "strict_keys": str(1 + n),
        "proof_work": 3 * M,
        "owner": 1,
    }


def profiles():
    return dict.fromkeys(
        ("step2", "tail4"), np.array([[0, 20, 10, 8, 1, 7, 5 * M, 5 * M, 32 * M]])
    )


def metric(stage, prediction, delta, actual):
    return {
        "case": "case",
        "stage": stage,
        "gap": actual,
        "price": 0,
        "strict": 0,
        "linear": prediction,
        "full": prediction,
        "first": "a",
        "second": "b",
        **{k: prediction if k == "temporal" else prediction + delta for k in LEARNED},
    }


class Eligibility(unittest.TestCase):
    def test_exact_fallback(self):
        rows = [bid("a", 0, -1), bid("b", 1, -2)]
        self.assertEqual(select("guarded", rows, True), "b")
        self.assertEqual(select("guarded", rows, False), "")
        rows[0]["room"] -= 1
        self.assertEqual(select("guarded", rows, True), "")

    def test_no_veto_override(self):
        rows = [bid("a", 0, -1, True), bid("b", 1, 2)]
        self.assertEqual(select("guarded", rows, True), "")
        self.assertEqual(select("mode", rows, True), "b")

    def test_preserve_old_vote_when_eligible(self):
        for x, y, a, b in itertools.product(
            (-1, 0, 1), (-1, 0, 1), (True, False), (True, False)
        ):
            if a or b:
                rows = [bid("a", 1, x, a), bid("b", 2, y, b)]
                self.assertEqual(
                    select("guarded", rows, True), choose("strict-linear", rows)
                )

    def test_common_horizons(self):
        rows = [bid("a", 1, -2, False, 4), bid("b", 2, 3, True, 2)]
        for m in METHODS[9:]:
            self.assertEqual(select(m, rows, True), "a")
            self.assertEqual([r["eligible"] for r in admitted(m, rows)], [1, 0])
        rows[0]["horizon"] = 2
        self.assertTrue(all(not select(m, rows, True) for m in METHODS[9:]))

    def test_order_and_stable_tie(self):
        rows = [bid("a", 2, 1), bid("b", 2, 3)]
        self.assertEqual(
            [select(m, rows, True) for m in METHODS[9:]], ["b", "a", "a", "b"]
        )
        rows[1]["linear"] = 1
        self.assertEqual(select("mode", rows, True), "a")

    def test_trigger_and_partial(self):
        rows = {a: {**prefix(i), "complete": 1} for i, a in enumerate(ARMS)}
        _, labels, plans = fallback("x", rows, 1)
        self.assertFalse(labels)
        self.assertTrue(all(p["continuation"] == ",".join(ARMS) for p in plans))
        self.assertEqual([r["method"] for r in plans], list(METHODS))
        rows[ARMS[-1]]["complete"] = 0
        _, _, plans = fallback("x", rows, 0)
        self.assertTrue(all(not p["continuation"] for p in plans[1:]))


class Leases(unittest.TestCase):
    def test_size_verification_only(self):
        for step, bill, answer in [
            ("step2", 14 * M, 5 + 3 + 3),
            ("tail4", 14 * M, 5 + 3 + 2),
            ("step2", 100 * M, 5 + 3 + 7),
        ]:
            self.assertEqual(
                estimate(profiles(), step, ARMS[0], prefix(0), 20 * M, bill, False),
                answer * M,
            )

    def test_suppression_keeps_nonproof(self):
        self.assertEqual(
            estimate(profiles(), "step2", ARMS[0], prefix(0), 50 * M, 100 * M, True),
            5 * M + 2,
        )

    def test_conditional_clock(self):
        paid = {a: prefix(i) for i, a in enumerate(ARMS)}
        row = {"leader": ARMS[0], "parent": ARMS[1], "room": 36 * M}
        quotes = {a: {"deadline_first": 50 * M, "deadline_tail": 12 * M} for a in ARMS}
        model = (None, None, profiles(), M)
        pair = projected(model, paid, quotes, row, True)
        self.assertEqual(pair["horizon"], 8)
        self.assertEqual(pair["projected"], 21 * M + 8)
        self.assertEqual(pair["terminal"], M)
        self.assertTrue(pair["tail4_parent_defer"])
        empty = projected(model, paid, quotes, row, False)
        self.assertEqual((empty["horizon"], empty["projected"]), (2, 0))
        pair = projected(model, paid, quotes, {**row, "room": 18 * M}, True)
        self.assertEqual(pair["horizon"], 4)

    def test_no_reentry_after_short_stop(self):
        paid = {a: prefix(i) for i, a in enumerate(ARMS)}
        quotes = {a: {"deadline_first": 10 * M, "deadline_tail": 1} for a in ARMS}
        model = (None, None, profiles(), M)
        row = {"leader": ARMS[0], "parent": ARMS[1], "room": 16 * M}
        tmp = projected(model, paid, quotes, row, False)
        self.assertEqual((tmp["projected"], tmp["horizon"]), (10 * M, 2))

    def test_affordability_boundary(self):
        r = score(12, 13, 12, 12)
        self.assertEqual((r["old_false_skip"], r["false_skip"]), (1, 0))

    def test_fees_and_two_targets(self):
        paid = {a: prefix(i) for i, a in enumerate(ARMS)}
        scores = {
            m: np.array([[2, 0, 0], [0, 2, 2]])
            for m in ("linear", "residual", "shuffle")
        }
        with (
            patch("repairs_race_model.evaluate", return_value=scores),
            patch("turns_race_model.evaluate", return_value=scores),
        ):
            models = (None, None, profiles(), M)
            _, qs, plans = forecast(models, corpus(), "x", paid, M, fee=M)
            self.assertEqual(qs[0]["room"], 194 * M)
            self.assertEqual(len(plans), len(METHODS) + 2)
            self.assertAlmostEqual(qs[0]["temporal"], 0.2)
            self.assertEqual(plans[-3]["parent"], ARMS[2])
            with self.assertRaises(ValueError):
                forecast(models, corpus(), "x", paid, M, fee=196 * M)


class Diagnostics(unittest.TestCase):
    def test_strict_keys(self):
        paid = {a: prefix(i) for i, a in enumerate(ARMS)}
        record = {**bid(ARMS[1], 1, 2), "deadline_first": 5 * M, "leader": ARMS[0]}
        parts = observations(paid, record)
        self.assertEqual(parts[5:10], [1, 1, 1, 0, 0])
        paid[ARMS[2]]["strict_keys"] = "2"
        self.assertEqual(observations(paid, record)[5:10], [1, 1, 0, 0, 1])
        paid[ARMS[0]]["strict_keys"] = ""
        with self.assertRaises(ValueError):
            observations(paid, record)

    def test_reversal_independent_of_missing(self):
        rows = [metric("4", 1, -1, 3), metric("final", 1, -1, -1)]
        self.assertEqual(next(reversals(rows))["turn"], 1)
        self.assertEqual(next(reversals(rows[1:]))["gap4"], "")
        self.assertEqual(next(reversals(rows[1:]))["turn"], 0)

    def test_reduction_and_tie(self):
        q = metric("4", 1, -2, -1)
        self.assertEqual(next(energy([q]))["reduction"], 4)
        price = next(ranks([q]))
        self.assertEqual((price["ties"], price["benefit"], price["regret"]), (1, 0, 1))

    def test_resample_unit(self):
        self.assertEqual(interval(np.full(64, 2))["lo"], 128)
        with self.assertRaises(ValueError):
            interval(np.zeros(63))


class PaidUpdates(unittest.TestCase):
    def test_strict_surplus_boundary(self):
        for gain, private in ((-1, 0), (-1, 1), (1, 0), (1, 1)):
            self.assertEqual(
                gate(gain, private, 30 * M, 42 * M),
                {
                    "safe": 1,
                    "value": int(gain > 0 or private > 0),
                    "joint": int(gain > 0 and private > 0),
                },
            )
        self.assertFalse(any(gate(10, 3, 30 * M, 42 * M - 1).values()))

    def test_directed_motion(self):
        a, b, l, r = (
            {
                "score": s,
                "blocks": np.array([s, 0]),
                "groups": {1, frozenset({s})},
                "keys": k,
            }
            for s, k in ((10, {2: 4}), (11, {3: 1}), (9, {3: 1}), (7, {4: 2}))
        )
        x = designs(a, b, l, r, "shared")
        self.assertEqual(x["absolute"][0], 2)
        self.assertEqual(x["strict"], 3)
        self.assertEqual(x["drift"], 5)
        self.assertEqual(proposal(a, l), [1, 1, 0, 0, 1, -3, 1])
        self.assertGreater(len(x["dynamic"]), len(x["static"]))

    def test_signed_gap_vs_winner(self):
        rows = [
            {
                "case": "demo",
                "horizon": 8,
                "signed": p,
                "value": max(0, p),
                **dict.fromkeys(LATE_METHODS, e),
            }
            for p, e in ((-2, -1), (3, -2))
        ]
        result = next(measures(rows))
        self.assertEqual((result["positive"], result["regret"]), (1, 3))
        self.assertEqual((result["signed_mae"], result["mae"]), (3, 1.5))

    def test_unavailable_job_is_missing(self):
        rows = [{"case": "x", "horizon": 8, "parent": "a", "hold": 2}]
        with patch("repairs_race_late.truth", return_value={("x", "a"): {"net8": ""}}):
            self.assertEqual(list(outcomes(None, rows)), [])


if __name__ == "__main__":
    unittest.main()
