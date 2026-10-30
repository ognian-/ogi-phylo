#!/usr/bin/env python3
"""Weighted raw-root tail completion, actual consumption and owned witnesses."""
import argparse
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

from test_larch3_extract_cli import LIMITS
from test_larch3_rs_joint_cli import prefix, root_passes, assert_default_response_cache, COMPLETION_FIELDS
from test_larch3_rs_joint_profiles_cli import encoded, objective, oracle, quartet_data, Q0, Q1, PAIR

LEFT = ((("a", "b"), "c"), ("a", ("b", "c")))
RIGHT = (("d", ("e", "f")), (("d", "e"), "f"))


def strong_data():
    y, x, z = (1, 2, 2, 1, 1, 1), (2, 2, 1, 1, 1, 1), (1, 1, 1, 1, 2, 2)
    columns = (y, y, x, z, (1,) * 6, (1,) * 6)
    return "AAAACG", [[column[leaf] for column in columns] for leaf in range(6)]


def independent_class_bounds(reference, masks):
    columns = [(ref, tuple(row[site] for row in masks)) for site, ref in enumerate(reference)]
    classes = list(dict.fromkeys(columns)); raw, conditioned = [], []
    for ref, column in classes:
        rows = [[mask] for mask in column]; weight = columns.count((ref, column))
        raw.append(weight * min(objective((a, b), ref, rows)[0] for a in LEFT for b in RIGHT))
        conditioned.append(weight * min(objective((LEFT[0], b), ref, rows)[0] for b in RIGHT))
    return raw, conditioned


class RsJointCompletionCli(unittest.TestCase):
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

    def test_strong_multiclass_early_bound_and_source_retired_fresh_checkpoint(self):
        reference, masks = strong_data(); expected = oracle(LEFT, RIGHT, reference, masks)
        self.assertEqual(expected["raw_scores"], [(8, 2), (9, 2), (7, 2), (8, 2)])
        self.assertEqual((expected["classes"], expected["retained"], expected["ordinal"], expected["relaxed"]), (5, 2, 2, 6))
        raw, conditioned = independent_class_bounds(reference, masks)
        self.assertEqual((raw, conditioned), ([2, 1, 1, 1, 1], [4, 1, 1, 1, 1]))
        self.assertEqual(conditioned[0] + sum(raw[1:]), 8)
        with tempfile.TemporaryDirectory(prefix="ogi-bound-completion-cli-") as temporary:
            root = Path(temporary); a, b = root / "a.pb", root / "b.pb"
            a.write_bytes(encoded((LEFT[0], RIGHT[0]), reference, masks))
            b.write_bytes(encoded((LEFT[1], RIGHT[1]), reference, masks))
            for tile, bound_cells, skipped_classes, bound_tiles, skipped_tiles, candidate_tiles, candidate_checks, candidate_skipped in ((1, 11, 4, 11, 4, 5, 4, 0), (2, 12, 3, 7, 2, 3, 2, 0)):
                with self.subTest(tile=tile):
                    output = root / f"winner-{tile}.pb"; flags = ("--tile-sites", str(tile))
                    actual = self.invoke(prefix(a, b) + 'rs_envelopes(grammar);rs_optimize(winner,grammar);'
                        f'rs_envelopes(grammar);rs_drop(grammar);rs_score(winner);rs_checkpoint(winner,"{output}");rs_drop(winner);objects;', flags)
                    self.successful_and_retired(actual)
                    rows = self.rows(actual, "rs_optimize "); self.assertEqual(len(rows), 1); row = rows[0]
                    self.assertEqual(tuple(row[key] for key in ("status", "completed", "verified", "published", "scoped_optimal", "completion_ready")),
                                     ("complete", "1", "1", "1", "1", "1"))
                    trace = {"total": "7", "ua": "2", "selected_derivation": "2", "derivations": "4", "profile_retained_derivations": "4", "retained_derivations": "2", "dominance_removed": "1",
                             "derivations_scored": "2", "derivations_pruned": "0", "prefixes_visited": "3", "prefixes_pruned": "0",
                             "partial_prefixes_pruned": "0", "max_prefix_depth": "1", "bound_passes": "3", "seed_derivations": "1",
                             "seed_derivation": "0", "incumbent_attempts": "2", "incumbents_verified": "2", "incumbent_materialized_nodes": "22",
                             "completion_lower_bound": "6", "completion_classes": "5", "bound_early_completions": "1", "query_current_bytes": "0",
                             "candidate_rejected": "0", "candidate_rejected_class_cells": "0", "candidate_skipped_classes": "0"}
                    self.assertEqual({key: row[key] for key in trace}, trace)
                    self.assertEqual(tuple(int(row[key]) for key in ("bound_class_cells", "bound_skipped_classes", "bound_completion_tiles", "bound_skipped_tiles")),
                                     (bound_cells, skipped_classes, bound_tiles, skipped_tiles))
                    self.assertEqual(int(row["class_derivation_cells"]), 10)
                    self.assertEqual(tuple(int(row[key]) for key in ("candidate_completion_tiles", "candidate_checks", "candidate_skipped_tiles")),
                                     (candidate_tiles, candidate_checks, candidate_skipped))
                    self.assertEqual(int(row["incumbent_topology_copy_bytes"]), 2 * int(row["topology_copy_bytes"]))
                    assert_default_response_cache(self, row, root_passes(row), occurrences=4)
                    self.assertEqual((row["response_forms"], row["response_cached_classes"], row["response_capacity_cells"], row["response_capacity_bytes"]),
                                     ("4", "5", "20", "384"))
                    self.assertEqual(int(row["node_class_cells"]), int(row["reachable_forms"]) * 5)
                    self.assertEqual([int(r["relaxed_total"]) for r in self.rows(actual, "rs_envelopes ")], [6, 6])
                    self.assertEqual([(r["total"], r["ua"]) for r in self.rows(actual, "rs_score ")], [("7", "2")])
                    checkpoint = self.rows(actual, "rs_checkpoint ")[0]
                    self.assertEqual(tuple(checkpoint[key] for key in ("completed", "verified", "published", "total", "ua")),
                                     ("1", "1", "1", "7", "2"))
                    fresh = self.invoke(f'load(raw,"{output}");rs_fold(restored,raw);drop(raw);'
                        'rs_optimize(copy,restored);rs_drop(restored);rs_score(copy);rs_drop(copy);objects;', flags)
                    self.successful_and_retired(fresh); restored = self.rows(fresh, "rs_optimize ")[0]
                    self.assertEqual((restored["derivations"], restored["total"], restored["ua"]), ("1", "7", "2"))
                    assert_default_response_cache(self, restored, root_passes(restored))
                    self.assertEqual([(r["total"], r["ua"]) for r in self.rows(fresh, "rs_score ")], [("7", "2")])
                    self.assertEqual(list(root.glob(output.name + ".tmp.*")), [])

    def test_D1_and_actual_profile_retained_one_bypass_summary(self):
        reference, masks = strong_data()
        weighted_ref, weighted_masks = quartet_data(1, 2)
        with tempfile.TemporaryDirectory(prefix="ogi-completion-bypass-") as temporary:
            root = Path(temporary); a, b = root / "a.pb", root / "b.pb"
            a.write_bytes(encoded((LEFT[0], RIGHT[0]), reference, masks))
            fixed = self.invoke(f'load(raw,"{a}");rs_fold(source,raw);drop(raw);'
                'rs_optimize(winner,source);rs_drop(source);rs_score(winner);rs_drop(winner);objects;', ("--tile-sites", "1"))
            self.successful_and_retired(fixed); row = self.rows(fixed, "rs_optimize ")[0]
            self.assertEqual((row["derivations"], row["retained_derivations"], row["total"], row["ua"]), ("1", "1", "8", "2"))
            assert_default_response_cache(self, row, root_passes(row))
            a.write_bytes(encoded((Q0, PAIR), weighted_ref, weighted_masks)); b.write_bytes(encoded((Q1, PAIR), weighted_ref, weighted_masks))
            reduced = self.invoke(prefix(a, b) + 'rs_optimize(winner,grammar);rs_drop(grammar);rs_score(winner);rs_drop(winner);objects;', ("--tile-sites", "1"))
            self.successful_and_retired(reduced); row = self.rows(reduced, "rs_optimize ")[0]
            self.assertEqual(tuple(row[key] for key in ("derivations", "retained_derivations", "derivations_scored", "selected_derivation", "total", "ua", "branched")),
                             ("4", "1", "1", "2", "4", "0", "0"))
            for field in COMPLETION_FIELDS:
                self.assertEqual(row[field], "0", field)
            self.assertEqual(row["response_forms"], "4")
            assert_default_response_cache(self, row, root_passes(row), occurrences=4)
            self.assertEqual([(r["total"], r["ua"]) for r in self.rows(reduced, "rs_score ")], [("4", "0")])


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
