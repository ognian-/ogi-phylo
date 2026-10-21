#!/usr/bin/env python3
"""Actual described fragment command; native tests own exact graph science."""
import argparse
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

from test_larch3_extract_cli import LIMITS


def literal_fixture(base=False, variant=0):
    """Independent C/G contexts and a C-boundary/T-root fragment source.

    All leaves have their original A genomes. BASE is a literal DAG, never
    production merge output. The complete template is sampled/extracted through
    the actual CLI to obtain the explicit resident anchored_fragment permission.
    """
    def varint(value):
        result = bytearray()
        while value >= 128:
            result.append((value & 127) | 128)
            value >>= 7
        return bytes(result + bytes([value]))

    def integer(field, value):
        return varint(field << 3) + varint(value)

    def message(field, value):
        return varint((field << 3) | 2) + varint(len(value)) + value

    if base:
        states = [(0, 0, 0), (1, 0, 0), (2, 0, 0), (0, 0, 0),
                  (0, 0, 0), (0, 0, 0), (0, 0, 0)]
        links = [(0, 1, 0, 11.), (1, 3, 0, 13.), (1, 6, 1, 14.),
                 (0, 2, 0, 12.), (2, 3, 0, 15.), (2, 6, 1, 16.),
                 (3, 4, 0, 17.), (3, 5, 1, 18.)]
        names = {4: b"a", 5: b"b", 6: b"c"}
    else:
        states = [(0, 0, 0), (1, 0, 0), (3, 1, 0),
                  (0, 0, 0), (0, 0, 0), (0, 0, 0)]
        links = [(0, 1, 0, 11.), (1, 2, 0, -0.), (1, 5, 1, 14.),
                 (2, 3, 0, 5.), (2, 4, 1, 6.)]
        names = {3: b"a", 4: b"b", 5: b"c"}
        if variant == 1:
            names[3] = b"d"
        elif variant == 2:
            states[3] = (2, 0, 0)
        elif variant == 3:
            names[4], names[5] = b"c", b"b"
    output = message(4, b"AAC" if variant == 4 else b"AAA")
    for index, (parent, child, clade, weight) in enumerate(links):
        edge = integer(1, index) + integer(2, parent) + integer(3, clade) + integer(4, child)
        for position, (before, after) in enumerate(zip(states[parent], states[child]), 1):
            if before != after:
                mutation = integer(1, position) + integer(2, before) + message(3, varint(after))
                edge += message(5, mutation)
        edge += varint((6 << 3) | 5) + struct.pack("<f", weight)
        output += message(1, edge)
    for node in range(len(states)):
        encoded = integer(1, node)
        if node in names:
            encoded += message(2, names[node])
        output += message(2, encoded)
    return output


class MergeFragmentCli(unittest.TestCase):
    def invoke(self, source="", flags=()):
        return subprocess.run([str(OPTIONS.larch3), *LIMITS, *flags], input=source,
                              text=True, capture_output=True, timeout=30)

    @staticmethod
    def rows(actual, prefix):
        return [dict(part.split("=", 1) for part in line.split() if "=" in part)
                for line in actual.stdout.splitlines() if line.startswith(prefix)]

    def test_actual_two_contexts_and_owned_result_survive_all_input_drops(self):
        with tempfile.TemporaryDirectory(prefix="ogi-fragment-cli-") as temporary:
            root = Path(temporary)
            base, template = root / "base.pb", root / "template.pb"
            base.write_bytes(literal_fixture(base=True))
            template.write_bytes(literal_fixture())
            for storage in ("chain", "cdra"):
                for workers in ("1", "4"):
                    with self.subTest(storage=storage, workers=workers):
                        saved = root / f"joined-{storage}-{workers}.pb"
                        source = (f'load(base,"{base}"); load(template,"{template}");\n'
                                  'sample(parent,template,1979,12); extract(fragment,parent,2);\n'
                                  'const prior=1;\n'
                                  'merge_fragment(/* description owns punctuation */\n'
                                  'joined,\nbase, // raw-token/source index differs\nfragment);\n'
                                  'merge_fragment(repeated,joined,fragment); drop(repeated);\n'
                                  'merge(copy,joined); drop(copy);\n'
                                  f'save(joined,"{saved}");\n'
                                  'drop(base); drop(template); drop(parent); drop(fragment);\n'
                                  'objects; validate(joined);\n'
                                  'sample(child,joined,1979,12); drop(joined);\n'
                                  'validate(child); drop(child); objects; quit;\n')
                        flags = ("--storage", storage, "--workers", workers)
                        actual = self.invoke(source, flags)
                        self.assertEqual((actual.returncode, actual.stderr), (0, ""), actual.stderr)
                        summaries = self.rows(actual, "merge_fragment ")
                        self.assertEqual(len(summaries), 2)
                        for index, row in enumerate(summaries):
                            self.assertEqual(len(row), 76)
                            self.assertEqual((row["count"], row["added"], row["published"],
                                              row["workers_requested"], row["workers_used"],
                                              row["graphs_added"], row["add_calls"], row["add_successes"],
                                              row["fragment_calls"], row["fragment_successes"], row["fragment_failures"],
                                              row["snapshot_calls"], row["snapshot_failures"], row["anchored_calls"]),
                                             ("2", "2", "1", workers, "1", "1", "1", "1", "1", "1", "0", "1", "0", "0"))
                            self.assertEqual((row["output_nodes"], row["output_edges"], row["output_mutations"],
                                              row["output_alleles"], row["fragment_local_nodes"],
                                              row["fragment_internal_edges"], row["fragment_context_attachments"],
                                              row["merger_current_bytes"], row["validated"], row["cancelled"]),
                                             ("8", "12", "14", "14", "3", "2", "2", "0", "1", "0"))
                            self.assertEqual((row["source_nodes"], row["source_edges"], row["fragment_context_node_scans"]),
                                             ("7", "8", "6") if index == 0 else ("8", "12", "7"))
                            self.assertGreater(int(row["output_current_bytes"]), 0)
                            self.assertEqual(row["anchored_outside_node_scans"], "0")
                            self.assertEqual(row["anchored_outside_edge_scans"], "0")
                            phases = ("fragment_setup_ns", "fragment_validation_ns", "fragment_local_ns",
                                      "fragment_context_ns", "fragment_statistics_ns")
                            self.assertLessEqual(sum(int(row[key]) for key in phases), int(row["fragment_attempt_ns"]))
                            self.assertLessEqual(int(row["fragment_attempt_ns"]), int(row["total_ns"]))
                        inputs = self.rows(actual, "merge_fragment_input ")
                        self.assertEqual([row["index"] for row in inputs], ["0", "1", "0", "1"])
                        for row in inputs:
                            self.assertEqual(len(row), 7)
                            self.assertEqual((row["attempted"], row["added"], row["problem"], row["problem_offset"]),
                                             ("1", "1", "0", "0"))
                        # Historical ordinary command retains EXACT old schema.
                        ordinary = self.rows(actual, "merged ")
                        self.assertEqual(len(ordinary), 1)
                        self.assertEqual(len(ordinary[0]), 49)
                        inventory = self.rows(actual, "objects ")
                        self.assertEqual([row["graphs"] for row in inventory], ["1", "0"])
                        self.assertTrue(all(row["loads"] == "2" and row["inspections"] == "0" for row in inventory))
                        self.assertEqual((inventory[-1]["main_owned_bytes"], inventory[-1]["private_owned_bytes"],
                                          inventory[-1]["private_reserved_bytes"]), ("192", "0", "0"))
                        self.assertTrue(all(row["count"] == row["succeeded"] for row in self.rows(actual, "validated ")))
                        reloaded = self.invoke(f'load(copy,"{saved}"); validate(copy); drop(copy); quit;\n', flags)
                        self.assertEqual((reloaded.returncode, reloaded.stderr), (0, ""), reloaded.stderr)

    def test_late_incompatibility_wrong_kind_and_budget_fail_stick_at_prefix(self):
        with tempfile.TemporaryDirectory(prefix="ogi-fragment-prefix-") as temporary:
            root = Path(temporary)
            base = root / "base.pb"
            base.write_bytes(literal_fixture(base=True))
            for variant in range(5):
                template, suffix = root / f"template{variant}.pb", root / "never.pb"
                template.write_bytes(literal_fixture(variant=variant))
                cases = [("merge_fragment(joined,base,fragment);", ())] if variant else [
                    ("merge_fragment(joined,fragment,fragment);", ()),
                    ("merge_fragment(joined,base,parent);", ()),
                    ("merge_fragment(joined,missing,fragment);", ()),
                    ("merge_fragment(joined,base,fragment);", ("--merge-bytes", "1"))]
                for command, flags in cases:
                    with self.subTest(variant=variant, command=command, flags=flags):
                        source = (f'load(base,"{base}"); load(template,"{template}");\n'
                                  'sample(parent,template,1979,12); extract(fragment,parent,2);\n'
                                  f'{command}\nsave(base,"{suffix}");\n')
                        actual = self.invoke(source, flags)
                        self.assertEqual(actual.returncode, 1, actual.stderr)
                        self.assertIn("committed_commands=4;", actual.stderr)
                        self.assertEqual(self.rows(actual, "merge_fragment "), [])
                        self.assertEqual(self.rows(actual, "merge_fragment_input "), [])
                        self.assertFalse(suffix.exists())
                        self.assertNotIn("ownership imbalance", actual.stderr)

    def test_described_exact_three_names_check_no_effects_and_bad_productions(self):
        with tempfile.TemporaryDirectory(prefix="ogi-fragment-check-") as temporary:
            root = Path(temporary)
            script, missing, output = root / "check.l3", root / "missing.pb", root / "never.pb"
            valid = ("merge_fragment(out,base,fragment);",
                     "const earlier=1+2; merge_fragment(/*c*/out,\nbase,\nfragment);",
                     f"merge_fragment({'x' * 63},base,fragment);")
            for source in valid:
                script.write_text(source, encoding="ascii")
                actual = self.invoke(flags=("--check", "--script", str(script), "--script-mode", "submission"))
                self.assertEqual((actual.returncode, actual.stdout, actual.stderr), (0, "", ""))
            invalid = ("merge_fragment();", "merge_fragment(out);", "merge_fragment(out,base);",
                       "merge_fragment(out,base,fragment,extra);", "merge_fragment(out,base,fragment,);",
                       "merge_fragment(out,(base),fragment);", 'merge_fragment(out,"base",fragment);',
                       "merge_fragment(out,1,fragment);", "merge_fragment(out,base,1+2);",
                       "merge_fragment(out,base,fragment) extra;", "merge_fragment(out,base,fragment;",
                       "merge_fragment(out,base,);", f"merge_fragment({'x' * 64},base,fragment);")
            for source in invalid:
                with self.subTest(source=source):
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
