#!/usr/bin/env python3
"""One-pass attached-M reads/joins without changing exact ROOT science."""
import argparse
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

from test_larch3_extract_cli import LIMITS
from test_larch3_rs_joint_cli import prefix, root_passes, assert_default_response_cache, MINIMUM_FIELDS
from test_larch3_rs_joint_profiles_cli import encoded, oracle, quartet_data, Q0, Q1, PAIR
from test_larch3_rs_joint_completion_cli import LEFT, RIGHT, strong_data


class RsJointMinimaCli(unittest.TestCase):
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

    def test_actual_root_and_full_raw_reads_joins_keep_science_and_retired_checkpoint(self):
        reference, masks = strong_data(); expected = oracle(LEFT, RIGHT, reference, masks)
        self.assertEqual(expected["raw_scores"], [(8, 2), (9, 2), (7, 2), (8, 2)])
        self.assertEqual((expected["classes"], expected["retained"], expected["ordinal"], expected["relaxed"]), (5, 2, 2, 6))
        with tempfile.TemporaryDirectory(prefix="ogi-attached-minima-cli-") as temporary:
            root = Path(temporary); a, b = root / "a.pb", root / "b.pb"
            a.write_bytes(encoded((LEFT[0], RIGHT[0]), reference, masks))
            b.write_bytes(encoded((LEFT[1], RIGHT[1]), reference, masks))
            for tile, bound_cells, reads, joins, requests in ((1, 11, 47, 168, 31), (2, 12, 49, 176, 19)):
                with self.subTest(tile=tile):
                    output = root / f"winner-{tile}.pb"; flags = ("--tile-sites", str(tile))
                    actual = self.invoke(prefix(a, b) + 'rs_envelopes(grammar);rs_optimize(winner,grammar);'
                        f'rs_envelopes(grammar);rs_drop(grammar);rs_score(winner);rs_checkpoint(winner,"{output}");rs_drop(winner);objects;', flags)
                    self.successful_and_retired(actual); row = self.rows(actual, "rs_optimize ")[0]
                    trace = {"status": "complete", "completed": "1", "verified": "1", "published": "1", "scoped_optimal": "1",
                             "branched": "1", "total": "7", "ua": "2", "verified_total": "7", "verified_ua": "2",
                             "selected_derivation": "2", "derivations": "4", "profile_retained_derivations": "4", "retained_derivations": "2", "dominance_removed": "1", "derivations_scored": "2",
                             "derivations_pruned": "0", "class_derivation_cells": "10", "seed_derivation": "0", "incumbents_verified": "2",
                             "prefixes_visited": "3", "prefixes_pruned": "0", "partial_prefixes_pruned": "0", "bound_passes": "3",
                             "candidate_rejected": "0", "candidate_rejected_class_cells": "0", "candidate_skipped_classes": "0",
                             "completion_lower_bound": "6", "completion_ready": "1", "query_current_bytes": "0"}
                    self.assertEqual({key: row[key] for key in trace}, trace)
                    self.assertEqual(tuple(int(row[key]) for key in MINIMUM_FIELDS), (reads, joins, 20, 40))
                    self.assertEqual(int(row["bound_class_cells"]), bound_cells)
                    # Two slots and four parent states for every actually read
                    # coherent/bound class, independent of tile width/cache hits.
                    self.assertEqual(joins, 4 * 2 * (10 + bound_cells))
                    self.assertEqual(int(row["response_requests"]), requests)
                    assert_default_response_cache(self, row, root_passes(row), occurrences=4)
                    self.assertEqual((row["response_forms"], row["response_capacity_cells"], row["response_capacity_bytes"]), ("4", "20", "384"))
                    self.assertEqual([int(r["relaxed_total"]) for r in self.rows(actual, "rs_envelopes ")], [6, 6])
                    self.assertEqual([(r["total"], r["ua"]) for r in self.rows(actual, "rs_score ")], [("7", "2")])
                    checkpoint = self.rows(actual, "rs_checkpoint ")[0]
                    self.assertEqual(tuple(checkpoint[key] for key in ("completed", "verified", "published", "total", "ua")), ("1", "1", "1", "7", "2"))
                    fresh = self.invoke(f'load(raw,"{output}");rs_fold(restored,raw);drop(raw);'
                        'rs_optimize(copy,restored);rs_drop(restored);rs_score(copy);rs_drop(copy);objects;', flags)
                    self.successful_and_retired(fresh); restored = self.rows(fresh, "rs_optimize ")[0]
                    self.assertEqual((restored["derivations"], restored["total"], restored["ua"]), ("1", "7", "2"))
                    self.assertEqual(tuple(restored[key] for key in MINIMUM_FIELDS), ("0", "0", "0", "0"))
                    assert_default_response_cache(self, restored, root_passes(restored))
                    self.assertEqual([(r["total"], r["ua"]) for r in self.rows(fresh, "rs_score ")], [("7", "2")])
                    self.assertEqual(list(root.glob(output.name + ".tmp.*")), [])

    def test_D1_and_real_profile_retained_one_bypass_all_new_work(self):
        reference, masks = strong_data()
        with tempfile.TemporaryDirectory(prefix="ogi-attached-minima-bypass-") as temporary:
            root = Path(temporary); a, b = root / "a.pb", root / "b.pb"
            a.write_bytes(encoded((LEFT[0], RIGHT[0]), reference, masks))
            fixed = self.invoke(f'load(raw,"{a}");rs_fold(source,raw);drop(raw);'
                'rs_optimize(winner,source);rs_drop(source);rs_score(winner);rs_drop(winner);objects;', ("--tile-sites", "1"))
            self.successful_and_retired(fixed); row = self.rows(fixed, "rs_optimize ")[0]
            self.assertEqual((row["derivations"], row["retained_derivations"], row["total"], row["ua"], row["branched"]), ("1", "1", "8", "2", "0"))
            self.assertEqual(tuple(row[key] for key in MINIMUM_FIELDS), ("0", "0", "0", "0"))
            assert_default_response_cache(self, row, root_passes(row))
            self.assertEqual([(r["total"], r["ua"]) for r in self.rows(fixed, "rs_score ")], [("8", "2")])
            reference, masks = quartet_data(1, 2)
            a.write_bytes(encoded((Q0, PAIR), reference, masks)); b.write_bytes(encoded((Q1, PAIR), reference, masks))
            reduced = self.invoke(prefix(a, b) + 'rs_optimize(winner,grammar);rs_drop(grammar);rs_score(winner);rs_drop(winner);objects;', ("--tile-sites", "1"))
            self.successful_and_retired(reduced); row = self.rows(reduced, "rs_optimize ")[0]
            self.assertEqual(tuple(row[key] for key in ("derivations", "retained_derivations", "selected_derivation", "total", "ua", "branched")),
                             ("4", "1", "2", "4", "0", "0"))
            self.assertEqual(tuple(row[key] for key in MINIMUM_FIELDS), ("0", "0", "0", "0"))
            assert_default_response_cache(self, row, root_passes(row), occurrences=4)
            self.assertEqual([(r["total"], r["ua"]) for r in self.rows(reduced, "rs_score ")], [("4", "0")])


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
