"""Small deterministic tests for receipts, publication cutoffs and policy identity."""

import json
import unittest
from pathlib import Path
from tempfile import TemporaryDirectory
from unittest.mock import patch

from alternatives_rights import digest
from alternatives_rights_dual_grade import frontier
from alternatives_rights_grade import intervals, last, publications
from alternatives_rights_price import MODES, allocate, read_quote, validate_owner
from alternatives_rights_race import decide
from bundles_paired_live import METER


class RightsTests(unittest.TestCase):
    def test_bad_quote_fails_closed(self):
        with TemporaryDirectory() as d:
            p = Path(d) / "report"
            for bad in ("status=truncated", "status=complete status=complete"):
                p.write_text("alternative_nni " + bad)
                with self.assertRaises(ValueError):
                    read_quote(p)

    def test_prefix_identity(self):
        with TemporaryDirectory() as d:
            folder = Path(d)
            row = {"snapshot": d}
            for key, name in (
                ("commit", "COMMIT.txt"),
                ("sha256", "witness.pb"),
                ("pin", "source.pb"),
            ):
                path = folder / name
                path.write_bytes(b"input")
                row[key] = digest(path)
            validate_owner(row)
            path.write_bytes(b"changed")
            with self.assertRaises(ValueError):
                validate_owner(row)

    def test_only_identical_strict_donors_share_a_paid_branch(self):
        with TemporaryDirectory() as d:
            p, q = Path(d) / "a", Path(d) / "b"
            p.write_bytes(b"a")
            q.write_bytes(b"b")
            native = {}
            for i, m in enumerate(MODES):
                file = q if m == "random2" else p
                native["c", m] = {
                    "donor": str(file),
                    "best": 11 if m == "all4" else 10,
                    "sha256": digest(file),
                    "cpu_s": 0.1,
                    "work": 100 + i,
                }
            other = {
                "c": {
                    "method": "spectral",
                    "input": 11,
                    "donor": "",
                    "sha256": "",
                    "price": 11,
                    "cpu_ns": 500,
                    "work": 8,
                }
            }
            with patch(
                "alternatives_rights_price.snapshot", return_value=(None, None, 10)
            ):
                rows = allocate({"case": "c", "admission": 11}, native, other)
            policies = {r["method"]: r for r in rows}
            self.assertEqual(policies["random2"]["branch"], "random2")
            self.assertEqual(policies["ranked2"]["branch"], "incumbent")
            self.assertEqual(policies["all4"]["branch"], "none")
            self.assertEqual(policies["spectral"]["branch"], "none")
            self.assertEqual(policies["ranked2"]["producer_work"], 101)
            self.assertEqual(policies["spectral"]["proxy"], 8)

    def test_proof_published_after_its_own_payment(self):
        with TemporaryDirectory() as d:
            folder = Path(d)
            run = folder / "run"
            run.mkdir()
            check = folder / "check.stdout"
            evidence = {"dir": "p", "snapshot": "a", "lower_bound": 4}
            check.write_text(json.dumps({"evidence": [evidence]}))
            events = [
                {
                    "event": "commit",
                    "snapshot": "a",
                    "total": 7,
                    "jobs": 0,
                    **dict.fromkeys(METER, 0),
                    "chart_work": 21,
                },
                {
                    **evidence,
                    "event": "proof",
                    "verified": True,
                    "guide_work": 0,
                    "work": 3,
                    "proof_allowance": 3,
                    "verify_allowance": 4,
                    "verify_work": 4,
                },
            ]
            (run / "LEDGER.jsonl").write_text(
                "".join(json.dumps(e) + "\n" for e in events)
            )
            (run / "RESULT.json").write_text(
                json.dumps(
                    {
                        "profile_work": 1,
                        "fresh_proof_work": 3,
                        "fresh_verify_work": 4,
                        "price_work": 0,
                        "lower_bound": 4,
                    }
                )
            )
            with patch("alternatives_rights_grade.intake", return_value=1):
                pts = publications(folder, digest(check), 29)
                with self.assertRaises(ValueError):
                    publications(folder, digest(check), 28)
            self.assertIsNone(last(pts, 21))
            self.assertEqual(last(pts, 22)["score"], 7)
            self.assertEqual(last(pts, 28)["floor"], 0)
            self.assertEqual(last(pts, 29)["floor"], 4)

    def test_race_retains_best_at_ties_and_restarts(self):
        menu = {
            "all4": {"price": 9, "branch": "a"},
            "incumbent": {"price": 10, "branch": "b"},
        }
        two = {("c", "a"): {"score": 7}, ("c", "b"): {"score": 7}}
        self.assertEqual(decide(menu, two, "c"), "all4")
        two["c", "b"]["score"] = 6
        self.assertEqual(decide(menu, two, "c"), "incumbent")
        path = frontier(
            [
                {"score": 7, "floor": 5},
                {"score": 10, "floor": 6},
                {"score": 6, "floor": 6},
            ]
        )
        self.assertEqual([r["score"] for r in path], [7, 7, 6])

    def test_bootstrap_paired_direction(self):
        result = intervals([-2, 0, 1, -1])
        self.assertEqual(
            [result[k] for k in ("difference", "wins", "ties", "losses")], [-2, 2, 1, 1]
        )
        self.assertEqual(result, intervals([-2, 0, 1, -1]))


if __name__ == "__main__":
    unittest.main()
