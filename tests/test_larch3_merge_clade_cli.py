#!/usr/bin/env python3
"""Actual checked clade-publication commands; native tests own full science."""

import argparse
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

from test_larch3_extract_cli import LIMITS
from test_larch3_fragment_spr_cli import fragment_fixture


class MergeCladeCli(unittest.TestCase):
    def invoke(self, source="", flags=()):
        return subprocess.run([str(OPTIONS.larch3), *LIMITS, *flags], input=source,
                              text=True, capture_output=True, timeout=30)

    @staticmethod
    def rows(actual, prefix):
        return [dict(part.split("=", 1) for part in line.split() if "=" in part)
                for line in actual.stdout.splitlines() if line.startswith(prefix)]

    def test_original_plus_substitution_and_source_free_whole_consumers(self):
        with tempfile.TemporaryDirectory(prefix="ogi-merge-clade-cli-") as temporary:
            root = Path(temporary)
            fixture = root / "literal.pb"
            fixture.write_bytes(fragment_fixture())
            for storage in ("chain", "cdra"):
                for workers in ("1", "4"):
                    with self.subTest(storage=storage, workers=workers):
                        saved = root / f"whole-{storage}-{workers}.pb"
                        script = (f'load(source,"{fixture}");\nsample(parent,source,1979,12);\n'
                                  'extract_many(part,parent,2,4,6,1);\nfitch(assigned,part_0);\n'
                                  'spr(improved,2718,12,4,assigned_0);\n'
                                  'merge_clade(raw,parent,2,part_0);\ndrop(raw);\n'
                                  'merge_clade(whole,parent,1,part_3);\ndrop(whole);\n'
                                  'merge_clade(single,parent,6,part_2);\ndrop(single);\n'
                                  'const node=(1+\n1); merge_clade(joined,parent,node,improved_0);\nobjects;\n'
                                  'validate(joined);\ndrop(source);\ndrop(parent);\ndrop(part_0);\n'
                                  'drop(part_1);\ndrop(part_2);\ndrop(part_3);\ndrop(assigned_0);\ndrop(improved_0);\n'
                                  'objects;\nvalidate(joined);\nsample_batch(children,joined,1979,12,2);\n'
                                  f'merge(copy,joined);\nsave(copy,"{saved}");\n'
                                  'drop(joined);\nvalidate(copy,children_0,children_1);\n'
                                  'drop(copy);\ndrop(children_0);\ndrop(children_1);\nobjects;\nquit;\n')
                        flags = ("--storage", storage, "--workers", workers,
                                 "--fitch-genome-access", "stream-bulk", "--fitch-emission", "journal")
                        actual = self.invoke(script, flags)
                        self.assertEqual((actual.returncode, actual.stderr), (0, ""), actual.stderr)
                        rows = self.rows(actual, "merge_clade ")
                        self.assertEqual(len(rows), 4)
                        for row in rows:
                            self.assertEqual((row["workers_requested"], row["workers_used"], row["graphs_added"], row["add_calls"], row["add_successes"], row["anchored_calls"], row["anchored_successes"]),
                                             (workers, "1", "2", "1", "1", "1", "1"))
                            for phase in ("atlas_prepared", "merger_initialized", "source_bound", "anchor_prepared", "added", "snapshot_attempted", "snapshot_complete", "validated", "published"):
                                self.assertEqual(row[phase], "1")
                            self.assertEqual((row["cancelled"], row["controller_current_bytes"], row["merger_current_bytes"]), ("0", "0", "0"))
                            self.assertGreater(int(row["output_current_bytes"]), 0)
                            self.assertEqual(row["output_nodes"], row["nodes_checked"])
                            self.assertEqual(row["output_edges"], row["edges_checked"])
                        self.assertEqual([(row["output_nodes"], row["output_edges"]) for row in rows[:3]], [("10", "9")] * 3)
                        # Successful native ingestion is not a novelty flag:
                        # the three unchanged substitutions above are idempotent.
                        self.assertGreater(int(rows[3]["output_nodes"]), 10)
                        self.assertGreater(int(rows[3]["output_edges"]), 9)
                        self.assertEqual((rows[3]["source_node"], rows[3]["subtree_nodes"], rows[3]["subtree_leaves"], rows[3]["boundary_entries"]), ("2", "7", "4", "1"))
                        spr = self.rows(actual, "spr_job ")[0]
                        self.assertEqual((spr["initial_score"], spr["final_score"], spr["accepted"]), ("2", "1", "1"))
                        inventory = self.rows(actual, "objects ")
                        self.assertEqual([row["graphs"] for row in inventory], ["9", "1", "0"])
                        self.assertTrue(all(row["loads"] == "1" and row["inspections"] == "0" for row in inventory))
                        objects = self.rows(actual, "object ")
                        self.assertEqual(objects[-1]["kind"], "merged_result")
                        final = inventory[-1]
                        self.assertEqual((final["main_owned_bytes"], final["private_owned_bytes"], final["private_reserved_bytes"], final["owned_bytes"]), ("192", "0", "0", "192"))
                        self.assertTrue(all(row["succeeded"] == row["count"] for row in self.rows(actual, "validated ")))
                        samples = self.rows(actual, "sample_job ")
                        self.assertEqual([(row["selected_nodes"], row["selected_edges"]) for row in samples], [("10", "9")] * 2)
                        self.assertTrue(saved.exists() and saved.stat().st_size > 0)
                        reloaded = self.invoke(f'load(reloaded,"{saved}");\nvalidate(reloaded);\ndrop(reloaded);\nquit;\n', flags)
                        self.assertEqual((reloaded.returncode, reloaded.stderr), (0, ""), reloaded.stderr)
                        self.assertEqual(self.rows(reloaded, "validated ")[0]["succeeded"], "1")

    def test_runtime_rejection_keeps_committed_prefix_and_suppresses_suffix(self):
        with tempfile.TemporaryDirectory(prefix="ogi-merge-clade-failure-") as temporary:
            root = Path(temporary)
            fixture, suffix = root / "source.pb", root / "suffix.pb"
            fixture.write_bytes(fragment_fixture())
            cases = (("extract_many(parts,parent,4,5);\nmerge_clade(out,parent,4,parts_1);", (), 3),
                     ("extract(fragment,parent,2);\nmerge_clade(out,source,2,fragment);", (), 3),
                     ("extract(fragment,parent,2);\nmerge_clade(out,parent,0,fragment);", (), 3),
                     ("extract(fragment,parent,2);\nmerge_clade(out,parent,2,fragment);", ("--merge-bytes", "1"), 3))
            for tail, flags, committed in cases:
                with self.subTest(tail=tail, flags=flags):
                    source = (f'load(source,"{fixture}");\nsample(parent,source,1979,12);\n'
                              f'{tail}\nsave(source,"{suffix}");\n')
                    actual = self.invoke(source, flags)
                    self.assertEqual(actual.returncode, 1, actual.stderr)
                    self.assertIn(f"committed_commands={committed};", actual.stderr)
                    self.assertEqual(self.rows(actual, "merge_clade "), [])
                    self.assertFalse(suffix.exists())
                    self.assertNotIn("ownership imbalance", actual.stderr)

    def test_pure_expression_checking_and_full_submission_preflight(self):
        with tempfile.TemporaryDirectory(prefix="ogi-merge-clade-check-") as temporary:
            root = Path(temporary)
            script, absent, output = root / "check.l3", root / "missing.pb", root / "never.pb"
            valid = ("const node=(1+1)*2; merge_clade(out,parent,node,fragment);",
                     "merge_clade(out,parent,0,fragment);",
                     "merge_clade(out,parent,18446744073709551615,fragment);",
                     f"merge_clade({'x' * 63},parent,2,fragment);")
            for source in valid:
                script.write_text(source, encoding="ascii")
                actual = self.invoke(flags=("--check", "--script", str(script), "--script-mode", "submission"))
                self.assertEqual((actual.returncode, actual.stdout, actual.stderr), (0, "", ""))
            invalid = ("merge_clade();", "merge_clade(out,parent,1);", "merge_clade(out,parent,1,fragment,extra);",
                       "merge_clade(out,parent,-1,fragment);", "merge_clade(out,parent,1+,fragment);",
                       "const node=\"path\"; merge_clade(out,parent,node,fragment);",
                       f"merge_clade({'x' * 64},parent,2,fragment);")
            for source in invalid:
                script.write_text(f'load(source,"{absent}"); {source} save(source,"{output}");', encoding="ascii")
                actual = self.invoke(flags=("--script", str(script), "--script-mode", "submission"))
                self.assertEqual((actual.returncode, actual.stdout), (1, ""))
                self.assertIn("committed_commands=0;", actual.stderr)
                self.assertFalse(output.exists())
                self.assertNotIn("cannot open", actual.stderr)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
