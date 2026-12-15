"""Small integration and failure checks for capture, prediction and grading."""

import copy
import json
import tempfile
import unittest
from pathlib import Path

import geo_diagnostics as diag
import geo_grade as grade
import geo_panel as ep
import geo_predict as predict
import numpy as np
import realize_trials as rt
import survive_predict as sp


class PanelTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        temp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(temp.cleanup)
        cls.folder = Path(temp.name)
        cls.row, _ = rt.make((cls.folder, "test-045"))
        cls.seed = rt.SEED
        (cls.folder / "inputs/test-045/4.pb").unlink()

    def test_roundtrip(self):
        r = ep.capture((self.folder, self.seed, self.row))
        saved = json.loads(ep.encode(r))
        for module in ep.MODULES:
            names, v, _ = ep.measure((module, saved))
            alt = copy.deepcopy(saved)
            alt["row"]["candidates"].reverse()
            renamed, w, _ = ep.measure((module, alt))
            self.assertEqual(renamed, names)
            for k, arr in v.items():
                self.assertEqual(arr.shape, (sp.H, len(names[k])))
                np.testing.assert_allclose(arr, w[k], atol=1e-10)

    def test_reject_leaks(self):
        for kind in ("next", "alias", "quote", "state", "duplicate"):
            row = copy.deepcopy(self.row)
            if kind == "next":
                row["next"] = 0
            elif kind == "alias":
                row["prefix"][-1] = "inputs/test-045/4.pb"
            elif kind == "quote":
                row["candidates"][1]["physical"]["after"] += 1
            elif kind == "state":
                row["stages"][2]["B"] += 1
            else:
                row["candidates"].append(row["candidates"][0])
            with self.assertRaises(ValueError):
                ep.capture((self.folder, self.seed, row))

    def test_source_pins(self):
        with tempfile.TemporaryDirectory() as td:
            out = Path(td)
            ep.publish(out, {"prices": b"old"})
            seal = ep.pins(out, ["prices"])
            with self.assertRaises(FileExistsError):
                ep.publish(out, {"prices": b"other"})
            (out / "prices").write_bytes(b"other")
            with self.assertRaises(ValueError):
                ep.require_pins(out, seal)

    def test_policy(self):
        e = np.zeros((3, sp.H))
        e[0, :2] = 2
        e[1, :2] = 2
        p = np.zeros((*e.shape, 3))
        p[0, 0, 2] = 1
        p[1, 1, 2] = 1
        p[2, 0, 2] = 0.5
        v = np.zeros_like(p)
        v[:, 1, 2] = 2
        v[:, 2, 2] = 10
        choices = predict.policies({"direct": p, "combined": v}, e)
        np.testing.assert_array_equal(choices["direct"], [0, 1, sp.H])
        np.testing.assert_array_equal(choices["combined_tie"], [1, 1, sp.H])
        v[0, 1, 2] = np.nan
        with self.assertRaises(ValueError):
            predict.choose(v[:, :, 2])

    def test_endpoint_checks(self):
        rows = [
            {
                **dict.fromkeys(
                    (*grade.STAGES, "prefix", "literal", "upper", "floor"), 3
                ),
                "case": "a",
                "candidate_id": a,
                "gap": 0,
                "work": 10,
                "jobs": 4,
                "complete": 1,
                "ok": 1,
            }
            for a in sp.ALL
        ]
        early = np.zeros((1, sp.H))
        grade.endpoints(rows, ["a"], early)
        for k in ("ok", "complete", "action", "jobs", "upper"):
            with self.assertRaises(ValueError):
                grade.endpoints([{**rows[0], k: 0}, *rows[1:]], ["a"], early)
        with self.assertRaises(ValueError):
            grade.endpoints([*rows, rows[0]], ["a"], early)

    def test_pair_counts(self):
        price = np.zeros((2, sp.H))
        truth = price.copy()
        truth[0, 1] = 1
        draw = np.array([[0, 1], [1, 1]])
        tied, positive, flat = diag.ordering(
            {"m": {"terminal": price}}, price, truth, draw
        )
        self.assertEqual(tied["hits"], (sp.H - 1) / 2)
        self.assertEqual(flat["effect"], 0)
        self.assertEqual(flat["draws"], 1)
        self.assertEqual(positive["draws"], 0)


if __name__ == "__main__":
    unittest.main()
