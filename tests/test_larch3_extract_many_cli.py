#!/usr/bin/env python3
"""Actual small shared-atlas command controls; native tests own full payload proof."""

import argparse
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

from test_larch3_extract_cli import LIMITS
from test_larch3_genome_access_cli import feedback_fixture


class ExtractManyCli(unittest.TestCase):
    def invoke(self, source="", flags=()):
        return subprocess.run([str(OPTIONS.larch3), *LIMITS, *flags], input=source,
                              text=True, capture_output=True, timeout=30)

    @staticmethod
    def rows(actual, prefix):
        return [dict(item.split("=", 1) for item in line.split() if "=" in item)
                for line in actual.stdout.splitlines() if line.startswith(prefix)]

    def test_counts_expressions_duplicate_owners_fitch_and_source_free_survivors(self):
        with tempfile.TemporaryDirectory(prefix="ogi-extract-many-cli-") as temporary:
            fixture = Path(temporary) / "choices.pb"
            fixture.write_bytes(feedback_fixture())
            expressions = ("first", "(\ninner)", "leaf", "inner")
            expected = ((1, 0, 0, 1, 16, 16, 8, 0, 19),
                        (2, 1, 1, 2, 9, 8, 4, 3, 8),
                        (9, 4, 8, 5, 6, 2, 1, 3, 2),
                        (2, 1, 1, 2, 9, 8, 4, 3, 8))
            for storage in ("chain", "cdra"):
                for workers in ("1", "4"):
                    controller = None
                    for count in range(1, 5):
                        names = ",".join(f"batch_{i}" for i in range(count))
                        assigned = ",".join(f"assigned_{i}" for i in range(count))
                        source = (f'load(source,"{fixture}");\nsample(parent,source,1979,12);\n'
                                  'const first=1; const inner=first+1; const leaf=3*3; '
                                  f'extract_many(batch,parent,{",".join(expressions[:count])});\nobjects;\n'
                                  f'validate({names});\nobjects;\ndrop(source);\ndrop(parent);\n'
                                  f'validate({names});\nobjects;\nfitch(assigned,{names});\n'
                                  + "".join(f"drop(batch_{i});\n" for i in range(count))
                                  + f"validate({assigned});\nobjects;\n"
                                  + "".join(f"drop(assigned_{i});\n" for i in range(count))
                                  + "objects;\nquit;\n")
                        actual = self.invoke(source, ("--storage", storage, "--workers", workers,
                                                     "--fitch-genome-access", "stream-bulk", "--fitch-emission", "journal"))
                        with self.subTest(storage=storage, workers=workers, count=count):
                            self.assertEqual((actual.returncode, actual.stderr), (0, ""), actual.stderr)
                            summaries = self.rows(actual, "extract_many ")
                            self.assertEqual(len(summaries), 1)
                            summary = summaries[0]
                            self.assertEqual((summary["count"], summary["published"], summary["atlas_prepared"], summary["cancelled"], summary["controller_current_bytes"]), (str(count), str(count), "1", "0", "0"))
                            self.assertEqual((summary["source_slot"], summary["source_generation"], summary["atlas_nodes"], summary["atlas_edges"], summary["atlas_leaves"], summary["atlas_index_bytes"]), ("1", "1", "16", "15", "8", "512"))
                            history = tuple(summary[key] for key in ("controller_peak_bytes", "controller_scratch_peak_bytes", "controller_allocations", "controller_tracked_copy_bytes"))
                            if controller is None:
                                controller = history
                            self.assertEqual(history, controller)
                            jobs = self.rows(actual, "extract_job ")
                            self.assertEqual(len(jobs), count)
                            identities = set()
                            for i, (job, values) in enumerate(zip(jobs, expected)):
                                keys = ("source_node", "source_parent", "source_edge", "preorder_begin", "preorder_end", "extraction_nodes", "extraction_leaves", "boundary_entries", "output_mutations")
                                self.assertEqual(tuple(int(job[key]) for key in keys), values)
                                self.assertEqual((job["input"], job["published"], job["verified"], job["problem"], job["cancelled"]), (str(i), "1", "1", "0", "0"))
                                self.assertEqual(job["output_mutations"], job["output_alleles"])
                                self.assertGreater(int(job["output_current_bytes"]), 0)
                                identities.add((job["handle_slot"], job["handle_generation"]))
                            self.assertEqual(len(identities), count)
                            self.assertEqual([line.split()[1] for line in actual.stdout.splitlines() if line.startswith("extract_job ")], [f"batch_{i}" for i in range(count)])
                            inventory = self.rows(actual, "objects ")
                            self.assertEqual([int(row["graphs"]) for row in inventory], [count + 2, count + 2, count, count, 0])
                            self.assertEqual(inventory[0], inventory[1])
                            self.assertTrue(all(row["loads"] == "1" and row["inspections"] == "0" for row in inventory))
                            self.assertEqual((inventory[-1]["main_owned_bytes"], inventory[-1]["private_owned_bytes"], inventory[-1]["private_reserved_bytes"]), ("192", "0", "0"))
                            self.assertTrue(all(row["kind"] == "anchored_fragment" for row in self.rows(actual, "object ")[-count:]))
                            fitch = self.rows(actual, "fitch_job ")
                            self.assertEqual([int(row["score"]) for row in fitch], [7, 5, 2, 5][:count])
                            self.assertEqual([int(row["ua_score"]) for row in fitch], [1, 2, 2, 2][:count])
                            self.assertTrue(all(row["dp_passes"] == "1" and row["score"] == row["validation_score"] for row in fitch))
                            validation = self.rows(actual, "validated ")
                            self.assertEqual(len(validation), 3)
                            self.assertTrue(all(row["count"] == str(count) and row["succeeded"] == str(count) and row["workers_used"] == str(min(count, int(workers))) for row in validation))

    def test_pure_checking_and_failures_publish_no_batch_or_suffix(self):
        with tempfile.TemporaryDirectory(prefix="ogi-extract-many-errors-") as temporary:
            root = Path(temporary)
            script, fixture, suffix = root / "check.l3", root / "choices.pb", root / "suffix.pb"
            fixture.write_bytes(feedback_fixture())
            for source in ("extract_many(out,absent,0,18446744073709551615);",
                           "const n=2; extract_many(out,absent,1,n,3*3,n);",
                           f'extract_many({"n" * 61},absent,1);'):
                script.write_text(source, encoding="ascii")
                actual = self.invoke(flags=("--script", str(script), "--script-mode", "submission", "--check"))
                self.assertEqual((actual.returncode, actual.stdout, actual.stderr), (0, "", ""))
            for source in ("extract_many();", "extract_many(a,b);", "extract_many(a,b,1,2,3,4,5);",
                           "extract_many(a,b,-1);", "extract_many(a,b,1,unknown);",
                           "extract_many(a,b,1,2,3,18446744073709551615+1);",
                           f'extract_many({"n" * 62},b,1);'):
                script.write_text("help; " + source, encoding="ascii")
                actual = self.invoke(flags=("--script", str(script), "--script-mode", "submission"))
                self.assertEqual(actual.returncode, 1, actual.stderr)
                self.assertEqual(actual.stdout, "")
                self.assertIn("committed_commands=0;", actual.stderr)
            setup = f'load(source,"{fixture}");\nsample(parent,source,1979,12);\n'
            cases = (("extract_many(failed,parent,9,0);", (), 2),
                     ("extract_many(failed,parent,9,1);", ("--max-search-nodes", "2"), 2),
                     ("extract_many(failed,parent,9,2);", ("--output-bytes", "1"), 2),
                     ("extract(collision_2,parent,9);\nextract_many(collision,parent,1,2,9,2);", (), 3))
            for operation, flags, committed in cases:
                actual = self.invoke(setup + operation + f'\nsave(source,"{suffix}");\n', flags)
                with self.subTest(operation=operation, flags=flags):
                    self.assertEqual(actual.returncode, 1, actual.stderr)
                    self.assertIn(f"committed_commands={committed};", actual.stderr)
                    self.assertEqual(self.rows(actual, "extract_many "), [])
                    self.assertEqual(self.rows(actual, "extract_job "), [])
                    self.assertFalse(suffix.exists())
                    self.assertNotIn("ownership imbalance", actual.stderr)

    def test_fitch_source_is_eligible_but_fragment_source_is_not(self):
        with tempfile.TemporaryDirectory(prefix="ogi-extract-many-kinds-") as temporary:
            root = Path(temporary)
            fixture = root / "choices.pb"
            fixture.write_bytes(feedback_fixture())
            setup = f'load(source,"{fixture}");\nsample(parent,source,1979,12);\n'
            actual = self.invoke(setup + 'fitch(assigned,parent);\nextract_many(batch,assigned_0,2,9);\n'
                                 'drop(source);\ndrop(parent);\ndrop(assigned_0);\nvalidate(batch_0,batch_1);\nobjects;\nquit;\n')
            self.assertEqual((actual.returncode, actual.stderr), (0, ""), actual.stderr)
            self.assertEqual([row["boundary_entries"] for row in self.rows(actual, "extract_job ")], ["1", "1"])
            self.assertEqual([row["kind"] for row in self.rows(actual, "object ")], ["anchored_fragment", "anchored_fragment"])
            for anchor in (1, 2):
                actual = self.invoke(setup + f'extract_many(first,parent,{anchor});\nextract_many(no,first_0,1);\n')
                self.assertEqual(actual.returncode, 1, actual.stderr)
                self.assertIn("committed_commands=3;", actual.stderr)
                self.assertEqual(len(self.rows(actual, "extract_many ")), 1)
                self.assertEqual(len(self.rows(actual, "extract_job ")), 1)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
