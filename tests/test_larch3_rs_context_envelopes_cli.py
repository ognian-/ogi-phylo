#!/usr/bin/env python3
"""Selected-slot contextual bounds on independent tiny synthetic observations."""
import argparse
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from test_larch3_extract_cli import LIMITS
from test_larch3_rs_envelopes_cli import fixture


def prefix(a, b, retire=True):
    return (f'load(raw_a,"{a}");rs_fold(carrier,raw_a);drop(raw_a);'
            f'load(raw_b,"{b}");rs_fold(other,raw_b);drop(raw_b);'
            'rs_union(grammar,carrier,other);' + ('rs_drop(other);' if retire else ''))


class ContextEnvelopesCli(unittest.TestCase):
    def invoke(self, source="", flags=()):
        return subprocess.run([str(OPTIONS.larch3), *LIMITS, *flags], input=source,
                              text=True, capture_output=True, timeout=30)

    @staticmethod
    def rows(actual, prefix_text):
        return [dict(item.split("=", 1) for item in line.split() if "=" in item)
                for line in actual.stdout.splitlines() if line.startswith(prefix_text)]

    def test_selected_language_strict_bound_tiles_and_transient_inventory(self):
        with tempfile.TemporaryDirectory(prefix="ogi-context-envelope-") as temporary:
            root = Path(temporary); a, b = root / "a.pb", root / "b.pb"
            a.write_bytes(fixture()); b.write_bytes(fixture(True))
            source = (prefix(a, b, False) + 'const c=1+6;const p=0;const s=0;'
                      'rs_context_envelopes(carrier,c,other,p,s);rs_drop(other);objects;'
                      'rs_context_envelopes(carrier,c+0,grammar,p+0,s*1);objects;'
                      'rs_drop(carrier);rs_drop(grammar);objects;')
            for storage in ("chain", "cdra"):
                for workers in ("1", "4"):
                    for tile in ("1", "4"):
                        actual = self.invoke(source, ("--storage", storage, "--workers", workers, "--tile-sites", tile))
                        with self.subTest(storage=storage, workers=workers, tile=tile):
                            self.assertEqual((actual.returncode, actual.stderr), (0, ""), actual.stdout)
                            rows = self.rows(actual, "rs_context_envelopes ")
                            self.assertEqual(len(rows), 2, actual.stdout)
                            self.assertEqual(rows[0]["contextual_relaxation"], "9")
                            row = rows[1]
                            expected = {"status": "complete", "scope": "context_per_class_relaxation", "domain": "selected_root_slot",
                                        "contextual_relaxation": "7", "inside_relaxation": "7", "context_adjustment": "0",
                                        "cut": "7", "root_partition": "0", "root_slot": "0", "listed_alternatives": "2", "part_leaves": "3",
                                        "classes": "2", "classes_completed": "2", "sites": "7", "logical_leaves": "6", "reachable_forms": "10",
                                        "node_class_cells": "20", "compatible": "1", "compatibility_completed": "1", "rows_retained": "0",
                                        "output_current_bytes": "0", "query_current_bytes": "0", "completed": "1"}
                            self.assertEqual({key: row[key] for key in expected}, expected)
                            self.assertEqual(row["tiles"], "2" if tile == "1" else "1")
                            self.assertEqual(int(row["work"]), int(row["preparation_work"]) + int(row["analysis_work"]))
                            self.assertTrue(all(key not in row for key in ("total", "ua", "joint_best", "optimal", "witness", "class_id")))
                            inventory = self.rows(actual, "objects ")
                            self.assertEqual([(r["graphs"], r["folds"]) for r in inventory], [("0", "2"), ("0", "2"), ("0", "0")])
                            for key in ("private_owned_bytes", "private_reserved_bytes", "owned_bytes"):
                                self.assertEqual(inventory[0][key], inventory[1][key])
                            self.assertEqual((inventory[-1]["private_owned_bytes"], inventory[-1]["private_reserved_bytes"]), ("0", "0"))

    def test_authored_shape_names_before_all_noncontiguous_folds_and_cut_domain(self):
        with tempfile.TemporaryDirectory(prefix="ogi-context-envelope-shape-") as temporary:
            root = Path(temporary); script = root / "check.l3"
            script.write_text("const c=7;rs_context_envelopes(absent,c,also_absent,0,0);", encoding="ascii")
            actual = self.invoke(flags=("--check", "--script", str(script), "--script-mode", "submission"))
            self.assertEqual((actual.returncode, actual.stdout, actual.stderr), (0, "", ""))
            malformed = ("rs_context_envelopes();", "rs_context_envelopes(a,7,b,0);", "rs_context_envelopes(a,7,b,0,0,0);",
                         "rs_context_envelopes((a),1/0,b,0,0);", "rs_context_envelopes(a,1/0,(b),0,0);",
                         "rs_context_envelopes(a,7,b,1+,0);", "rs_context_envelopes(a,7,b,0,);", "rs_context_envelopes(a,-1,b,0,0);")
            for source in malformed:
                script.write_text("help;" + source, encoding="ascii")
                actual = self.invoke(flags=("--script", str(script), "--script-mode", "submission"))
                self.assertEqual(actual.returncode, 1, actual.stderr); self.assertEqual(actual.stdout, "")
                self.assertIn("committed_commands=0;", actual.stderr)
                if "1/0" in source:
                    self.assertNotIn("division", actual.stderr.lower())
            a, b = root / "a.pb", root / "b.pb"; a.write_bytes(fixture()); b.write_bytes(fixture(True))
            for call in ("carrier,99,grammar,0,0", "carrier,7,grammar,99,0", "carrier,7,grammar,0,99",
                         "carrier,7,grammar,0,1", "carrier,10,grammar,0,0", "grammar,7,grammar,0,0"):
                actual = self.invoke(prefix(a, b) + f'rs_context_envelopes({call});load(suffix,"{a}");')
                self.assertEqual(actual.returncode, 1, actual.stderr); self.assertIn("committed_commands=8;", actual.stderr)
                self.assertEqual(self.rows(actual, "rs_context_envelopes "), []); self.assertNotIn("loaded suffix ", actual.stdout)

    def test_bounded_or_wrong_kind_queries_publish_no_bound_and_stop_suffix(self):
        with tempfile.TemporaryDirectory(prefix="ogi-context-envelope-limits-") as temporary:
            root = Path(temporary); a, b = root / "a.pb", root / "b.pb"
            a.write_bytes(fixture()); b.write_bytes(fixture(True))
            actual = self.invoke(prefix(a, b) + f'rs_context_envelopes(carrier,7,grammar,0,0);load(suffix,"{a}");',
                                 ("--max-active-sites", "1"))
            self.assertEqual(actual.returncode, 1, actual.stderr); self.assertIn("committed_commands=8;", actual.stderr)
            self.assertEqual(self.rows(actual, "rs_context_envelopes "), []); self.assertNotIn("loaded suffix ", actual.stdout)
            fixed = f'load(raw,"{a}");rs_fold(carrier,raw);drop(raw);'
            actual = self.invoke(fixed + f'rs_context_envelopes(carrier,7,carrier,0,0);load(suffix,"{a}");', ("--score-bytes", "64"))
            self.assertEqual(actual.returncode, 1, actual.stderr); self.assertIn("committed_commands=3;", actual.stderr)
            self.assertEqual(self.rows(actual, "rs_context_envelopes "), []); self.assertNotIn("loaded suffix ", actual.stdout)
            self.assertNotIn("ownership imbalance", actual.stderr)
            actual = self.invoke(f'load(raw,"{a}");rs_context_envelopes(raw,7,raw,0,0);load(suffix,"{a}");')
            self.assertEqual(actual.returncode, 1, actual.stderr); self.assertIn("committed_commands=1;", actual.stderr)
            self.assertEqual(self.rows(actual, "rs_context_envelopes "), []); self.assertNotIn("loaded suffix ", actual.stdout)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
