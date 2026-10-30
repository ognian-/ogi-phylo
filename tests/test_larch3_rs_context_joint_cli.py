#!/usr/bin/env python3
"""Identity plus listed fixed parts, composed into one owned whole carrier."""
import argparse
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from test_larch3_extract_cli import LIMITS
from test_larch3_rs_joint_cli import fixture


def prefix(a, b):
    return (f'load(raw_a,"{a}");rs_fold(carrier,raw_a);drop(raw_a);'
            f'load(raw_b,"{b}");rs_fold(other,raw_b);drop(raw_b);'
            'rs_union(grammar,carrier,other);rs_drop(other);')


CONTEXT_COMPLETION_FIELDS = ("candidate_completion_tiles", "candidate_checks",
                             "candidate_rejected_class_cells", "candidate_skipped_classes", "candidate_skipped_tiles")


def assert_context_counts(test, row):
    classes, candidates, scored, rejected = (int(row[key]) for key in
        ("classes", "candidates", "candidates_scored", "candidates_rejected"))
    listed, capacity, batches = (int(row[key]) for key in ("listed_alternatives", "batch_capacity", "batches"))
    cells, processed, skipped = (int(row[key]) for key in
        ("class_candidate_cells", "candidate_rejected_class_cells", "candidate_skipped_classes"))
    test.assertEqual(candidates, listed + 1)
    test.assertEqual(scored + rejected, candidates)
    test.assertGreaterEqual(scored, 1)  # The independently scored identity is ordinal0.
    test.assertEqual(cells, classes * (scored - 1) + processed)
    test.assertEqual(processed + skipped, classes * rejected)
    test.assertEqual(capacity, min(64, listed))
    test.assertEqual(batches, (listed + capacity - 1) // capacity)
    test.assertGreater(int(row["batch_capacity_bytes"]), 0)
    test.assertEqual(row["identity_verifications"], "1")
    test.assertGreater(int(row["identity_score_work"]), 0)
    test.assertGreaterEqual(int(row["identity_work"]), int(row["identity_score_work"]))
    test.assertGreaterEqual(int(row["identity_node_class_cells"]), classes)
    attempts, verified = (int(row[key]) for key in ("incumbent_attempts", "incumbents_verified"))
    test.assertEqual(attempts, verified)
    test.assertGreaterEqual(int(row["incumbent_work"]), int(row["incumbent_score_work"]))
    test.assertGreaterEqual(int(row["optimization_work"]), int(row["identity_work"]) + int(row["incumbent_work"]))
    if not verified:
        for key in ("incumbent_work", "incumbent_score_work", "incumbent_node_class_cells",
                    "incumbent_materialized_nodes", "incumbent_topology_copy_bytes"):
            test.assertEqual(row[key], "0", key)
    actual_prefix, width = (int(row[key]) for key in ("classes_completed", "max_tile_classes"))
    test.assertGreaterEqual(actual_prefix, 1)
    test.assertLessEqual(actual_prefix, classes)
    if scored > 1:
        test.assertEqual(actual_prefix, classes)
    else:
        test.assertLess(actual_prefix, classes)
    test.assertEqual(int(row["candidate_checks"]), int(row["candidate_completion_tiles"]) - (scored - 1))
    test.assertGreaterEqual(processed, rejected)
    test.assertGreaterEqual(skipped, rejected)
    test.assertGreaterEqual(int(row["candidate_skipped_tiles"]), rejected)
    if batches == 1:
        test.assertEqual(int(row["tiles"]), (actual_prefix + width - 1) // width)
        test.assertEqual(int(row["node_class_cells"]), int(row["reachable_forms"]) * actual_prefix)
    test.assertEqual(int(row["work"]), int(row["preparation_work"]) + int(row["optimization_work"]))
    test.assertEqual((row["context_output_current_bytes"], row["query_current_bytes"]), ("0", "0"))


class RsContextJointCli(unittest.TestCase):
    def invoke(self, source="", flags=()):
        return subprocess.run([str(OPTIONS.larch3), *LIMITS, *flags], input=source,
                              text=True, capture_output=True, timeout=30)

    @staticmethod
    def rows(actual, tag):
        return [dict(item.split("=", 1) for item in line.split() if "=" in item)
                for line in actual.stdout.splitlines() if line.startswith(tag)]

    def test_scoped_joint_gap_whole_rescore_retirement_and_positive_identity(self):
        with tempfile.TemporaryDirectory(prefix="ogi-context-joint-") as temporary:
            root = Path(temporary); a, b = root / "a.pb", root / "b.pb"
            a.write_bytes(fixture()); b.write_bytes(fixture(True))
            source = (prefix(a, b) + 'const c=1+6;const p=0;const s=0;rs_context_envelopes(carrier,c,grammar,p,s);'
                      'rs_context_optimize(winner,carrier,c+0,grammar,p+0,s*1);rs_drop(carrier);rs_drop(grammar);objects;'
                      'rs_score(winner);rs_envelopes(winner);rs_context(winner,0);'
                      'rs_context_optimize(identity,winner,c,winner,p,s);rs_drop(winner);rs_score(identity);objects;rs_drop(identity);objects;')
            for storage in ("chain", "cdra"):
                for workers in ("1", "4"):
                    for tile in ("1", "4"):
                        actual = self.invoke(source, ("--storage", storage, "--workers", workers, "--tile-sites", tile))
                        with self.subTest(storage=storage, workers=workers, tile=tile):
                            self.assertEqual((actual.returncode, actual.stderr), (0, ""), actual.stdout)
                            rows = self.rows(actual, "rs_context_optimize "); self.assertEqual(len(rows), 2, actual.stdout)
                            row = rows[0]
                            expected = {"status": "complete", "scope": "fixed_context_candidate_list_exact", "domain": "identity_plus_listed_fixed_alternatives",
                                        "baseline_total": "12", "total": "9", "ua": "0", "verified_total": "9", "verified_ua": "0", "scoped_optimal": "1", "verified": "1",
                                        "verification_completed": "1", "completed": "1", "prepared": "1", "identity_ordinal": "0", "selected_candidate": "2", "selected_identity": "0", "improved": "1",
                                        "cut": "7", "root_partition": "0", "root_slot": "0", "listed_alternatives": "2", "candidates": "3", "candidates_scored": "3", "part_leaves": "3",
                                        "classes": "2", "classes_completed": "2", "sites": "7", "logical_leaves": "6", "class_candidate_cells": "4", "materialized_nodes": "11",
                                        "context_output_current_bytes": "0", "query_current_bytes": "0", "published": "1"}
                            self.assertEqual({key: row[key] for key in expected}, expected)
                            assert_context_counts(self, row)
                            self.assertEqual(int(row["work"]), int(row["preparation_work"]) + int(row["optimization_work"]))
                            self.assertEqual(row["tiles"], "2" if tile == "1" else "1")
                            identity = rows[1]
                            assert_context_counts(self, identity)
                            self.assertEqual(tuple(identity[k] for k in ("total", "selected_candidate", "selected_identity", "improved", "candidates")), ("9", "0", "1", "0", "2"))
                            self.assertGreater(int(identity["output_current_bytes"]), 0)
                            scores = self.rows(actual, "rs_score "); self.assertEqual([(r["total"], r["ua"]) for r in scores], [("9", "0"), ("9", "0")])
                            self.assertEqual(self.rows(actual, "rs_context_envelopes ")[0]["contextual_relaxation"], "7")
                            self.assertEqual(self.rows(actual, "rs_envelopes ")[0]["relaxed_total"], "9")
                            self.assertEqual(self.rows(actual, "rs_context ")[0]["identity_total"], "9")
                            self.assertTrue(all(k not in row for k in ("all_optimal", "global_optimal", "local_ua", "candidate_ua")))
                            inventory = self.rows(actual, "objects ")
                            self.assertEqual([(r["graphs"], r["folds"]) for r in inventory], [("0", "1"), ("0", "1"), ("0", "0")])
                            self.assertEqual(inventory[0]["private_reserved_bytes"], inventory[1]["private_reserved_bytes"])
                            self.assertEqual((inventory[-1]["private_owned_bytes"], inventory[-1]["private_reserved_bytes"]), ("0", "0"))

    def test_mixed_winner_TOTAL_only_identity_tie_and_reference_classes(self):
        with tempfile.TemporaryDirectory(prefix="ogi-context-joint-controls-") as temporary:
            root = Path(temporary); a, b = root / "a.pb", root / "b.pb"
            controls = (("mixed", "19", "16", "2", "2", "1"), ("ua_tie", "3", "3", "1", "0", "0"), ("ambiguity", "3", "3", "3", "0", "0"))
            for mode, baseline, total, ua, ordinal, improved in controls:
                a.write_bytes(fixture(mode=mode)); b.write_bytes(fixture(True, mode))
                for workers in ("1", "4"):
                    actual = self.invoke(prefix(a, b) + 'rs_context_optimize(winner,carrier,7,grammar,0,0);rs_drop(carrier);rs_drop(grammar);rs_score(winner);', ("--workers", workers))
                    with self.subTest(mode=mode, workers=workers):
                        self.assertEqual((actual.returncode, actual.stderr), (0, ""), actual.stdout)
                        row = self.rows(actual, "rs_context_optimize ")[0]; independent = self.rows(actual, "rs_score ")[0]
                        self.assertEqual(tuple(row[k] for k in ("baseline_total", "total", "ua", "selected_candidate", "improved")), (baseline, total, ua, ordinal, improved))
                        self.assertEqual((independent["total"], independent["ua"]), (total, ua))
                        self.assertEqual((row["verified_total"], row["verified_ua"], row["published"]), (total, ua, "1"))
                        assert_context_counts(self, row)

    def test_three_names_before_all_numeric_folds_and_atomic_runtime_prefix(self):
        with tempfile.TemporaryDirectory(prefix="ogi-context-joint-shape-") as temporary:
            root = Path(temporary); script = root / "check.l3"
            script.write_text("const c=7;rs_context_optimize(destination,absent,c,also_absent,0,0);", encoding="ascii")
            actual = self.invoke(flags=("--check", "--script", str(script), "--script-mode", "submission"))
            self.assertEqual((actual.returncode, actual.stdout, actual.stderr), (0, "", ""))
            malformed = ("rs_context_optimize();", "rs_context_optimize(a,b,7,c,0);", "rs_context_optimize(a,b,7,c,0,0,0);",
                         "rs_context_optimize((a),b,1/0,c,0,0);", "rs_context_optimize(a,(b),1/0,c,0,0);", "rs_context_optimize(a,b,1/0,(c),0,0);",
                         "rs_context_optimize(a,b,7,c,1+,0);", "rs_context_optimize(a,b,7,c,0,);", "rs_context_optimize(a,b,-1,c,0,0);")
            for source in malformed:
                script.write_text("help;" + source, encoding="ascii")
                actual = self.invoke(flags=("--script", str(script), "--script-mode", "submission"))
                self.assertEqual(actual.returncode, 1, actual.stderr); self.assertEqual(actual.stdout, "")
                self.assertIn("committed_commands=0;", actual.stderr)
                if "1/0" in source:
                    self.assertNotIn("division", actual.stderr.lower())
            a, b = root / "a.pb", root / "b.pb"; a.write_bytes(fixture()); b.write_bytes(fixture(True))
            for call in ("winner,carrier,99,grammar,0,0", "winner,carrier,7,grammar,99,0", "winner,carrier,7,grammar,0,99",
                         "winner,carrier,7,grammar,0,1", "winner,carrier,10,grammar,0,0", "winner,grammar,7,grammar,0,0", "carrier,carrier,7,grammar,0,0"):
                actual = self.invoke(prefix(a, b) + f'rs_context_optimize({call});load(suffix,"{a}");')
                self.assertEqual(actual.returncode, 1, actual.stderr); self.assertIn("committed_commands=8;", actual.stderr)
                self.assertEqual(self.rows(actual, "rs_context_optimize "), []); self.assertNotIn("loaded suffix ", actual.stdout)

    def test_whole_work_three_budget_and_class_censors_publish_no_witness(self):
        with tempfile.TemporaryDirectory(prefix="ogi-context-joint-censors-") as temporary:
            root = Path(temporary); a, b = root / "a.pb", root / "b.pb"
            a.write_bytes(fixture()); b.write_bytes(fixture(True))
            baseline = self.invoke(prefix(a, b) + 'rs_context_optimize(winner,carrier,7,grammar,0,0);')
            self.assertEqual((baseline.returncode, baseline.stderr), (0, ""), baseline.stdout)
            work = int(self.rows(baseline, "rs_context_optimize ")[0]["work"])
            for flags in (("--max-active-sites", "1"), ("--max-node-site-work", str(work - 1)), ("--aggregate-bytes", str((232 << 20) - 1))):
                actual = self.invoke(prefix(a, b) + f'rs_context_optimize(winner,carrier,7,grammar,0,0);load(suffix,"{a}");', flags)
                self.assertEqual(actual.returncode, 1, actual.stderr); self.assertIn("committed_commands=8;", actual.stderr)
                self.assertEqual(self.rows(actual, "rs_context_optimize "), []); self.assertNotIn("loaded suffix ", actual.stdout)
                self.assertNotIn("ownership imbalance", actual.stderr)
            fixed = f'load(raw,"{a}");rs_fold(carrier,raw);drop(raw);'
            actual = self.invoke(fixed + f'rs_context_optimize(winner,carrier,7,carrier,0,0);load(suffix,"{a}");', ("--score-bytes", "64"))
            self.assertEqual(actual.returncode, 1, actual.stderr); self.assertIn("committed_commands=3;", actual.stderr)
            self.assertEqual(self.rows(actual, "rs_context_optimize "), []); self.assertNotIn("loaded suffix ", actual.stdout)
            actual = self.invoke(f'load(raw,"{a}");rs_context_optimize(winner,raw,7,raw,0,0);load(suffix,"{a}");')
            self.assertEqual(actual.returncode, 1, actual.stderr); self.assertIn("committed_commands=1;", actual.stderr)
            self.assertEqual(self.rows(actual, "rs_context_optimize "), []); self.assertNotIn("loaded suffix ", actual.stdout)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
