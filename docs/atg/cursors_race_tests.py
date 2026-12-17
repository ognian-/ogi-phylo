"""Small deterministic tests for temporal rank contrasts, witness rights and metered follow-up."""

import unittest
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

import numpy as np
from alternatives_race_test import corpus, observation
from cursors_race_grade import interval, priced, ranking
from cursors_race_model import ARMS, RANKERS, SHARED, design, forecast, score, select
from cursors_race_physical import literal, ownership
from cursors_race_retry import MINIMUM, remaining


class RankTests(unittest.TestCase):
    def setUp(self):
        rng = np.random.default_rng(411)
        self.model = {
            "center": rng.normal(size=39),
            "scale": np.ones(39),
            "base": rng.normal(size=(40, 3)),
            "fold": np.eye(39),
            "degree": np.ones(117),
            "incidence": rng.normal(size=(118, 6)),
            "quadratic": rng.normal(size=(39, 39, 6)),
        }
        self.x = rng.normal(size=(2, 39))
        self.x[1, list(SHARED)] = self.x[0, list(SHARED)]
        self.models = self.model, rng.normal(size=len(design(self.model, self.x)))

    def test_polarization_under_swap(self):
        raw = design(self.model, self.x)
        np.testing.assert_array_equal(design(self.model, self.x[::-1]), -raw)
        items = [{"gap": gap, "x": x} for gap, x in enumerate(self.x)]
        v, rev = score(self.models, items), score(self.models, items[::-1])
        for method in RANKERS:
            np.testing.assert_allclose(v[method], rev[method][::-1])
        np.testing.assert_allclose(v["shrunk"], v["linear"] * 0.75 + 0.25 * v["full"])
        self.assertAlmostEqual(v["linear"].mean(), v["paired"].mean())
        self.assertLessEqual(np.max(abs(v["paired"] - v["linear"])), 0.5 + 1e-8)

    def test_inconsistent_incumbent(self):
        self.x[0, 0] += 1
        with self.assertRaises(ValueError):
            design(self.model, self.x)

    def test_common_gate_and_ineligible_leader(self):
        scores = {m: [3, 0] for m in RANKERS}
        scores["linear"] = [-1, 0]
        self.assertEqual(select("price", scores, [0, 1]), 0)
        self.assertTrue(all(select(m, scores, [0, 1]) is None for m in RANKERS))
        scores["linear"] = [-2, 1]
        self.assertEqual(select("paired", scores, [0, 1]), 0)
        self.assertEqual(select("paired", scores, [1]), 1)
        self.assertIsNone(select("linear", scores, [0]))

    def test_charged_planning(self):
        paid = {a: observation(i) for i, a in enumerate(ARMS)}
        with patch(
            "cursors_race_model.score", return_value={m: [1, 2] for m in RANKERS}
        ):
            _, _, x = forecast(None, corpus(), "test-000", paid, 1000000)
            _, _, y = forecast(None, corpus(), "test-000", paid, 1000000, fee=2000000)
        self.assertTrue(
            [r for r in x if r["cap"] == 64 and r["method"] == "linear" and r["parent"]]
        )
        self.assertFalse([r for r in y if r["cap"] == 64 and r["parent"]])

    def test_no_score_masking(self):
        h = {("c", a, s): [(1, 12)] for a in ARMS for s in ("step0", "step2", "tail4")}
        history = [
            {"case": "c", "arm": a, **{f"score{k}": 12 for k in (2, 4, 6, 8)}}
            for a in ARMS
        ]
        f = {
            "case": "c",
            "leader": "shared",
            "parent": "none",
            "cap": 64,
            "room": 63999996,
            "eligible": "1",
            "deadline_first": 2,
            **{m: "0.001" for m in RANKERS},
        }
        with patch("cursors_race_grade.read_rows", side_effect=[history, [f]]):
            row = next(priced(Path(), {"c": {"work": 1, "floor": ""}}, h))
        self.assertEqual(row["pair_work"], 4)
        self.assertEqual(row["full"], "0.001")

    def test_tied_prediction(self):
        a = {
            "funded": 1,
            "cap": 256,
            "case": "x",
            "parent": "shared",
            "leader": "none",
            "gap": 2,
            "actual": 0,
            "covered": 1,
            "eligible": 1,
            **{f"lead{k}": 0 for k in (4, 6, 8)},
            **{m: "1" for m in RANKERS},
        }
        b = dict(a, parent="compensation", actual=3)
        pair = list(ranking([a, b]))
        self.assertTrue(all(r["correct"] == 0.5 and r["regret"] == 3 for r in pair))
        self.assertEqual(interval(np.full(64, 2))["lo"], 128)
        with self.assertRaises(ValueError):
            interval([1] * 128)


class PhysicalTests(unittest.TestCase):
    def test_reorder_and_relabel(self):
        g = SimpleNamespace(names={"a": 1, "b": 2}, price=lambda shape: 1)

        def graph(label):
            m = [(1, 2)]
            return SimpleNamespace(
                names={0: b"", 1: b"", 2: b"a", 3: b"b"},
                reference=b"A",
                edges=[
                    (0, 0, 1, m if label else []),
                    (1, 0, 2, m if label else []),
                    (1, 1, 3, [] if label else m),
                ],
            )

        origin = graph(False)
        a = literal(g, origin)
        origin.edges.reverse()
        self.assertEqual(literal(g, origin), a)
        alt = graph(True)
        alt.edges[1] = (1, 0, 2, [(1, 1)])
        b = literal(g, alt)
        self.assertEqual(a["basis"], b["basis"])
        self.assertEqual(a["shape"], b["shape"])
        self.assertNotEqual(a["stars"], b["stars"])
        self.assertEqual(a["parts"], b["parts"])

    def test_paid_exclusivity(self):
        a = {"shape": 1, "parts": {1}, "stars": {1}, "free": 9, "total": 9}
        b = {"shape": 2, "parts": {2}, "stars": {2}, "free": 8, "total": 8}
        r = {(leader, k): a for leader in ("x", "y") for k in (2, 4, 6, 8)}
        r["y", 8] = b
        z = {(leader, k): [] for leader in ("x", "y") for k in (4, 6, 8)}
        z["y", 8] = [b]
        self.assertEqual(ownership([a], z, r, "x", "y", 6)["novel"], 0)
        self.assertEqual(ownership([a], z, r, "x", "y", 8)["winner_parts"], 1)
        self.assertEqual(ownership([a, b], z, r, "x", "y", 8)["novel"], 0)

    def test_guard_after_proof(self):
        x = {
            "stop": "guard/shared/step2",
            "lower": 10,
            "room": MINIMUM,
            "defer": 0,
            "continuation": "shared,none",
        }
        self.assertEqual(
            remaining(x),
            [
                ("shared", "step2"),
                ("none", "step2"),
                ("shared", "tail4"),
                ("none", "tail4"),
            ],
        )
        self.assertEqual(
            remaining(dict(x, stop="guard/none/tail4")), [("none", "tail4")]
        )
        for alt in (
            {"defer": 1},
            {"lower": 0},
            {"room": MINIMUM - 1},
            {"stop": "partial/none/step2"},
            {"stop": "guard/shared/step0"},
        ):
            self.assertFalse(remaining({**x, **alt}))


if __name__ == "__main__":
    unittest.main()
