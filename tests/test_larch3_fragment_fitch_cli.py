#!/usr/bin/env python3
"""Tiny actual fragment-local Fitch CLI controls; native tests own full science."""

import argparse
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

from test_larch3_extract_cli import LIMITS
from test_larch3_genome_access_cli import feedback_fixture


class FragmentFitchCli(unittest.TestCase):
    def invoke(self, source="", flags=()):
        return subprocess.run([str(OPTIONS.larch3), *LIMITS, *flags], input=source,
                              text=True, capture_output=True, timeout=30)

    @staticmethod
    def rows(actual, prefix):
        return [dict(item.split("=", 1) for item in line.split() if "=" in item)
                for line in actual.stdout.splitlines() if line.startswith(prefix)]

    def test_mixed_kinds_fixed_points_and_source_free_survivors(self):
        with tempfile.TemporaryDirectory(prefix="ogi-fragment-fitch-cli-") as temporary:
            fixture = Path(temporary) / "choices.pb"
            fixture.write_bytes(feedback_fixture())
            source = (f'load(source,"{fixture}");\nsample(parent,source,1979,12);\n'
                      'extract(reference,parent,1);\nextract(inner,parent,2);\nextract(leaf,parent,9);\n'
                      'fitch(assigned,inner,parent,reference,inner);\nobjects;\n'
                      'validate(assigned_0,assigned_1,assigned_2,assigned_3);\nobjects;\n'
                      'drop(source);\ndrop(parent);\ndrop(reference);\ndrop(inner);\ndrop(leaf);\nobjects;\n'
                      'validate(assigned_0,assigned_1,assigned_2,assigned_3);\n'
                      'fitch(repeated,assigned_0,assigned_1,assigned_2,assigned_3);\n'
                      'drop(assigned_0);\ndrop(assigned_1);\ndrop(assigned_2);\ndrop(assigned_3);\nobjects;\n'
                      'validate(repeated_0,repeated_1,repeated_2,repeated_3);\n'
                      'drop(repeated_0);\ndrop(repeated_1);\ndrop(repeated_2);\ndrop(repeated_3);\nobjects;\nquit;\n')
            for storage in ("chain", "cdra"):
                for workers in ("1", "4"):
                    actual = self.invoke(source, ("--storage", storage, "--workers", workers,
                                                 "--fitch-genome-access", "stream-bulk", "--fitch-emission", "journal"))
                    with self.subTest(storage=storage, workers=workers):
                        self.assertEqual(actual.returncode, 0, actual.stderr)
                        self.assertEqual(actual.stderr, "")
                        batches = self.rows(actual, "fitch ")
                        self.assertEqual(len(batches), 2)
                        self.assertEqual([row["initialized_sources"] for row in batches], ["3", "4"])
                        for row in batches:
                            self.assertEqual((row["count"], row["published"], row["succeeded"], row["failed"], row["workers_used"], row["controller_current_bytes"]), ("4", "4", "4", "0", workers, "0"))
                            self.assertTrue(1 <= int(row["peak_active_job_lifetimes"]) <= int(workers))
                        jobs = self.rows(actual, "fitch_job ")
                        expected = ((8, 0, 5, 2), (19, 3, 7, 1), (19, 3, 7, 1), (8, 0, 5, 2))
                        self.assertEqual(len(jobs), 8)
                        for row, values in zip(jobs[:4], expected):
                            self.assertEqual(tuple(int(row[key]) for key in ("source_score", "source_ua_score", "score", "ua_score")), values)
                        for before, after in zip(jobs[:4], jobs[4:]):
                            self.assertEqual((after["source_score"], after["source_ua_score"], after["score"], after["ua_score"]),
                                             (before["score"], before["ua_score"], before["score"], before["ua_score"]))
                        self.assertTrue(all(row["dp_passes"] == "1" and row["score"] == row["validation_score"] and int(row["output_current_bytes"]) > 0 for row in jobs))
                        inventory = self.rows(actual, "objects ")
                        self.assertEqual([row["graphs"] for row in inventory], ["9", "9", "4", "4", "0"])
                        self.assertEqual(inventory[0], inventory[1])
                        self.assertTrue(all(row["loads"] == "1" and row["inspections"] == "0" for row in inventory))
                        # Empty inventory precedes workspace destruction: the
                        # existing main-budget bookkeeping is released by the
                        # CLI's checked teardown, not by the last graph drop.
                        final = inventory[-1]
                        self.assertEqual((final["main_owned_bytes"], final["private_owned_bytes"], final["private_reserved_bytes"]), ("192", "0", "0"))
                        self.assertEqual(int(final["owned_bytes"]), int(final["main_owned_bytes"]) + int(final["private_owned_bytes"]))
                        kinds = [row["kind"] for row in self.rows(actual, "object ")]
                        self.assertEqual(kinds[-4:], ["anchored_fragment", "fitch_tree", "anchored_fragment", "anchored_fragment"])
                        self.assertTrue(all(row["count"] == "4" and row["succeeded"] == "4" for row in self.rows(actual, "validated ")))

    def test_derived_fragments_keep_all_eight_consumer_bans(self):
        with tempfile.TemporaryDirectory(prefix="ogi-derived-fragment-cli-") as temporary:
            root = Path(temporary)
            fixture = root / "choices.pb"
            fixture.write_bytes(feedback_fixture())
            saved, suffix = root / "forbidden.pb", root / "suffix.pb"
            operations = ("sample(out,assigned_0,1979,12);", "sample_batch(out,assigned_0,1979,12,1);",
                          "merge(out,assigned_0);", f'save(assigned_0,"{saved}");',
                          "begin(run,assigned_0,1,2,3,1,1,1,2718);", "clades(assigned_0,0,2,8,32,4);",
                          "extract(out,assigned_0,1);", "spr(out,2718,12,1,assigned_0);")
            for anchor in (1, 2):
                for operation in operations:
                    source = (f'load(source,"{fixture}");\nsample(parent,source,1979,12);\n'
                              f'extract(fragment,parent,{anchor});\nfitch(assigned,fragment);\n'
                              f'{operation}\nsave(source,"{suffix}");\n')
                    actual = self.invoke(source)
                    with self.subTest(anchor=anchor, operation=operation):
                        self.assertEqual(actual.returncode, 1, actual.stderr)
                        self.assertIn("committed_commands=4;", actual.stderr)
                        self.assertEqual(len(self.rows(actual, "fitch_job ")), 1)
                        self.assertFalse(saved.exists())
                        self.assertFalse(suffix.exists())
                        self.assertNotIn("ownership imbalance", actual.stderr)

    def test_check_only_and_failed_batch_do_not_publish_or_run_suffix(self):
        with tempfile.TemporaryDirectory(prefix="ogi-fragment-fitch-failure-") as temporary:
            root = Path(temporary)
            script = root / "check.l3"
            script.write_text("fitch(out,missing_fragment,missing_tree);", encoding="ascii")
            actual = self.invoke(flags=("--check", "--script", str(script), "--script-mode", "submission"))
            self.assertEqual((actual.returncode, actual.stdout, actual.stderr), (0, "", ""))
            fixture, suffix = root / "choices.pb", root / "suffix.pb"
            fixture.write_bytes(feedback_fixture())
            source = (f'load(source,"{fixture}");\nsample(parent,source,1979,12);\n'
                      'extract(reference,parent,1);\nextract(inner,parent,2);\nextract(leaf,parent,9);\n'
                      f'fitch(failed,inner,leaf,reference,inner);\nsave(source,"{suffix}");\n')
            actual = self.invoke(source, ("--max-node-site-work", "30"))
            self.assertEqual(actual.returncode, 1, actual.stderr)
            self.assertIn("committed_commands=5;", actual.stderr)
            self.assertEqual(self.rows(actual, "fitch "), [])
            self.assertFalse(suffix.exists())
            self.assertNotIn("ownership imbalance", actual.stderr)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
