#!/usr/bin/env python3
"""Exact current-root derivation selection and owned fixed witnesses."""
import argparse
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from test_larch3_extract_cli import LIMITS
from test_larch3_rs_score_cli import native_tree


def fixture(alternate=False, mode="gap"):
    left = ("a", ("b", "c")) if alternate else (("a", "b"), "c")
    right = ("d", ("e", "f")) if alternate else (("d", "e"), "f")
    reference = "ACAGT" if mode == "ambiguity" else ("A" if mode == "ua_tie" else "AAAAAAA")
    parents, names, overrides = [], {}, {}
    def visit(tree, parent):
        node = len(parents) + 1; parents.append(parent)
        if isinstance(tree, str):
            rank = ord(tree) - ord("a"); names[node] = (f"{tree}-full-original-leaf",)
            for site in range(len(reference)):
                if mode == "ambiguity":
                    mask = 1 if site < 2 else (15 if site == 4 and rank == 0 else 3)
                elif mode == "ua_tie":
                    mask = (1, 1, 2, 2, 1, 2)[rank]
                else:
                    mask = 2 if (rank in (0, 1) if site < 2 else rank in (1, 2)) else 1
                    if mode == "mixed" and rank >= 3:
                        mask = 2 if rank < 5 else 1
                overrides[node, site + 1] = mask
        else:
            visit(tree[0], node); visit(tree[1], node)
    visit((left, right), 0)
    return native_tree(reference, tuple(parents), overrides, names)


def prefix(a, b):
    return (f'load(raw_a,"{a}");rs_fold(left,raw_a);drop(raw_a);'
            f'load(raw_b,"{b}");rs_fold(right,raw_b);drop(raw_b);'
            'rs_union(grammar,left,right);rs_drop(left);rs_drop(right);')


RESPONSE_FIELDS = (
    "response_forms", "response_cached_classes", "response_capacity_cells", "response_capacity_bytes",
    "response_prepare_work", "response_fill_cells", "response_restore_cells", "response_hit_tiles",
    "response_copy_bytes", "response_work", "response_requests",
)


COMPLETION_FIELDS = (
    "completion_capacity_tiles", "completion_capacity_bytes", "completion_classes", "completion_tiles",
    "completion_prepare_work", "completion_lower_bound", "completion_ready", "bound_completion_tiles",
    "bound_early_completions", "bound_skipped_classes", "bound_skipped_tiles",
)


CANDIDATE_FIELDS = (
    "candidate_rejected", "candidate_completion_tiles", "candidate_checks",
    "candidate_rejected_class_cells", "candidate_skipped_classes", "candidate_skipped_tiles",
)



MINIMUM_FIELDS = ("root_message_reads", "root_state_joins", "raw_message_reads", "raw_state_joins")


def assert_attached_minima(test, row):
    """Actual BnB callers own all reads and four-state joins; bypasses do none."""
    values = tuple(int(row[field]) for field in MINIMUM_FIELDS)
    if row["branched"] == "0":
        test.assertEqual(values, (0, 0, 0, 0))
        return
    root_reads, root_joins, raw_reads, raw_joins = values
    test.assertGreater(root_joins, 0)
    test.assertEqual(root_joins % 4, 0)
    test.assertGreaterEqual(root_reads, root_joins // 4)
    if row["completion_ready"] == "1":
        test.assertGreater(raw_joins, 0)
        test.assertEqual(raw_joins % 4, 0)
        test.assertGreaterEqual(raw_reads, raw_joins // 4)
    else:
        test.assertEqual((raw_reads, raw_joins), (0, 0))
    test.assertGreaterEqual(int(row["work"]), sum(values))


def root_passes(row):
    """Nominal class passes; proper bounds can consume only a tile prefix."""
    profiles = 1 + int(row["profile_equality_passes"]) if int(row["profile_alternatives"]) else 0
    scoring = (int(row["bound_passes"]) + int(row["derivations_scored"])
               if row["branched"] == "1" else int(row["batches"]))
    return profiles + int(row["dominance_passes"]) + scoring


def assert_bound_completion(test, row):
    classes, width = (int(row[key]) for key in ("classes", "max_tile_classes"))
    tiles = (classes + width - 1) // width
    bounds = int(row["bound_passes"])
    test.assertEqual(int(row["bound_class_cells"]) + int(row["bound_skipped_classes"]), classes * bounds)
    if row["branched"] == "0":
        for field in COMPLETION_FIELDS:
            test.assertEqual(row[field], "0", field)
        return
    test.assertEqual(row["completion_ready"], "1")
    test.assertEqual(int(row["completion_capacity_tiles"]), tiles)
    test.assertEqual(int(row["completion_capacity_bytes"]), (tiles + 1) * 8 + 16)
    test.assertEqual(int(row["completion_classes"]), classes)
    test.assertEqual(int(row["completion_tiles"]), tiles)
    test.assertGreater(int(row["completion_prepare_work"]), 0)
    test.assertLessEqual(int(row["completion_lower_bound"]), int(row["total"]))
    actual = int(row["bound_completion_tiles"])
    test.assertGreaterEqual(actual, bounds)
    test.assertEqual(actual + int(row["bound_skipped_tiles"]), bounds * tiles)
    early = int(row["bound_early_completions"])
    test.assertLessEqual(early, bounds)
    test.assertGreaterEqual(int(row["bound_skipped_classes"]), early)
    test.assertGreaterEqual(int(row["bound_skipped_tiles"]), early)
    test.assertEqual(bool(early), bool(int(row["bound_skipped_classes"])))


DOMINANCE_FIELDS = ("dominance_passes", "dominance_tiles", "dominance_pairs",
                    "dominance_class_cells", "dominance_removed", "dominance_work")


def assert_dominance(test, row):
    raw, profile, retained = (int(row[key]) for key in
                              ("derivations", "profile_retained_derivations", "retained_derivations"))
    test.assertLessEqual(retained, profile)
    test.assertLessEqual(profile, raw)
    test.assertGreaterEqual(retained, 1)
    passes, tiles, pairs, cells, removed, work = (int(row[key]) for key in DOMINANCE_FIELDS)
    if not passes:
        test.assertEqual((tiles, pairs, cells, removed, work), (0, 0, 0, 0, 0))
    else:
        classes, width = (int(row[key]) for key in ("classes", "max_tile_classes"))
        test.assertEqual(tiles, passes * ((classes + width - 1) // width))
        test.assertGreater(pairs, 0)
        test.assertGreaterEqual(cells, pairs)
        test.assertGreater(work, 0)
        test.assertGreaterEqual(int(row["work"]), work)
    test.assertEqual(bool(removed), retained < profile)
    if not int(row["profile_alternatives"]):
        test.assertEqual(profile, raw)
        test.assertEqual(tuple(row[key] for key in DOMINANCE_FIELDS), ("0",) * len(DOMINANCE_FIELDS))


def assert_default_response_cache(test, row, passes, occurrences=None):
    """These bounded CLI fixtures fit the default cache's complete class prefix."""
    classes, width, nodes = (int(row[key]) for key in ("classes", "max_tile_classes", "reachable_forms"))
    tiles = (classes + width - 1) // width
    assert_bound_completion(test, row)
    assert_attached_minima(test, row)
    assert_dominance(test, row)
    rejected = int(row["candidate_rejected"])
    processed = int(row["candidate_rejected_class_cells"])
    skipped_tiles = int(row["candidate_skipped_tiles"])
    test.assertEqual(int(row["class_derivation_cells"]), classes * int(row["derivations_scored"]) + processed)
    test.assertEqual(processed + int(row["candidate_skipped_classes"]), classes * rejected)
    test.assertLessEqual(rejected, int(row["derivations_pruned"]))
    if row["branched"] == "0":
        for field in CANDIDATE_FIELDS:
            test.assertEqual(row[field], "0", field)
    else:
        eligible_full = int(row["derivations_scored"]) - 1
        candidate_tiles = (eligible_full + rejected) * tiles - skipped_tiles
        test.assertEqual(int(row["candidate_completion_tiles"]), candidate_tiles)
        test.assertEqual(int(row["candidate_checks"]), candidate_tiles - eligible_full)
        test.assertGreaterEqual(processed, rejected)
        test.assertGreaterEqual(int(row["candidate_skipped_classes"]), rejected)
        test.assertGreaterEqual(skipped_tiles, rejected)
    full_passes = passes - int(row["bound_passes"])
    requests = tiles * full_passes + int(row["bound_completion_tiles"]) + rejected * tiles - skipped_tiles
    consumed = classes * full_passes + int(row["bound_class_cells"]) + processed
    if int(row["derivations"]) == 1:
        for field in RESPONSE_FIELDS:
            test.assertEqual(row[field], "0", field)
        test.assertEqual(int(row["tiles"]), tiles * passes)
        test.assertEqual(int(row["node_class_cells"]), nodes * classes * passes)
        return
    forms = int(row["response_forms"])
    cells = forms * classes
    test.assertGreater(forms, 0)
    test.assertLessEqual(cells, 65536)
    test.assertEqual(int(row["response_cached_classes"]), classes)
    test.assertEqual(int(row["response_capacity_cells"]), cells)
    test.assertEqual(int(row["response_requests"]), requests)
    test.assertEqual(int(row["response_hit_tiles"]), requests - tiles)
    test.assertEqual(int(row["response_fill_cells"]), cells)
    test.assertEqual(int(row["response_restore_cells"]), forms * (consumed - classes))
    # Native message records and allocation headers are 16 bytes on this LP64
    # fixture platform; IDs retain their original occurrence-sized capacity.
    id_bytes = int(row["response_copy_bytes"]) - 16 * forms * consumed
    test.assertGreaterEqual(id_bytes, forms * 8)
    test.assertEqual(id_bytes % 8, 0)
    if occurrences is not None:
        test.assertEqual(id_bytes, occurrences * 8)
    test.assertEqual(int(row["response_capacity_bytes"]), id_bytes + 16 + cells * 16 + 16)
    test.assertEqual(int(row["tiles"]), int(row["response_requests"]) - int(row["response_hit_tiles"]))
    test.assertEqual(int(row["tiles"]), tiles)
    test.assertEqual(int(row["node_class_cells"]), nodes * classes)
    test.assertGreater(int(row["response_prepare_work"]), 0)
    test.assertGreaterEqual(int(row["response_work"]), int(row["response_prepare_work"]))
    test.assertGreaterEqual(int(row["work"]), int(row["response_work"]))


class RsJointCli(unittest.TestCase):
    def invoke(self, source="", flags=()):
        return subprocess.run([str(OPTIONS.larch3), *LIMITS, *flags], input=source,
                              text=True, capture_output=True, timeout=30)

    @staticmethod
    def rows(actual, tag):
        return [dict(item.split("=", 1) for item in line.split() if "=" in item)
                for line in actual.stdout.splitlines() if line.startswith(tag)]

    def test_gap_exact_winner_independent_rescore_flattened_source_retirement(self):
        with tempfile.TemporaryDirectory(prefix="ogi-joint-cli-") as temporary:
            root = Path(temporary); a, b = root / "a.pb", root / "b.pb"
            a.write_bytes(fixture()); b.write_bytes(fixture(True))
            source = (prefix(a, b) + 'rs_envelopes(grammar);rs_optimize(winner,grammar);rs_drop(grammar);objects;'
                      'rs_score(winner);rs_envelopes(winner);rs_context(winner,0);'
                      'rs_optimize(second,winner);rs_drop(winner);rs_score(second);objects;rs_drop(second);objects;')
            for storage in ("chain", "cdra"):
                for workers in ("1", "4"):
                    for tile in ("1", "4"):
                        actual = self.invoke(source, ("--storage", storage, "--workers", workers, "--tile-sites", tile))
                        with self.subTest(storage=storage, workers=workers, tile=tile):
                            self.assertEqual((actual.returncode, actual.stderr), (0, ""), actual.stdout)
                            rows = self.rows(actual, "rs_optimize "); self.assertEqual(len(rows), 2, actual.stdout)
                            row = rows[0]
                            expected = {"status": "complete", "scope": "current_root_product_exact", "domain": "derivations",
                                        "total": "9", "ua": "0", "verified_total": "9", "verified_ua": "0", "scoped_optimal": "1", "verified": "1",
                                        "verification_completed": "1", "completed": "1", "prepared": "1", "published": "1", "classes": "2", "classes_completed": "2",
                                        "sites": "7", "logical_leaves": "6", "root_partitions": "1", "derivations": "4", "retained_derivations": "2", "derivations_scored": "2",
                                        "profile_alternatives": "4", "profile_groups": "3", "profile_removed": "1", "profile_hash_cells": "8",
                                        "selected_derivation": "2", "selected_partition": "0", "selected_slots": "2", "materialized_nodes": "11", "class_derivation_cells": "4", "query_current_bytes": "0"}
                            self.assertEqual({key: row[key] for key in expected}, expected)
                            self.assertEqual(int(row["derivations_scored"]) + int(row["derivations_pruned"]), int(row["retained_derivations"]))
                            assert_default_response_cache(self, row, root_passes(row), occurrences=4)
                            self.assertEqual((rows[1]["derivations"], rows[1]["total"]), ("1", "9"))
                            assert_default_response_cache(self, rows[1], root_passes(rows[1]))
                            scores = self.rows(actual, "rs_score "); self.assertEqual([(r["total"], r["ua"]) for r in scores], [("9", "0"), ("9", "0")])
                            bounds = self.rows(actual, "rs_envelopes "); self.assertEqual([r["relaxed_total"] for r in bounds], ["7", "9"])
                            self.assertEqual(self.rows(actual, "rs_context ")[0]["identity_total"], "9")
                            self.assertTrue(all(key not in row for key in ("all_optimal", "global_optimal", "joint_lower_bound", "biological_improvement")))
                            inventory = self.rows(actual, "objects ")
                            self.assertEqual([(r["graphs"], r["folds"]) for r in inventory], [("0", "1"), ("0", "1"), ("0", "0")])
                            self.assertEqual(inventory[0]["private_reserved_bytes"], inventory[1]["private_reserved_bytes"])
                            self.assertEqual((inventory[-1]["private_owned_bytes"], inventory[-1]["private_reserved_bytes"]), ("0", "0"))

    def test_genuine_mixed_winner_TOTAL_tie_and_reference_ambiguity(self):
        with tempfile.TemporaryDirectory(prefix="ogi-joint-controls-") as temporary:
            root = Path(temporary); a, b = root / "a.pb", root / "b.pb"
            controls = (("mixed", "16", "2", "2"), ("ua_tie", "3", "1", "0"), ("ambiguity", "3", "3", "0"))
            for mode, total, ua, ordinal in controls:
                a.write_bytes(fixture(mode=mode)); b.write_bytes(fixture(True, mode))
                for workers in ("1", "4"):
                    actual = self.invoke(prefix(a, b) + 'rs_optimize(winner,grammar);rs_drop(grammar);rs_score(winner);', ("--workers", workers))
                    with self.subTest(mode=mode, workers=workers):
                        self.assertEqual((actual.returncode, actual.stderr), (0, ""), actual.stdout)
                        row = self.rows(actual, "rs_optimize ")[0]; independent = self.rows(actual, "rs_score ")[0]
                        self.assertEqual((row["total"], row["ua"], row["selected_derivation"]), (total, ua, ordinal))
                        self.assertEqual((independent["total"], independent["ua"]), (total, ua))
                        self.assertEqual((row["verified_total"], row["verified_ua"], row["published"]), (total, ua, "1"))
                        assert_default_response_cache(self, row, root_passes(row), occurrences=4)

    def test_authored_shape_check_only_and_runtime_prefix_without_false_publication(self):
        with tempfile.TemporaryDirectory(prefix="ogi-joint-errors-") as temporary:
            root = Path(temporary); script = root / "check.l3"
            script.write_text("rs_optimize(destination,absent);", encoding="ascii")
            actual = self.invoke(flags=("--check", "--script", str(script), "--script-mode", "submission"))
            self.assertEqual((actual.returncode, actual.stdout, actual.stderr), (0, "", ""))
            for malformed in ("rs_optimize();", "rs_optimize(a);", "rs_optimize(a,b,c);", "rs_optimize((a),b);", "rs_optimize(a,(b));", "rs_optimize(a,1);", "rs_optimize a,b;"):
                script.write_text("help;" + malformed, encoding="ascii")
                actual = self.invoke(flags=("--script", str(script), "--script-mode", "submission"))
                self.assertEqual(actual.returncode, 1, actual.stderr); self.assertEqual(actual.stdout, "")
                self.assertIn("committed_commands=0;", actual.stderr)
            a, b = root / "a.pb", root / "b.pb"; a.write_bytes(fixture()); b.write_bytes(fixture(True))
            for destination, grammar in (("grammar", "grammar"), ("winner", "absent")):
                actual = self.invoke(prefix(a, b) + f'rs_optimize({destination},{grammar});load(suffix,"{a}");')
                self.assertEqual(actual.returncode, 1, actual.stderr); self.assertIn("committed_commands=9;", actual.stderr)
                self.assertEqual(self.rows(actual, "rs_optimize "), []); self.assertNotIn("loaded suffix ", actual.stdout)
            actual = self.invoke(f'load(raw,"{a}");rs_optimize(winner,raw);load(suffix,"{a}");')
            self.assertEqual(actual.returncode, 1, actual.stderr); self.assertIn("committed_commands=1;", actual.stderr)
            self.assertEqual(self.rows(actual, "rs_optimize "), []); self.assertNotIn("loaded suffix ", actual.stdout)

    def test_class_whole_work_and_query_byte_censors_stop_without_witness(self):
        with tempfile.TemporaryDirectory(prefix="ogi-joint-censors-") as temporary:
            root = Path(temporary); a, b = root / "a.pb", root / "b.pb"
            a.write_bytes(fixture()); b.write_bytes(fixture(True))
            baseline = self.invoke(prefix(a, b) + 'rs_optimize(winner,grammar);')
            self.assertEqual((baseline.returncode, baseline.stderr), (0, ""), baseline.stdout)
            whole_work = int(self.rows(baseline, "rs_optimize ")[0]["work"])
            for flags in (("--max-active-sites", "1"), ("--max-node-site-work", str(whole_work - 1)),
                          ("--aggregate-bytes", str((200 << 20) - 1))):
                actual = self.invoke(prefix(a, b) + f'rs_optimize(winner,grammar);load(suffix,"{a}");', flags)
                self.assertEqual(actual.returncode, 1, actual.stderr); self.assertIn("committed_commands=9;", actual.stderr)
                self.assertEqual(self.rows(actual, "rs_optimize "), []); self.assertNotIn("loaded suffix ", actual.stdout)
                self.assertNotIn("ownership imbalance", actual.stderr)
            fixed = f'load(raw,"{a}");rs_fold(fixed,raw);drop(raw);'
            actual = self.invoke(fixed + f'rs_optimize(winner,fixed);load(suffix,"{a}");', ("--score-bytes", "64"))
            self.assertEqual(actual.returncode, 1, actual.stderr); self.assertIn("committed_commands=3;", actual.stderr)
            self.assertEqual(self.rows(actual, "rs_optimize "), []); self.assertNotIn("loaded suffix ", actual.stdout)
            self.assertNotIn("ownership imbalance", actual.stderr)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
