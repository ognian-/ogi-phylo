"""Small regressions for a frozen action menu and historical job-prefix comparison."""

import unittest
from types import SimpleNamespace
from unittest.mock import patch

import shift_panel
from shift_ordinary_grade import matched
from shift_ordinary_long import settings
from shift_panel_access import rights


class PanelTests(unittest.TestCase):
    def test_registration_rejects_replaced_action_and_extra_rows(self):
        job = {
            "case": "test",
            "candidate_id": "hold",
            "prefix": list(range(4)),
            "actions": [],
        }
        plan = {"jobs": {"test/hold": job}, "seed": shift_panel.SEED, "pins": {}}
        with patch.object(shift_panel, "CASES", ["test"]):
            shift_panel.validate(plan)
            for updates in (
                {"actions": ["bonus.pb"]},
                {"candidate_id": "anchor"},
                {"prefix": [1, 2, 3]},
            ):
                with self.assertRaises(ValueError):
                    shift_panel.validate(
                        {**plan, "jobs": {"test/hold": {**job, **updates}}}
                    )
            with self.assertRaises(ValueError):
                shift_panel.validate({**plan, "jobs": {**plan["jobs"], "other": job}})

    def test_distinct_work_breaks_matching_even_when_score_does_not_change(self):
        def row(index):
            return {
                "case": "d1",
                "job": index,
                "kind": "paid",
                "depth": 1,
                "wide": 0,
                "start": 10,
                "total": 10,
                "complete": 1,
                "stop": "done",
                "offers": 0,
                "work": 100,
                "wall_ns": 500,
            }

        short = [row(1), row(2), row(3)]
        long = [{**r, "wall_ns": 999} for r in short] + [row(4)]
        self.assertEqual(matched(short, long), 3)
        long[1]["work"] = 101
        self.assertEqual(matched(short, long), 1)
        self.assertEqual(matched([], long), 0)

    def test_one_missing_contact_degree(self):
        # A two-slot product (1 + x)^2. The x^2 branch must not
        # contribute to the exact one-contact count.
        slots = {4: [[(0, None), (1, 0)], [(2, None), (3, 1)]]}
        u = SimpleNamespace(
            groups={4: [{0}, {2}]},
            leaves=range(4),
            roots=[4],
            partitions={v: (v,) for v in range(5)},
            cover={0: (0,), 1: (0,), 2: (1,), 3: (1,), 4: (0, 1)},
        )
        menu = SimpleNamespace(
            order=range(5), u=u, slots=slots, tops=[4], contact=[0, 1]
        )
        counts, installed, optional = rights(menu)
        self.assertEqual(counts, {"D": 1, "E": 2, "P": 1})
        self.assertEqual(len(installed), 2)
        self.assertEqual(len(optional), 2)

    def test_long_keeps_the_ordinary_menu(self):
        args = settings()
        self.assertIn("--proof-preflight", args)
        self.assertNotIn("--paths-after", args)
        self.assertNotIn("--construct", args)
        for k, v in (
            ("--rounds", "1"),
            ("--slice-jobs", "13"),
            ("--verify-total-work", "1"),
        ):
            self.assertEqual(args[args.index(k) + 1], v)


if __name__ == "__main__":
    unittest.main()
