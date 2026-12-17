"""Small regressions independent of the historical files and native fixtures."""

import unittest
import numpy as np
from preserve_fit import fit, evaluate
from preserve_race_model import predict
from preserve_online import Planner
from preserve_ledger import select, prior


class Predictor(unittest.TestCase):
    def test_feature_folding_and_constant_columns(self):
        rng = np.random.default_rng(9553)
        for width in (6, 27):
            x = rng.integers(-2, 3, size=(19, width))
            x[:15, 0] = 0
            x[15, 1] = 100
            train = [
                {"case": i // 4, "x": v, "y": rng.normal(size=3)}
                for i, v in enumerate(x[:15])
            ]
            expected = predict(train, [{"x": v} for v in x[15:]])
            model = fit(train)
            for i, v in enumerate(x[15:]):
                got = evaluate(model, [v])
                for name in expected:
                    np.testing.assert_allclose(
                        got[name][0], expected[name][i], atol=1e-10
                    )
            for bad in ([np.nan] * width, [], [0] * (width + 1)):
                with self.assertRaises(ValueError):
                    evaluate(model, [bad])

    def test_prefix_order(self):
        planner = Planner({}, "test-000", 100)
        self.assertEqual(planner.choose()["arm"], "shared")
        with self.assertRaisesRegex(ValueError, "unrequested"):
            planner.observe({"case": "test-000", "arm": "none"})
        with self.assertRaises(ValueError):
            Planner({}, "test-000", 256_000_000)


class Register(unittest.TestCase):
    def setUp(self):
        self.base = {
            "owner": "prior",
            "scope": "all_topologies",
            "scoring": "unit",
            "lower": 5,
            "upper": 9,
            "version": 5,
            "case": "d10",
            "UA": 0,
            "work": 100,
            "source_sha256": "src",
            "source_file_sha256": "file",
            "proof_sha256": "proof",
            **dict.fromkeys(prior.history.PINS, "same"),
        }
        self.spec = {
            "case": "d10",
            "lower": 5,
            "upper": 9,
            "gap": 4,
            "version": 5,
            "UA": 0,
        }
        for prefix in ("tree_", "lower_"):
            for k in ("owner", "source_file_sha256", "proof_sha256"):
                self.spec[prefix + k] = self.base[k]

    def issue(self, *extra):
        return select(
            self.spec, {"prior": self.base}, [dict(self.base, **r) for r in extra]
        )

    def test_keep_historical_ties(self):
        row = self.issue({"owner": "split", "version": 6, "work": 1})
        self.assertEqual((row["lower_owner"], row["tree_owner"]), ("prior", "prior"))

    def test_cross_version(self):
        split = {"owner": "split", "version": 6, "lower": 6}
        row = self.issue(split)
        self.assertEqual(
            (row["lower_owner"], row["gap"], row["version"]), ("split", 3, 6)
        )
        row = self.issue(split, {"owner": "plain", "lower": 6, "work": 50})
        self.assertEqual((row["lower_owner"], row["tree_owner"]), ("plain", "prior"))

    def test_reject_stale_or_inconsistent(self):
        for bad in (
            {"source_sha256": "wrong"},
            {"upper": 8},
            {"lower": 10},
            {"version": 7},
        ):
            with self.assertRaises(ValueError):
                self.issue({"owner": "new", **bad})
        self.spec["tree_proof_sha256"] = "wrong"
        with self.assertRaises(ValueError):
            self.issue()


if __name__ == "__main__":
    unittest.main()
