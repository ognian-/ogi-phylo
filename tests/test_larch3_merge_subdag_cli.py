#!/usr/bin/env python3
"""Actual direct-DAG command with an independent five-taxon wire oracle."""
import argparse
from collections import Counter
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

from test_larch3_extract_cli import LIMITS
from test_sampling_campaign import fields, parse_native


# Explicit ordinary graphs, not outputs from the production merger. Four
# descendant taxa form the selected DAG; e is outside both matching contexts.
BASE_STATES = ((0, 0, 0), (1, 1, 0), (2, 0, 0)) + ((0, 0, 0),) * 8
BASE_NAMES = {6: b"a", 7: b"b", 8: b"c", 9: b"d", 10: b"e"}
BASE_EDGES = ((0, 1, 0, 11.), (1, 3, 0, 13.), (1, 10, 1, 14.),
              (0, 2, 0, 12.), (2, 3, 0, 15.), (2, 10, 1, 16.),
              (3, 4, 0, 17.), (3, 9, 1, 18.), (4, 5, 0, 19.),
              (4, 8, 1, 20.), (5, 6, 0, 21.), (5, 7, 1, 22.))
DONOR_STATES = ((0, 0, 0), (2, 0, 0), (1, 1, 0), (3, 1, 0),
                (1, 0, 0), (2, 0, 0)) + ((0, 0, 0),) * 6
DONOR_NAMES = {7: b"a", 8: b"b", 9: b"c", 10: b"d", 11: b"e"}
DONOR_EDGES = ((0, 1, 0, 11.), (1, 3, 0, -0.), (1, 11, 1, 14.),
               (0, 2, 0, 12.), (2, 3, 0, -3.5), (2, 11, 1, 16.),
               (3, 4, 0, 17.), (3, 5, 0, 18.), (3, 10, 1, 19.),
               (4, 6, 0, 20.), (4, 9, 1, 21.), (5, 6, 0, 22.),
               (5, 9, 1, 23.), (6, 7, 0, 24.), (6, 8, 1, 25.))


def native_bytes(states, names, edges):
    def varint(value):
        result = bytearray()
        while value >= 128:
            result.append((value & 127) | 128)
            value >>= 7
        return bytes(result + bytes([value]))

    def integer(field, value):
        return varint(field << 3) + varint(value)

    def message(field, value):
        return varint(field << 3 | 2) + varint(len(value)) + value

    output = message(4, b"AAA")
    for index, (parent, child, clade, weight) in enumerate(edges):
        # Distinct source IDs intentionally are NOT the runtime edge selectors.
        edge = integer(1, 1000 + index) + integer(2, parent) + integer(3, clade) + integer(4, child)
        for position, (before, after) in enumerate(zip(states[parent], states[child]), 1):
            if before != after:
                edge += message(5, integer(1, position) + integer(2, before) + message(3, varint(after)))
        output += message(1, edge + varint(6 << 3 | 5) + struct.pack("<f", weight))
    for node in range(len(states)):
        output += message(2, integer(1, node) + (message(2, names[node]) if node in names else b""))
    return output


def roles(states, names, edges, root):
    """Finite literal leaf sets and clade partitions; no canonicalizer used."""
    leaves = {node: {names[node]} if node in names else set() for node in states}
    for _ in states:
        for parent, child, _, _ in edges:
            leaves[parent].update(leaves[child])
    result = {}
    for node in states:
        partitions = {}
        for parent, child, clade, _ in edges:
            if parent == node:
                partitions.setdefault(clade, set()).update(leaves[child])
        result[node] = (0 if node == root else 2 if node in names else 1,
                        names.get(node, b""), states[node], tuple(sorted(leaves[node])),
                        tuple((clade, tuple(sorted(value))) for clade, value in sorted(partitions.items())))
    return result


def expected_projection(attachment):
    # BASE's Z->a/b records remain once with smaller weights21/22; each new
    # U/V alternative shares Z and c, rather than duplicating them per path.
    states = dict(enumerate(BASE_STATES + ((3, 1, 0), (1, 0, 0), (2, 0, 0))))
    edges = BASE_EDGES + ((11, 12, 0, 17.), (11, 13, 0, 18.), (11, 9, 1, 19.),
                         (12, 5, 0, 20.), (12, 8, 1, 21.),
                         (13, 5, 0, 22.), (13, 8, 1, 23.),
                         (1, 11, 0, attachment), (2, 11, 0, attachment))
    node_roles = roles(states, BASE_NAMES, edges, 0)
    wire_edges = Counter()
    for parent, child, clade, weight in edges:
        mutations = tuple((position, before, (after,), b"")
                          for position, (before, after) in enumerate(zip(states[parent], states[child]), 1)
                          if before != after)
        wire_edges[(node_roles[parent], node_roles[child], clade, struct.pack("<f", weight), mutations)] += 1
    return Counter(node_roles.values()), wire_edges


def actual_projection(path):
    graph = parse_native(path)
    names = {node: name for node, name in graph["nodes"].items() if name is not None}
    edges = [(edge[2], edge[4], edge.get(3, 0), 0) for edge in graph["edges"]]
    node_roles = roles(graph["states"], names, edges, graph["root"])
    wire_edges = Counter((node_roles[edge[2]], node_roles[edge[4]], edge.get(3, 0),
                          edge[6], tuple(edge["mutations"])) for edge in graph["edges"])
    return graph, Counter(node_roles.values()), wire_edges


class MergeSubdagCli(unittest.TestCase):
    processes = 0

    @classmethod
    def tearDownClass(cls):
        print(f"merge_subdag_cli actual_subprocesses={cls.processes}")

    def invoke(self, source="", flags=()):
        type(self).processes += 1
        return subprocess.run([str(OPTIONS.larch3), *LIMITS, *flags], input=source,
                              text=True, capture_output=True, timeout=30)

    @staticmethod
    def rows(actual, prefix):
        return [dict(part.split("=", 1) for part in line.split() if "=" in part)
                for line in actual.stdout.splitlines() if line.startswith(prefix)]

    @staticmethod
    def inputs(root):
        base, donor = root / "base.pb", root / "donor.pb"
        base.write_bytes(native_bytes(BASE_STATES, BASE_NAMES, BASE_EDGES))
        donor.write_bytes(native_bytes(DONOR_STATES, DONOR_NAMES, DONOR_EDGES))
        return base, donor

    @staticmethod
    def setup(base, donor):
        return f'load(base,"{base}"); load(donor,"{donor}");\n'

    def test_real_alternative_dag_both_runtime_edges_exact_science_and_owned_ABA(self):
        with tempfile.TemporaryDirectory(prefix="ogi-subdag-cli-") as temporary:
            root = Path(temporary)
            base, donor = self.inputs(root)
            for storage in ("chain", "cdra"):
                for workers in ("1", "4"):
                    for edge, parent, boundary, weight in ((1, 1, 1, -0.), (4, 2, 2, -3.5)):
                        with self.subTest(storage=storage, workers=workers, edge=edge):
                            saved = root / f"joined-{storage}-{workers}-{edge}.pb"
                            source = (self.setup(base, donor) +
                                      'const prior=1;\nmerge_subdag(/* whole described command */\n'
                                      f'joined,base,\ndonor,{edge});\n'
                                      'drop(base); drop(donor); validate(joined);\n'
                                      f'save(joined,"{saved}"); objects;\n'
                                      f'load(probe,"{saved}"); objects; validate(probe);\n'
                                      'drop(joined); validate(probe); drop(probe); objects; quit;\n')
                            actual = self.invoke(source, ("--storage", storage, "--workers", workers,
                                                         "--max-search-nodes", "1", "--max-search-leaves", "1"))
                            self.assertEqual((actual.returncode, actual.stderr), (0, ""), actual.stderr)
                            summaries = self.rows(actual, "merge_subdag ")
                            self.assertEqual(len(summaries), 1)  # NeedInput must not redispatch any prefix.
                            row = summaries[0]
                            self.assertEqual(len(row), 103)
                            numbers = dict(count=2, added=2, published=1, workers_requested=int(workers), workers_used=1,
                                           graphs_added=1, source_nodes=11, source_edges=12, add_calls=1, add_successes=1,
                                           add_failures=0, output_nodes=14, output_edges=21, output_mutations=22, output_alleles=22,
                                           snapshot_attempted=1, snapshot_complete=1, validated=1, cancelled=0, merger_current_bytes=0,
                                           batch_attempted=1, batch_complete=1, batch_count=1, batch_stage_attempted=1, batch_staged=1,
                                           batch_attach_attempted=1, batch_attached=1, batch_final_prefix_nodes=14,
                                           batch_problem=0, batch_problem_offset=0, batch_local_nodes=8, batch_internal_edges=9,
                                           batch_context_attachments=2, batch_context_node_scans=13, batch_projection_edges=8,
                                           subdag_source_edge=edge, subdag_source_parent=parent, subdag_source_root=3,
                                           subdag_source_nodes=12, subdag_source_edges=15, subdag_selected_nodes=8,
                                           subdag_selected_edges=10, subdag_selected_leaves=4, subdag_boundary_entries=boundary,
                                           subdag_source_validated=1, subdag_selection_complete=1, subdag_source_node_scans=12,
                                           subdag_selection_node_visits=8, subdag_selection_edge_visits=9,
                                           subdag_alternative_scanned_edges=10, subdag_alternative_checks=2,
                                           subdag_alternative_projection_edges=2)
                            for key, value in numbers.items():
                                self.assertEqual(int(row[key]), value, (key, row))
                            self.assertNotIn("fragment_calls", row)
                            self.assertGreater(int(row["output_current_bytes"]), 0)
                            self.assertGreater(int(row["subdag_selection_scratch_bytes"]), 0)
                            self.assertGreaterEqual(int(row["subdag_selection_incoming_scans"]), 7)
                            phases = ("batch_setup_ns", "batch_validation_ns", "batch_local_ns", "batch_context_ns", "batch_statistics_ns")
                            self.assertLessEqual(sum(int(row[key]) for key in phases), int(row["batch_total_ns"]))
                            self.assertLessEqual(int(row["subdag_alternative_ns"]), int(row["batch_local_ns"]))
                            self.assertLessEqual(int(row["batch_total_ns"]), int(row["total_ns"]))
                            common = self.rows(actual, "merge_subdag_input ")
                            fragments = self.rows(actual, "merge_subdag_fragment ")
                            self.assertEqual([item["index"] for item in common], ["0", "1"])
                            self.assertEqual([item["source"] for item in common], ["0:1", "1:1"])
                            self.assertEqual([len(item) for item in common], [7, 7])
                            for item in common:
                                self.assertEqual((item["attempted"], item["added"], item["problem"], item["problem_offset"]),
                                                 ("1", "1", "0", "0"))
                            self.assertEqual(len(fragments), 1)
                            fragment = fragments[0]
                            self.assertEqual(len(fragment), 10)
                            self.assertEqual((fragment["index"], fragment["source"], fragment["stage_attempted"], fragment["staged"],
                                              fragment["attach_attempted"], fragment["attached"], fragment["problem"], fragment["problem_offset"]),
                                             ("0", "1:1", "1", "1", "1", "1", "0", "0"))
                            self.assertEqual(int(common[1]["add_ns"]), int(fragment["stage_ns"]) + int(fragment["attach_ns"]))
                            self.assertEqual([item["graphs"] for item in self.rows(actual, "objects ")], ["1", "2", "0"])
                            self.assertEqual([item["handle"] for item in self.rows(actual, "loaded ")], ["0:1", "1:1", "0:2"])
                            self.assertEqual(row["handle"], "2:1")
                            for item in self.rows(actual, "validated "):
                                self.assertEqual((item["count"], item["succeeded"], item["failed"]), ("1", "1", "0"))
                            empty = self.rows(actual, "objects ")[-1]
                            self.assertEqual((empty["private_owned_bytes"], empty["private_reserved_bytes"]), ("0", "0"))
                            graph, nodes, arcs = actual_projection(saved)
                            self.assertEqual(graph["reference"], b"AAA")
                            self.assertEqual((len(graph["nodes"]), len(graph["edges"])), (14, 21))
                            self.assertEqual((nodes, arcs), expected_projection(weight))
                            self.assertEqual(sum(len(item["mutations"]) for item in graph["edges"]), 22)
                            # The canonical serializer carries no optional reference field.
                            for field, payload in fields(saved.read_bytes()):
                                if field == 1:
                                    for nested, mutation in fields(payload):
                                        if nested == 5:
                                            self.assertNotIn(4, dict(fields(mutation)))

    def test_runtime_failures_have_no_merge_rows_or_suffix_effects(self):
        with tempfile.TemporaryDirectory(prefix="ogi-subdag-prefix-") as temporary:
            root = Path(temporary)
            base, donor = self.inputs(root)
            never = root / "must-not-exist.pb"
            bad_names = dict(DONOR_NAMES)
            bad_names[10] = b"f"
            incompatible = root / "unknown-leaf.pb"
            incompatible.write_bytes(native_bytes(DONOR_STATES, bad_names, DONOR_EDGES))
            cases = [
                (self.setup(base, donor), 'merge_subdag(out,missing,donor,1);', (), 2),
                (self.setup(base, donor), 'merge_subdag(base,base,donor,1);', (), 2),
                (self.setup(base, donor), 'merge_subdag(out,base,donor,0);', (), 2),
                (self.setup(base, donor), 'merge_subdag(out,base,donor,15);', (), 2),
                (self.setup(base, donor), 'merge_subdag(out,base,donor,18446744073709551615);', (), 2),
                (self.setup(base, donor), 'merge_subdag(out,base,donor,1);', ("--merge-bytes", "1"), 2),
                (self.setup(base, donor), 'merge_subdag(out,base,donor,1);', ("--output-bytes", "1"), 2),
                (self.setup(base, incompatible), 'merge_subdag(out,base,donor,1);', (), 2),
                (self.setup(base, donor) + f'drop(donor); load(reused,"{donor}");\n',
                 'merge_subdag(out,base,donor,1);', (), 4),
                (self.setup(base, donor) + 'sample(tree,donor,1979,12); extract(fragment,tree,1);\n',
                 'merge_subdag(out,base,fragment,1);', (), 4),
            ]
            for prefix, command, flags, committed in cases:
                with self.subTest(command=command, flags=flags, committed=committed):
                    actual = self.invoke(prefix + command + f'save(base,"{never}");\nobjects;\n', flags)
                    self.assertEqual(actual.returncode, 1, actual.stderr)
                    self.assertIn(f"committed_commands={committed};", actual.stderr)
                    for label in ("merge_subdag ", "merge_subdag_input ", "merge_subdag_fragment ", "objects "):
                        self.assertEqual(self.rows(actual, label), [])
                    self.assertFalse(never.exists())
                    self.assertNotIn("ownership imbalance", actual.stderr)
            # Quit stops execution, not refinement of the rest of a submission.
            actual = self.invoke(self.setup(base, donor) + f'quit; merge_subdag(out,base,donor,1); save(base,"{never}");\n')
            self.assertEqual((actual.returncode, actual.stderr), (0, ""))
            self.assertEqual(self.rows(actual, "merge_subdag "), [])
            self.assertFalse(never.exists())

    def test_literal_only_description_check_without_effects_and_output_failure(self):
        with tempfile.TemporaryDirectory(prefix="ogi-subdag-grammar-") as temporary:
            root = Path(temporary)
            script, missing, never = root / "commands.l3", root / "not-there.pb", root / "never.pb"
            valid = ('merge_subdag(out,base,donor,0);',
                     'const prior=1; merge_subdag(/*c*/out,\nbase, donor,18446744073709551615);',
                     f'merge_subdag({"x" * 63},base,donor,1);')
            for source in valid:
                script.write_text(source, encoding="ascii")
                actual = self.invoke(flags=("--check", "--script", str(script), "--script-mode", "submission"))
                self.assertEqual((actual.returncode, actual.stdout, actual.stderr), (0, "", ""))
            invalid = ('merge_subdag();', 'merge_subdag(out,base,donor);',
                       'merge_subdag(out,base,donor,1,2);', 'merge_subdag(out,base,donor,-1);',
                       'merge_subdag(out,base,donor,18446744073709551616);',
                       'merge_subdag(out,base,donor,1+0);', 'merge_subdag(out,base,donor,(1));',
                       'const edge=1; merge_subdag(out,base,donor,edge);',
                       'merge_subdag(out,(base),donor,1);', 'merge_subdag(out,base,"donor",1);',
                       'merge_subdag(out,base,donor,1;', f'merge_subdag({"x" * 64},base,donor,1);')
            for source in invalid:
                script.write_text(f'load(base,"{missing}"); {source} save(base,"{never}");', encoding="ascii")
                actual = self.invoke(flags=("--script", str(script), "--script-mode", "submission"))
                self.assertEqual((actual.returncode, actual.stdout), (1, ""), actual.stderr)
                self.assertIn("committed_commands=0;", actual.stderr)
                self.assertNotIn("cannot open", actual.stderr)
                self.assertFalse(never.exists())
            base, donor = self.inputs(root)
            script.write_text(self.setup(base, donor), encoding="ascii")
            # Ignore SIGPIPE inherited from Python so EPIPE reaches the actual
            # checked response writer AFTER this new merge has committed.
            type(self).processes += 1
            process = subprocess.Popen([str(OPTIONS.larch3), *LIMITS, "--stay", "--script", str(script),
                                        "--script-mode", "submission"], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                       stderr=subprocess.PIPE, text=True, restore_signals=False)
            try:
                self.assertTrue(process.stdout.readline().startswith("loaded base "))
                self.assertTrue(process.stdout.readline().startswith("loaded donor "))
                process.stdout.close()
                process.stdout = None
                process.stdin.write(f'merge_subdag(out,base,donor,1); save(base,"{never}");\n')
                process.stdin.close()
                process.stdin = None
                _, errors = process.communicate(timeout=30)
                self.assertEqual(process.returncode, 1, errors)
                self.assertIn("committed_commands=3;", errors)
                self.assertIn("command output failed", errors)
                self.assertNotIn("ownership imbalance", errors)
                self.assertFalse(never.exists())
            finally:
                if process.poll() is None:
                    process.kill()
                    process.communicate()


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
