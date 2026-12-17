"""Small independent checks on the frozen terminal proof protocol."""

import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

from frontier_actions import digest
from futures_hold_retry import admit_replay
from reversals_retry import check_plan, events
from reversals_retry_audit import omitted
from reversals_retry_grade import TERMINAL, arm, compare_evidence, compare_parts, reason
from reversals_retry_mix import choose


class Recheck(unittest.TestCase):
    def test_paid_branch(self):
        choice = {"first": "0", "last": "1", "fixed": "0100", "adaptive": "0101"}
        vote = {"buy_survival": "0", "buy_profit": "1"}
        self.assertEqual(choose(vote, choice, "profit", "fixed"), (1, "0100"))
        self.assertEqual(choose(vote, choice, "profit", "adaptive"), (1, "0101"))
        self.assertEqual(choose(vote, choice, "survival", "adaptive"), (0, "tbr24"))
        with self.assertRaises(ValueError):
            choose(vote, {**choice, "adaptive": "0110"}, "always", "adaptive")

    def test_counters(self):
        h = {
            "structural_rows": "0",
            "structural_clause_rows": "1",
            "weight_rows": "0",
            "reprice_rows": "1",
            "structural_lower": "5",
            "weighted_lower": "0",
        }
        body = b"topology_certify_structural_clause S x\ntopology_certify_reprice S x\ntopology_certify_reprice_cut S x\n"
        self.assertEqual(omitted(h, body)["omitted_cutoffs"], 1)
        with self.assertRaises(ValueError):
            omitted({**h, "structural_clause_rows": "0"}, body)

    def test_decisions(self):
        with tempfile.TemporaryDirectory() as name:
            folder = Path(name)
            check_plan(folder)
            (folder / "plan.json").write_text("{}")
            with self.assertRaises(ValueError):
                check_plan(folder)

    def test_failed_and_tied_proof(self):
        start = 150, "original"
        miss = {"verified": "0", "bound": "200", "candidate": "unresolved"}
        equal = {"verified": "1", "bound": "150", "candidate": "tie"}
        self.assertEqual(arm(start, [miss, equal]), start)
        win = {"verified": "1", "bound": "151", "candidate": "winner"}
        self.assertEqual(arm(start, [miss, win, equal]), (151, "winner"))

    def test_incomplete(self):
        with patch("reversals_retry.ledger", return_value=[]):
            self.assertEqual(events(Path(".")), {})
        a = {"event": "proof", "reason": "final", "final_step": 0}
        with (
            patch("reversals_retry.ledger", return_value=[a, a]),
            self.assertRaises(ValueError),
        ):
            events(Path("."))

    def test_unresolved_is_paid(self):
        c = {"lower_bound": "123", "upper_bound": "200"}
        prefix = "topology_verify S accepted=1 lower_available=1 upper_available=1 lower_bound=123 upper_bound=200 work=30 "
        self.assertEqual(
            admit_replay(prefix + "status=unresolved stop=work_limit", c, 30),
            (30, 0, "unresolved", "work_limit"),
        )
        valid = prefix + "status=verified stop=none"
        self.assertEqual(admit_replay(valid, c, 30)[1], 123)
        for msg, limit in [
            (valid, 29),
            (valid.replace("123", "124"), 30),
            (valid + "\n" + valid, 30),
        ]:
            with self.assertRaises(ValueError):
                admit_replay(msg, c, limit)

    def test_competing_claim(self):
        row = {k: "1" for k in TERMINAL}
        row.update(
            phase="cheap",
            status="verified",
            claim="50",
            version="2",
            structural="50",
            weighted="49",
            blocks="1",
            weights="0",
            cutoffs="0",
        )
        self.assertEqual(reason(row), "competing_tie")
        self.assertEqual(
            compare_parts(row, {**row, "compact_status": "compact"}), "ineligible"
        )
        self.assertEqual(compare_parts(row, {**row, "witness": "2"}), "witness")
        row.update(structural="49")
        self.assertEqual(reason(row), "independent_candidate")
        row.update(phase="multiblock")
        self.assertEqual(reason(row), "other_phase")
        row.update(phase="cheap", blocks="0")
        self.assertEqual(reason(row), "nothing_to_omit")

    def test_evidence(self):
        with tempfile.TemporaryDirectory() as name:

            def create(tag, n, body):
                path = Path(name) / tag
                path.write_bytes(
                    f"topology_certify S lower_bound=6 structural_rows={n} first_floor_ns={n}\n".encode()
                    + body
                )
                return {
                    "proof_sha": digest(path),
                    "candidate": str(path),
                    "pin": digest(path),
                    "receipt": str(path),
                }

            a = create(
                "base",
                3,
                b"data 123 elapsed_ns=111\ntopology_certify_structural_site X\ntail\n",
            )
            b = create("ok", 0, b"data 123 elapsed_ns=1\ntail\n")
            self.assertEqual(compare_evidence(a, b, True), "")
            self.assertNotEqual(compare_evidence(a, b, False), "")
            c = create("mut", 0, b"data 124 elapsed_ns=1\ntail\n")
            self.assertEqual(compare_evidence(a, c, True), "body")
            d = create("bad", 2, b"data 123 elapsed_ns=1\ntail\n")
            self.assertEqual(compare_evidence(a, d, True), "nonempty_omission")


if __name__ == "__main__":
    unittest.main()
