"""Small independent checks on selection, paired deadlines, coverage and spectral attribution."""

import unittest
from unittest.mock import patch

import numpy as np
from alternatives_race_contrast import SHARED, split
from alternatives_race_grade import interval, trace
from alternatives_race_guard import execute
from alternatives_race_jobs import trace as job_trace
from alternatives_race_model import ARMS, CAPS, METHODS, estimate, forecast
from preserve_fit import evaluate

CASE = "test-000"
M = 1000000


def observation(index):
    return {
        "arm": ARMS[index],
        "coordinate": 0,
        "work": 20 * M,
        "verify_work": 8 * M,
        "score": [10, 11, 13][index],
        "j1": 3,
        "j2": 1,
        "strict": 1,
        "sum_gain": 2,
        "max_gain": 2,
        "nodes": 10,
        "edges": 13,
        "paid": 1,
        "blocks": [0, 1, 2],
        "chart_work": 3,
    }


def corpus():
    return [{**observation(i), "first": M, "tail": 5 * M} for i in range(3)]


def fake(models, items):
    for r in items:
        for m in ("linear", "residual", "shuffle"):
            yield {**r, "method": m, "gain": models[m][r["arm"]]}


class ClockTests(unittest.TestCase):
    def test_deadlines_retain_separate_arms(self):
        rows = {a: observation(i) for i, a in enumerate(ARMS)}
        scores = {
            "linear": {"compensation": 1, "none": 3},
            "residual": {"compensation": 0, "none": -4},
            "shuffle": {"compensation": 2, "none": 2},
        }
        with patch("alternatives_race_model.predict", new=fake):
            _, _, out = forecast(scores, corpus(), CASE, rows, M)
        require = {(r["method"], r["cap"]): r["continuation"] for r in out}
        self.assertEqual(len(require), len(CAPS) * len(METHODS))
        self.assertEqual(require["price", 64], "shared,compensation")
        self.assertEqual(require["price-repeat", 64], "shared")
        self.assertEqual(require["linear-deadline", 64], "shared,none")
        self.assertEqual(require["linear-repeat", 128], "shared,none")
        self.assertEqual(require["shuffle-repeat", 128], "shared,compensation")
        self.assertEqual(require["residual-repeat", 256], "shared")
        self.assertEqual(require["residual-deadline", 256], "shared")

    def test_no_unpaid_menu(self):
        rows = {a: observation(i) for i, a in enumerate(ARMS)}
        with patch("alternatives_race_model.predict", new=fake):
            _, labels, choices = forecast({}, corpus(), CASE, rows, 600 * M)
        self.assertTrue(all(r["residual"] == "" for r in labels))
        self.assertTrue(all(not r["parent"] for r in choices if r["method"] != "price"))

    def test_coordinate_paid_only_once(self):
        memo = corpus()[:1]
        memo[0]["coordinate"] = 2 * M
        memo[0]["first"] = 9 * M
        r = {**memo[0], "coordinate": 3 * M, "work": 21 * M}
        rates = estimate(memo, "shared", r)
        self.assertEqual(
            rates,
            {
                "repeat_first": 21 * M,
                "repeat_tail": 42 * M,
                "deadline_first": 9 * M,
                "deadline_tail": 5 * M,
            },
        )
        memo[0]["tail"] = 0
        with self.assertRaises(ValueError):
            estimate(memo, "shared", r)

    def test_prefix_order_ties(self):
        paid = {a: {**observation(i), "score": 12} for i, a in enumerate(ARMS)}
        with patch("alternatives_race_model.predict", return_value=[]):
            _, _, choices = forecast(None, corpus(), CASE, paid, 600 * M)
        self.assertTrue(
            all(
                r["incumbent"] == "compensation"
                for r in choices
                if r["method"] != "single"
            )
        )
        self.assertTrue(
            all(r["incumbent"] == "shared" for r in choices if r["method"] == "single")
        )


class PublicationTests(unittest.TestCase):
    def test_calendar(self):
        rng = np.random.default_rng(117)
        for _ in range(15):
            h = {}
            for arm in ("a", "b"):
                score = 100 + 4 * int(arm == "b")
                for step in ("step2", "tail4"):
                    work = 0
                    events = []
                    for _ in range(3):
                        work += int(rng.integers(1, 6))
                        score -= int(rng.integers(0, 5))
                        events.append((work, score))
                    h[CASE, arm, step] = events
            first_a = h[CASE, "a", "step2"][-1][0]
            first_b = h[CASE, "b", "step2"][-1][0]
            tail_a = h[CASE, "a", "tail4"][-1][0]
            for room in range(-1, 55):
                expected = min(
                    [100]
                    + [
                        score
                        for arm, step, offset in (
                            ("a", "step2", 0),
                            ("b", "step2", first_a),
                            ("a", "tail4", first_a + first_b),
                            ("b", "tail4", first_a + first_b + tail_a),
                        )
                        for tick, score in h[CASE, arm, step]
                        if tick + offset <= room
                    ]
                )
                actual = trace(h, CASE, room, 100, "a", "b")
                self.assertEqual(actual["pair"], expected)
                self.assertEqual(
                    actual["actual"], actual["extension"] - actual["delay"]
                )
                self.assertEqual(actual["first"], first_a + first_b)

    def test_overrun_partial_publication_and_owner(self):
        def event(work, price, lower, jobs, name):
            return {
                "work": work * M,
                "price": price,
                "lower": lower,
                "jobs": jobs,
                "witness": name,
                "proof": name + ".proof",
            }

        data = {
            (CASE, "initial", "initial"): [event(2, 20, 7, 0, "original")],
            (CASE, "shared", "step0"): [event(2, 16, 10, 2, "opening")],
            (CASE, "shared", "step2"): [
                event(1, 16, 12, 0, "proof"),
                event(4, 13, 9, 2, "search"),
            ],
            (CASE, "shared", "tail4"): [event(4, 12, 12, 4, "late")],
        }
        plan = {"case": CASE, "prefix": "shared", "incumbent": "shared", "parent": ""}
        costs = {(CASE, "shared"): {"deadline_first": 4 * M, "deadline_tail": 4 * M}}
        soft = execute(data, costs, plan, 20, 6, "soft")
        hard = execute(data, costs, plan, 20, 6, "hard")
        gate = execute(data, costs, plan, 20, 6, "deadline")
        self.assertEqual((soft["witness"], soft["proof"]), ("opening", "proof.proof"))
        self.assertEqual(
            (soft["paid"], soft["used"], soft["overrun"]), (5 * M, 8 * M, 2 * M)
        )
        self.assertEqual((soft["jobs"], soft["launched"]), (2, 4))
        self.assertEqual(gate, hard)
        self.assertEqual(hard["lower"], 10)
        boundary = execute(data, costs, plan, 20, 8, "soft")
        self.assertEqual(
            (boundary["calls"], boundary["overrun"], boundary["score"]), (3, 0, 13)
        )
        rejected = execute(data, costs, plan, 20, 1, "hard")
        self.assertEqual((rejected["calls"], rejected["witness"]), (0, "source"))

    def test_job_match_charges_whole_tail(self):
        def mark(jobs, price, lower, work):
            return {"jobs": jobs, "price": price, "lower": lower, "work": work}

        data = {
            (CASE, "initial", "initial"): [mark(0, 20, 7, 1)],
            (CASE, "shared", "step0"): [mark(2, 16, 10, 4)],
            (CASE, "shared", "step2"): [mark(2, 15, 11, 5)],
            (CASE, "shared", "tail4"): [mark(2, 14, 9, 6), mark(4, 13, 12, 8)],
        }
        plan = {"case": CASE, "prefix": "shared", "incumbent": "shared", "parent": ""}
        self.assertEqual(
            job_trace(data, plan, 6),
            {"score": 14, "lower": 11, "published_work": 16, "used": 18, "launched": 8},
        )
        with self.assertRaises(ValueError):
            job_trace(data, plan, 10)

    def test_bootstrap_complete(self):
        self.assertEqual(interval(np.ones(64))["lo"], 64)
        with self.assertRaises(ValueError):
            interval(np.ones(63))


class DecompositionTests(unittest.TestCase):
    def test_signed_contrast(self):
        rng = np.random.default_rng(4)
        raw = rng.normal(size=(2, 39))
        raw[1, list(SHARED)] = raw[0, list(SHARED)]
        model = {
            "center": rng.normal(size=39),
            "scale": np.ones(39),
            "base": rng.normal(size=(40, 3)),
            "fold": np.eye(39),
            "degree": np.ones(117),
            "incidence": rng.normal(size=(118, 6)),
            "quadratic": rng.normal(size=(39, 39, 6)),
        }
        d = split(model, raw)
        self.assertAlmostEqual(d["shared"][0], d["shared"][1])
        np.testing.assert_allclose(
            sum(d.values()), evaluate(model, raw)["residual"][:, 0]
        )
        raw[1, 0] += 1
        with self.assertRaises(ValueError):
            split(model, raw)


if __name__ == "__main__":
    unittest.main()
