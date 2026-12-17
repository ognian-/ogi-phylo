"""Cross-check triple replacement, exact pricing and the physical receipt comparison."""

import unittest
from fractions import Fraction
from itertools import product
from pathlib import Path
from tempfile import TemporaryDirectory

from turns_credit import pair_value
from turns_final import content
from turns_ledger import charge


class ReleaseTests(unittest.TestCase):
    def test_fractional_match(self):
        feasible = [
            (a, b, c)
            for a, b, c in product(range(5), repeat=3)
            if max(a + b, a + c, b + c) <= 4
        ]
        for ranks in product(range(6), repeat=3):
            optimum = max(
                Fraction(sum(u * v for u, v in zip(weights, ranks, strict=True)), 4)
                for weights in feasible
            )
            self.assertEqual(optimum, pair_value(ranks))

    def test_boundary(self):
        row = {
            "hybrid_numerator": "627",
            "hybrid_denominator": "1",
            "hybrid_extra_numerator": "1",
            "hybrid_extra_denominator": str(10**18),
        }
        self.assertGreater(charge(row), 627)
        self.assertEqual(float(charge(row)), 627.0)

    def test_clock_fields_only(self):
        with TemporaryDirectory() as tmp:
            receipt = Path(tmp) / "proof.txt"
            line = (
                "lower_bound=627 first_floor_ns=97 elapsed_ns=8 millis_limit=4 work=321"
            )
            receipt.write_text(line)
            base = content(receipt)
            receipt.write_text(line.replace("=97", "=572"))
            self.assertEqual(content(receipt), base)
            for old, new in (("627", "628"), ("321", "322")):
                receipt.write_text(line.replace(old, new))
                self.assertNotEqual(content(receipt), base)
