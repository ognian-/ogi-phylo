"""Small checks of paired estimates, signs, input contracts and action eligibility."""

import tempfile
import unittest
from pathlib import Path

import diverge_grade as grade
import geo_panel as ep
import numpy as np
from numpy.testing import assert_allclose


class GradeTest(unittest.TestCase):
    def test_pooled_ratio(self):
        gains = np.array([1.0, -1.0, 2.0, 0.5])
        counts = np.array([1, 4, 10, 3])
        draws = np.random.default_rng(703261).integers(4, size=(4000, 4))
        direct = gains[draws].sum(1) / counts[draws].sum(1)
        result = grade.comparison(gains, grade.bootstrap(4), counts)
        self.assertAlmostEqual(result["gain"], 2.5 / 18)
        self.assertNotAlmostEqual(result["gain"], (gains / counts).mean())
        assert_allclose(
            [result["lo"], result["hi"]], np.quantile(direct, [0.0125, 0.9875])
        )
        self.assertEqual(grade.comparison(gains, grade.bootstrap(4))["gain"], 2.5)

    def test_auc_and_calibration(self):
        y = np.array([False, True, False, True])
        self.assertEqual(grade.auc(y, np.array([0.0, 0.5, 0.5, 1.0])), 0.875)
        self.assertEqual(grade.auc(y, np.ones(4)), 0.5)
        self.assertIsNone(grade.auc(y & False, np.ones(4)))
        rows = grade.reliability(y, np.array([0, 0.1, 0.9, 1]))
        self.assertEqual([x["n"] for x in rows], [1, 1, 2])
        self.assertEqual(rows[-1]["observed"], 0.5)
        a = np.array([[0, 1], [1, 0]], bool)
        selected = np.array([[True, False], [True, True]])
        metrics, _, pair = grade.topology_metrics(
            {"probe": a.astype(float), "current": np.ones_like(a, float)},
            a,
            {"ties": selected},
            grade.bootstrap(2),
        )
        self.assertEqual(metrics[0]["brier"], 0)
        self.assertAlmostEqual(metrics[1]["brier"], 2 / 3)
        self.assertAlmostEqual(pair[0]["gain"], 2 / 3)

    def test_policy_and_effects(self):
        n = 3
        idx = np.arange(n)
        d = {
            k: np.full((n, grade.N), 99)
            for k in (*grade.TIMING, *grade.dp.STAGES, "upper", "floor", "literal")
        }
        d["literal"][idx, [1, 1, 3]] = [86, 91, 92]
        d["literal"][0, 2] = 82
        d["upper"] = d["search4"] = d["literal"]
        d["floor"] -= 20
        early = np.zeros((n, grade.N))
        early[0, 2] = 1
        chosen = {
            "hold": np.full(n, grade.sp.H),
            "direct": np.array([0, grade.sp.H, 0]),
            "partners_tie": np.array([0, grade.sp.H, 1]),
            "spectral_tie": np.array([1, grade.sp.H, 3]),
        }
        o = grade.options(chosen, early, d)
        self.assertEqual(o["oracle"].tolist(), [2, 1, 3])
        self.assertEqual(o["oracle_tie"].tolist(), [1, grade.sp.H, 3])
        corrupt = {**chosen, "another_tie": np.array([1, 1, 3])}
        with self.assertRaisesRegex(ValueError, "stratum"):
            grade.options(corrupt, early, d)
        d["topology"] = d["literal"][:, grade.I] != d["literal"][:, grade.J]
        d["action_topology"] = early[:, grade.I] != early[:, grade.J]
        truth = d["literal"][:, grade.J] - d["literal"][:, grade.I]
        prob = {
            "instant": d["action_topology"].astype(float),
            "probe": d["topology"].astype(float),
            "current": np.full(truth.shape, 0.5),
        }
        p = {"current": truth, "probe": -truth}
        answer, tables = grade.grade(
            [{"uid": str(i)} for i in idx], early, prob, p, p, chosen, d
        )
        self.assertEqual(answer["price_ties"], 3 * 66 - 11)
        self.assertEqual(answer["decision"]["gain"], 20)
        self.assertEqual(answer["topology"]["gain"], 0.25)
        self.assertEqual(tables["effects"][0]["direction"], 1)
        self.assertEqual(tables["effects"][1]["direction"], 0)
        self.assertEqual(tables["effects"][0]["mae"], 0)
        self.assertEqual(tables["policies"][-1]["regret"], 12)

    def test_lock(self):
        with tempfile.TemporaryDirectory() as path:
            q = Path(path)
            a = q / "fresh/actions"
            ep.publish(
                a,
                {
                    "held/SUMMARY.json": b"",
                    "held.tsv": b"r",
                    "search.tsv": b"s",
                    "held/PLAN.json": b"p",
                },
            )
            ep.publish(
                q / "fresh/predict",
                {
                    "choices.tsv": b"c",
                    "freeze.json": ep.encode({"choices_sha256": ep.sha(b"c")}),
                },
            )
            summary = {
                "founders": 1,
                "errors": 0,
                "rows": 12,
                "choices": ep.sha(b"c"),
                "table": ep.sha(b"r"),
                "plan": ep.sha(b"p"),
                "search": ep.sha(b"s"),
            }
            (a / "held/SUMMARY.json").write_bytes(ep.encode(summary))
            meta = {
                "rows": 12,
                "tables": {str(grade.dp.SEED): summary},
                "sha256": ep.sha(b"l"),
            }
            ep.publish(q / "labels", {"test.tsv": b"l", "test.json": ep.encode(meta)})
            grade.bind(q, [None])
            (a / "held.tsv").write_bytes(b"changed")
            with self.assertRaisesRegex(ValueError, "unbound"):
                grade.bind(q, [None])


if __name__ == "__main__":
    unittest.main()
