"""Small tests of the opt-in fixed-exterior replacement producer."""

import sys
import unittest
from pathlib import Path
from random import Random
from runpy import run_path
from time import monotonic
from types import SimpleNamespace

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from tools.larch3_shared import adaptive_pairs as paid
from tools.larch3_shared import repair


def meter(work=100_000_000):
    return paid.Meter(work, monotonic() + 30, 2 << 30)


def quartet():
    # A and G inside a mixed cherry, with A and G directly attached outside.
    # A single change is possible after regrouping the two G tips.
    children = {0: (1,), 1: (2, 3, 4), 2: (5, 6), 3: (), 4: (), 5: (), 6: ()}
    return SimpleNamespace(
        children=children,
        order=tuple(children),
        total=2,
        meter=meter(),
        ua=0,
        root=1,
        parent={c: p for p, kids in children.items() for c in kids},
        reference=(1,),
        site_profiles={3: (0, {}), 4: (0, {0: 4}), 5: (0, {}), 6: (0, {0: 4})},
    )


def sankoff(shape, masks, outside):
    def visit(branch):
        if type(branch) is int:
            return [0 if s & masks[branch] else 1000 for s in paid.BASES]
        vectors = [visit(k) for k in branch]
        return [sum(min(v[i], 1 + min(v)) for v in vectors) for i in range(4)]

    return min(d + int(not s & outside) for s, d in zip(paid.BASES, visit(shape)))


class Repairs(unittest.TestCase):
    def test_isolated_row_before_empty_pair(self):
        unchanged, levels, stop = paid.search(quartet(), True, 2)
        self.assertIsNone(unchanged)
        self.assertEqual(stop, "completed_declared_menu")
        self.assertNotIn("repair_scopes", levels[0])
        best, levels, stop = paid.search(
            quartet(), True, 2, repair_policy=repair.RepairPolicy()
        )
        self.assertEqual(stop, "found_strict_local_quote")
        self.assertEqual(best["original_deltas"], {1: -1})
        self.assertEqual(levels[0]["eligible"], 0)
        self.assertEqual(levels[0]["repair_scopes"], 1)
        self.assertGreater(levels[0]["repair_duplicates"], 0)

    def test_tiny_exact_still_takes_precedence(self):
        best, levels, _ = paid.search(
            quartet(), True, 3, repair_policy=repair.RepairPolicy()
        )
        self.assertEqual(best["method"], "all_active_originals")
        self.assertEqual(levels[0]["repair_scopes"], 0)

    def test_budget_and_scope(self):
        best, levels, stop = paid.search(
            quartet(), True, 2, repair_policy=repair.RepairPolicy(work_limit=1)
        )
        self.assertIsNone(best)
        self.assertEqual(stop, "incomplete_replacement_search")
        self.assertEqual(levels[0]["repair_open"], 1)
        self.assertEqual(levels[0]["repair_status"], "incomplete")
        with self.assertRaises(ValueError):
            paid.search(
                quartet(), True, None, repair_policy=repair.RepairPolicy(wide=True)
            )
        with self.assertRaises(ValueError):
            repair.RepairPolicy(chains=True)
        budget = repair.Budget(meter(), repair.RepairPolicy(max_expansions=1))
        with self.assertRaises(repair.Cap):
            repair.domains((1, 2, 3, 3), 1, budget)

    def test_strict_archive_counts_omitted_winners(self):
        policy = repair.RepairPolicy(archive_limit=1)
        level = {"repair_wins": [], "repair_strict": 0, "archive_truncated": False}
        paid.archive(level, "repair", {"carrier": 1}, policy)
        paid.archive(level, "repair", {"carrier": 2}, policy)
        self.assertEqual(level["repair_wins"], [{"carrier": 1}])
        self.assertEqual(level["repair_strict"], 2)
        self.assertTrue(level["archive_truncated"])

    def test_two_distant_inside_costs_join_at_common_parent(self):
        paths = run_path(
            str(
                Path(__file__).resolve().parents[2]
                / "docs"
                / "atg"
                / "optimizer-paths.py"
            )
        )
        children = {
            0: (1,),
            1: (2, 3),
            2: (4, 5),
            3: (6, 7),
            4: (8, 9),
            5: (),
            6: (10, 11),
            7: (),
            8: (),
            9: (),
            10: (),
            11: (),
        }
        tree = SimpleNamespace(
            children=children,
            order=tuple(children),
            total=2,
            meter=meter(),
            ua=0,
            root=1,
            parent={c: p for p, kids in children.items() for c in kids},
            reference=(1,),
            site_profiles={
                n: (0, {0: 2} if n in (9, 11) else {})
                for n, kids in children.items()
                if not kids
            },
        )
        profiles = paid.Profiles(tree)
        self.assertEqual(paths["apertures"](tree, profiles, 5, 3, 4), {})
        self.assertEqual(
            paths["apertures"](tree, profiles, 6, 3, 4), {(1, (2, 4, 3, 6)): {0}}
        )
        result = {"depths": []}
        paths["search"](
            tree,
            SimpleNamespace(
                width=6, minimum=3, limit=4, debit=5, work=1_000_000, loss_rows=1
            ),
            result,
        )
        self.assertEqual(
            result["depths"][0]["repair_wins"][0]["original_deltas"], {1: -1}
        )

    def test_wide_suppresses_previously_eligible_scopes(self):
        best, levels, _ = paid.search(
            quartet(), True, 3, repair_policy=repair.RepairPolicy(wide=True)
        )
        self.assertIsNone(best)
        self.assertEqual(levels[0]["wide_selected"], 0)
        self.assertEqual(levels[0]["all_original_scopes_started"], 0)

    def test_interval_membership_and_refinement_against_independent_binary_oracle(self):
        rng = Random(4002)
        budget = repair.Budget(meter(), repair.RepairPolicy())
        layouts = paid.binary_layouts(meter())
        for n in range(3, 6):
            bank = [
                (shape, repair.clades(shape)[0]) for shape in layouts(tuple(range(n)))
            ]
            for _ in range(30):
                masks = tuple(rng.randrange(1, 16) for i in range(n))
                outside = rng.randrange(1, 16)
                interval = repair.domains(masks, outside, budget)
                family = rng.choice(bank)[1]
                keep = {
                    x for x in family if x.bit_count() in (1, n) or rng.randrange(2)
                }
                branches = repair.skeleton(keep, budget)
                lower, states = repair.refinement(branches, masks, outside, budget)
                resolved = repair.resolve(keep, branches, states, outside, budget)
                self.assertTrue(keep <= repair.clades(resolved)[0])
                self.assertEqual(lower, sankoff(resolved, masks, outside))
                best = 1000
                for shape, clades in bank:
                    score = sankoff(shape, masks, outside)
                    self.assertEqual(score == 1, bool(interval & clades))
                    if keep <= clades:
                        best = min(best, score)
                self.assertEqual(lower, best)


if __name__ == "__main__":
    unittest.main()
