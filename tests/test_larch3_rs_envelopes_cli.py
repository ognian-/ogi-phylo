#!/usr/bin/env python3
"""Full-grammar class relaxations on independent tiny synthetic observations."""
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
    reference = "ACAGT" if mode == "ambiguity" else "AAAAAAA"
    parents, names, overrides = [], {}, {}
    def visit(tree, parent):
        node = len(parents) + 1
        parents.append(parent)
        if isinstance(tree, str):
            rank = ord(tree) - ord("a")
            names[node] = (f"{tree}-full-original-leaf",)
            for site in range(len(reference)):
                if mode == "ambiguity":
                    mask = 1 if site < 2 else (15 if site == 4 and rank == 0 else 3)
                elif mode == "all_c":
                    mask = 2
                else:
                    mask = 2 if (rank in (0, 1) if site < 2 else rank in (1, 2)) else 1
                overrides[node, site + 1] = mask
        else:
            visit(tree[0], node); visit(tree[1], node)
    visit((left, right), 0)
    return native_tree(reference, tuple(parents), overrides, names)


def grammar_prefix(a, b):
    return (f'load(raw_a,"{a}");rs_fold(left,raw_a);drop(raw_a);'
            f'load(raw_b,"{b}");rs_fold(right,raw_b);drop(raw_b);'
            'rs_union(grammar,left,right);rs_drop(left);rs_drop(right);')


class RsEnvelopesCli(unittest.TestCase):
    def invoke(self, source="", flags=()):
        return subprocess.run([str(OPTIONS.larch3), *LIMITS, *flags], input=source,
                              text=True, capture_output=True, timeout=30)

    @staticmethod
    def rows(actual, prefix):
        return [dict(item.split("=", 1) for item in line.split() if "=" in item)
                for line in actual.stdout.splitlines() if line.startswith(prefix)]

    def test_strict_relaxation_gap_scope_tiles_and_retired_sources(self):
        with tempfile.TemporaryDirectory(prefix="ogi-rs-envelope-cli-") as temporary:
            root = Path(temporary); a, b = root / "a.pb", root / "b.pb"
            a.write_bytes(fixture()); b.write_bytes(fixture(True))
            source = grammar_prefix(a, b) + 'rs_envelopes(grammar);objects;rs_drop(grammar);objects;'
            for storage in ("chain", "cdra"):
                for workers in ("1", "4"):
                    for tile in ("1", "4"):
                        actual = self.invoke(source, ("--storage", storage, "--workers", workers, "--tile-sites", tile))
                        with self.subTest(storage=storage, workers=workers, tile=tile):
                            self.assertEqual((actual.returncode, actual.stderr), (0, ""), actual.stdout)
                            rows = self.rows(actual, "rs_envelopes "); self.assertEqual(len(rows), 1, actual.stdout)
                            row = rows[0]
                            expected = {"status": "complete", "scope": "full_grammar_per_class_relaxation", "relaxed_total": "7",
                                        "inside_relaxation": "7", "reference_closure_adjustment": "0", "classes": "2",
                                        "classes_completed": "2", "sites": "7", "logical_leaves": "6", "reachable_forms": "21",
                                        "node_class_cells": "42", "query_current_bytes": "0", "completed": "1"}
                            self.assertEqual({key: row[key] for key in expected}, expected)
                            self.assertEqual(row["tiles"], "2" if tile == "1" else "1")
                            self.assertTrue(all(key not in row for key in ("total", "ua", "optimal", "joint_best", "class_id", "witness")))
                            self.assertNotIn("rs_envelope_row ", actual.stdout)
                            inventory = self.rows(actual, "objects ")
                            self.assertEqual([(r["graphs"], r["folds"]) for r in inventory], [("0", "1"), ("0", "0")])
                            self.assertEqual((inventory[-1]["private_owned_bytes"], inventory[-1]["private_reserved_bytes"]), ("0", "0"))

    def test_reference_masks_I_M_and_fixed_display_control(self):
        with tempfile.TemporaryDirectory(prefix="ogi-rs-envelope-controls-") as temporary:
            root = Path(temporary); a, b = root / "a.pb", root / "b.pb"
            a.write_bytes(fixture(mode="ambiguity")); b.write_bytes(fixture(True, "ambiguity"))
            actual = self.invoke(grammar_prefix(a, b) + 'rs_envelopes(grammar);')
            self.assertEqual((actual.returncode, actual.stderr), (0, ""), actual.stdout)
            row = self.rows(actual, "rs_envelopes ")[0]
            self.assertEqual(tuple(row[k] for k in ("relaxed_total", "inside_relaxation", "reference_closure_adjustment", "classes")), ("3", "0", "3", "5"))
            a.write_bytes(fixture(mode="all_c"))
            actual = self.invoke(f'load(raw,"{a}");rs_fold(fixed,raw);drop(raw);rs_score(fixed);rs_envelopes(fixed);')
            self.assertEqual((actual.returncode, actual.stderr), (0, ""), actual.stdout)
            score, row = self.rows(actual, "rs_score ")[0], self.rows(actual, "rs_envelopes ")[0]
            self.assertEqual((score["total"], score["ua"], row["relaxed_total"], row["inside_relaxation"], row["reference_closure_adjustment"]), ("7", "7", "7", "0", "7"))

    def test_shapes_class_budget_and_query_bytes_publish_no_partial_aggregate(self):
        with tempfile.TemporaryDirectory(prefix="ogi-rs-envelope-fail-") as temporary:
            root = Path(temporary); script = root / "check.l3"
            script.write_text("rs_envelopes(absent);", encoding="ascii")
            actual = self.invoke(flags=("--check", "--script", str(script), "--script-mode", "submission"))
            self.assertEqual((actual.returncode, actual.stdout, actual.stderr), (0, "", ""))
            for malformed in ("rs_envelopes();", "rs_envelopes(a,b);", "rs_envelopes(1);", "rs_envelopes((a));", "rs_envelopes a;"):
                script.write_text("help;" + malformed, encoding="ascii")
                actual = self.invoke(flags=("--script", str(script), "--script-mode", "submission"))
                self.assertEqual(actual.returncode, 1, actual.stderr); self.assertEqual(actual.stdout, "")
                self.assertIn("committed_commands=0;", actual.stderr)
            a, b = root / "a.pb", root / "b.pb"; a.write_bytes(fixture()); b.write_bytes(fixture(True))
            actual = self.invoke(grammar_prefix(a, b) + f'rs_envelopes(grammar);load(suffix,"{a}");', ("--max-active-sites", "1"))
            self.assertEqual(actual.returncode, 1, actual.stderr); self.assertIn("committed_commands=9;", actual.stderr)
            self.assertEqual(self.rows(actual, "rs_envelopes "), []); self.assertNotIn("loaded suffix ", actual.stdout)
            fixed = f'load(raw,"{a}");rs_fold(fixed,raw);drop(raw);'
            actual = self.invoke(fixed + f'rs_envelopes(fixed);load(suffix,"{a}");', ("--score-bytes", "64"))
            self.assertEqual(actual.returncode, 1, actual.stderr); self.assertIn("committed_commands=3;", actual.stderr)
            self.assertEqual(self.rows(actual, "rs_envelopes "), []); self.assertNotIn("loaded suffix ", actual.stdout)
            self.assertNotIn("ownership imbalance", actual.stderr)
            actual = self.invoke(f'load(raw,"{a}");rs_envelopes(raw);load(suffix,"{a}");')
            self.assertEqual(actual.returncode, 1, actual.stderr); self.assertIn("committed_commands=1;", actual.stderr)
            self.assertEqual(self.rows(actual, "rs_envelopes "), []); self.assertNotIn("loaded suffix ", actual.stdout)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
