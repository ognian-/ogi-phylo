#!/usr/bin/env python3
"""Proper-prefix BnB, verified incumbents and retained raw-order controls."""
import argparse
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from test_larch3_extract_cli import LIMITS
from test_larch3_rs_joint_cli import fixture as old_fixture, prefix, root_passes, assert_default_response_cache
from test_larch3_rs_joint_profiles_cli import encoded, objective, oracle, quartet_data, Q0, Q1, PAIR, TRIPLE0, TRIPLE1, RIGHT0, RIGHT1

LEFT0, LEFT1 = (("a", "b"), "c"), (("a", "c"), "b")
RIGHT_A, RIGHT_B = (("d", "e"), "f"), (("d", "f"), "e")


def proper_data(repeats=1):
    return "A" * repeats, [[mask] * repeats for mask in (1, 2, 1, 2, 1, 2)]


class RsJointBnbCli(unittest.TestCase):
    def invoke(self, source, flags=()):
        return subprocess.run([str(OPTIONS.larch3), *LIMITS, *flags], input=source,
                              text=True, capture_output=True, timeout=30)

    @staticmethod
    def rows(actual, tag):
        return [dict(word.split("=", 1) for word in line.split() if "=" in word)
                for line in actual.stdout.splitlines() if line.startswith(tag)]

    def successful(self, actual):
        self.assertEqual((actual.returncode, actual.stderr), (0, ""), actual.stdout)

    def complete(self, actual, total, ua, ordinal, retained, occurrences=4):
        row = self.rows(actual, "rs_optimize ")[0]
        self.assertEqual(tuple(row[key] for key in ("status", "completed", "verified", "published", "scoped_optimal", "branched")), ("complete", "1", "1", "1", "1", "1" if retained > 1 else "0"))
        self.assertEqual(tuple(int(row[key]) for key in ("total", "ua", "selected_derivation", "retained_derivations")), (total, ua, ordinal, retained))
        self.assertEqual(int(row["derivations_scored"]) + int(row["derivations_pruned"]), retained)
        self.assertEqual((row["batches"], row["batch_capacity"], row["query_current_bytes"]),
                         ("0", "0", "0") if retained > 1 else ("1", "1", "0"))
        classes = int(row["classes"])
        self.assertEqual(int(row["class_derivation_cells"]), classes * int(row["derivations_scored"]) + int(row["candidate_rejected_class_cells"]))
        self.assertEqual(int(row["bound_class_cells"]) + int(row["bound_skipped_classes"]), classes * int(row["bound_passes"]))
        assert_default_response_cache(self, row, root_passes(row), occurrences=occurrences)
        self.assertEqual(tuple(self.rows(actual, "objects ")[-1][key] for key in ("graphs", "folds", "private_owned_bytes")), ("0", "0", "0"))
        return row

    def test_true_prefix_improves_before_prune_weighted_checkpoint_fresh_process(self):
        with tempfile.TemporaryDirectory(prefix="ogi-bnb-prefix-") as temporary:
            root = Path(temporary); a, b = root / "a.pb", root / "b.pb"
            for repeats in (1, 3):
                reference, masks = proper_data(repeats)
                exact = oracle((LEFT0, LEFT1), (RIGHT_A, RIGHT_B), reference, masks)
                self.assertEqual(exact["raw_scores"], [(3 * repeats, 0), (2 * repeats, 0), (3 * repeats, repeats), (2 * repeats, 0)])
                a.write_bytes(encoded((LEFT0, RIGHT_A), reference, masks)); b.write_bytes(encoded((LEFT1, RIGHT_B), reference, masks))
                for tile, storage, workers in ((1, "chain", "1"), (4, "cdra", "4")):
                    with self.subTest(repeats=repeats, tile=tile):
                        output = root / f"winner-{repeats}-{tile}.pb"
                        flags = ("--tile-sites", str(tile), "--storage", storage, "--workers", workers)
                        actual = self.invoke(prefix(a, b) + 'rs_envelopes(grammar);rs_optimize(winner,grammar);rs_envelopes(grammar);rs_drop(grammar);'
                            f'rs_score(winner);rs_checkpoint(winner,"{output}");rs_drop(winner);objects;', flags)
                        self.successful(actual); row = self.complete(actual, 2 * repeats, 0, 1, 4)
                        expected = {"derivations": "4", "derivations_scored": "2", "derivations_pruned": "2", "prefixes_visited": "3", "prefixes_pruned": "1", "partial_prefixes_pruned": "1", "max_prefix_depth": "1", "bound_passes": "3", "seed_derivations": "1", "seed_derivation": "0", "incumbent_attempts": "2", "incumbents_verified": "2", "incumbent_materialized_nodes": "22"}
                        self.assertEqual({key: row[key] for key in expected}, expected)
                        self.assertEqual(int(row["incumbent_topology_copy_bytes"]), 2 * int(row["topology_copy_bytes"]))
                        self.assertEqual([int(item["relaxed_total"]) for item in self.rows(actual, "rs_envelopes ")], [2 * repeats] * 2)
                        checkpoint = self.rows(actual, "rs_checkpoint ")[0]
                        self.assertEqual(tuple(checkpoint[key] for key in ("completed", "verified", "published", "total", "ua")), ("1", "1", "1", str(2 * repeats), "0"))
                        fresh = self.invoke(f'load(raw,"{output}");rs_fold(restored,raw);drop(raw);rs_score(restored);rs_drop(restored);objects;', flags)
                        self.successful(fresh)
                        self.assertEqual([(item["total"], item["ua"]) for item in self.rows(fresh, "rs_score ")], [(str(2 * repeats), "0")])
                        self.assertEqual(tuple(self.rows(fresh, "objects ")[-1][key] for key in ("graphs", "folds", "private_owned_bytes")), ("0", "0", "0"))
                        self.assertEqual(list(root.glob(output.name + ".tmp.*")), [])

    def test_reordered_sources_keep_first_TOTAL_tie(self):
        with tempfile.TemporaryDirectory(prefix="ogi-bnb-order-") as temporary:
            root = Path(temporary); a, b = root / "a.pb", root / "b.pb"; reference, masks = proper_data()
            exact = oracle((LEFT1, LEFT0), (RIGHT_B, RIGHT_A), reference, masks)
            self.assertEqual(exact["raw_scores"], [(2, 0), (3, 1), (2, 0), (3, 0)])
            a.write_bytes(encoded((LEFT1, RIGHT_B), reference, masks)); b.write_bytes(encoded((LEFT0, RIGHT_A), reference, masks))
            for tile in (1, 4):
                actual = self.invoke(prefix(a, b) + 'rs_optimize(winner,grammar);rs_drop(grammar);rs_score(winner);rs_drop(winner);objects;', ("--tile-sites", str(tile)))
                self.successful(actual); row = self.complete(actual, 2, 0, 0, 1)
                self.assertEqual(tuple(row[key] for key in ("profile_retained_derivations", "dominance_removed", "derivations_scored", "derivations_pruned", "prefixes_visited", "incumbents_verified", "seed_derivations")),
                                 ("4", "2", "1", "0", "0", "0", "0"))

    def test_gap_earlier_UA1_and_positive_retained_seed(self):
        with tempfile.TemporaryDirectory(prefix="ogi-bnb-controls-") as temporary:
            root = Path(temporary); a, b, c = root / "a.pb", root / "b.pb", root / "c.pb"
            for mode, total, ua, ordinal in (("gap", 9, 0, 2), ("ua_tie", 3, 1, 0)):
                a.write_bytes(old_fixture(mode=mode)); b.write_bytes(old_fixture(True, mode))
                actual = self.invoke(prefix(a, b) + 'rs_envelopes(grammar);rs_optimize(winner,grammar);rs_drop(grammar);rs_score(winner);rs_drop(winner);objects;')
                self.successful(actual); row = self.complete(actual, total, ua, ordinal, 2 if mode == "gap" else 1)
                self.assertEqual(row["derivations"], "4")
                self.assertEqual(int(self.rows(actual, "rs_envelopes ")[0]["relaxed_total"]), 7 if mode == "gap" else 3)
            reference, masks = quartet_data(1, 2)
            cross = ((("a", "d"), "e"), (("b", "c"), "f"))
            a.write_bytes(encoded((Q0, PAIR), reference, masks)); b.write_bytes(encoded((Q1, PAIR), reference, masks)); c.write_bytes(encoded(cross, reference, masks))
            raw_scores = [objective((left, right), reference, masks) for left in (Q0, Q1) for right in (PAIR, PAIR)] + [objective(cross, reference, masks)]
            self.assertEqual(raw_scores, [(5, 0), (5, 0), (4, 0), (4, 0), (6, 0)])
            script = (prefix(a, b) + f'load(raw_c,"{c}");rs_fold(cross,raw_c);drop(raw_c);'
                      'rs_union(both,grammar,cross);rs_drop(grammar);rs_drop(cross);rs_optimize(winner,both);rs_drop(both);rs_score(winner);rs_drop(winner);objects;')
            actual = self.invoke(script); self.successful(actual); row = self.complete(actual, 4, 0, 2, 2, occurrences=6)
            self.assertEqual(tuple(row[key] for key in ("derivations", "seed_derivations", "seed_derivation", "derivations_scored", "derivations_pruned", "incumbents_verified")), ("5", "1", "2", "1", "1", "1"))


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
