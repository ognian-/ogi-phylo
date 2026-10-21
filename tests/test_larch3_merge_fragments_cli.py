#!/usr/bin/env python3
"""Actual ordered plural commands; native tests own the primary literal oracle."""
import argparse
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

from test_larch3_extract_cli import LIMITS
from test_larch3_merge_fragment_cli import literal_fixture
from test_sampling_campaign import parse_native


def singleton_template():
    # Literal template's sole 5.0 edge is T->a. The singleton extracted from
    # this SECOND source contributes -0 without changing the first fragment.
    data = literal_fixture()
    old, new = b"\x35" + struct.pack("<f", 5.), b"\x35" + struct.pack("<f", -0.)
    if data.count(old) != 1:
        raise ValueError("literal singleton template edge is not unique")
    return data.replace(old, new, 1)


def four_fixture(variant=0):
    def varint(value):
        out = bytearray()
        while value >= 128:
            out.append((value & 127) | 128)
            value >>= 7
        out.append(value)
        return bytes(out)

    def integer(field, value):
        return varint(field << 3) + varint(value)

    def message(field, value):
        return varint((field << 3) | 2) + varint(len(value)) + value

    states = [(0, 0, 0), (1, 0, 0)] + [(0, 0, 0)] * 6
    names = {4: b"a", 5: b"b", 6: b"c", 7: b"d"}
    if variant and variant <= 2:
        states[2], states[3] = (3, 1, 0), (2, 0, 0)
        names[5], names[6] = b"c", b"b"
        if variant == 2:
            states[3] = (0, 0, 3)
    elif variant >= 3:
        states[2] = (3, 1, 0)
        if variant == 4:
            states[3] = (0, 0, 3)
    links = ((0, 1, 0, 11.), (1, 2, 0, -0.), (1, 7, 1, 14.),
             (2, 3, 0, 17.), (2, 6, 1, 18.), (3, 4, 0, 19.), (3, 5, 1, 20.))
    output = message(4, b"AAA")
    for index, (parent, child, clade, weight) in enumerate(links):
        edge = integer(1, index) + integer(2, parent) + integer(3, clade) + integer(4, child)
        for position, (before, after) in enumerate(zip(states[parent], states[child]), 1):
            if before != after:
                edge += message(5, integer(1, position) + integer(2, before) + message(3, varint(after)))
        output += message(1, edge + varint((6 << 3) | 5) + struct.pack("<f", weight))
    for node in range(8):
        output += message(2, integer(1, node) + (message(2, names[node]) if node in names else b""))
    return output


def root_to_a_weight(path):
    graph = parse_native(path)
    roots = [n for n in graph["nodes"] if graph["states"][n] == (3, 1, 0)]
    leaves = [n for n, name in graph["nodes"].items() if name == b"a"]
    if len(roots) != 1 or len(leaves) != 1:
        raise ValueError("expected unique literal T root and a leaf")
    edges = [edge for edge in graph["edges"] if edge[2] == roots[0] and edge[4] == leaves[0]]
    if len(edges) != 1:
        raise ValueError("expected exactly one T->a edge")
    return edges[0][6]


class MergeFragmentsCli(unittest.TestCase):
    def invoke(self, source="", flags=()):
        return subprocess.run([str(OPTIONS.larch3), *LIMITS, *flags], input=source,
                              text=True, capture_output=True, timeout=30)

    @staticmethod
    def rows(actual, prefix):
        return [dict(part.split("=", 1) for part in line.split() if "=" in part)
                for line in actual.stdout.splitlines() if line.startswith(prefix)]

    @staticmethod
    def setup(base, first, second, four=False):
        return (f'load(base,"{base}"); load(s0,"{first}"); load(s1,"{second}");\n'
                'sample(p0,s0,1979,12); sample(p1,s1,1979,12);\n'
                f'extract(f0,p0,2); extract(f1,p1,4);\n')

    def test_all_arities_both_successful_orders_and_source_free_owned_projection(self):
        with tempfile.TemporaryDirectory(prefix="ogi-fragments-cli-") as temporary:
            root = Path(temporary)
            base, first, second = (root / name for name in ("base.pb", "first.pb", "second.pb"))
            base.write_bytes(literal_fixture(base=True))
            first.write_bytes(literal_fixture())
            second.write_bytes(singleton_template())
            for storage in ("chain", "cdra"):
                for workers in ("1", "4"):
                    forward, reverse, triple, control = (root / f"{name}-{storage}-{workers}.pb"
                                                          for name in ("forward", "reverse", "triple", "control"))
                    source = (self.setup(base, first, second) +
                              'const earlier=1979; merge_fragments(one,base,f0); drop(one);\n'
                              'merge_fragments(/*whole description*/forward,\nbase, f0,\nf1);\n'
                              f'save(forward,"{forward}"); drop(forward);\n'
                              'merge_fragments(reverse,base,f1,f0);\n'
                              f'save(reverse,"{reverse}"); drop(reverse);\n'
                              'merge_fragments(joined,base,f0,f1,f0);\n'
                              'merge_fragment(c0,base,f0); merge_fragment(c1,c0,f1);\n'
                              f'save(c1,"{control}"); drop(c0); drop(c1);\n'
                              f'save(joined,"{triple}");\n'
                              'drop(base); drop(s0); drop(s1); drop(p0); drop(p1); drop(f0); drop(f1);\n'
                              'objects; validate(joined); sample(child,joined,1979,12);\n'
                              'drop(joined); validate(child); drop(child); objects; quit;\n')
                    flags = ("--storage", storage, "--workers", workers)
                    actual = self.invoke(source, flags)
                    self.assertEqual((actual.returncode, actual.stderr), (0, ""), actual.stderr)
                    summaries = self.rows(actual, "merge_fragments ")
                    self.assertEqual(len(summaries), 4)
                    counts = ((2, 1, 3, 2, 2, 6), (3, 2, 4, 2, 4, 13),
                              (3, 2, 4, 2, 3, 12), (4, 3, 7, 4, 6, 20))
                    for row, (count, fragments, local, internal, attachments, scans) in zip(summaries, counts):
                        self.assertEqual(len(row), 76)
                        expected = {"count": count, "added": count, "published": 1, "workers_requested": int(workers),
                                    "workers_used": 1, "graphs_added": 1, "source_nodes": 7, "source_edges": 8,
                                    "add_calls": 1, "add_successes": 1, "add_failures": 0,
                                    "fragment_calls": fragments, "fragment_successes": fragments, "fragment_failures": 0,
                                    "fragment_local_nodes": local, "fragment_internal_edges": internal,
                                    "fragment_context_attachments": attachments, "fragment_context_node_scans": scans,
                                    "snapshot_calls": 1, "snapshot_failures": 0, "anchored_calls": 0,
                                    "output_nodes": 8, "output_edges": 12, "output_mutations": 14, "output_alleles": 14,
                                    "validated": 1, "cancelled": 0, "merger_current_bytes": 0}
                        for key, value in expected.items():
                            self.assertEqual(int(row[key]), value, (key, row))
                        self.assertGreater(int(row["output_current_bytes"]), 0)
                    rows = self.rows(actual, "merge_fragments_input ")
                    self.assertEqual([row["index"] for row in rows], ["0", "1", "0", "1", "2", "0", "1", "2", "0", "1", "2", "3"])
                    for row in rows:
                        self.assertEqual(len(row), 7)
                        self.assertEqual((row["attempted"], row["added"], row["problem"]), ("1", "1", "0"))
                    self.assertEqual(rows[-1]["source"], rows[-3]["source"])  # F0 preserved twice.
                    self.assertEqual([len(row) for row in self.rows(actual, "merge_fragment ")], [76, 76])
                    self.assertEqual(root_to_a_weight(forward), struct.pack("<f", -0.))
                    self.assertEqual(root_to_a_weight(reverse), struct.pack("<f", 5.))
                    self.assertEqual(forward.read_bytes(), triple.read_bytes())
                    self.assertEqual(forward.read_bytes(), control.read_bytes())  # projection, NOT occurrence history.
                    inventory = self.rows(actual, "objects ")
                    self.assertEqual([row["graphs"] for row in inventory], ["1", "0"])
                    self.assertEqual((inventory[-1]["main_owned_bytes"], inventory[-1]["private_owned_bytes"],
                                      inventory[-1]["private_reserved_bytes"]), ("192", "0", "0"))
                    reloaded = self.invoke(f'load(copy,"{triple}"); validate(copy); drop(copy); quit;\n', flags)
                    self.assertEqual((reloaded.returncode, reloaded.stderr), (0, ""), reloaded.stderr)

    def test_newly_created_context_required_before_later_fragment_and_failure_prefixes(self):
        with tempfile.TemporaryDirectory(prefix="ogi-fragments-prefix-") as temporary:
            root = Path(temporary)
            four = [root / f"four{variant}.pb" for variant in range(3)]
            for variant, path in enumerate(four):
                path.write_bytes(four_fixture(variant))
            order_sources = [root / f"order{variant}.pb" for variant in (3, 4)]
            for variant, path in zip((3, 4), order_sources):
                path.write_bytes(four_fixture(variant))
            order_prefix = self.setup(four[0], *order_sources, four=True)
            both = self.invoke(order_prefix + 'merge_fragments(forward,base,f0,f1); '
                               'merge_fragments(reverse,base,f1,f0); validate(forward,reverse); quit;\n')
            self.assertEqual((both.returncode, both.stderr), (0, ""), both.stderr)
            self.assertEqual([(row["output_nodes"], row["output_edges"], row["fragment_context_attachments"])
                              for row in self.rows(both, "merge_fragments ")], [("10", "14", "3"), ("10", "13", "2")])
            prefix = self.setup(*four, four=True)
            success = self.invoke(prefix + 'merge_fragments(out,base,f0,f1,f1); validate(out); quit;\n', ("--workers", "4"))
            self.assertEqual((success.returncode, success.stderr), (0, ""), success.stderr)
            row = self.rows(success, "merge_fragments ")[0]
            self.assertEqual((row["count"], row["fragment_successes"], row["fragment_context_attachments"],
                              row["fragment_local_nodes"], row["fragment_internal_edges"], row["output_nodes"], row["output_edges"]),
                             ("4", "3", "3", "11", "8", "11", "15"))
            suffix = root / "never.pb"
            failed = self.invoke(prefix + f'merge_fragments(out,base,f1,f0); save(base,"{suffix}");\n')
            self.assertEqual(failed.returncode, 1, failed.stderr)
            self.assertIn("committed_commands=7;", failed.stderr)
            self.assertEqual(self.rows(failed, "merge_fragments "), [])
            self.assertFalse(suffix.exists())
            base, first, second = (root / name for name in ("base.pb", "first.pb", "second.pb"))
            base.write_bytes(literal_fixture(base=True)); first.write_bytes(literal_fixture()); second.write_bytes(singleton_template())
            prefix = self.setup(base, first, second) + 'extract(full,p0,1);\n'
            commands = (("merge_fragments(out,base,full,f1,f0);", ()),
                        ("merge_fragments(out,base,f0,full,f0);", ()),
                        ("merge_fragments(out,base,f0,f1,full);", ()),
                        ("merge_fragments(out,base,f0,p1,f0);", ()),
                        ("merge_fragments(out,base,f0,f1,missing);", ()),
                        ("merge_fragments(out,base,f0,f1,f0);", ("--merge-bytes", "1")))
            for command, flags in commands:
                actual = self.invoke(prefix + f'{command} save(base,"{suffix}");\n', flags)
                self.assertEqual(actual.returncode, 1, actual.stderr)
                self.assertIn("committed_commands=8;", actual.stderr)
                self.assertEqual(self.rows(actual, "merge_fragments "), [])
                self.assertEqual(self.rows(actual, "merge_fragments_input "), [])
                self.assertFalse(suffix.exists())
                self.assertNotIn("ownership imbalance", actual.stderr)

    def test_all_three_described_productions_check_without_effects_and_reject_bad_shapes(self):
        with tempfile.TemporaryDirectory(prefix="ogi-fragments-check-") as temporary:
            root = Path(temporary)
            script, missing, output = root / "check.l3", root / "missing.pb", root / "never.pb"
            valid = ("merge_fragments(out,base,f0);", "merge_fragments(out,base,f0,f1);",
                     "const n=1979; merge_fragments(out,base,f0,f1,f0); sample(child,out,n+1,12);",
                     f"merge_fragments({'x' * 63},base,/*c*/f0,\nf1,f2);")
            for source in valid:
                script.write_text(source, encoding="ascii")
                actual = self.invoke(flags=("--check", "--script", str(script), "--script-mode", "submission"))
                self.assertEqual((actual.returncode, actual.stdout, actual.stderr), (0, "", ""))
            invalid = ("merge_fragments();", "merge_fragments(out,base);", "merge_fragments(out,base,f0,f1,f2,f3);",
                       "merge_fragments(out,base,f0,);", "merge_fragments(out,base,f0,f1,);",
                       "merge_fragments(out,base,f0,,f1);", "merge_fragments(out,base,(f0));",
                       'merge_fragments(out,base,"f0");', "merge_fragments(out,base,1);",
                       "merge_fragments(out,base,f0,f1,2+3);", "merge_fragments(out,base,f0) extra;",
                       "merge_fragments(out,base,f0;", f"merge_fragments({'x' * 64},base,f0,f1,f2);")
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
