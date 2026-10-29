#!/usr/bin/env python3
"""Bounded multi-class default ROOT-response cache and owned D1 controls."""
import argparse
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

from test_larch3_extract_cli import LIMITS
from test_larch3_rs_joint_cli import prefix, root_passes, assert_default_response_cache
from test_larch3_rs_joint_profiles_cli import encoded, objective, oracle

LEFT = ((("a", "b"), "c"), (("a", "c"), "b"))
RIGHT = ((("d", "e"), "f"), (("d", "f"), "e"))


def multiclass():
    reference = "ACAGTCT"
    columns = ((1, 2, 1, 2, 1, 2), (2, 1, 2, 1, 2, 1), (2, 2, 1, 1, 1, 1),
               (1, 2, 2, 1, 1, 1), (1, 2, 1, 2, 1, 2),
               (2, 1, 2, 1, 2, 1), (1, 2, 1, 2, 1, 2))
    return reference, [[column[leaf] for column in columns] for leaf in range(6)]


class RsJointCacheCli(unittest.TestCase):
    def invoke(self, script, flags=()):
        return subprocess.run([str(OPTIONS.larch3), *LIMITS, *flags], input=script,
                              text=True, capture_output=True, timeout=30)

    @staticmethod
    def rows(actual, tag):
        return [dict(word.split("=", 1) for word in line.split() if "=" in word)
                for line in actual.stdout.splitlines() if line.startswith(tag)]

    def successful_and_retired(self, actual):
        self.assertEqual((actual.returncode, actual.stderr), (0, ""), actual.stdout)
        self.assertEqual(tuple(self.rows(actual, "objects ")[-1][key]
                               for key in ("graphs", "folds", "private_owned_bytes", "private_reserved_bytes")),
                         ("0", "0", "0", "0"))

    def test_multiclass_full_prefix_reuse_and_source_retired_fresh_checkpoint(self):
        reference, masks = multiclass()
        expected = oracle(LEFT, RIGHT, reference, masks)
        self.assertEqual(expected["raw_scores"], [(21, 3), (16, 3), (20, 6), (17, 3)])
        self.assertEqual(tuple(expected[key] for key in ("classes", "raw", "retained", "ordinal", "total", "ua")),
                         (5, 4, 4, 1, 16, 3))
        with tempfile.TemporaryDirectory(prefix="ogi-response-cache-cli-") as temporary:
            root = Path(temporary); a, b = root / "a.pb", root / "b.pb"
            a.write_bytes(encoded((LEFT[0], RIGHT[0]), reference, masks))
            b.write_bytes(encoded((LEFT[1], RIGHT[1]), reference, masks))
            for tile in (2, 3):
                with self.subTest(tile=tile):
                    output = root / f"winner-{tile}.pb"; flags = ("--tile-sites", str(tile))
                    actual = self.invoke(prefix(a, b) + 'rs_envelopes(grammar);rs_optimize(winner,grammar);'
                        f'rs_envelopes(grammar);rs_drop(grammar);rs_score(winner);rs_checkpoint(winner,"{output}");rs_drop(winner);objects;', flags)
                    self.successful_and_retired(actual)
                    rows = self.rows(actual, "rs_optimize "); self.assertEqual(len(rows), 1)
                    row = rows[0]
                    self.assertEqual(tuple(row[key] for key in ("status", "completed", "verified", "published", "scoped_optimal")),
                                     ("complete", "1", "1", "1", "1"))
                    self.assertEqual(tuple(int(row[key]) for key in ("total", "ua", "selected_derivation", "classes", "sites", "derivations", "retained_derivations")),
                                     (16, 3, 1, 5, 7, 4, 4))
                    self.assertEqual(int(row["derivations_scored"]) + int(row["derivations_pruned"]), 4)
                    self.assertEqual(int(row["class_derivation_cells"]), 5 * int(row["derivations_scored"]) + int(row["candidate_rejected_class_cells"]))
                    self.assertEqual(int(row["bound_class_cells"]) + int(row["bound_skipped_classes"]), 5 * int(row["bound_passes"]))
                    self.assertEqual((row["response_forms"], row["response_capacity_cells"], row["response_capacity_bytes"]),
                                     ("4", "20", "384"))
                    self.assertEqual(row["query_current_bytes"], "0")
                    assert_default_response_cache(self, row, root_passes(row), occurrences=4)
                    self.assertGreater(int(row["response_hit_tiles"]), 0)
                    self.assertEqual([int(r["relaxed_total"]) for r in self.rows(actual, "rs_envelopes ")], [expected["relaxed"]] * 2)
                    self.assertEqual([(r["total"], r["ua"]) for r in self.rows(actual, "rs_score ")], [("16", "3")])
                    checkpoint = self.rows(actual, "rs_checkpoint ")[0]
                    self.assertEqual(tuple(checkpoint[key] for key in ("completed", "verified", "published", "total", "ua")),
                                     ("1", "1", "1", "16", "3"))
                    fresh = self.invoke(f'load(raw,"{output}");rs_fold(restored,raw);drop(raw);'
                        'rs_optimize(copy,restored);rs_drop(restored);rs_score(copy);rs_drop(copy);objects;', flags)
                    self.successful_and_retired(fresh)
                    restored = self.rows(fresh, "rs_optimize ")[0]
                    self.assertEqual((restored["derivations"], restored["total"], restored["ua"]), ("1", "16", "3"))
                    assert_default_response_cache(self, restored, root_passes(restored))
                    self.assertEqual([(r["total"], r["ua"]) for r in self.rows(fresh, "rs_score ")], [("16", "3")])
                    self.assertEqual(list(root.glob(output.name + ".tmp.*")), [])

    def test_fixed_and_single_leaf_D1_do_not_allocate_response_cache(self):
        reference, masks = multiclass()
        fixed = (LEFT[0], RIGHT[0])
        controls = ((fixed, reference, masks, objective(fixed, reference, masks)),
                    ("a", "ACG", [[1, 2, 4]], (0, 0)))
        with tempfile.TemporaryDirectory(prefix="ogi-response-cache-D1-") as temporary:
            path = Path(temporary) / "fixed.pb"
            for tree, reference, masks, expected in controls:
                with self.subTest(single_leaf=isinstance(tree, str)):
                    path.write_bytes(encoded(tree, reference, masks))
                    actual = self.invoke(f'load(raw,"{path}");rs_fold(fixed,raw);drop(raw);'
                        'rs_optimize(winner,fixed);rs_drop(fixed);rs_score(winner);rs_drop(winner);objects;',
                        ("--tile-sites", "2"))
                    self.successful_and_retired(actual)
                    row = self.rows(actual, "rs_optimize ")[0]
                    self.assertEqual(tuple(row[key] for key in ("derivations", "retained_derivations", "derivations_scored", "branched", "batches")),
                                     ("1", "1", "1", "0", "1"))
                    self.assertEqual((int(row["total"]), int(row["ua"])), expected)
                    assert_default_response_cache(self, row, root_passes(row))
                    self.assertEqual([(int(r["total"]), int(r["ua"])) for r in self.rows(actual, "rs_score ")], [expected])


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
