#!/usr/bin/env python3
"""Actual fused clade/BASE commands; native tests own independent DAG science."""

import argparse
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

from test_larch3_extract_cli import LIMITS
from test_larch3_fragment_spr_cli import fragment_fixture


def branching_fixture():
    """Literal two-alternative DAG with five fixed leaves and a new site3 state.

    Node10 duplicates node2's leaf partition but has a distinct internal genome.
    This does not invoke the library's merger or derive BASE from its output.
    """
    def varint(value):
        output = bytearray()
        while value >= 128:
            output.append((value & 127) | 128)
            value >>= 7
        output.append(value)
        return bytes(output)

    def integer(field, value):
        return varint(field << 3) + varint(value)

    def message(field, value):
        return varint((field << 3) | 2) + varint(len(value)) + value

    states = ((0, 0, 0), (0, 1, 0), (1, 1, 0), (2, 1, 0), (2, 1, 0),
              (0, 1, 0), (1, 1, 0), (0, 1, 0), (1, 1, 0), (0, 1, 0), (1, 1, 2))
    links = ((0, 1, 0), (1, 2, 0), (2, 3, 0), (2, 4, 1), (3, 5, 0),
             (3, 6, 1), (4, 7, 0), (4, 8, 1), (1, 9, 1),
             (1, 10, 0), (10, 3, 0), (10, 4, 1))
    output = message(4, b"AAA")
    for index, (parent, child, clade) in enumerate(links):
        edge = integer(1, index) + integer(2, parent) + integer(3, clade) + integer(4, child)
        for site, (before, after) in enumerate(zip(states[parent], states[child]), 1):
            if before != after:
                edge += message(5, integer(1, site) + integer(2, before) + integer(3, after))
        edge += varint((6 << 3) | 5) + struct.pack("<f", 0.0 if index == 0 else 1.0)
        output += message(1, edge)
    for node in range(5, 10):
        output += message(2, integer(1, node) + message(2, f"L{node - 5}".encode("ascii")))
    return output


class MergeCladesIntoCli(unittest.TestCase):
    def invoke(self, source="", flags=()):
        return subprocess.run([str(OPTIONS.larch3), *LIMITS, *flags], input=source,
                              text=True, capture_output=True, timeout=30)

    @staticmethod
    def rows(actual, prefix):
        return [dict(part.split("=", 1) for part in line.split() if "=" in part)
                for line in actual.stdout.splitlines() if line.startswith(prefix)]

    def test_branching_base_fused_counts_staged_equivalence_and_source_free_survival(self):
        with tempfile.TemporaryDirectory(prefix="ogi-clades-into-cli-") as temporary:
            root = Path(temporary)
            source_path, base_path = root / "source.pb", root / "branching.pb"
            source_path.write_bytes(fragment_fixture())
            base_path.write_bytes(branching_fixture())
            for storage in ("chain", "cdra"):
                for workers in ("1", "4"):
                    with self.subTest(storage=storage, workers=workers):
                        fused = root / f"fused-{storage}-{workers}.pb"
                        staged = root / f"staged-{storage}-{workers}.pb"
                        saved = root / f"saved-{storage}-{workers}.pb"
                        source = (f'load(source,"{source_path}");\nload(base,"{base_path}");\n'
                                  'sample(parent,source,1979,12);\nextract_many(part,parent,2,4,5);\n'
                                  'fitch(normalized,part_0,part_1,part_2);\nspr(improved,2718,12,4,part_0);\n'
                                  'merge_clades_into(one,base,parent,2,part_0);\ndrop(one);\n'
                                  'merge_clades_into(repeated,parent,parent,2,part_0,2,part_0);\ndrop(repeated);\n'
                                  'merge_clades_into(disjoint,base,parent,4,normalized_1,5,normalized_2);\ndrop(disjoint);\n'
                                  'const first=1+1; const node=first; '
                                  'merge_clades_into(joined,base,parent,(node),improved_0,(2*\n2),normalized_1);\n'
                                  'merge_clades(local,parent,2,improved_0,4,normalized_1);\nmerge(staged,local,base);\n'
                                  f'save(joined,"{fused}");\nsave(staged,"{staged}");\n'
                                  'drop(local);\ndrop(staged);\nobjects;\nvalidate(joined);\n'
                                  'drop(source);\ndrop(base);\ndrop(parent);\ndrop(part_0);\ndrop(part_1);\n'
                                  'drop(part_2);\ndrop(normalized_0);\ndrop(normalized_1);\ndrop(normalized_2);\n'
                                  'drop(improved_0);\nobjects;\nvalidate(joined);\n'
                                  'sample_batch(children,joined,1979,12,2);\n'
                                  f'merge(copy,joined);\nsave(copy,"{saved}");\ndrop(joined);\n'
                                  'validate(copy,children_0,children_1);\ndrop(copy);\ndrop(children_0);\n'
                                  'drop(children_1);\nobjects;\nquit;\n')
                        flags = ("--storage", storage, "--workers", workers,
                                 "--fitch-genome-access", "stream-bulk", "--fitch-emission", "journal")
                        actual = self.invoke(source, flags)
                        self.assertEqual((actual.returncode, actual.stderr), (0, ""), actual.stderr)
                        summaries = self.rows(actual, "merge_clades_into ")
                        self.assertEqual([row["count"] for row in summaries], ["1", "2", "2", "2"])
                        requests = self.rows(actual, "merge_clades_into_request ")
                        self.assertEqual(len(requests), 7)
                        self.assertEqual([row["input"] for row in requests], ["0", "0", "1", "0", "1", "0", "1"])
                        for row in summaries:
                            self.assertEqual(len(row), 112)
                            count = int(row["count"])
                            self.assertEqual((row["added"], row["workers_requested"], row["workers_used"],
                                              row["graphs_added"], row["add_calls"], row["add_successes"],
                                              row["anchored_calls"], row["anchored_successes"], row["snapshot_calls"]),
                                             (str(count), workers, "1", str(count + 2), "2", "2", str(count), str(count), "1"))
                            self.assertEqual((row["base_attempted"], row["base_added"], row["base_problem"],
                                              row["base_problem_offset"], row["published"], row["validated"], row["cancelled"],
                                              row["controller_current_bytes"], row["merger_current_bytes"]),
                                             ("1", "1", "0", "0", "1", "1", "0", "0", "0"))
                            self.assertEqual(int(row["anchored_outside_node_scans"]), count * 10)
                            self.assertEqual(int(row["anchored_outside_edge_scans"]), count * 9)
                            self.assertGreater(int(row["output_current_bytes"]), 0)
                            self.assertLessEqual(int(row["base_add_ns"]), int(row["total_ns"]))
                        for row in requests:
                            self.assertEqual(len(row), 18)
                            self.assertEqual((row["anchor_prepared"], row["attempted"], row["added"], row["problem"]),
                                             ("1", "1", "1", "0"))
                        self.assertEqual((summaries[1]["output_nodes"], summaries[1]["output_edges"]), ("10", "9"))
                        self.assertGreater(int(summaries[0]["output_nodes"]), 10)
                        self.assertGreater(int(summaries[0]["output_edges"]), 9)
                        self.assertGreater(int(summaries[-1]["output_nodes"]), int(summaries[0]["output_nodes"]))
                        self.assertEqual([row["source_node"] for row in requests[-2:]], ["2", "4"])
                        self.assertEqual([row["boundary_entries"] for row in requests[-2:]], ["1", "2"])
                        # Secondary staged wire check; native tests independently
                        # reconstruct every scientific role/arc and occurrence.
                        self.assertEqual(fused.read_bytes(), staged.read_bytes())
                        spr = self.rows(actual, "spr_job ")[0]
                        self.assertEqual((spr["initial_score"], spr["final_score"], spr["accepted"]), ("2", "1", "1"))
                        inventory = self.rows(actual, "objects ")
                        self.assertEqual([row["graphs"] for row in inventory], ["11", "1", "0"])
                        self.assertTrue(all(row["loads"] == "2" and row["inspections"] == "0" for row in inventory))
                        self.assertTrue(all(row["count"] == row["succeeded"] for row in self.rows(actual, "validated ")))
                        self.assertEqual((inventory[-1]["main_owned_bytes"], inventory[-1]["private_owned_bytes"],
                                          inventory[-1]["private_reserved_bytes"]), ("192", "0", "0"))
                        self.assertTrue(saved.exists() and saved.stat().st_size > 0)
                        reloaded = self.invoke(f'load(reloaded,"{saved}");\nvalidate(reloaded);\ndrop(reloaded);\nquit;\n', flags)
                        self.assertEqual((reloaded.returncode, reloaded.stderr), (0, ""), reloaded.stderr)

    def test_failed_base_or_anchor_never_prints_prefix_or_executes_suffix(self):
        with tempfile.TemporaryDirectory(prefix="ogi-clades-into-prefix-") as temporary:
            root = Path(temporary)
            fixture, incompatible, suffix = root / "source.pb", root / "bad.pb", root / "suffix.pb"
            fixture.write_bytes(fragment_fixture())
            incompatible.write_bytes(fragment_fixture(True))  # Same names, changed leaf genomes.
            cases = (("merge_clades_into(out,bad,parent,4,part_0,5,part_1);", ()),
                     ("merge_clades_into(out,source,parent,4,part_0,4,part_1);", ()),
                     ("merge_clades_into(out,part_0,parent,4,part_0);", ()),
                     ("merge_clades_into(out,missing,parent,4,part_0);", ()),
                     ("merge_clades_into(out,source,parent,4,part_0,0,part_1);", ()),
                     ("merge_clades_into(out,source,parent,4,part_0,5,source);", ()),
                     ("merge_clades_into(out,source,parent,4,part_0);", ("--merge-bytes", "1")))
            for command, flags in cases:
                with self.subTest(command=command, flags=flags):
                    actual = self.invoke(f'load(source,"{fixture}");\nload(bad,"{incompatible}");\n'
                                         'sample(parent,source,1979,12);\nextract_many(part,parent,4,5);\n'
                                         f'{command}\nsave(source,"{suffix}");\n', flags)
                    self.assertEqual(actual.returncode, 1, actual.stderr)
                    self.assertIn("committed_commands=4;", actual.stderr)
                    self.assertEqual(self.rows(actual, "merge_clades_into "), [])
                    self.assertEqual(self.rows(actual, "merge_clades_into_request "), [])
                    self.assertFalse(suffix.exists())
                    self.assertNotIn("ownership imbalance", actual.stderr)

    def test_five_seven_arguments_check_aliases_and_atomic_submission_preflight(self):
        with tempfile.TemporaryDirectory(prefix="ogi-clades-into-check-") as temporary:
            root = Path(temporary)
            script, missing, output = root / "check.l3", root / "absent.pb", root / "never.pb"
            valid = ("const n=1+1; const alias=n; merge_clades_into(out,base,parent,alias,fragment);",
                     "merge_clades_into(out,base,parent,0,a,18446744073709551615,b);",
                     f"merge_clades_into({'x' * 63},base,parent,1,a);")
            for source in valid:
                script.write_text(source, encoding="ascii")
                actual = self.invoke(flags=("--check", "--script", str(script), "--script-mode", "submission"))
                self.assertEqual((actual.returncode, actual.stdout, actual.stderr), (0, "", ""))
            invalid = ("merge_clades_into();", "merge_clades_into(out,base,parent,1);",
                       "merge_clades_into(out,base,parent,1,a,2);", "merge_clades_into(out,base,parent,1,a,2,b,3,c);",
                       "merge_clades_into(out,base,parent,-1,a);", "merge_clades_into(out,base,parent,1+,a);",
                       "const n=\"path\"; const alias=n; merge_clades_into(out,base,parent,alias,a);",
                       "merge_clades_into(out,base,parent,later,a); const later=2;",
                       f"merge_clades_into({'x' * 64},base,parent,1,a);")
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
