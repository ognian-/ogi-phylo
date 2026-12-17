"""Independent arithmetic, ordinal rebasing and guarded review checks."""

import unittest
from unittest.mock import patch

from horizons_audit import projection_paths, separates
from horizons_guard_grade import veto
from horizons_issue import extend
from horizons_value_fit import Mark


class Independent(unittest.TestCase):
    def cut(self, terms):
        observations = [
            {j + 1: "C" for j in range(3) if i & (1 << j)} for i in range(8)
        ]
        return projection_paths(
            observations,
            "AAA",
            [({1: 1, 2: 1}, 1)],
            [{"kind": 0, "denominator": 1}],
            terms,
            3,
        )

    def test_mask_price(self):
        paths = [(2, 5), (4, 6), (5, 7), (6, 8)]
        self.assertEqual(self.cut([(0, 0), *paths]), ({1: 3, 2: 3, 3: 1}, 6))
        terms = [(1, 1), (1, 2), *paths]
        self.assertEqual(self.cut([*terms, (0, 5), (0, 3)]), ({1: 2, 2: 2, 3: 1}, 3))
        for masks in [[(0, 1), (0, 3)], [(0, 1)], [(1, 1), (0, 3)]]:
            with self.assertRaises(ValueError):
                self.cut([*terms, *masks])
        with self.assertRaises(ValueError):
            self.cut([*terms[:-1], (4, 8)])

    def test_chain_switches_separating_site(self):
        # Site 1 proves 2--3 avoids 0--1. Site 2 proves 3--4 does too.
        groups = {1: [3, 12], 2: [3, 24]}
        letters = {1: "AACCA", 2: "AAACC"}
        self.assertTrue(separates(groups, letters, (0, 1), (2, 4)))
        del groups[1]
        self.assertFalse(separates(groups, letters, (0, 1), (2, 4)))

    def test_insert(self):
        tag = "topology_certify_hybrid S ordinal="
        prior = (
            f"version=6 hybrid_rows=3 end\n{tag}0 kind=a x\n"
            f"{tag}1 kind=g x\n{tag}2 kind=leaf terms=0:1,1:5\n"
        )
        row = f"{tag}1 kind=p x\n"
        actual = extend(prior, [row])
        self.assertIn(f"{row}{tag}2 kind=g x\n{tag}3 kind=leaf terms=0:1,2:5", actual)
        self.assertIn("hybrid_rows=4 ", actual)
        with self.assertRaises(ValueError):
            extend(prior, [row.replace("1 kind", "2 kind")])

    def test_veto_compares_to_published_chart(self):
        mark = Mark("010", 10, 1, (12, 12), ((1, 2), (1, 2)), ("a", "b"), "w", "s")
        with (
            patch("horizons_guard_grade.cohort.inputs"),
            patch("horizons_guard_grade.packed"),
            patch("horizons_guard_grade.snapshot", return_value=(None, None, 12)),
            patch("horizons_guard_grade.path") as step,
        ):
            step.side_effect = [(12, 10), (12, 11), (12, 10), (12, 9)]
            self.assertEqual(veto(mark, "test-001", False), (False, 10))
            self.assertEqual(veto(mark, "test-001", False), (True, 9))
