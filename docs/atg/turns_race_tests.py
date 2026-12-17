"""Small independent checks on challenger choice, accounting and response measurement."""

import itertools
import unittest
from unittest.mock import patch

import numpy as np
from alternatives_race_test import corpus, observation
from foundry_time_data import Physical
from turns_race_grade import bootstrap, candidate
from turns_race_inspect import decomposition, residual
from turns_race_model import ARMS, RANKERS, choose, fallback, forecast
from turns_race_probe import Swap, candidates, dimension, probe, simultaneous, vector
from turns_race_reprice import select
from turns_race_trace import summarize


def row(parent, n, linear, full, eligible=True):
    return {
        "parent": parent,
        "strict": n,
        "linear": linear,
        "gap": 1,
        "full": full,
        "shrunk": 0.75 * linear + 0.25 * full,
        "shuffle": 2 * linear - full,
        "eligible": int(eligible),
    }


class Decisions(unittest.TestCase):
    def test_strict_precedence(self):
        pair = [row("a", 0, 900, 1200), row("b", 1, -1, -500)]
        self.assertEqual(choose("linear", pair), "a")
        for m in RANKERS:
            if m.startswith("strict"):
                self.assertEqual(choose(m, pair), "b")

    def test_tie_only(self):
        pair = [row("a", 2, 4, 0), row("b", 2, 3, 2)]
        self.assertEqual(choose("strict", pair), "a")
        self.assertEqual(choose("strict-linear", pair), "a")
        self.assertEqual(choose("strict-shrunk", pair), "a")
        self.assertEqual(choose("strict-full", pair), "b")
        self.assertEqual(choose("strict-shuffle", pair), "a")

    def test_ineligible_veto(self):
        pair = [row("a", 0, -1, 50), row("b", 3, 1, 1, False)]
        self.assertEqual(choose("price", pair), "a")
        self.assertTrue(all(not choose(k, pair) for k in RANKERS))

    def test_single_and_all_candidates(self):
        rows = {a: observation(i) for i, a in enumerate(ARMS)}
        scores = {m: np.ones((2, 3)) for m in ("linear", "residual", "shuffle")}
        with patch("turns_race_model.evaluate", return_value=scores):
            _, q, plans = forecast(None, corpus(), "x", rows, 1000000, fee=194000000)
            self.assertFalse(any(r["eligible"] for r in q))
            self.assertFalse(any(r["parent"] for r in plans[:10]))
            self.assertEqual([r["parent"] for r in plans[-2:]], list(ARMS[1:]))
            self.assertEqual(plans[0]["prefix"], "shared")
            with self.assertRaises(ValueError):
                forecast(None, corpus(), "x", rows, 1000000, fee=196000000)

    def test_reprice_only_with_two_slots_and_floor(self):
        pair = [
            {**row("a", 0, -2, -1, False), "room": 24_000_000},
            {**row("b", 1, -1, -1, False), "room": 24_000_000},
        ]
        self.assertEqual(select("fallback", "strict", pair, "", True), "b")
        self.assertEqual(select("minimum", "strict", pair, "", True), "")
        self.assertEqual(select("fallback", "strict", pair, "", False), "")
        pair[0]["room"] -= 1
        self.assertEqual(select("fallback", "strict", pair, "", True), "")

    def test_incomplete(self):
        arms = {a: {**observation(i), "complete": 1} for i, a in enumerate(ARMS)}
        _, _, plans = fallback("x", arms, 1)
        self.assertTrue(all(len(r["continuation"].split(",")) == 3 for r in plans))
        arms[ARMS[-1]]["complete"] = 0
        _, _, plans = fallback("x", arms, 0)
        self.assertEqual(plans[0]["continuation"], "shared")
        self.assertFalse(any(r["continuation"] for r in plans[1:]))


class Budgets(unittest.TestCase):
    def test_lost_time(self):
        head = {"step": "step0", "receipt": "x", "score": 15, "arm": "a", "lower": 4}
        first = {
            "step": "step2",
            "arm": "a",
            "work": 4,
            "score": 13,
            "jobs": 2,
            "complete": 1,
            "lower": 8,
            "deferred": 0,
        }
        alternative = {**first, "arm": "b", "score": 10, "work": 9, "lower": 9}
        proof = {**first, "step": "terminal", "score": 10, "lower": 10}
        results = {
            ("x", "leader"): {"score": 11, "lower": 8, "used": 12},
            ("x", "candidate-b"): {"score": 10, "lower": 10, "used": 20},
        }
        paid = {
            ("x", "leader"): [head, first],
            ("x", "candidate-b"): [head, first, alternative, proof],
        }
        got = candidate("x", "a", "b", results, paid)
        self.assertEqual((got["margin"], got["delay"], got["gain"]), (1, 2, 3))
        self.assertEqual((got["via_candidate"], got["via_final"]), (1, 1))
        self.assertEqual((got["first_work"], got["full_work"]), (13, ""))

    def test_regret_partition(self):
        for a, b, x, y in itertools.product((-2, 0, 3), (-1, 0, 7), (0, 1), (0, 1)):
            rows = [
                {"margin": a, "eligible": x, "parent": "a"},
                {"margin": b, "eligible": y, "parent": "b"},
            ]
            for arm in ["", *[r["parent"] for r in rows if r["eligible"]]]:
                got = decomposition(rows, arm)
                self.assertEqual(got["opportunity"], max(0, a, b))
                self.assertEqual(got["net"], {"": 0, "a": a, "b": b}[arm])

    def test_residual_energy(self):
        pair = [{**row("a", 0, 0, 1), "margin": 1}, {**row("b", 0, 0, 0), "margin": 0}]
        scores = list(residual({"x": pair}))
        by = {(r["scope"], r["model"]): r["reduction"] for r in scores}
        self.assertEqual(by["equal", "full"], 1)
        self.assertEqual(by["equal", "shuffle"], -3)

    def test_paired_sampling(self):
        self.assertEqual(bootstrap(np.full(64, 2))["lo"], 128)
        with self.assertRaises(ValueError):
            bootstrap(np.zeros(63))


class Response(unittest.TestCase):
    def test_overlap(self):
        shape = ((("a", "b"), "c"), (("d", "e"), "f"))
        edits = [Swap((0,), 0, 1, 0), Swap((1,), 0, 1, 1)]
        self.assertEqual(
            simultaneous(shape, edits), ((("c", "b"), "a"), (("d", "f"), "e"))
        )
        with self.assertRaises(ValueError):
            simultaneous(shape, [edits[0], Swap((), 0, 1, 0)])

    def test_packed_sites(self):
        x = {
            "leaves": {
                k: "".join("C" if (n >> i) & 1 else "A" for n in range(24))
                for i, k in enumerate("abcdef")
            },
            "reference": "A" * 24,
        }
        g = Physical(x)
        t = ((("a", "b"), "c"), (("d", "e"), "f"))
        got = probe(g, t)
        self.assertEqual(got["strict"], len(g.swaps(t)))
        for s in candidates(t):
            q = simultaneous(t, [s])
            cost = vector(g, q)
            self.assertEqual(cost.sum(), g.price(q))

    def test_rank(self):
        self.assertEqual(dimension([]), 0)
        self.assertEqual(dimension([[1, 0], [-1, 0]]), 1)
        self.assertEqual(dimension([[1, 0], [0, 1]]), 2)

    def test_no_imputation(self):
        base = [(2, 7, {1}, []), (4, 6, {1}, [])]
        alt = [(2, 9, {2}, []), (4, 5, {3}, [{4}]), (6, 5, {4}, [])]
        out = summarize({3, 4}, base, base, alt)
        self.assertEqual(
            (out["witnessed"], out["offered"], out["retained"], out["lost"]),
            (2, 1, 1, 1),
        )
        self.assertEqual(out["net4"], 1)
        self.assertEqual(out["net6"], "")


if __name__ == "__main__":
    unittest.main()
