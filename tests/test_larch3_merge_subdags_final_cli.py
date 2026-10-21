#!/usr/bin/env python3
"""Actual multi-DONOR CLI; literal DAG science, not production grammar tables."""
import argparse
from collections import Counter
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

from test_larch3_extract_cli import LIMITS, MIB
from test_larch3_merge_subdag_cli import (BASE_STATES, BASE_NAMES, BASE_EDGES,
    DONOR_STATES, DONOR_NAMES, DONOR_EDGES, native_bytes, actual_projection,
    expected_projection, roles)


# A's selected W(a,c) has no BASE context. B introduces an (a,c) clade with
# TWO existing alternatives U/V, so final reconciliation also attaches W there.
# These arrays are independent wire input; no production merger constructs it.
A_STATES = BASE_STATES[:4] + ((1, 0, 0), (0, 0, 3)) + BASE_STATES[6:]
A_NAMES = dict(BASE_NAMES)
A_NAMES[7], A_NAMES[8] = b"c", b"b"
B_STATES = ((0, 0, 0), (2, 0, 0), (1, 1, 0), (3, 1, 0),
            (0, 1, 0), (1, 0, 0), (2, 0, 0)) + ((0, 0, 0),) * 5
B_NAMES = {7: b"a", 8: b"b", 9: b"c", 10: b"d", 11: b"e"}
B_EDGES = ((0, 1, 0, 11.), (1, 3, 0, -0.), (1, 11, 1, 14.),
           (0, 2, 0, 12.), (2, 3, 0, -3.5), (2, 11, 1, 16.),
           (3, 4, 0, 17.), (3, 10, 1, 19.),
           (4, 5, 0, 20.), (4, 6, 0, 22.), (4, 8, 1, 21.),
           (5, 7, 0, 24.), (5, 9, 1, 25.), (6, 7, 0, 26.), (6, 9, 1, 27.))


def prerequisite_projection():
    """Literal BASE + W/U/V/B arcs, not a sequential production-merge oracle."""
    states = dict(enumerate(BASE_STATES + ((0, 0, 3), (0, 1, 0),
                                         (1, 0, 0), (2, 0, 0))))
    edges = BASE_EDGES + ((11, 6, 0, 21.), (11, 8, 1, 22.),
        (12, 13, 0, 20.), (12, 14, 0, 22.), (12, 7, 1, 21.),
        (13, 6, 0, 24.), (13, 8, 1, 25.), (14, 6, 0, 26.), (14, 8, 1, 27.),
        (3, 12, 0, 17.), (12, 11, 0, 19.))
    node_roles = roles(states, BASE_NAMES, edges, 0)
    arcs = Counter()
    for parent, child, clade, weight in edges:
        mutations = tuple((position, before, (after,), b"")
            for position, (before, after) in enumerate(zip(states[parent], states[child]), 1)
            if before != after)
        arcs[node_roles[parent], node_roles[child], clade, struct.pack("<f", weight), mutations] += 1
    return Counter(node_roles.values()), arcs


class MergeSubdagsFinalCli(unittest.TestCase):
    processes = 0

    @classmethod
    def tearDownClass(cls):
        print(f"merge_subdags_final_cli actual_subprocesses={cls.processes}")

    def invoke(self, source="", flags=()):
        type(self).processes += 1
        return subprocess.run([str(OPTIONS.larch3), *LIMITS, *flags], input=source,
                              text=True, capture_output=True, timeout=30)

    @staticmethod
    def rows(actual, prefix, name=None):
        return [dict(item.split("=", 1) for item in line.split() if "=" in item)
            for line in actual.stdout.splitlines()
            if line.startswith(prefix) and (name is None or line.split()[1] == name)]

    @staticmethod
    def fixtures(root, prerequisite=False):
        base, first, second = (root / name for name in ("base.pb", "first.pb", "second.pb"))
        base.write_bytes(native_bytes(BASE_STATES, BASE_NAMES, BASE_EDGES))
        first.write_bytes(native_bytes(A_STATES if prerequisite else DONOR_STATES,
                                      A_NAMES if prerequisite else DONOR_NAMES,
                                      BASE_EDGES if prerequisite else DONOR_EDGES))
        second.write_bytes(native_bytes(B_STATES, B_NAMES, B_EDGES))
        return base, first, second

    @staticmethod
    def setup(base, first, second=None):
        source = f'load(base,"{base}"); load(a,"{first}");\n'
        return source + (f'load(b,"{second}");\n' if second is not None else "")

    def report(self, actual, name, *, count, donors, first_indices, local, internal,
               attachments, nodes, edges, mutations, workers, selected):
        summaries = self.rows(actual, "merge_subdags_final ", name)
        self.assertEqual(len(summaries), 1)  # Whole-command NeedInput/replay is once-only.
        row = summaries[0]
        self.assertEqual(len(row), 82)
        numbers = dict(count=count + 1, added=count + 1, published=1,
            workers_requested=workers, workers_used=1, graphs_added=1, source_nodes=11,
            source_edges=12, add_calls=1, add_successes=1, add_failures=0,
            output_nodes=nodes, output_edges=edges, output_mutations=mutations,
            output_alleles=mutations, snapshot_attempted=1, snapshot_complete=1,
            validated=1, cancelled=0, merger_current_bytes=0,
            batch_attempted=1, batch_complete=1, batch_count=count,
            batch_stage_attempted=count, batch_staged=count,
            batch_attach_attempted=count, batch_attached=count,
            batch_final_prefix_nodes=nodes, batch_problem=0, batch_problem_offset=0,
            batch_local_nodes=local, batch_internal_edges=internal,
            batch_context_attachments=attachments, batch_context_node_scans=count * (nodes - 1),
            unique_donors=donors, donor_validation_attempts=donors,
            donors_validated=donors, donor_validation_reuses=count - donors)
        for key, expected in numbers.items():
            self.assertEqual(int(row[key]), expected, (key, row))
        self.assertNotIn("fragment_calls", row)
        self.assertGreater(int(row["output_current_bytes"]), 0)
        phases = ("batch_setup_ns", "batch_validation_ns", "batch_local_ns",
                  "batch_context_ns", "batch_statistics_ns")
        self.assertLessEqual(sum(int(row[key]) for key in phases), int(row["batch_total_ns"]))
        self.assertLessEqual(int(row["batch_total_ns"]), int(row["total_ns"]))
        self.assertLessEqual(int(row["donor_validation_ns"]), int(row["batch_validation_ns"]))
        common = self.rows(actual, "merge_subdags_final_input ", name)
        selections = self.rows(actual, "merge_subdags_final_selection ", name)
        fragments = self.rows(actual, "merge_subdags_final_fragment ", name)
        self.assertEqual(len(common), count + 1)
        self.assertEqual(len(selections), count)
        self.assertEqual(len(fragments), count)
        self.assertEqual([int(item["index"]) for item in common], list(range(count + 1)))
        for item in common:
            self.assertEqual(len(item), 7)
            self.assertEqual((item["attempted"], item["added"], item["problem"], item["problem_offset"]),
                             ("1", "1", "0", "0"))
        for i, (selection, fragment, first, expected) in enumerate(zip(selections, fragments, first_indices, selected)):
            self.assertEqual(len(selection), 32)
            self.assertEqual(len(fragment), 10)
            self.assertEqual((int(selection["index"]), int(fragment["index"])), (i, i))
            self.assertEqual(selection["source"], common[i + 1]["source"])
            self.assertEqual(fragment["source"], selection["source"])
            self.assertEqual((fragment["stage_attempted"], fragment["staged"],
                              fragment["attach_attempted"], fragment["attached"],
                              fragment["problem"], fragment["problem_offset"]), ("1", "1", "1", "1", "0", "0"))
            self.assertEqual(int(common[i + 1]["add_ns"]), int(fragment["stage_ns"]) + int(fragment["attach_ns"]))
            self.assertEqual(int(selection["validation_input"]), first)  # NOT common-row index+1.
            self.assertEqual(int(selection["validation_attempted"]), int(first == i))
            self.assertEqual(int(selection["validation_reused"]), int(first != i))
            self.assertEqual((selection["subdag_source_validated"], selection["subdag_selection_complete"]), ("1", "1"))
            if first != i:
                self.assertEqual(selection["source"], selections[first]["source"])
                self.assertEqual(selection["donor_validation_ns"], "0")
            self.assertLessEqual(int(selection["donor_validation_ns"]), int(fragment["stage_ns"]))
            for key, value in expected.items():
                self.assertEqual(int(selection["subdag_" + key]), value, (i, key, selection))
        self.assertEqual(sum(int(item["donor_validation_ns"]) for item in selections), int(row["donor_validation_ns"]))
        self.assertLessEqual(sum(int(item["subdag_selection_ns"]) for item in selections), int(row["batch_setup_ns"]))
        self.assertLessEqual(sum(int(item["subdag_alternative_ns"]) for item in selections), int(row["batch_local_ns"]))
        self.assertLessEqual(sum(int(item["stage_ns"]) + int(item["attach_ns"]) for item in fragments), int(row["batch_total_ns"]))
        return row

    def empty(self, actual):
        last = self.rows(actual, "objects ")[-1]
        self.assertEqual((last["graphs"], last["private_owned_bytes"], last["private_reserved_bytes"]), ("0", "0", "0"))
        self.assertNotIn("ownership imbalance", actual.stderr)

    def test_all_arities_repeated_donor_different_boundaries_owned_reload_and_old_schema(self):
        with tempfile.TemporaryDirectory(prefix="ogi-subdags-arities-") as temporary:
            root = Path(temporary)
            base, donor, _ = self.fixtures(root)
            for storage in ("chain", "cdra"):
                for workers in (1, 4):
                    with self.subTest(storage=storage, workers=workers):
                        paths = [root / f"{label}-{storage}-{workers}.pb" for label in ("one", "two", "joined")]
                        source = (self.setup(base, donor) +
                            'merge_subdag(old,base,a,1); drop(old);\nconst prior=1;\n'
                            f'merge_subdags_final(one,base,a,1); save(one,"{paths[0]}"); drop(one);\n'
                            'merge_subdags_final(/* all captured positions */two,\nbase,a,1,a,4);\n'
                            f'save(two,"{paths[1]}"); drop(two);\n'
                            'merge_subdags_final(joined,base,a,1,a,4,a,1);\n'
                            f'save(joined,"{paths[2]}"); drop(base); drop(a); validate(joined); objects;\n'
                            f'load(probe,"{paths[2]}"); objects; validate(probe); drop(joined); validate(probe); drop(probe); objects; quit;\n')
                        actual = self.invoke(source, ("--storage", storage, "--workers", str(workers)))
                        self.assertEqual((actual.returncode, actual.stderr), (0, ""), actual.stderr)
                        old = self.rows(actual, "merge_subdag ")
                        self.assertEqual([len(item) for item in old], [103])
                        self.assertEqual((old[0]["output_nodes"], old[0]["output_edges"]), ("14", "21"))
                        for count, name in enumerate(("one", "two", "joined"), 1):
                            selected = [dict(source_edge=edge, source_parent=1 if edge == 1 else 2,
                                source_root=3, source_nodes=12, source_edges=15, selected_nodes=8,
                                selected_edges=10, selected_leaves=4, boundary_entries=1 if edge == 1 else 2)
                                for edge in (1, 4, 1)[:count]]
                            self.report(actual, name, count=count, donors=1, first_indices=[0] * count,
                                local=8 * count, internal=9 * count, attachments=2 * count,
                                nodes=14, edges=21, mutations=22, workers=workers, selected=selected)
                        for path, weight in zip(paths, (-0., -3.5, -3.5)):
                            graph, nodes, arcs = actual_projection(path)
                            self.assertEqual(graph["reference"], b"AAA")
                            self.assertEqual((nodes, arcs), expected_projection(weight))
                        self.assertEqual([row["graphs"] for row in self.rows(actual, "objects ")], ["1", "2", "0"])
                        self.assertEqual([row["handle"] for row in self.rows(actual, "loaded ")], ["0:1", "1:1", "0:2"])
                        self.assertEqual(self.rows(actual, "merge_subdags_final ", "joined")[0]["handle"], "2:4")
                        self.empty(actual)

    def test_genuine_later_dag_context_both_orders_and_nonconsecutive_validation_reuse(self):
        with tempfile.TemporaryDirectory(prefix="ogi-subdags-prerequisite-") as temporary:
            root = Path(temporary)
            base, first, second = self.fixtures(root, True)
            expected = prerequisite_projection()
            selections = {"a": dict(source_edge=8, source_parent=4, source_root=5, source_nodes=11,
                source_edges=12, selected_nodes=3, selected_edges=3, selected_leaves=2, boundary_entries=1),
                "b": dict(source_edge=6, source_parent=3, source_root=4, source_nodes=12,
                source_edges=15, selected_nodes=6, selected_edges=8, selected_leaves=3, boundary_entries=2)}
            singular = self.invoke(self.setup(base, first, second) + 'merge_subdag(no,base,a,8); objects;\n')
            self.assertEqual(singular.returncode, 1)
            self.assertIn("committed_commands=3;", singular.stderr)
            self.assertEqual(self.rows(singular, "merge_subdag "), [])
            for storage in ("chain", "cdra"):
                for workers in (1, 4):
                    with self.subTest(storage=storage, workers=workers):
                        paths = [root / f"{name}-{storage}-{workers}.pb" for name in ("forward", "reverse", "joined")]
                        source = (self.setup(base, first, second) +
                            f'merge_subdags_final(forward,base,a,8,b,6); save(forward,"{paths[0]}"); drop(forward);\n'
                            f'merge_subdags_final(reverse,base,b,6,a,8); save(reverse,"{paths[1]}"); drop(reverse);\n'
                            f'merge_subdags_final(joined,base,a,8,b,6,a,8); save(joined,"{paths[2]}");\n'
                            'drop(base); drop(a); drop(b); validate(joined); objects;\n'
                            f'load(probe,"{paths[2]}"); validate(probe); drop(joined); validate(probe); drop(probe); objects; quit;\n')
                        actual = self.invoke(source, ("--storage", storage, "--workers", str(workers)))
                        self.assertEqual((actual.returncode, actual.stderr), (0, ""), actual.stderr)
                        for name, order, firsts in (("forward", "ab", [0, 1]), ("reverse", "ba", [0, 1]),
                                                    ("joined", "aba", [0, 1, 0])):
                            repeated = len(order) == 3
                            self.report(actual, name, count=len(order), donors=2, first_indices=firsts,
                                local=12 if repeated else 9, internal=11 if repeated else 9,
                                attachments=3 if repeated else 2, nodes=15, edges=23, mutations=23,
                                workers=workers, selected=[selections[key] for key in order])
                        for path in paths:
                            graph, nodes, arcs = actual_projection(path)
                            self.assertEqual((nodes, arcs), expected)
                            self.assertEqual((len(graph["nodes"]), len(graph["edges"]),
                                sum(len(edge["mutations"]) for edge in graph["edges"])), (15, 23, 23))
                        self.assertEqual([item["graphs"] for item in self.rows(actual, "objects ")], ["1", "0"])
                        self.empty(actual)

    def test_base_donor_alias_validation_not_reused_from_ingestion_exact_no_controller_quota(self):
        with tempfile.TemporaryDirectory(prefix="ogi-subdags-alias-") as temporary:
            root = Path(temporary)
            base, _, _ = self.fixtures(root)
            actual = self.invoke(f'load(base,"{base}"); merge_subdags_final(out,base,base,1,base,4); '
                'drop(base); drop(out); objects; quit;\n',
                ("--aggregate-bytes", str(128 * MIB), "--controller-bytes", "1",
                 "--max-search-nodes", "1", "--max-search-leaves", "1"))
            self.assertEqual((actual.returncode, actual.stderr), (0, ""), actual.stderr)
            row = self.rows(actual, "merge_subdags_final ")[0]
            self.assertEqual((row["unique_donors"], row["donor_validation_attempts"], row["donors_validated"],
                row["donor_validation_reuses"], row["reserved_bytes"]), ("1", "1", "1", "1", str(128 * MIB)))
            selections = self.rows(actual, "merge_subdags_final_selection ")
            self.assertEqual([item["source"] for item in selections], ["0:1", "0:1"])
            self.assertEqual([item["validation_attempted"] for item in selections], ["1", "0"])
            self.assertEqual([item["validation_reused"] for item in selections], ["0", "1"])
            self.empty(actual)

    def test_failure_prefix_no_publication_suffix_or_partial_response(self):
        with tempfile.TemporaryDirectory(prefix="ogi-subdags-errors-") as temporary:
            root = Path(temporary)
            base, first, second = self.fixtures(root, True)
            bad_names = dict(B_NAMES); bad_names[9] = b"z"
            incompatible = root / "incompatible.pb"
            incompatible.write_bytes(native_bytes(B_STATES, bad_names, B_EDGES))
            never = root / "never.pb"
            cases = [('merge_subdags_final(out,base,a,8,missing,6);', (), second),
                ('merge_subdags_final(base,base,a,8,b,6);', (), second),
                ('merge_subdags_final(out,base,a,8,b,0);', (), second),
                ('merge_subdags_final(out,base,a,8,b,18446744073709551615);', (), second),
                ('merge_subdags_final(out,base,a,8);', (), second),  # ALL staged; no final matching context.
                ('merge_subdags_final(out,base,a,8,b,6);', (), incompatible),  # Later local incompatibility.
                ('merge_subdags_final(out,base,a,8,b,6);', ("--merge-bytes", "1"), second),
                ('merge_subdags_final(out,base,a,8,b,6);', ("--output-bytes", "1"), second),
                ('merge_subdags_final(out,base,a,8,b,6);', ("--aggregate-bytes", str(96 * MIB)), second)]
            for command, flags, donor in cases:
                with self.subTest(command=command, flags=flags, donor=donor):
                    actual = self.invoke(self.setup(base, first, donor) + command + f'save(base,"{never}"); objects;\n', flags)
                    self.assertEqual(actual.returncode, 1, actual.stderr)
                    self.assertIn("committed_commands=3;", actual.stderr)
                    for label in ("merge_subdags_final ", "merge_subdags_final_input ",
                                  "merge_subdags_final_selection ", "merge_subdags_final_fragment ", "objects "):
                        self.assertEqual(self.rows(actual, label), [])
                    self.assertFalse(never.exists())
                    self.assertNotIn("ownership imbalance", actual.stderr)
            stopped = self.invoke(self.setup(base, first, second) +
                f'quit; merge_subdags_final(out,base,a,8,b,6); save(base,"{never}");\n')
            self.assertEqual((stopped.returncode, stopped.stderr), (0, ""))
            self.assertEqual(self.rows(stopped, "merge_subdags_final "), [])
            self.assertFalse(never.exists())

    def test_whole_descriptions_check_only_literal_diagnostics_and_epipe_once(self):
        with tempfile.TemporaryDirectory(prefix="ogi-subdags-grammar-") as temporary:
            root = Path(temporary)
            script, missing, never = root / "commands.l3", root / "missing.pb", root / "never.pb"
            valid = ('merge_subdags_final(out,base,a,0);',
                'merge_subdags_final(out,base,a,1,b,18446744073709551615);',
                'const prior=1; merge_subdags_final(/*c*/out,\nbase,a,1,b,6,a,8);',
                f'merge_subdags_final({"x" * 63},base,a,1,b,2,c,3);')
            for source in valid:
                script.write_text(source, encoding="ascii")
                actual = self.invoke(flags=("--check", "--script", str(script), "--script-mode", "submission"))
                self.assertEqual((actual.returncode, actual.stdout, actual.stderr), (0, "", ""))
            invalid = ('merge_subdags_final();', 'merge_subdags_final(out,base,a);',
                'merge_subdags_final(out,base,a,1,b,2,c,3,d,4);', 'merge_subdags_final(out,base,a,1,);',
                'merge_subdags_final(out,base,"a",1);', 'merge_subdags_final(out,base,a,(1));',
                'merge_subdags_final(out,base,a,-1);', 'merge_subdags_final(out,base,a,1+0);',
                'const edge=1; merge_subdags_final(out,base,a,edge);',
                'merge_subdags_final(out,base,a,1,b,2,c,18446744073709551616);',
                f'merge_subdags_final({"x" * 64},base,a,1);', 'merge_subdags_final(out,base,a,1) extra;')
            for source in invalid:
                script.write_text(f'load(base,"{missing}"); {source} save(base,"{never}");', encoding="ascii")
                actual = self.invoke(flags=("--script", str(script), "--script-mode", "submission"))
                self.assertEqual((actual.returncode, actual.stdout), (1, ""), actual.stderr)
                self.assertIn("committed_commands=0;", actual.stderr)
                self.assertNotIn("cannot open", actual.stderr)
                self.assertFalse(never.exists())
            base, first, second = self.fixtures(root, True)
            script.write_text(self.setup(base, first, second), encoding="ascii")
            type(self).processes += 1
            process = subprocess.Popen([str(OPTIONS.larch3), *LIMITS, "--stay", "--script", str(script),
                "--script-mode", "submission"], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                stderr=subprocess.PIPE, text=True, restore_signals=False)
            try:
                for name in ("base", "a", "b"):
                    self.assertTrue(process.stdout.readline().startswith(f"loaded {name} "))
                process.stdout.close(); process.stdout = None
                process.stdin.write(f'merge_subdags_final(out,base,a,8,b,6); save(base,"{never}");\n')
                process.stdin.close(); process.stdin = None
                _, errors = process.communicate(timeout=30)
                self.assertEqual(process.returncode, 1, errors)
                self.assertIn("committed_commands=4;", errors)
                self.assertIn("command output failed", errors)
                self.assertNotIn("ownership imbalance", errors)
                self.assertFalse(never.exists())
            finally:
                if process.poll() is None:
                    process.kill(); process.communicate()


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
