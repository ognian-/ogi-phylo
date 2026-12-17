"""The earlier checkpoint keeps both owners until the next publication."""

import unittest
from unittest.mock import patch

from horizons_guard_match import append, endpoint


class GuardTimeline(unittest.TestCase):
    def test_charged_prefix(self):
        pay = [
            {"event": "commit", "online_used": 55, "total": 12},
            {
                "event": "proof",
                "work": 17,
                "verify_work": 8,
                "guide_work": 1,
                "verified": False,
            },
            {
                "event": "proof",
                "work": 10,
                "verify_work": 8,
                "guide_work": 1,
                "verified": True,
                "lower_bound": 11,
            },
        ]
        terminal = {
            "over": 0,
            "proposal": "yes",
            "price": 12,
            "floor": 11,
            "total": 200,
        }
        with patch("horizons_guard_match.ledger", return_value=pay):
            path = append([(100, 14, 9)], None, terminal)
            self.assertEqual(endpoint(path, 154), (100, 14, 9))
            self.assertEqual(endpoint(path, 155), (155, 12, 9))
            self.assertEqual(endpoint(path, 199), (181, 12, 9))
            self.assertEqual(endpoint(path, 200), (200, 12, 11))
            with self.assertRaises(ValueError):
                append([(100, 14, 9)], None, {**terminal, "total": 199})

    def test_prior_receipt_survives(self):
        records = [
            {"event": "commit", "online_used": 5, "total": 7},
            {
                "event": "proof",
                "work": 8,
                "verify_work": 2,
                "guide_work": 0,
                "verified": True,
                "lower_bound": 3,
            },
        ]
        with patch("horizons_guard_match.ledger", return_value=records):
            path = append(
                [(10, 9, 6)],
                None,
                {"over": 0, "proposal": "yes", "price": 7, "floor": 6, "total": 25},
            )
            self.assertEqual(path[-1], (25, 7, 6))
