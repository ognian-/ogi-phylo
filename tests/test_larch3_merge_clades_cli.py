#!/usr/bin/env python3
"""Actual shared-owner clade transactions; independent native science is separate."""

import argparse
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

from test_larch3_extract_cli import LIMITS
from test_larch3_fragment_spr_cli import fragment_fixture


class MergeCladesCli(unittest.TestCase):
    def invoke(self, source="", flags=()):
        return subprocess.run([str(OPTIONS.larch3), *LIMITS, *flags], input=source,
                              text=True, capture_output=True, timeout=30)

    @staticmethod
    def rows(actual, prefix):
        return [dict(part.split("=", 1) for part in line.split() if "=" in part)
                for line in actual.stdout.splitlines() if line.startswith(prefix)]

    def test_counts_repeated_disjoint_nested_original_variants_and_survival(self):
        with tempfile.TemporaryDirectory(prefix="ogi-merge-clades-cli-") as temporary:
            root = Path(temporary)
            fixture = root / "literal.pb"
            fixture.write_bytes(fragment_fixture())
            for storage in ("chain", "cdra"):
                for workers in ("1", "4"):
                    with self.subTest(storage=storage, workers=workers):
                        one, single, saved = (root / f"{name}-{storage}-{workers}.pb" for name in ("one", "single", "saved"))
                        source = (f'load(source,"{fixture}");\nsample(parent,source,1979,12);\n'
                                  'extract_many(part,parent,2,4,5);\nfitch(normalized,part_0,part_1,part_2);\n'
                                  'spr(improved,2718,12,4,normalized_0);\n'
                                  f'merge_clades(one,parent,2,part_0);\nsave(one,"{one}");\n'
                                  f'merge_clade(single,parent,2,part_0);\nsave(single,"{single}");\n'
                                  'drop(one);\ndrop(single);\n'
                                  'merge_clades(disjoint,parent,4,normalized_1,5,normalized_2);\ndrop(disjoint);\n'
                                  'merge_clades(repeated,parent,2,part_0,2,part_0,2,part_0);\ndrop(repeated);\n'
                                  'const first=1+1; merge_clades(joined,parent,(first),improved_0,(2*\n2),normalized_1,2+3,normalized_2);\n'
                                  'objects;\nvalidate(joined);\ndrop(source);\ndrop(parent);\n'
                                  'drop(part_0);\ndrop(part_1);\ndrop(part_2);\ndrop(normalized_0);\n'
                                  'drop(normalized_1);\ndrop(normalized_2);\ndrop(improved_0);\nobjects;\n'
                                  'validate(joined);\nsample_batch(children,joined,1979,12,2);\n'
                                  f'merge(copy,joined);\nsave(copy,"{saved}");\ndrop(joined);\n'
                                  'validate(copy,children_0,children_1);\ndrop(copy);\ndrop(children_0);\ndrop(children_1);\nobjects;\nquit;\n')
                        flags = ("--storage", storage, "--workers", workers,
                                 "--fitch-genome-access", "stream-bulk", "--fitch-emission", "journal")
                        actual = self.invoke(source, flags)
                        self.assertEqual((actual.returncode, actual.stderr), (0, ""), actual.stderr)
                        summaries = self.rows(actual, "merge_clades ")
                        self.assertEqual([row["count"] for row in summaries], ["1", "2", "3", "3"])
                        requests = self.rows(actual, "merge_clades_request ")
                        self.assertEqual(len(requests), 9)
                        self.assertEqual([row["input"] for row in requests], ["0", "0", "1", "0", "1", "2", "0", "1", "2"])
                        for row in summaries:
                            self.assertEqual(len(row), 105)
                            count = int(row["count"])
                            self.assertEqual((row["added"], row["workers_requested"], row["workers_used"], row["graphs_added"], row["add_calls"], row["anchored_calls"], row["anchored_successes"], row["snapshot_calls"]),
                                             (str(count), workers, "1", str(count + 1), "1", str(count), str(count), "1"))
                            self.assertEqual((row["published"], row["validated"], row["cancelled"], row["controller_current_bytes"], row["merger_current_bytes"]), ("1", "1", "0", "0", "0"))
                            self.assertEqual(int(row["anchored_outside_node_scans"]), count * 10)
                            self.assertEqual(int(row["anchored_outside_edge_scans"]), count * 9)
                            self.assertGreater(int(row["output_current_bytes"]), 0)
                        for row in requests:
                            self.assertEqual(len(row), 18)
                            self.assertEqual((row["anchor_prepared"], row["attempted"], row["added"], row["problem"]), ("1", "1", "1", "0"))
                        self.assertEqual([(row["output_nodes"], row["output_edges"]) for row in (summaries[0], summaries[2])], [("10", "9")] * 2)
                        self.assertGreater(int(summaries[-1]["output_nodes"]), 10)
                        self.assertGreater(int(summaries[-1]["output_edges"]), 9)
                        self.assertEqual([row["source_node"] for row in requests[-3:]], ["2", "4", "5"])
                        self.assertEqual([row["boundary_entries"] for row in requests[-3:]], ["1", "2", "2"])
                        # Count1 remains exactly the previous command's native wire.
                        self.assertEqual(one.read_bytes(), single.read_bytes())
                        spr = self.rows(actual, "spr_job ")[0]
                        self.assertEqual((spr["initial_score"], spr["final_score"], spr["accepted"]), ("2", "1", "1"))
                        inventory = self.rows(actual, "objects ")
                        self.assertEqual([row["graphs"] for row in inventory], ["10", "1", "0"])
                        self.assertTrue(all(row["loads"] == "1" and row["inspections"] == "0" for row in inventory))
                        self.assertEqual(self.rows(actual, "object ")[-1]["kind"], "merged_result")
                        final = inventory[-1]
                        self.assertEqual((final["main_owned_bytes"], final["private_owned_bytes"], final["private_reserved_bytes"], final["owned_bytes"]), ("192", "0", "0", "192"))
                        self.assertTrue(all(row["count"] == row["succeeded"] for row in self.rows(actual, "validated ")))
                        self.assertTrue(saved.exists() and saved.stat().st_size > 0)
                        reloaded = self.invoke(f'load(reloaded,"{saved}");\nvalidate(reloaded);\ndrop(reloaded);\nquit;\n', flags)
                        self.assertEqual((reloaded.returncode, reloaded.stderr), (0, ""), reloaded.stderr)
                        self.assertEqual(self.rows(reloaded, "validated ")[0]["succeeded"], "1")

    def test_failed_first_or_third_never_prints_partial_success_or_runs_suffix(self):
        with tempfile.TemporaryDirectory(prefix="ogi-merge-clades-prefix-") as temporary:
            root = Path(temporary)
            fixture, suffix = root / "source.pb", root / "suffix.pb"
            fixture.write_bytes(fragment_fixture())
            cases = (("merge_clades(out,parent,4,part_0,4,part_0,4,part_1);", ()),
                     ("merge_clades(out,parent,4,part_1,4,part_0,4,part_0);", ()),
                     ("merge_clades(out,parent,4,part_0,4,part_0,4,source);", ()),
                     ("merge_clades(out,parent,4,part_0,4,part_0,4,missing);", ()),
                     ("merge_clades(out,parent,4,part_0,4,part_0,0,part_0);", ()),
                     ("merge_clades(out,parent,4,part_0,5,part_1);", ("--merge-bytes", "1")))
            for command, flags in cases:
                with self.subTest(command=command, flags=flags):
                    actual = self.invoke(f'load(source,"{fixture}");\nsample(parent,source,1979,12);\n'
                                         f'extract_many(part,parent,4,5);\n{command}\nsave(source,"{suffix}");\n', flags)
                    self.assertEqual(actual.returncode, 1, actual.stderr)
                    self.assertIn("committed_commands=3;", actual.stderr)
                    self.assertEqual(self.rows(actual, "merge_clades "), [])
                    self.assertEqual(self.rows(actual, "merge_clades_request "), [])
                    self.assertFalse(suffix.exists())
                    self.assertNotIn("ownership imbalance", actual.stderr)

    def test_pure_pair_arity_numeric_constants_and_whole_submission_preflight(self):
        with tempfile.TemporaryDirectory(prefix="ogi-merge-clades-check-") as temporary:
            root = Path(temporary)
            script, missing, output = root / "check.l3", root / "absent.pb", root / "never.pb"
            valid = ("const a=1+1; merge_clades(out,parent,a,fragment);",
                     "merge_clades(out,parent,0,a,18446744073709551615,b);",
                     "merge_clades(out,parent,1,a,2,b,3,c);",
                     f"merge_clades({'x' * 63},parent,1,a);")
            for source in valid:
                script.write_text(source, encoding="ascii")
                actual = self.invoke(flags=("--check", "--script", str(script), "--script-mode", "submission"))
                self.assertEqual((actual.returncode, actual.stdout, actual.stderr), (0, "", ""))
            invalid = ("merge_clades();", "merge_clades(out,parent,1);", "merge_clades(out,parent,1,a,2);",
                       "merge_clades(out,parent,1,a,2,b,3);", "merge_clades(out,parent,1,a,2,b,3,c,4,d);",
                       "merge_clades(out,parent,-1,a);", "merge_clades(out,parent,1+,a);",
                       "const n=\"path\"; merge_clades(out,parent,n,a);", f"merge_clades({'x' * 64},parent,1,a);")
            for source in invalid:
                script.write_text(f'load(source,"{missing}"); {source} save(source,"{output}");', encoding="ascii")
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
