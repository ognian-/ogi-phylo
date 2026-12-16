"""Regression cases for conflict evidence and historical attribution."""

import tempfile
import unittest
from fractions import Fraction
from pathlib import Path

from next_records import parse
from next_records_ablate import terms
from next_records_grade import support
from next_records_triangles import prices


class Checks(unittest.TestCase):
    def parse(self, suffix, published=False):
        fixed = "widen width=16 group_limit=24000 rounds=5 work=10 intake_work=1 discovery_work=9 replay_work=0 write_work=0 peak_bytes=123 "
        return parse((fixed + suffix).encode(), "record", {"lower": 25}, published)

    def test_limit_has_no_new_evidence(self):
        row = self.parse("status=unresolved stop=work_limit published=0")
        self.assertEqual(row["prior"], row["lower"])
        with self.assertRaises(ValueError):
            self.parse("status=unresolved stop=deadline published=0 lower=26")

    def test_reject_unsafe_claims(self):
        for suffix, published in [
            ("prior=25 lower=26 published=0", False),
            ("prior=26 lower=26 published=1", True),
            ("prior=25 lower=24 published=1", True),
            ("prior=25 lower=26 published=1", False),
            ("prior=25 lower=25 published=0 work=12", False),
        ]:
            with self.assertRaises(ValueError):
                self.parse("status=verified stop=none " + suffix, published)

    def test_strict_conflict_publication(self):
        fixed = "status=verified stop=none prior=25 "
        self.parse(fixed + "lower=25 best_lower=25 published=0")
        self.parse(fixed + "lower=26 best_lower=26 published=1", True)
        with self.assertRaises(ValueError):
            self.parse(fixed + "lower=25 best_lower=25 published=1", True)
        with self.assertRaises(ValueError):
            self.parse(fixed + "lower=25 best_lower=26 published=0")

    def test_triangle(self):
        with tempfile.TemporaryDirectory() as work:
            proof = Path(work) / "proof"
            rows = [
                f"ordinal={i} kind=q index=4 n=0 d=1 terms=0:0,0:1,0:2,0:3,{x}:1,{y}:1"
                for i, (x, y) in enumerate([(10, 11), (10, 12), (11, 12)])
            ]
            rows.append("ordinal=3 kind=g index=2 n=1 d=1 terms=0:1,1:1,2:1")
            proof.write_text("".join(f"topology_certify_hybrid S {r}\n" for r in rows))
            lines = proof.read_text().splitlines()
            self.assertEqual(prices(lines, {0: 1, 1: 1, 2: 1}), (0, 1, 1))
            self.assertEqual(terms(lines, False), [])
            payments = terms(lines, True)
            self.assertEqual(len(payments), 3)
            self.assertTrue(
                all(Fraction(n, d) == Fraction(1, 2) for _, _, n, d in payments)
            )
            with self.assertRaises(ValueError):
                prices(lines, {0: 1, 1: 1, 2: 2})
            a, t = support(proof)
            self.assertEqual(len(a), 3)
            self.assertEqual(t, {frozenset([10, 11, 12])})
            proof.write_text(proof.read_text().replace("11:1,12:1", "11:1,13:1"))
            self.assertEqual(support(proof)[1], set())


if __name__ == "__main__":
    unittest.main()
