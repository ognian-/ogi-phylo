"""Small independent checks for work accounting, tie order and separation."""

import tempfile
import unittest
from itertools import combinations
from pathlib import Path
from unittest.mock import patch

import diverge_exact
import numpy as np
import realize_trials
import response_audit_bank as bank
import response_audit_predict as fast
from geo_panel import capture
from realize_actions import SESSION
from response_audit import minimum
from response_audit_lock import triple
from response_work import CAP, PRODUCTION, VERIFICATION, account


class WorkAudit(unittest.TestCase):
    def setUp(self):
        self.commits = [dict.fromkeys(SESSION, 0) | {"total": v} for v in (9, 8)]
        self.proofs = [{"work": 100, "guide_work": 0, "verify_work": VERIFICATION}]
        self.events = [{"event": "proof_skip"}]
        self.result = {
            "proof_skips": 1,
            "fresh_proof_work": 100,
            "fresh_verify_work": VERIFICATION,
            "profile_work": CAP - VERIFICATION - 100,
            "price_work": 0,
            "recovery_work": 0,
            "requests": 0,
            "request_work": 0,
            "conditional_work": 0,
        }

    def debit(self):
        return account(self.events, self.commits, self.result, self.proofs, CAP)

    def test_inclusive_cap_and_failed_receipt(self):
        self.assertEqual(self.debit()["work"], CAP)
        self.commits[-1]["trace_work"] = 1
        with self.assertRaises(ValueError):
            self.debit()

    def test_reset(self):
        self.commits[0]["trace_work"] = 1
        with self.assertRaises(ValueError):
            self.debit()

    def test_missing_replay_or_skipped_proof(self):
        self.events.clear()
        with self.assertRaises(AssertionError):
            self.debit()
        self.result["proof_skips"] = 0
        self.result["fresh_verify_work"] -= 1
        with self.assertRaises(AssertionError):
            self.debit()

    def test_proof_pools_independent(self):
        self.proofs[0]["verify_work"] += 1
        self.result["profile_work"] -= 1
        self.result["fresh_verify_work"] += 1
        with self.assertRaises(ValueError):
            self.debit()
        self.proofs = [
            {"work": 250000, "guide_work": 0, "verify_work": 0} for _ in range(6)
        ]
        self.result.update(fresh_proof_work=PRODUCTION + 250000, fresh_verify_work=0)
        with self.assertRaises(ValueError):
            self.debit()


class GeometryAudit(unittest.TestCase):
    def test_minimum_sets(self):
        rng = np.random.default_rng(411)
        for cols in range(1, 9):
            for _ in range(6):
                a = rng.integers(2, size=(10, cols)).astype(bool)
                want = a.any(axis=1)
                best = next(
                    combo
                    for r in range(cols + 1)
                    for combo in combinations(range(cols), r)
                    if np.array_equal(a[:, combo].any(axis=1), want)
                )
                self.assertEqual(minimum(a), best)
        self.assertEqual(minimum(np.zeros((66, 50), bool)), ())

    def test_traceback(self):
        seed = 7719307
        with (
            tempfile.TemporaryDirectory() as folder,
            patch.object(realize_trials, "SEED", seed),
        ):
            line, _ = realize_trials.make((Path(folder), "test-000"))
            record = capture((Path(folder), seed, line))
            for law in (diverge_exact.scenarios, triple):
                with patch.object(diverge_exact, "scenarios", law):
                    mass, expected = diverge_exact.outcomes(record)
                weights, words = fast.outcomes(record, law)
                np.testing.assert_array_equal(mass, weights)
                np.testing.assert_array_equal(expected, words)
                _, actual, stats = bank.outcomes(record, law)
                np.testing.assert_array_equal(expected, actual)
                self.assertGreater(stats["ambiguous"], 0)
                self.assertGreater(stats["fresh"], 0)
                self.assertGreater(stats["hits"], 0)
