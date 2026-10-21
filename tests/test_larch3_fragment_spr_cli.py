#!/usr/bin/env python3
"""Tiny actual fragment-SPR commands; native tests own the full DP/RNG oracle."""

import argparse
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

from test_larch3_extract_cli import LIMITS


def fragment_fixture(uniform=False):
    """Literal 10-node source: clipped four-leaf optimum 2, then 1 by SPR.

    Site two supplies a real nonreference attachment (C); site one has the
    deliberately noisy G/C ancestors and A,C/A,C leaves used by the native
    independent model. The uniform variant has only the attachment site.
    """
    def varint(value):
        result = bytearray()
        while value >= 128:
            result.append((value & 127) | 128)
            value >>= 7
        result.append(value)
        return bytes(result)

    def integer(field, value):
        return varint(field << 3) + varint(value)

    def message(field, value):
        return varint((field << 3) | 2) + varint(len(value)) + value

    parents = (0, 0, 1, 2, 2, 3, 3, 4, 4, 1)
    bases = (0,) * 10 if uniform else (0, 0, 1, 2, 2, 0, 1, 0, 1, 0)
    result = message(3, b"ref\0clip") + message(4, b"AAA")
    clades = [0] * 10
    for child in range(1, 10):
        parent = parents[child]
        record = (integer(1, child - 1) + integer(2, parent) +
                  integer(3, clades[parent]) + integer(4, child))
        clades[parent] += 1
        if bases[parent] != bases[child]:
            record += message(5, integer(1, 1) + integer(2, bases[parent]) + integer(3, bases[child]))
        if child == 1:
            record += message(5, integer(1, 2) + integer(2, 0) + integer(3, 1))
        result += message(1, record)
    for child in range(5, 10):
        result += message(2, integer(1, child) + message(2, f"L{child - 5}".encode("ascii")))
    return result


class FragmentSprCli(unittest.TestCase):
    def invoke(self, source="", flags=()):
        return subprocess.run([str(OPTIONS.larch3), *LIMITS, *flags], input=source,
                              text=True, capture_output=True, timeout=30)

    @staticmethod
    def rows(actual, prefix):
        return [dict(item.split("=", 1) for item in line.split() if "=" in item)
                for line in actual.stdout.splitlines() if line.startswith(prefix)]

    def clean(self, actual):
        self.assertEqual(actual.returncode, 0, actual.stderr)
        self.assertEqual(actual.stderr, "")  # Includes the CLI's destructor ownership check.

    def test_beneficial_mixed_inputs_repeated_search_and_source_free_survivors(self):
        with tempfile.TemporaryDirectory(prefix="ogi-fragment-spr-cli-") as temporary:
            fixture = Path(temporary) / "beneficial.pb"
            fixture.write_bytes(fragment_fixture())
            source = (f'load(source,"{fixture}");\nsample(parent,source,1979,12);\n'
                      'extract_many(fragment,parent,2,4,6,1);\nfitch(canonical,fragment_0);\n'
                      'const seed=2700+18; spr(out,seed,3*4,(1+1)*2,fragment_0,canonical_0,fragment_3,parent);\nobjects;\n'
                      'spr(normalized,2718,12,4,canonical_0);\ndrop(normalized_0);\n'
                      'drop(source);\ndrop(parent);\ndrop(fragment_0);\ndrop(fragment_1);\n'
                      'drop(fragment_2);\ndrop(fragment_3);\ndrop(canonical_0);\nobjects;\n'
                      'validate(out_0,out_1,out_2,out_3);\nspr(again,2718,12,4,out_0,out_1,out_2,out_3);\n'
                      'drop(out_0);\ndrop(out_1);\ndrop(out_2);\ndrop(out_3);\nobjects;\n'
                      'validate(again_0,again_1,again_2,again_3);\n'
                      'drop(again_0);\ndrop(again_1);\ndrop(again_2);\ndrop(again_3);\nobjects;\nquit;\n')
            for storage in ("chain", "cdra"):
                for workers in ("1", "4"):
                    with self.subTest(storage=storage, workers=workers):
                        actual = self.invoke(source, ("--storage", storage, "--workers", workers,
                                                     "--fitch-genome-access", "stream-bulk", "--fitch-emission", "journal"))
                        self.clean(actual)
                        batches = self.rows(actual, "spr ")
                        self.assertEqual([row["count"] for row in batches], ["4", "1", "4"])
                        for row in batches:
                            self.assertEqual(row["published"], row["count"])
                            self.assertEqual(row["runtime_workers_prepared"], workers)
                            for phase in ("search", "publication"):
                                self.assertEqual(row[f"{phase}_succeeded"], row["count"])
                                self.assertEqual(row[f"{phase}_failed"], "0")
                                self.assertEqual(int(row[f"{phase}_workers_used"]), min(int(workers), int(row["count"])))
                            self.assertEqual(row["controller_current_bytes"], "0")
                        jobs = self.rows(actual, "spr_job ")
                        self.assertEqual(len(jobs), 9)
                        first, normalized = jobs[0], jobs[4]
                        for row in (first, normalized):
                            self.assertEqual(tuple(int(row[key]) for key in ("initial_score", "initial_ua_score", "final_score", "final_ua_score", "accepted")), (2, 0, 1, 0, 1))
                        self.assertEqual((first["compact_mutations"], normalized["compact_mutations"]), ("6", "2"))
                        trial = self.rows(actual, "spr_trial ")[0]
                        self.assertEqual(tuple(int(trial[key]) for key in ("attempts", "src", "dst", "candidate_score", "accepted")), (3, 4, 7, 1, 1))
                        for row in jobs:
                            self.assertEqual((row["completed_trials"], row["query_count"], row["assigned_dp_passes"], row["working_current_bytes"]), ("4", "5", "1", "0"))
                            self.assertEqual(row["final_score"], row["assigned_score"])
                            self.assertEqual(row["final_ua_score"], row["assigned_ua_score"])
                            self.assertEqual(row["final_score"], row["validation_score"])
                            self.assertEqual(sum(int(row[key]) for key in ("accepted", "ties", "worse")), 4)
                            self.assertGreater(int(row["output_current_bytes"]), 0)
                        for earlier, later in zip(jobs[:4], jobs[5:]):
                            self.assertEqual(later["initial_score"], earlier["final_score"])
                            self.assertLessEqual(int(later["final_score"]), int(later["initial_score"]))
                        inventory = self.rows(actual, "objects ")
                        self.assertEqual([row["graphs"] for row in inventory], ["11", "4", "4", "0"])
                        self.assertTrue(all(row["loads"] == "1" and row["inspections"] == "0" for row in inventory))
                        self.assertEqual([row["kind"] for row in self.rows(actual, "object ")][-4:],
                                         ["anchored_fragment"] * 3 + ["fitch_tree"])
                        final = inventory[-1]
                        # Last graph drop does not destroy the workspace's retained main bookkeeping.
                        self.assertEqual((final["main_owned_bytes"], final["private_owned_bytes"], final["private_reserved_bytes"]), ("192", "0", "0"))
                        self.assertEqual(int(final["owned_bytes"]), int(final["main_owned_bytes"]))
                        self.assertTrue(all(row["count"] == "4" and row["succeeded"] == "4" for row in self.rows(actual, "validated ")))

    def test_ua_only_success_honest_exhaustion_and_failed_publication_prefix(self):
        with tempfile.TemporaryDirectory(prefix="ogi-fragment-spr-prefix-") as temporary:
            root = Path(temporary)
            positive, uniform, suffix = root / "positive.pb", root / "uniform.pb", root / "suffix.pb"
            positive.write_bytes(fragment_fixture())
            uniform.write_bytes(fragment_fixture(True))
            source = (f'load(source,"{uniform}");\nsample(parent,source,1979,12);\nextract(fragment,parent,2);\n'
                      'spr(zero,2718,12,4,fragment);\ndrop(source);\ndrop(parent);\ndrop(fragment);\n'
                      'validate(zero_0);\ndrop(zero_0);\nquit;\n')
            actual = self.invoke(source, ("--fitch-emission", "journal", "--max-fitch-journal-entries", "0"))
            self.clean(actual)
            row = self.rows(actual, "spr_job ")[0]
            self.assertEqual(tuple(int(row[key]) for key in ("initial_score", "final_score", "accepted", "ties", "initial_active_sites", "assigned_active_sites", "assigned_mutations")), (0, 0, 0, 4, 1, 1, 0))
            for anchor in (4, 6):  # Two-leaf and singleton clades have no legal proposal.
                actual = self.invoke(f'load(source,"{positive}");\nsample(parent,source,1979,12);\nextract(fragment,parent,{anchor});\n'
                                     f'spr(failed,2718,12,1,fragment);\nsave(source,"{suffix}");\n', ("--attempts", "7"))
                self.assertEqual(actual.returncode, 1, actual.stderr)
                self.assertIn("committed_commands=3;", actual.stderr)
                self.assertEqual(self.rows(actual, "spr "), [])
                self.assertFalse(suffix.exists())
                self.assertNotIn("ownership imbalance", actual.stderr)
            source = (f'load(a,"{positive}");\nsample(pa,a,1979,12);\nextract(positive,pa,2);\n'
                      f'load(b,"{uniform}");\nsample(pb,b,1979,12);\nextract(zero,pb,2);\n'
                      f'spr(failed,2718,12,4,zero,zero,positive,zero);\nsave(a,"{suffix}");\n')
            actual = self.invoke(source, ("--fitch-emission", "journal", "--max-fitch-journal-entries", "0"))
            self.assertEqual(actual.returncode, 1, actual.stderr)
            self.assertIn("committed_commands=6;", actual.stderr)
            self.assertEqual(self.rows(actual, "spr "), [])
            self.assertEqual(self.rows(actual, "spr_job "), [])
            self.assertFalse(suffix.exists())
            self.assertNotIn("ownership imbalance", actual.stderr)

    def test_derived_fragment_bans_and_pure_checking(self):
        with tempfile.TemporaryDirectory(prefix="ogi-fragment-spr-bans-") as temporary:
            root = Path(temporary)
            fixture, saved, suffix = root / "source.pb", root / "forbidden.pb", root / "suffix.pb"
            fixture.write_bytes(fragment_fixture())
            operations = ("sample(out,assigned_0,1979,12);", "sample_batch(out,assigned_0,1979,12,1);",
                          "merge(out,assigned_0);", f'save(assigned_0,"{saved}");',
                          "begin(run,assigned_0,1,2,3,1,1,1,2718);", "clades(assigned_0,0,2,8,32,4);",
                          "extract(out,assigned_0,1);", "extract_many(out,assigned_0,1);")
            for anchor in (1, 2):  # Empty and nonempty actual-UA boundaries must retain the fragment tag.
                for operation in operations:
                    actual = self.invoke(f'load(source,"{fixture}");\nsample(parent,source,1979,12);\nextract(fragment,parent,{anchor});\n'
                                         f'spr(assigned,2718,12,4,fragment);\n{operation}\nsave(source,"{suffix}");\n')
                    with self.subTest(anchor=anchor, operation=operation):
                        self.assertEqual(actual.returncode, 1, actual.stderr)
                        self.assertIn("committed_commands=4;", actual.stderr)
                        self.assertEqual(len(self.rows(actual, "spr_job ")), 1)
                        self.assertFalse(saved.exists())
                        self.assertFalse(suffix.exists())
                        self.assertNotIn("ownership imbalance", actual.stderr)
            script = root / "check.l3"
            script.write_text("const seed=2700+18; spr(out,seed,12,4,missing_fragment,missing_tree);", encoding="ascii")
            actual = self.invoke(flags=("--check", "--script", str(script), "--script-mode", "submission"))
            self.assertEqual((actual.returncode, actual.stdout, actual.stderr), (0, "", ""))
            script.write_text(f'load(source,"{fixture}"); spr(out,2718,12,4,missing,-1);', encoding="ascii")
            actual = self.invoke(flags=("--script", str(script), "--script-mode", "submission"))
            self.assertEqual((actual.returncode, actual.stdout), (1, ""))
            self.assertIn("committed_commands=0;", actual.stderr)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
