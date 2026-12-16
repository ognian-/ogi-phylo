"""Directed transfer, clock, and budget selection checks."""

import unittest

import numpy as np
from shift_spectral import fit, forecast
from shift_spectral_grade import decisions
from shift_spectral_graph import MODELS, incidence, message, select


class ScheduleTest(unittest.TestCase):
    def test_select(self):
        edges = {
            2: (9, None),
            3: (9, None),
            4: (6, None),
            8: (4, None),
            9: (3, None),
            7: (1, None),
        }
        self.assertEqual(select(edges), ([2, 3, 4], [8, 7]))
        self.assertEqual(select({}), ([], []))
        self.assertEqual(select({2: edges[2], 8: edges[8]}), ([2], [8]))

    def test_rectangular_transfer(self):
        a = np.array([[4.0, 2.0, 0.0], [1.0, 0.0, 3.0]])
        raw, operator, shuffle = incidence(a)
        np.testing.assert_allclose(
            operator @ (np.eye(3) + raw.T @ raw), 2 * raw, atol=1e-12
        )
        np.testing.assert_allclose(
            np.linalg.svd(operator, compute_uv=False),
            np.linalg.svd(shuffle, compute_uv=False),
            atol=1e-12,
        )
        for t in (raw, operator, shuffle):
            gain = message(t, a, a > 0, np.array([2, 4]))
            phantom = message(t, np.where(a > 0, a, 1e9), a > 0, np.array([2, 4]))
            self.assertEqual(gain, phantom)
            self.assertLessEqual(gain[0], 7.0)

    def test_producer(self):
        r = {
            "case": "toy",
            "candidate_id": "hold",
            "score": 100,
            "features": {"clock": []},
            "jobs": [
                (k, 6 if k == "paths3" else 0, 10)
                for k in (
                    "pure0",
                    "paid0",
                    "repair0",
                    "paid1",
                    "repair1",
                    "paths3",
                    "pure0",
                    "paid0",
                )
            ],
        }
        model = fit([r], "clock")
        advanced = forecast(model, r, "clock", "advance")
        ordinary = forecast(model, r, "clock", "ordinary")
        delayed = forecast(model, r, "clock", "delay")
        omitted = forecast(model, r, "clock", "omit")
        self.assertEqual(advanced["gain1"], 9)
        self.assertEqual(advanced["paths1"], 2)
        self.assertEqual(ordinary["gain2"], 0)
        self.assertEqual(ordinary["gain3"], 6)
        self.assertEqual(delayed["gain3"], 0)
        self.assertEqual(delayed["gain4"], 6)
        self.assertEqual(omitted["gain4"], 0)
        self.assertEqual(omitted["producer4"], 80)

    def test_overrun(self):
        options = []
        for arm in ("advance", "ordinary", "delay", "omit"):
            for s in range(1, 5):
                for target in ("gain", "producer"):
                    truth = s * (20 if target == "producer" and arm == "advance" else 1)
                    forecast = s * (2 if arm == "advance" else 1)
                    options.append(
                        {
                            "case": "toy",
                            "arm": arm,
                            "stage": s,
                            "target": target,
                            "actual": truth,
                            **dict.fromkeys(MODELS, forecast),
                        }
                    )
        actions = list(decisions(options))
        capped = next(r for r in actions if r["budget"] == "50M")
        self.assertEqual(capped["funded"], 2)
        self.assertEqual(capped["regret"], 2)


if __name__ == "__main__":
    unittest.main()
