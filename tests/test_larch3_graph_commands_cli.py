#!/usr/bin/env python3
"""Actual CLI controls for the five migrated graph-command grammars."""

import argparse
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

from test_larch3_extract_cli import LIMITS
from test_larch3_genome_access_cli import feedback_fixture
from test_larch3_validate_cli import METRICS
from test_sampling_campaign import parse_native


FIELDS = {
    "loaded": "handle loads",
    "stats": "handle nodes edges mutations workspace_owned_bytes load kind reserved_bytes",
    "saved": "handle nodes edges mutations alleles encoded_bytes bytes_written write_calls buffer_bytes scratch_charge_bytes allocations tracked_copy_bytes total_ns",
    "dropped": "handle retained_graphs loads workspace_owned_bytes reserved_bytes",
    "validated": "count workers_requested workers_used submitted succeeded failed cancelled peak_active_job_lifetimes reserved_bytes native_aggregate_reserved_bytes control_bytes total_ns prepare_ns batch_ns controller_limit_bytes controller_current_bytes controller_peak_bytes controller_scratch_peak_bytes controller_allocations controller_tracked_copy_bytes",
    "validation_job": "input source_slot source_generation status problem problem_offset validation_ns scratch_limit_bytes scratch_current_bytes scratch_peak_bytes scratch_tagged_peak_bytes scratch_allocations scratch_tracked_copy_bytes",
}
FIELDS = {tag: set(names.split()) for tag, names in FIELDS.items()}
FIELDS["validation_job"].update(METRICS)


def quoted(path):
    value = str(path).replace("\\", "\\\\").replace('"', '\\"')
    return '"' + value.replace("\n", "\\n").replace("\t", "\\t") + '"'


class GraphCommandsCli(unittest.TestCase):
    processes = 0

    @classmethod
    def tearDownClass(cls):
        print(f"graph_commands_cli actual_subprocesses={cls.processes}")

    def invoke(self, source="", flags=()):
        type(self).processes += 1
        return subprocess.run([str(OPTIONS.larch3), *LIMITS, *flags], input=source,
                              text=True, capture_output=True, timeout=30)

    def submission(self, root, source, flags=()):
        script = root / "commands.l3"
        script.write_text(source, encoding="ascii")
        return self.invoke(flags=("--script", str(script), "--script-mode", "submission", *flags))

    @staticmethod
    def rows(actual, tag):
        return [dict(word.split("=", 1) for word in line.split() if "=" in word)
                for line in actual.stdout.splitlines() if line.split() and line.split()[0] == tag]

    def success(self, actual):
        self.assertEqual((actual.returncode, actual.stderr), (0, ""), actual.stderr)

    def rejected(self, actual, message, committed=0, offset=None):
        self.assertEqual(actual.returncode, 1, actual.stderr)
        self.assertIn(f"committed_commands={committed};", actual.stderr)
        self.assertIn(message, actual.stderr)
        if offset is not None:
            self.assertIn(f"(offset {offset})", actual.stderr)
        if not committed:
            self.assertEqual(actual.stdout, "")
        self.assertNotIn("ownership imbalance", actual.stderr)

    def test_quoted_alias_paths_wire_science_and_all_validate_arities(self):
        with tempfile.TemporaryDirectory(prefix="ogi-graph-grammar-") as temporary:
            root = Path(temporary)
            source = root / 'source"\\\t.pb'
            source.write_bytes(feedback_fixture())
            outputs = []
            for workers in (1, 4):
                first, second = root / f"first-{workers}.pb", root / f"second-{workers}.pb"
                # Constants and graph names intentionally share spellings. Both
                # path productions and comments/newlines exercise real staging.
                program = ("objects;\n"
                           f"const graph={quoted(source)}; const input=graph;\n"
                           f"const output={quoted(second)}; const target=output;\n"
                           "load(\n graph, /* argument gap */ input\n); stats(graph);\n"
                           f"save(graph,{quoted(first)}); load(copy,{quoted(first)});\n"
                           "validate(graph); validate(graph,copy); validate(graph,copy,graph);\n"
                           "validate(graph,copy,graph,copy); save(copy,target);\n"
                           "drop(graph); stats(copy); validate(copy); drop(copy); objects; quit;\n")
                actual = self.submission(root, program, ("--workers", str(workers)))
                self.success(actual)
                for tag, fields in FIELDS.items():
                    for row in self.rows(actual, tag):
                        self.assertEqual(set(row), fields, tag)
                self.assertEqual([row["handle"] for row in self.rows(actual, "loaded")], ["0:1", "1:1"])
                self.assertEqual([row["loads"] for row in self.rows(actual, "loaded")], ["1", "2"])
                for row in self.rows(actual, "stats") + self.rows(actual, "saved"):
                    self.assertEqual(tuple(row[k] for k in ("nodes", "edges", "mutations")), ("23", "30", "38"))
                self.assertEqual([row["retained_graphs"] for row in self.rows(actual, "dropped")], ["1", "0"])
                validations = self.rows(actual, "validated")
                self.assertEqual([row["count"] for row in validations], ["1", "2", "3", "4", "1"])
                self.assertEqual([int(row["workers_used"]) for row in validations],
                                 [min(workers, count) for count in (1, 2, 3, 4, 1)])
                self.assertTrue(all(row["count"] == row["succeeded"] and row["failed"] == row["cancelled"] == "0"
                                    for row in validations))
                jobs = self.rows(actual, "validation_job")
                self.assertEqual(len(jobs), 11)
                self.assertTrue(all(row["nodes_checked"] == "23" and row["edges_checked"] == "30"
                                    and row["scratch_current_bytes"] == "0" for row in jobs))
                inventories = self.rows(actual, "objects")
                self.assertEqual(len(inventories), 2)
                baseline, final = inventories
                self.assertEqual((baseline["graphs"], baseline["loads"], baseline["inspections"]),
                                 ("0", "0", "0"))
                self.assertEqual((final["graphs"], final["loads"], final["inspections"]),
                                 ("0", "2", "2"))
                # Only the invocation's initial frontend owner remains after
                # all graph owners retire; its implementation size may change.
                self.assertEqual(final["main_owned_bytes"], baseline["main_owned_bytes"])
                self.assertEqual(first.read_bytes(), second.read_bytes())
                graph = parse_native(second)
                self.assertEqual((len(graph["nodes"]), len(graph["edges"]), graph["reference"]), (23, 30, b"AAA"))
                self.assertEqual(graph["states"], dict(enumerate(
                    [(0, 0, 0)] + [(2, 1, 3)] * 14 + [(leaf % 2, 1, (leaf // 2) % 2) for leaf in range(8)])))
                self.assertEqual({n: name for n, name in graph["nodes"].items() if name is not None},
                                 {15 + leaf: f"L{leaf}".encode("ascii") for leaf in range(8)})
                outputs.append(second.read_bytes())
            self.assertEqual(outputs[0], outputs[1])

    def test_check_only_preserves_boundaries_input_dash_and_no_effects(self):
        with tempfile.TemporaryDirectory(prefix="ogi-graph-check-") as temporary:
            root = Path(temporary)
            never = root / "never.pb"
            name = "g" * 63
            program = ('const path="' + "p" * 4095 + '"; const alias=path;\n'
                       f"load({name},alias); stats({name}); validate({name}); drop({name});\n"
                       f"save(absent,{quoted(never)}); load(input,\"-\");\n")
            actual = self.submission(root, program, ("--check", "--memory-bytes", "32768", "--aggregate-bytes", "1"))
            self.success(actual)
            self.assertEqual(actual.stdout, "")
            self.assertFalse(never.exists())

    def test_typed_path_use_diagnostics_and_name_before_path_priority(self):
        cases = (
            ('const n=1; load(graph,n);', "path argument requires a path constant", "n);"),
            ('const n=1; save(graph,n);', "path argument requires a path constant", "n);"),
            ('load(graph,missing);', "unknown constant name (only earlier declarations are visible)", "missing"),
            ('save(graph,"-");', "save requires a file path, not '-'", '"-"'),
            ('const path="-"; const alias=path; save(graph,alias);', "save requires a file path, not '-'", "alias);"),
            ('load(graph,"");', "path must not be empty", '""'),
            (r'load(graph,"bad\q");', "path escape must be backslash, quote, n or t", '"bad'),
            ('load(graph,"' + "p" * 4096 + '");', "path exceeds 4095 bytes", '"pp'),
        )
        with tempfile.TemporaryDirectory(prefix="ogi-graph-types-") as temporary:
            root = Path(temporary)
            for source, message, mark in cases:
                with self.subTest(source=source[:90]):
                    self.rejected(self.submission(root, source, ("--check", "--workers", "4")),
                                  message, offset=source.index(mark))
            source = 'const n=1; load(' + "g" * 64 + ',n);'
            self.rejected(self.submission(root, source, ("--check",)), "object name exceeds 63 bytes")

    def test_targeted_malformed_roles_arities_and_suffix_never_fall_back(self):
        cases = (
            ('load(graph);', 'expected load(NAME, "PATH")', 0),
            ('load("graph","path");', 'expected load(NAME, "PATH")', 5),
            ('save(graph,"path",other);', 'expected save(NAME, "PATH")', 0),
            ('save(graph,7);', 'expected save(NAME, "PATH")', 11),
            ('stats();', "expected stats(NAME)", 0),
            ('stats("graph");', "expected stats(NAME)", 6),
            ('drop(graph,other);', "expected drop(NAME)", 0),
            ('drop((graph));', "expected drop(NAME)", 5),
            ('validate();', "expected validate(NAME0[, NAME1[, NAME2[, NAME3]]])", 0),
            ('validate(a,b,c,d,e);', "expected validate(NAME0[, NAME1[, NAME2[, NAME3]]])", 0),
            ('validate(a+1);', "expected validate(NAME0[, NAME1[, NAME2[, NAME3]]])", 9),
            ('load(graph,"path")(other);', 'expected load(NAME, "PATH")', 0),
        )
        with tempfile.TemporaryDirectory(prefix="ogi-graph-syntax-") as temporary:
            for source, message, offset in cases:
                with self.subTest(source=source):
                    self.rejected(self.submission(Path(temporary), source, ("--check",)), message, offset=offset)

    def test_runtime_failures_preserve_prefix_and_exclusive_output(self):
        with tempfile.TemporaryDirectory(prefix="ogi-graph-prefix-") as temporary:
            root = Path(temporary)
            source = root / "source.pb"
            source.write_bytes(feedback_fixture())
            never, saved = root / "never.pb", root / "saved.pb"
            actual = self.invoke(f"load(graph,{quoted(source)}); stats(graph); drop(graph); stats(graph); save(graph,{quoted(never)});\n")
            self.rejected(actual, "unknown workspace object or wrong object kind", committed=3)
            self.assertEqual(len(self.rows(actual, "stats")), 1)
            self.assertEqual(len(self.rows(actual, "dropped")), 1)
            self.assertFalse(never.exists())
            actual = self.invoke(f"load(graph,{quoted(source)}); save(graph,{quoted(saved)}); save(graph,{quoted(saved)}); save(graph,{quoted(never)});\n")
            self.rejected(actual, "save failed:", committed=2)
            self.assertEqual(len(self.rows(actual, "saved")), 1)
            self.assertTrue(saved.read_bytes())
            self.assertFalse(never.exists())

    def test_needinput_resumption_and_epipe_consume_once(self):
        with tempfile.TemporaryDirectory(prefix="ogi-graph-stream-") as temporary:
            root = Path(temporary)
            source, never = root / "source.pb", root / "never.pb"
            source.write_bytes(feedback_fixture())
            type(self).processes += 1
            process = subprocess.Popen([str(OPTIONS.larch3), *LIMITS], stdin=subprocess.PIPE,
                                       stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
            try:
                process.stdin.write("objects;\nload(graph,\n")
                process.stdin.flush()
                output, error = process.communicate(f"{quoted(source)}); stats(graph); validate(graph); drop(graph); objects; quit;\n", timeout=30)
                actual = subprocess.CompletedProcess(process.args, process.returncode, output, error)
                self.success(actual)
                for tag in ("loaded", "stats", "validated", "dropped"):
                    self.assertEqual(len(self.rows(actual, tag)), 1)
                inventories = self.rows(actual, "objects")
                self.assertEqual(len(inventories), 2)
                baseline, final = inventories
                self.assertEqual((baseline["graphs"], baseline["loads"], baseline["inspections"]),
                                 ("0", "0", "0"))
                self.assertEqual(final["main_owned_bytes"], baseline["main_owned_bytes"])
            finally:
                if process.poll() is None:
                    process.kill()
                    process.communicate()
            type(self).processes += 1
            process = subprocess.Popen([str(OPTIONS.larch3), *LIMITS], stdin=subprocess.PIPE,
                                       stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, restore_signals=False)
            try:
                process.stdin.write(f"load(graph,{quoted(source)});\n")
                process.stdin.flush()
                self.assertTrue(process.stdout.readline().startswith("loaded graph "))
                process.stdin.write("stats(\n")
                process.stdin.flush()
                process.stdout.close()
                process.stdout = None
                _, error = process.communicate(f"graph); save(graph,{quoted(never)});\n", timeout=30)
                self.assertEqual(process.returncode, 1, error)
                self.assertIn("committed_commands=2;", error)
                self.assertIn("command output failed", error)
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
