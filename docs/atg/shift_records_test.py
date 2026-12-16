"""Small deterministic regressions for projection pricing and record accounting."""

import random
import subprocess
import tempfile
import unittest
from fractions import Fraction
from itertools import combinations
from pathlib import Path

import construct_counter_ceiling as prices
import construct_records_bank as banks
import numpy as np
from scipy.sparse import csr_matrix
from shift_points import wire
from shift_records import tab
from shift_records_cells import generator, masks, panel
from shift_records_grade import choose, reconstruct, selected


class ProjectionTest(unittest.TestCase):
    def test_cube_uses_reference(self):
        observations = [
            {j + 1: 2 for j in range(3) if rank & (1 << j)} for rank in range(1, 8)
        ]
        k, rhs = panel(masks(observations), len(observations), (1, 2, 3))
        self.assertEqual((len(k[1][0]), rhs), (7, 4))
        blob = wire({k: (dict(k[1][1]), rhs)}, 3)
        cache = {}
        self.assertEqual(reconstruct(blob, observations, [1] * 3, cache), [(k, 4)])
        with self.assertRaises(ValueError):
            reconstruct(
                blob.replace(b"Q 7 3 4", b"Q 7 3 3"), observations, [1] * 3, cache
            )

    def test_price_oracle_including_word_boundary(self):
        rng = random.Random(45999)
        with tempfile.TemporaryDirectory() as work:
            lib = Path(work) / "test.so"
            source = Path(__file__).with_name("shift_records_cells.cpp")
            subprocess.run(
                ["c++", "-std=c++20", "-fPIC", "-shared", str(source), "-o", str(lib)],
                check=True,
            )
            for leaves in (8, 64, 67):
                columns = {i: rng.getrandbits(leaves) for i in range(1, 13)}
                candidates = generator(lib, columns, leaves)
                prices = np.array([rng.randrange(10) / 8 for _ in columns])
                offers = candidates(prices)
                for key, debit in offers.items():
                    self.assertEqual(debit, panel(columns, leaves, key)[1])
                for width in (2, 3):

                    def gap(key, rhs, prices=prices):
                        return rhs - sum(prices[i - 1] for i in key)

                    expected = {}
                    for key in combinations(columns, width):
                        debit = panel(columns, leaves, key)[1]
                        if debit >= width - 1:
                            expected[key] = debit
                    for i in columns:

                        def maximum(pool, i=i, width=width):
                            return max(
                                [0]
                                + [
                                    gap(k, d)
                                    for k, d in pool.items()
                                    if i in k and len(k) == width
                                ]
                            )

                        self.assertEqual(maximum(expected), maximum(offers))

    def test_uncovered_then_equality(self):
        entries = {
            0: ({0, 1}, set()),
            1: ({1}, set()),
            2: (set(), {0}),
            3: ({2}, set()),
        }
        self.assertEqual(choose(entries, "combined", 3, 3), [0, 2, 3])
        self.assertEqual(choose(entries, "violating", 3, 3), [0, 1, 3])
        self.assertEqual(choose(entries, "all", 3, 3), [0, 1, 2])

    def test_equivalent_rows_share_one_slot(self):
        terms = ((1, 1), (2, 1))
        pool = [(("q", ((0, 1, 2, t), terms)), 1) for t in (3, 4)]
        v = {
            "proj_limit": 1,
            "proj_read": 2,
            "proj_unique": 1,
            "proj_violating": 1,
            "proj_tight": 0,
            "proj_kept": 1,
            "proj_kept_tight": 0,
            "proj_covered": 1,
            "proj_mask": 1,
        }
        points = np.array([[0, 0], [1, 0]])
        self.assertEqual(selected(pool, set(), points, "all", v, 1), pool[:1])
        with self.assertRaises(ValueError):
            selected(pool, {(terms, 1)}, points, "all", v, 1)

    def test_negative_occurrence_charge(self):
        matrix = csr_matrix([[1, 1, -1], [0, 0, 1]], dtype=np.int64)
        bank = banks.Bank(2, 7, matrix, np.array([1, 1]), {})
        self.assertEqual(prices.validate(bank, 2, [[0, 3], [1, 1], [2, 2]]), 9)
        with self.assertRaises(ValueError):
            prices.validate(bank, 2, [[0, 2], [1, 1], [2, 2]])

    def test_study_targets(self):
        path = Path(__file__).with_name("shift_records.tsv")
        study = tab(path.read_bytes())
        self.assertEqual(len(study), 35)
        self.assertTrue(all(r["lp"] == r["cover"] for r in study))
        d3 = next(r for r in study if r["case"] == "d3" and r["mode"] == "base")
        self.assertEqual(Fraction(d3["lp"]), Fraction(249835272, 31489))
        self.assertEqual(
            (d3["prior"], d3["lower"], d3["history"]), ("7934", "7935", "7935")
        )
        self.assertLess(Fraction(d3["native_pack"]), Fraction(d3["lp"]))
        intervals = tab(path.with_name("shift_records_intervals.tsv").read_bytes())
        prior = tab(path.with_name("construct_records_intervals.tsv").read_bytes())
        self.assertEqual(len(intervals), 10)
        for old, new in zip(prior, intervals, strict=True):
            for field in ("case", "upper", "lower", "gap", "tree_owner", "lower_owner"):
                self.assertEqual(old[field], new[field])


if __name__ == "__main__":
    unittest.main()
