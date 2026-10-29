#!/usr/bin/env python3
"""Fixed-carrier context queries through authored syntax, synthetic only."""
import argparse
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from test_larch3_extract_cli import LIMITS
from test_larch3_rs_score_cli import native_tree

def fixture(alternate=False):
    part = (("a", "b"), "c") if alternate else ("a", ("b", "c"))
    parents, names, overrides = [], {}, {}
    def visit(node, parent):
        ident = len(parents) + 1; parents.append(parent)
        if isinstance(node, str):
            rank = ord(node) - ord("a"); names[ident] = (f"{node}-full-context-leaf",)
            for site in range(4):
                mask = (1 if site == 0 and rank >= 3 else 2) if site < 3 else (3, 15, 4, 2, 6)[rank]
                overrides[ident, site + 1] = mask
        else:
            visit(node[0], ident); visit(node[1], ident)
    visit(((part, "d"), "e"), 0)
    return native_tree("AACT", tuple(parents), overrides, names)

def prefix(path):
    return f'load(raw,"{path}");rs_fold(carrier,raw);drop(raw);'

class RsContextCli(unittest.TestCase):
    def invoke(self, source="", flags=()):
        return subprocess.run([str(OPTIONS.larch3), *LIMITS, *flags], input=source,
                              text=True, capture_output=True, timeout=30)

    @staticmethod
    def rows(actual, tag):
        return [dict(item.split("=", 1) for item in line.split() if "=" in item)
                for line in actual.stdout.splitlines() if line.startswith(tag)]

    def test_root_internal_leaf_expressions_and_tiled_transient_cleanup(self):
        with tempfile.TemporaryDirectory(prefix="ogi-rs-context-cli-") as temporary:
            path = Path(temporary) / "carrier.pb"; path.write_bytes(fixture())
            source = (prefix(path) + 'const part=(1+2)*2;objects;rs_context(carrier,part+0);'
                      'rs_context(carrier,4+4);rs_context(carrier,0);objects;rs_drop(carrier);objects;')
            for storage in ("chain", "cdra"):
                for workers in ("1", "4"):
                    for tile in ("1", "4"):
                        actual = self.invoke(source, ("--storage", storage, "--workers", workers, "--tile-sites", tile))
                        with self.subTest(storage=storage, workers=workers, tile=tile):
                            self.assertEqual((actual.returncode, actual.stderr), (0, ""), actual.stdout)
                            rows = self.rows(actual, "rs_context "); self.assertEqual(len(rows), 3, actual.stdout)
                            self.assertEqual([(r["cut"], r["root_cut"], r["part_leaves"], r["outside_steps"]) for r in rows], [("6", "0", "3", "8"), ("8", "1", "5", "0"), ("0", "0", "1", "12")])
                            self.assertEqual(rows[1]["parent"], str((1 << 64) - 1))
                            for row in rows:
                                expected = {"status": "complete", "scope": "fixed_carrier_context", "cut_domain": "local_fold_node",
                                            "identity_total": "4", "baseline_total": "4", "baseline_ua": "2", "classes": "4", "classes_completed": "4",
                                            "sites": "4", "logical_leaves": "5", "carrier_forms": "9", "node_class_cells": "36",
                                            "outside_excludes_part": "1", "outside_excludes_edge": "1", "incoming_includes_edge": "1",
                                            "prepared": "1", "completed": "1", "output_current_bytes": "0", "query_current_bytes": "0"}
                                self.assertEqual({key: row[key] for key in expected}, expected)
                                self.assertEqual(row["tiles"], "4" if tile == "1" else "1")
                                self.assertTrue(all(key not in row for key in ("candidate_total", "joint_optimum", "witness", "outside_0", "incoming_0")))
                            inventory = self.rows(actual, "objects ")
                            self.assertEqual([(r["graphs"], r["folds"]) for r in inventory], [("0", "1"), ("0", "1"), ("0", "0")])
                            self.assertEqual(inventory[0]["private_owned_bytes"], inventory[1]["private_owned_bytes"])
                            self.assertEqual((inventory[-1]["private_owned_bytes"], inventory[-1]["private_reserved_bytes"]), ("0", "0"))

    def test_check_only_shape_order_and_native_cut_domain(self):
        with tempfile.TemporaryDirectory(prefix="ogi-rs-context-shapes-") as temporary:
            root = Path(temporary); script = root / "check.l3"
            script.write_text("const cut=(1+2)*2;rs_context(absent,cut+0);", encoding="ascii")
            actual = self.invoke(flags=("--check", "--script", str(script), "--script-mode", "submission"))
            self.assertEqual((actual.returncode, actual.stdout, actual.stderr), (0, "", ""))
            for malformed in ("rs_context();", "rs_context(a);", "rs_context(a,1,2);", "rs_context((a),1/0);", "rs_context(a,1+);", "rs_context(a,);", "rs_context(a,-1);"):
                script.write_text("help;" + malformed, encoding="ascii")
                actual = self.invoke(flags=("--script", str(script), "--script-mode", "submission"))
                self.assertEqual(actual.returncode, 1, actual.stderr); self.assertEqual(actual.stdout, "")
                self.assertIn("committed_commands=0;", actual.stderr)
                if malformed == "rs_context((a),1/0);":
                    self.assertNotIn("division", actual.stderr.lower())
            path = root / "carrier.pb"; path.write_bytes(fixture())
            for cut in ("99", "18446744073709551615"):
                actual = self.invoke(prefix(path) + f'rs_context(carrier,{cut});load(suffix,"{path}");')
                self.assertEqual(actual.returncode, 1, actual.stderr); self.assertIn("committed_commands=3;", actual.stderr)
                self.assertEqual(self.rows(actual, "rs_context "), []); self.assertNotIn("loaded suffix ", actual.stdout)

    def test_bounded_or_wrong_kind_queries_publish_no_context_and_stop_suffix(self):
        with tempfile.TemporaryDirectory(prefix="ogi-rs-context-failures-") as temporary:
            root = Path(temporary); a, b = root / "a.pb", root / "b.pb"; a.write_bytes(fixture()); b.write_bytes(fixture(True))
            for flags in (("--score-bytes", "64"), ("--max-active-sites", "3"), ("--aggregate-bytes", str((136 << 20) - 1))):
                actual = self.invoke(prefix(a) + f'rs_context(carrier,6);load(suffix,"{a}");', flags)
                self.assertEqual(actual.returncode, 1, actual.stderr); self.assertIn("committed_commands=3;", actual.stderr)
                self.assertEqual(self.rows(actual, "rs_context "), []); self.assertNotIn("loaded suffix ", actual.stdout)
                self.assertNotIn("ownership imbalance", actual.stderr)
            actual = self.invoke(f'load(raw,"{a}");rs_context(raw,6);load(suffix,"{a}");')
            self.assertEqual(actual.returncode, 1, actual.stderr); self.assertIn("committed_commands=1;", actual.stderr)
            self.assertEqual(self.rows(actual, "rs_context "), []); self.assertNotIn("loaded suffix ", actual.stdout)
            source = prefix(a) + f'load(other_raw,"{b}");rs_fold(other,other_raw);drop(other_raw);rs_union(grammar,carrier,other);'
            actual = self.invoke(source + f'rs_context(grammar,6);load(suffix,"{a}");')
            self.assertEqual(actual.returncode, 1, actual.stderr); self.assertIn("committed_commands=7;", actual.stderr)
            self.assertEqual(self.rows(actual, "rs_context "), []); self.assertNotIn("loaded suffix ", actual.stdout)
            self.assertNotIn("ownership imbalance", actual.stderr)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
