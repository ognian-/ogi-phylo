"""Small independent checks for receipt parsing and the held retry policy."""

import unittest
from io import BytesIO
from pathlib import Path
from unittest.mock import patch

from futures_hold_retry import (
    CAP,
    MAX_RETRY,
    admit_replay,
    billing,
    fields,
    retry,
    script,
)
from futures_hold_retry_audit import validate
from futures_hold_retry_project import project
from futures_hold_retry_report import summarize

PROOF = {"lower_bound": "22", "upper_bound": "23"}
VERIFY = (
    "load S\nload W\n"
    "topology_verify S status=verified stop=none accepted=1 code=0 work=12 "
    "lower_available=1 upper_available=1 lower_bound=22 upper_bound=23\n"
)
SCRIPT = 'load(S,"source.pb");\nload(W,"witness.pb");\ntopology_verify(S,W,"proof.txt",8,128);\n'


def result(ok, work=12):
    return {
        "verified": int(ok),
        "header": 3,
        "work": work,
        "attempts": 1,
        "bound": 22 if ok else 0,
        "proof": "proof.txt" if ok else "",
    }


class HoldTests(unittest.TestCase):
    @staticmethod
    def candidate():
        claim = {
            "proof_version": "2",
            "incumbent": "witness",
            "lower_phase": "cheap",
            "refinement_rows": "0",
            "structural_lower": "12",
            "structural_intrinsic": "9",
            "weighted_lower": "10",
            "lower_bound": "15",
            "upper_bound": "20",
        }
        header = (
            "topology_certify S "
            + " ".join(f"{k}={v}" for k, v in claim.items())
            + "\n"
        ).encode()
        raw = (
            header
            + b"topology_certify_pair S ordinal=0\n"
            + b"topology_certify_structural_block S lower=2\n"
            + b"topology_certify_weight_row S ordinal=0\n"
            + b"topology_certify_reprice S ordinal=0\ntopology_certify_end S work=15\n"
        )
        return raw, header, claim

    def test_exact_retention(self):
        raw, header, claim = self.candidate()
        smaller, _ = project(BytesIO(raw), len(header), claim)
        original, _, removed = validate(raw, smaller)
        self.assertEqual(original, claim)
        self.assertEqual(removed, 3)

    def test_ineligible_evidence(self):
        raw, header, claim = self.candidate()
        for change in [
            {"lower_bound": "12"},
            {"proof_version": "5"},
            {"refinement_rows": "1"},
        ]:
            with self.assertRaises(ValueError):
                project(BytesIO(raw), len(header), {**claim, **change})

    def test_modified_claim_or_row(self):
        raw, header, claim = self.candidate()
        smaller, _ = project(BytesIO(raw), len(header), claim)
        for old, new in [
            (b"lower_bound=15", b"lower_bound=16"),
            (b"ordinal=0", b"ordinal=1"),
        ]:
            with self.assertRaises(ValueError):
                validate(raw, smaller.replace(old, new))

    def test_isolated_result(self):
        self.assertEqual(admit_replay(VERIFY, PROOF, 12), (12, 22, "verified", "none"))
        with self.assertRaises(ValueError):
            admit_replay(VERIFY + VERIFY, PROOF, 12)

    def test_unverified_header_never_counts(self):
        unresolved = VERIFY.replace("status=verified", "status=unresolved")
        self.assertEqual(admit_replay(unresolved, PROOF, 12)[1], 0)

    def test_tampering(self):
        with self.assertRaises(ValueError):
            admit_replay(VERIFY, {**PROOF, "lower_bound": "21"}, 12)
        with self.assertRaises(ValueError):
            admit_replay(
                VERIFY.replace("upper_available=1", "upper_available=0"), PROOF, 12
            )
        with self.assertRaises(ValueError):
            fields("topology_verify S work=1 work=2", "topology_verify")

    def test_verifier_overrun(self):
        with self.assertRaises(ValueError):
            admit_replay(VERIFY, PROOF, 11)

    def test_grant_substitution(self):
        self.assertEqual(script(SCRIPT, 17), SCRIPT.replace("8,128", "17,128"))
        for grant in [0, MAX_RETRY + 1]:
            with self.assertRaises(ValueError):
                script(SCRIPT, grant)
        with self.assertRaises(ValueError):
            script(SCRIPT + SCRIPT, 8)

    def test_conditional_replay(self):
        event = {2: {"verified": False, "dir": "a"}}
        args = ("small", None, Path("x"), Path("y"), event, {}, 20, CAP - 32, 0, False)
        with (
            patch("futures_hold_retry.inspect_header", return_value=(12, PROOF)),
            patch(
                "futures_hold_retry.verify_candidate", return_value=result(True)
            ) as call,
        ):
            retry(*args)
            self.assertEqual(call.call_args.args[4], 20)

    def test_weak_claim(self):
        event = {2: {"verified": False, "dir": "a"}}
        with (
            patch("futures_hold_retry.inspect_header", return_value=(12, PROOF)),
            patch("futures_hold_retry.verify_candidate") as call,
        ):
            small = retry(
                "small", None, Path("x"), Path("y"), event, {}, 22, 15, 0, False
            )
            call.assert_not_called()
            self.assertEqual((small["header"], small["attempts"]), (12, 0))

    def test_billing_failed_gate(self):
        a, b = result(False), result(True, 19)
        gated = billing("gate", a, b)
        self.assertEqual(
            (gated["extra"], gated["candidate"], gated["attempts"]), (18, 0, 1)
        )
        self.assertEqual(billing("full", a, b)["extra"], 37)
        self.assertEqual(billing("full", a, b)["candidate"], 22)

    def test_billing_passing_gate(self):
        a, b = result(True), result(False, 19)
        self.assertEqual(billing("gate", a, b), billing("full", a, b))
        self.assertEqual(billing("gate", a, b)["candidate"], 22)
        self.assertEqual(billing("small", a, b)["extra"], 15)
        self.assertEqual(billing("baseline", a, b)["extra"], 0)

    def test_matched_lost_opportunity(self):
        from futures_hold_retry_report import NUMBERS

        base = dict.fromkeys(NUMBERS, 0)
        sample = {
            "a": {
                "baseline": base,
                "small": base,
                "gate": base,
                "full": {**base, "revised": 1, "extra": 3},
            }
        }
        summary = {row["method"]: row for row in summarize("base", "0100", sample, 1)}
        gate = summary["gate"]
        self.assertEqual(
            (gate["misses"], gate["lost_lo"], gate["saved_hi"], gate["preserved"]),
            (1, 1, 3, 0),
        )


if __name__ == "__main__":
    unittest.main()
