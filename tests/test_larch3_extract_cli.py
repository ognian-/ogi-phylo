#!/usr/bin/env python3
"""Actual bounded fragment CLI workflow; native tests own exact rich payload proof."""

import argparse
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

from test_larch3_genome_access_cli import feedback_fixture


MIB = 1 << 20
LIMITS = ("--memory-bytes", str(64 * MIB), "--aggregate-bytes", str(512 * MIB),
          "--controller-bytes", str(32 * MIB), "--score-bytes", str(8 * MIB),
          "--output-bytes", str(32 * MIB), "--merge-bytes", str(32 * MIB),
          "--seed-bytes", str(8 * MIB), "--working-bytes", str(8 * MIB),
          "--max-search-nodes", "64", "--max-search-leaves", "8")


class ExtractCli(unittest.TestCase):
    def invoke(self, source="", flags=()):
        return subprocess.run([str(OPTIONS.larch3), *LIMITS, *flags], input=source,
                              text=True, capture_output=True, timeout=30)

    @staticmethod
    def rows(actual, prefix):
        return [dict(item.split("=", 1) for item in line.split() if "=" in item)
                for line in actual.stdout.splitlines() if line.startswith(prefix)]

    def test_three_owned_fragments_validate_after_both_inputs_drop(self):
        with tempfile.TemporaryDirectory(prefix="ogi-extract-cli-") as temporary:
            root = Path(temporary)
            fixture = root / "choices.pb"
            fixture.write_bytes(feedback_fixture())
            script = (f'load(source,"{fixture}");\n'
                      'sample_batch(parent,source,1979,12,1);\n'
                      'extract(reference,parent_0,1);\n'
                      'const node=1+1; extract(inner,parent_0,node);\n'
                      'extract(leaf,parent_0,9);\nobjects;\n'
                      'validate(parent_0,reference,inner,leaf);\nobjects;\n'
                      'drop(source);\ndrop(parent_0);\nvalidate(reference,inner,leaf);\nobjects;\n'
                      'drop(reference);\ndrop(inner);\ndrop(leaf);\nobjects;\nquit;\n')
            for storage in ("chain", "cdra"):
                for workers in ("1", "4"):
                    actual = self.invoke(script, ("--storage", storage, "--workers", workers))
                    with self.subTest(storage=storage, workers=workers):
                        self.assertEqual(actual.returncode, 0, actual.stderr)
                        self.assertEqual(actual.stderr, "")
                        extraction = self.rows(actual, "extracted ")
                        self.assertEqual(len(extraction), 3)
                        expected = ((1, 0, 0, 1, 16, 16, 8, 0, 19),
                                    (2, 1, 1, 2, 9, 8, 4, 3, 8),
                                    (9, 4, 8, 5, 6, 2, 1, 3, 2))
                        for row, values in zip(extraction, expected):
                            keys = ("source_node", "source_parent", "source_edge", "preorder_begin", "preorder_end",
                                    "extraction_nodes", "extraction_leaves", "boundary_entries", "output_mutations")
                            self.assertEqual(tuple(int(row[key]) for key in keys), values)
                            self.assertEqual(row["output_mutations"], row["output_alleles"])
                            self.assertEqual((row["published"], row["verified"], row["cancelled"], row["controller_current_bytes"]), ("1", "1", "0", "0"))
                            self.assertGreater(int(row["output_current_bytes"]), 0)
                            self.assertEqual((row["atlas_nodes"], row["atlas_edges"], row["atlas_leaves"]), ("16", "15", "8"))
                        inventory = self.rows(actual, "objects ")
                        self.assertEqual([row["graphs"] for row in inventory], ["5", "5", "3", "0"])
                        self.assertEqual(inventory[0], inventory[1])
                        self.assertTrue(all(row["loads"] == "1" and row["inspections"] == "0" for row in inventory))
                        objects = self.rows(actual, "object ")
                        self.assertEqual(sum(row["kind"] == "anchored_fragment" for row in objects), 9)
                        validation = self.rows(actual, "validated ")
                        self.assertEqual([row["count"] for row in validation], ["4", "3"])
                        self.assertEqual([row["workers_used"] for row in validation], [workers, "1" if workers == "1" else "3"])
                        self.assertTrue(all(row["succeeded"] == row["count"] and row["failed"] == "0" for row in validation))

    def test_fragments_are_not_complete_tree_inputs_even_with_reference_ua(self):
        with tempfile.TemporaryDirectory(prefix="ogi-extract-unsupported-") as temporary:
            root = Path(temporary)
            fixture = root / "choices.pb"
            fixture.write_bytes(feedback_fixture())
            saved = root / "unsupported.pb"
            suffix = root / "suffix-must-not-run.pb"
            operations = ("sample(out,fragment,1979,12);", "sample_batch(out,fragment,1979,12,1);",
                          "merge(out,fragment);", f'save(fragment,"{saved}");',
                          "begin(run,fragment,1,2,3,1,1,1,2718);", "clades(fragment,0,2,8,32,4);",
                          "extract(out,fragment,1);", "fitch(out,fragment);", "spr(out,2718,12,1,fragment);")
            for anchor in (1, 2):
                for operation in operations:
                    source = (f'load(source,"{fixture}");\nsample(parent,source,1979,12);\n'
                              f'extract(fragment,parent,{anchor});\n{operation}\nsave(source,"{suffix}");\n')
                    actual = self.invoke(source)
                    with self.subTest(anchor=anchor, operation=operation):
                        self.assertEqual(actual.returncode, 1, actual.stderr)
                        self.assertIn("committed_commands=3;", actual.stderr)
                        self.assertEqual(len(self.rows(actual, "extracted ")), 1)
                        self.assertFalse(saved.exists())
                        self.assertFalse(suffix.exists())
                        self.assertNotIn("ownership imbalance", actual.stderr)

    def test_check_only_and_runtime_node_domains_remain_distinct(self):
        with tempfile.TemporaryDirectory(prefix="ogi-extract-check-") as temporary:
            root = Path(temporary)
            script = root / "check.l3"
            for source in ("const node=(1+1); extract(out,absent,node);", "extract(out,absent,0);",
                           'const input="/definitely/missing.pb"; load(source,input); extract(out,source,18446744073709551615);'):
                script.write_text(source, encoding="ascii")
                actual = self.invoke(flags=("--check", "--script", str(script), "--script-mode", "submission"))
                self.assertEqual(actual.returncode, 0, actual.stderr)
                self.assertEqual(actual.stdout, "")
                self.assertEqual(actual.stderr, "")
            for source in ("extract();", "extract(a,b);", "extract(a,b,-1);", "extract(a,b,1+);", "extract(a,b,1,2);"):
                script.write_text("help; " + source, encoding="ascii")
                actual = self.invoke(flags=("--script", str(script), "--script-mode", "submission"))
                self.assertEqual(actual.returncode, 1, actual.stderr)
                self.assertEqual(actual.stdout, "")
                self.assertIn("committed_commands=0;", actual.stderr)
            fixture = root / "choices.pb"
            fixture.write_bytes(feedback_fixture())
            actual = self.invoke(f'load(source,"{fixture}");\nsample(parent,source,1979,12);\nextract(out,parent,0);\ndrop(parent);\n')
            self.assertEqual(actual.returncode, 1, actual.stderr)
            self.assertIn("committed_commands=2;", actual.stderr)
            self.assertEqual(self.rows(actual, "extracted "), [])


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
