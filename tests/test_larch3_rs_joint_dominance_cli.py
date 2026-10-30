#!/usr/bin/env python3
"""Earlier-only attached-response dominance, raw ties and owned checkpoints."""
import argparse
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

from test_larch3_extract_cli import LIMITS
from test_larch3_rs_joint_cli import prefix, root_passes, assert_default_response_cache, DOMINANCE_FIELDS
from test_larch3_rs_joint_profiles_cli import encoded, oracle
from test_larch3_rs_joint_bnb_cli import LEFT0, LEFT1, RIGHT_A, RIGHT_B


def data():
    columns = [(1, 2, 1, 2, 1, 2)] * 2 + [(3, 2, 1, 2, 1, 2), (15, 2, 1, 2, 1, 2)]
    return "AACG", [[column[leaf] for column in columns] for leaf in range(6)]


class RsJointDominanceCli(unittest.TestCase):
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

    def test_different_profiles_reduce_after_equality_and_reload_source_retired_winner(self):
        reference, masks = data(); left, right = (LEFT1, LEFT0), (RIGHT_B, RIGHT_A)
        expected = oracle(left, right, reference, masks)
        self.assertEqual(expected["raw_scores"], [(9, 1), (11, 3), (9, 1), (11, 1)])
        self.assertEqual(tuple(expected[key] for key in ("raw", "profile_retained", "retained", "groups", "removed", "dominance_removed", "ordinal", "relaxed")),
                         (4, 4, 1, 4, 0, 2, 0, 9))
        self.assertEqual(expected["survivors"], ((0,), (0,)))
        with tempfile.TemporaryDirectory(prefix="ogi-dominance-cli-") as temporary:
            root = Path(temporary); a, b = root / "a.pb", root / "b.pb"
            a.write_bytes(encoded((left[0], right[0]), reference, masks)); b.write_bytes(encoded((left[1], right[1]), reference, masks))
            for tile in (1, 2):
                with self.subTest(tile=tile):
                    output = root / f"winner-{tile}.pb"; flags = ("--tile-sites", str(tile))
                    actual = self.invoke(prefix(a, b) + 'rs_envelopes(grammar);rs_optimize(winner,grammar);'
                        f'rs_envelopes(grammar);rs_drop(grammar);rs_score(winner);rs_checkpoint(winner,"{output}");rs_drop(winner);objects;', flags)
                    self.successful_and_retired(actual); row = self.rows(actual, "rs_optimize ")[0]
                    trace = {"status": "complete", "completed": "1", "verified": "1", "published": "1", "scoped_optimal": "1",
                             "total": "9", "ua": "1", "verified_total": "9", "verified_ua": "1", "selected_derivation": "0",
                             "classes": "3", "sites": "4", "derivations": "4", "profile_retained_derivations": "4", "retained_derivations": "1",
                             "profile_alternatives": "4", "profile_groups": "4", "profile_removed": "0", "dominance_passes": "1",
                             "dominance_pairs": "2", "dominance_class_cells": "6", "dominance_removed": "2",
                             "derivations_scored": "1", "derivations_pruned": "0", "class_derivation_cells": "3", "branched": "0",
                             "prefixes_visited": "0", "bound_passes": "0", "seed_derivations": "0", "incumbents_verified": "0", "query_current_bytes": "0"}
                    self.assertEqual({key: row[key] for key in trace}, trace)
                    tiles = (3 + tile - 1) // tile
                    self.assertEqual(int(row["dominance_tiles"]), tiles)
                    self.assertGreater(int(row["dominance_work"]), 0)
                    self.assertEqual(int(row["response_requests"]), 3 * tiles)
                    self.assertEqual((row["response_forms"], row["response_capacity_cells"], row["response_capacity_bytes"]), ("4", "12", "256"))
                    assert_default_response_cache(self, row, root_passes(row), occurrences=4)
                    self.assertEqual([int(r["relaxed_total"]) for r in self.rows(actual, "rs_envelopes ")], [9, 9])
                    self.assertEqual([(r["total"], r["ua"]) for r in self.rows(actual, "rs_score ")], [("9", "1")])
                    checkpoint = self.rows(actual, "rs_checkpoint ")[0]
                    self.assertEqual(tuple(checkpoint[key] for key in ("completed", "verified", "published", "total", "ua")), ("1", "1", "1", "9", "1"))
                    fresh = self.invoke(f'load(raw,"{output}");rs_fold(restored,raw);drop(raw);'
                        'rs_optimize(copy,restored);rs_drop(restored);rs_score(copy);rs_drop(copy);objects;', flags)
                    self.successful_and_retired(fresh); restored = self.rows(fresh, "rs_optimize ")[0]
                    self.assertEqual(tuple(restored[key] for key in ("derivations", "profile_retained_derivations", "retained_derivations", "total", "ua")),
                                     ("1", "1", "1", "9", "1"))
                    self.assertEqual(tuple(restored[key] for key in DOMINANCE_FIELDS), ("0",) * len(DOMINANCE_FIELDS))
                    assert_default_response_cache(self, restored, root_passes(restored))
                    self.assertEqual([(r["total"], r["ua"]) for r in self.rows(fresh, "rs_score ")], [("9", "1")])
                    self.assertEqual(list(root.glob(output.name + ".tmp.*")), [])

    def test_later_stronger_response_cannot_remove_earlier_TOTAL_tie(self):
        reference, masks = data(); left, right = (LEFT0, LEFT1), (RIGHT_A, RIGHT_B)
        expected = oracle(left, right, reference, masks)
        self.assertEqual(expected["raw_scores"], [(11, 1), (9, 1), (11, 3), (9, 1)])
        self.assertEqual(tuple(expected[key] for key in ("profile_retained", "retained", "dominance_removed", "ordinal")), (4, 4, 0, 1))
        self.assertEqual(expected["survivors"], ((0, 1), (0, 1)))
        with tempfile.TemporaryDirectory(prefix="ogi-dominance-source-tie-") as temporary:
            root = Path(temporary); a, b = root / "a.pb", root / "b.pb"
            a.write_bytes(encoded((left[0], right[0]), reference, masks)); b.write_bytes(encoded((left[1], right[1]), reference, masks))
            for tile in (1, 2):
                actual = self.invoke(prefix(a, b) + 'rs_envelopes(grammar);rs_optimize(winner,grammar);'
                    'rs_drop(grammar);rs_score(winner);rs_drop(winner);objects;', ("--tile-sites", str(tile)))
                self.successful_and_retired(actual); row = self.rows(actual, "rs_optimize ")[0]
                trace = {"total": "9", "ua": "1", "selected_derivation": "1", "derivations": "4", "profile_retained_derivations": "4",
                         "retained_derivations": "4", "dominance_passes": "1", "dominance_pairs": "2", "dominance_class_cells": "2",
                         "dominance_removed": "0", "branched": "1", "derivations_scored": "2", "derivations_pruned": "2",
                         "seed_derivation": "0", "incumbents_verified": "2", "query_current_bytes": "0"}
                self.assertEqual({key: row[key] for key in trace}, trace)
                assert_default_response_cache(self, row, root_passes(row), occurrences=4)
                self.assertEqual([int(r["relaxed_total"]) for r in self.rows(actual, "rs_envelopes ")], [9])
                self.assertEqual([(r["total"], r["ua"]) for r in self.rows(actual, "rs_score ")], [("9", "1")])


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
