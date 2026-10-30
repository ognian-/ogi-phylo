#!/usr/bin/env python3
"""Default dominance before candidate tails, strict improvers and owned witnesses."""
import argparse
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

from test_larch3_extract_cli import LIMITS
from test_larch3_rs_joint_cli import prefix, root_passes, assert_default_response_cache, CANDIDATE_FIELDS
from test_larch3_rs_joint_profiles_cli import encoded, objective, oracle, quartet_data, Q0, Q1, PAIR
from test_larch3_rs_joint_completion_cli import LEFT, RIGHT, strong_data
from test_larch3_rs_joint_cache_cli import LEFT as LATE_LEFT, RIGHT as LATE_RIGHT


def independent_rows(reference, masks):
    columns = [(ref, tuple(row[site] for row in masks)) for site, ref in enumerate(reference)]
    classes = list(dict.fromkeys(columns))
    return [[columns.count((ref, column)) * objective((a, b), ref, [[mask] for mask in column])[0]
             for ref, column in classes] for a in LEFT for b in RIGHT]


class RsJointCandidatesCli(unittest.TestCase):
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

    def test_dominance_removes_later_candidate_after_raw_proof_and_reloads(self):
        reference, masks = strong_data(); expected = oracle(LEFT, RIGHT, reference, masks)
        self.assertEqual(expected["raw_scores"], [(8, 2), (9, 2), (7, 2), (8, 2)])
        rows = independent_rows(reference, masks)
        self.assertEqual(rows, [[4, 1, 1, 1, 1], [4, 1, 2, 1, 1], [2, 2, 1, 1, 1], [2, 2, 2, 1, 1]])
        lower = [min(column) for column in zip(*rows)]
        self.assertEqual(lower, [2, 1, 1, 1, 1])
        for end in range(1, 5):
            self.assertLess(sum(rows[2][:end]) + sum(lower[end:]), 8)
        self.assertLess(rows[3][0] + sum(lower[1:]), 7)
        self.assertEqual(sum(rows[3][:2]) + sum(lower[2:]), 7)
        with tempfile.TemporaryDirectory(prefix="ogi-candidate-proof-cli-") as temporary:
            root = Path(temporary); a, b = root / "a.pb", root / "b.pb"
            a.write_bytes(encoded((LEFT[0], RIGHT[0]), reference, masks)); b.write_bytes(encoded((LEFT[1], RIGHT[1]), reference, masks))
            for tile, candidate_tiles, checks, skipped_tiles, requests in ((1, 5, 4, 0, 31), (2, 3, 2, 0, 19)):
                with self.subTest(tile=tile):
                    output = root / f"winner-{tile}.pb"; flags = ("--tile-sites", str(tile))
                    actual = self.invoke(prefix(a, b) + 'rs_envelopes(grammar);rs_optimize(winner,grammar);'
                        f'rs_envelopes(grammar);rs_drop(grammar);rs_score(winner);rs_checkpoint(winner,"{output}");rs_drop(winner);objects;', flags)
                    self.successful_and_retired(actual); row = self.rows(actual, "rs_optimize ")[0]
                    trace = {"status": "complete", "completed": "1", "verified": "1", "published": "1", "scoped_optimal": "1",
                             "total": "7", "ua": "2", "verified_total": "7", "verified_ua": "2", "selected_derivation": "2",
                             "derivations": "4", "profile_retained_derivations": "4", "retained_derivations": "2", "dominance_removed": "1", "derivations_scored": "2", "derivations_pruned": "0",
                             "candidate_rejected": "0", "candidate_rejected_class_cells": "0", "candidate_skipped_classes": "0",
                             "class_derivation_cells": "10", "seed_derivation": "0", "seed_derivations": "1", "incumbents_verified": "2",
                             "prefixes_visited": "3", "prefixes_pruned": "0", "partial_prefixes_pruned": "0", "bound_passes": "3",
                             "completion_lower_bound": "6", "completion_ready": "1", "query_current_bytes": "0"}
                    self.assertEqual({key: row[key] for key in trace}, trace)
                    self.assertEqual(tuple(int(row[key]) for key in ("candidate_completion_tiles", "candidate_checks", "candidate_skipped_tiles", "response_requests")),
                                     (candidate_tiles, checks, skipped_tiles, requests))
                    self.assertEqual((row["response_forms"], row["response_capacity_cells"], row["response_capacity_bytes"]), ("4", "20", "384"))
                    assert_default_response_cache(self, row, root_passes(row), occurrences=4)
                    self.assertEqual([int(r["relaxed_total"]) for r in self.rows(actual, "rs_envelopes ")], [6, 6])
                    self.assertEqual([(r["total"], r["ua"]) for r in self.rows(actual, "rs_score ")], [("7", "2")])
                    checkpoint = self.rows(actual, "rs_checkpoint ")[0]
                    self.assertEqual(tuple(checkpoint[key] for key in ("completed", "verified", "published", "total", "ua")), ("1", "1", "1", "7", "2"))
                    fresh = self.invoke(f'load(raw,"{output}");rs_fold(restored,raw);drop(raw);'
                        'rs_optimize(copy,restored);rs_drop(restored);rs_score(copy);rs_drop(copy);objects;', flags)
                    self.successful_and_retired(fresh); restored = self.rows(fresh, "rs_optimize ")[0]
                    self.assertEqual((restored["derivations"], restored["total"], restored["ua"]), ("1", "7", "2"))
                    assert_default_response_cache(self, restored, root_passes(restored))
                    self.assertEqual([(r["total"], r["ua"]) for r in self.rows(fresh, "rs_score ")], [("7", "2")])
                    self.assertEqual(list(root.glob(output.name + ".tmp.*")), [])

    def test_late_strict_improver_finishes_and_retained_one_bypasses_candidates(self):
        reference = "ACGTA"; columns = [(1,) * 6] * 4 + [(4, 8, 4, 8, 4, 8)]
        masks = [[column[leaf] for column in columns] for leaf in range(6)]
        expected = oracle(LATE_LEFT, LATE_RIGHT, reference, masks)
        self.assertEqual(expected["raw_scores"], [(7, 4), (6, 4), (6, 4), (6, 4)])
        with tempfile.TemporaryDirectory(prefix="ogi-candidate-full-cli-") as temporary:
            root = Path(temporary); a, b = root / "a.pb", root / "b.pb"
            a.write_bytes(encoded((LATE_LEFT[0], LATE_RIGHT[0]), reference, masks)); b.write_bytes(encoded((LATE_LEFT[1], LATE_RIGHT[1]), reference, masks))
            actual = self.invoke(prefix(a, b) + 'rs_envelopes(grammar);rs_optimize(winner,grammar);rs_drop(grammar);rs_score(winner);rs_drop(winner);objects;', ("--tile-sites", "1"))
            self.successful_and_retired(actual); row = self.rows(actual, "rs_optimize ")[0]
            expected_row = {"total": "6", "ua": "4", "selected_derivation": "1", "derivations_scored": "2", "candidate_rejected": "0",
                            "candidate_rejected_class_cells": "0", "candidate_skipped_classes": "0", "candidate_skipped_tiles": "0",
                            "candidate_completion_tiles": "5", "candidate_checks": "4", "class_derivation_cells": "10", "incumbents_verified": "2"}
            self.assertEqual({key: row[key] for key in expected_row}, expected_row)
            assert_default_response_cache(self, row, root_passes(row), occurrences=4)
            self.assertEqual([(r["total"], r["ua"]) for r in self.rows(actual, "rs_score ")], [("6", "4")])
            self.assertEqual(int(self.rows(actual, "rs_envelopes ")[0]["relaxed_total"]), expected["relaxed"])
            reference, masks = quartet_data(1, 2)
            a.write_bytes(encoded((Q0, PAIR), reference, masks)); b.write_bytes(encoded((Q1, PAIR), reference, masks))
            reduced = self.invoke(prefix(a, b) + 'rs_optimize(winner,grammar);rs_drop(grammar);rs_score(winner);rs_drop(winner);objects;', ("--tile-sites", "1"))
            self.successful_and_retired(reduced); row = self.rows(reduced, "rs_optimize ")[0]
            self.assertEqual(tuple(row[key] for key in ("derivations", "retained_derivations", "selected_derivation", "total", "ua", "branched")),
                             ("4", "1", "2", "4", "0", "0"))
            for field in CANDIDATE_FIELDS:
                self.assertEqual(row[field], "0", field)
            assert_default_response_cache(self, row, root_passes(row), occurrences=4)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
