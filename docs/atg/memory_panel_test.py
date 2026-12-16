"""Small adversarial tests for locked choices and accounting on the fresh clock panel."""

import unittest
from itertools import product
from pathlib import Path
from unittest.mock import patch

from memory_panel_audit import trace
from memory_panel_audit import validate as validate_clocks
from memory_panel_grade import checkpoint
from memory_panel_lock import validate
from memory_panel_plan import CLOCKS, MODELS
from memory_panel_receipts import match


class ForecastTests(unittest.TestCase):
    def setUp(self):
        self.roster = [{"case": k, "admission": 12} for k in ("empty", "paired")]
        self.offers = [
            {
                "case": "paired",
                "parent": k,
                "status": "offer",
                "before": 12,
                "price": 11,
            }
            for k in ("p001", "p000")
        ]
        self.calls = [
            {
                "case": k,
                "method": m,
                "schedule": s,
                "parent": "ordinary" if k == "empty" else "p000",
            }
            for k, m, s in product(("paired", "empty"), MODELS, CLOCKS)
        ]
        self.predictions = [
            {
                "case": "paired",
                "method": m,
                "schedule": s,
                "parent": o["parent"],
                "arrival": 11,
                "search1": 10,
                "search2": 9,
                "search3": 9,
                "search4": 8,
                "work": 1,
            }
            for o, m, s in product(self.offers, MODELS, CLOCKS)
        ]

    def check(self):
        return validate(self.roster, self.offers, self.predictions, self.calls)

    def test_ties_and_empty(self):
        self.assertEqual(self.check(), [(self.roster[1], self.offers[1])])
        self.calls[0]["parent"] = "p001"
        with self.assertRaisesRegex(ValueError, "changed choice"):
            self.check()

    def test_fallback(self):
        self.calls[-1]["parent"] = "p000"
        with self.assertRaisesRegex(ValueError, "missing fallback"):
            self.check()

    def test_predictions(self):
        self.predictions[0]["work"] = float("nan")
        with self.assertRaisesRegex(ValueError, "invalid response"):
            self.check()
        self.predictions.pop(0)
        with self.assertRaisesRegex(ValueError, "incomplete forecast"):
            self.check()


class ChargeTests(unittest.TestCase):
    def setUp(self):
        self.run = {
            "case": "test",
            "parent": "ordinary",
            "common_work": 20,
            "before": 30,
            "quoted": 29,
            "arrival": 29,
            "grammar_sha": "g",
            "admission_sha": "a",
            "prior_lower": 4,
        }
        for k in range(5):
            self.run[f"search{k}"] = 29 - k
            self.run[f"work{k}"] = 2 + k * 5

    def test_donors_include_prior_commit(self):
        self.assertEqual(checkpoint(self.run, 1), (30, 0, -1))
        self.assertEqual(checkpoint(self.run, 2), (29, 2, 0))
        self.assertEqual(checkpoint(self.run, 21), (26, 17, 3))
        self.assertEqual(checkpoint(self.run, 22), (25, 22, 4))

    def test_held_total(self):
        hold = {"work": 10, "job4": 52}
        self.assertEqual(checkpoint(self.run, 18, hold), (52, 10, -2))
        self.assertEqual(checkpoint(self.run, 20, hold), (30, 20, -1))
        self.assertEqual(checkpoint(self.run, 27, hold), (28, 27, 1))
        with self.assertRaisesRegex(ValueError, "unaffordable hold"):
            checkpoint(self.run, 9, hold)

    def test_retention_screen(self):
        settings = {
            "path_work": 1000000,
            "paths_after": 0,
            "proof_work": 3000000,
            "proof_total_work": 3000000,
            "verify_work": 120000000,
            "proof_preflight": True,
        }
        settled = {
            "event": "enrichment-offer",
            "start_TOTAL": 29,
            "settled": True,
            "settled_TOTAL": 29,
            "admitted": True,
        }
        screened = {
            "event": "enrichment-offer-screened",
            "reason": "retention_allowance",
        }
        job = {
            "event": "enrichment-job",
            "kind": "regional",
            "depth": 0,
            "input_TOTAL": 29,
            "generation": 1,
            "offers": 2,
            "complete": True,
            "work": 4,
            "publication_work": 10,
            "wall_ns": 20,
            "stop": "complete",
        }
        source = dict(self.run, schedule="early1", producer_work=32)
        source.update({f"search{i}": 29 for i in range(5)})
        with (
            patch("memory_panel_audit.read", return_value={"settings": settings}),
            patch(
                "memory_panel_audit.ledger", return_value=[settled, screened, job] * 2
            ),
        ):
            rows = trace(Path("dummy"), source)
            self.assertEqual(len(rows), 8)
            self.assertTrue(
                all(
                    (r["offers"], r["screened"], r["accepted"]) == (2, 1, 1)
                    for r in rows
                )
            )
            job["offers"] = 1
            with self.assertRaisesRegex(ValueError, "unmatched job input"):
                trace(Path("dummy"), source)

    def test_matched(self):
        rows = [dict(self.run, schedule=k) for k in CLOCKS]
        validate_clocks(rows)
        rows[0]["grammar_sha"] = "wrong"
        with self.assertRaisesRegex(ValueError, "unmatched admission"):
            validate_clocks(rows)


class ReceiptTests(unittest.TestCase):
    def test_matching(self):
        a = {
            "case": "x",
            "alignment": "a",
            "reference": "r",
            "score": "19",
            "prior": "",
            "terminal_lower": "7",
            "terminal_status": "verified",
            "verification": "3",
            "production": "4",
            "proof_sha": "s",
        }
        b = dict(
            a,
            method="p",
            schedule="k",
            score="17",
            literal_sha="l",
            owner_sha="t",
            live_lower="9",
            terminal_lower="10",
        )
        r = {
            "case": "x",
            "parent": "p",
            "schedule": "k",
            "score": "17",
            "witness_sha": "l",
            "before": "19",
            "prior_lower": "",
            "best_lower": "9",
            "retained_lower": "9",
        }
        rec = match(r, a, b)
        self.assertEqual(
            (rec["change"], rec["after_live"], rec["apparent_gain"]), (3, 1, None)
        )
        b["terminal_status"] = "unverified"
        rec = match(r, a, b)
        self.assertEqual((rec["pair"], rec["retained"], rec["change"]), (0, 9, None))
        b["literal_sha"] = "other"
        with self.assertRaisesRegex(ValueError, "unmatched endpoint"):
            match(r, a, b)


if __name__ == "__main__":
    unittest.main()
