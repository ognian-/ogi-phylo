#!/usr/bin/env python3
"""Opt-in prepared merge through the actual CLI; independent one-site science."""

import argparse
from collections import Counter
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

from test_larch3_extract_cli import LIMITS, MIB
from test_larch3_merge_subdag_cli import actual_projection, roles
from test_sampling_campaign import integer, message, varint, parse_native


STATES = ((0,), (1,), (2,), (0,), (1,), (2,))
NAMES = {3: b"a", 4: b"b", 5: b"c"}
AB = ((0, 1, 0), (1, 2, 0), (1, 5, 1), (2, 3, 0), (2, 4, 1))
AC = ((0, 1, 0), (1, 2, 0), (1, 4, 1), (2, 3, 0), (2, 5, 1))
COMMON = set("handle count added published output_nodes output_edges output_mutations output_alleles reserved_bytes workers_requested workers_used snapshot_attempted snapshot_complete validated cancelled graphs_added source_nodes source_edges duplicate_nodes duplicate_edges add_calls add_successes add_failures projection_edges projection_mutations projection_alleles projection_shared_updates alternative_scanned_edges alternative_checks snapshot_clade_assignments validated_nodes validated_edges initialize_ns add_attempt_ns snapshot_ns validation_ns total_ns merger_limit_bytes merger_current_bytes merger_peak_bytes merger_scratch_peak_bytes merger_allocations merger_tracked_copy_bytes output_limit_bytes output_current_bytes output_peak_bytes output_scratch_peak_bytes output_allocations output_tracked_copy_bytes".split())
INPUT_FIELDS = set("index source attempted added problem problem_offset add_ns".split())
PREPARED_EXTRA = set("unique_sources preparation_started preparation_workers_requested preparation_workers_used preparation_submitted preparation_succeeded preparation_failed preparation_cancelled preparation_aggregate_reserved_bytes preparation_total_ns preparation_source_current_bytes preparation_controller_current_bytes controller_limit_bytes controller_current_bytes controller_peak_bytes controller_scratch_peak_bytes controller_allocations controller_tracked_copy_bytes".split())
JOB_FIELDS = set("index source input_index status attempted prepared cancelled source_nodes source_edges alternative_scanned_edges alternative_checks projection_edges projection_mutations projection_alleles projection_shared_updates projection_copied_materializations projection_copied_builds alternative_projection_edges alternative_projection_mutations alternative_projection_alleles alternative_projection_shared_updates alternative_projection_copied_materializations alternative_projection_copied_builds projection_ns alternative_ns total_ns payload_bytes native_budget_current_bytes native_budget_peak_bytes problem problem_offset owner_limit_bytes owner_current_bytes owner_peak_bytes owner_scratch_peak_bytes owner_allocations owner_tracked_copy_bytes".split())
IMPORT_FIELDS = set("index source preparation_index attempted added source_nodes source_edges transfer_roots transfer_map_bytes transfer_ns total_ns problem problem_offset".split())


def fixture(alternate=False, weight=-0.0):
    output = message(3, b"independent-prepared-cli") + message(4, b"A")
    for i, (p, c, clade) in enumerate(AC if alternate else AB):
        edge = integer(1, 9000 + i) + integer(2, 1000 + 13*p) + integer(3, clade) + integer(4, 1000 + 13*c)
        if STATES[p] != STATES[c]:
            edge += message(5, integer(1, 1) + integer(2, STATES[p][0]) + message(3, varint(STATES[c][0])))
        output += message(1, edge + varint(6 << 3 | 5) + struct.pack("<f", 1.0 if i else weight))
    for n in range(6):
        output += message(2, integer(1, 1000 + 13*n) + (message(2, NAMES[n]) if n in NAMES else b""))
    return output


def expected_union():
    states = dict(enumerate(STATES + ((1,), (2,))))
    edges = tuple((p, c, clade, -0.0 if i == 0 else 1.0) for i, (p, c, clade) in enumerate(AB))
    edges += ((0, 6, 0, 1.25), (6, 7, 0, 1.0), (6, 4, 1, 1.0), (7, 3, 0, 1.0), (7, 5, 1, 1.0))
    keys = roles(states, NAMES, edges, 0)
    arcs = Counter()
    for p, c, clade, weight in edges:
        changes = () if states[p] == states[c] else ((1, states[p][0], states[c], b""),)
        arcs[keys[p], keys[c], clade, struct.pack("<f", weight), changes] += 1
    return Counter(keys.values()), arcs


def numbers(test, row, **expected):
    for key, value in expected.items():
        test.assertEqual(row[key], str(value), key)


class MergePreparedCli(unittest.TestCase):
    processes = 0

    @classmethod
    def tearDownClass(cls):
        print(f"merge_prepared_cli actual_subprocesses={cls.processes}")

    def invoke(self, source="", flags=()):
        type(self).processes += 1
        return subprocess.run([str(OPTIONS.larch3), *LIMITS, *flags], input=source,
                              text=True, capture_output=True, timeout=30)

    @staticmethod
    def rows(actual, tag):
        return [dict(w.split("=", 1) for w in line.split() if "=" in w)
                for line in actual.stdout.splitlines() if line.split() and line.split()[0] == tag]

    def success(self, actual):
        self.assertEqual((actual.returncode, actual.stderr), (0, ""), actual.stderr)

    def rejected(self, actual, committed):
        self.assertEqual(actual.returncode, 1, actual.stderr)
        self.assertIn(f"committed_commands={committed};", actual.stderr)
        self.assertNotIn("ownership imbalance", actual.stderr)

    def sources(self, root):
        paths = [root / (name + ".pb") for name in ("a", "b", "c")]
        for path, data in zip(paths, (fixture(), fixture(weight=0.0), fixture(True, 1.25))):
            path.write_bytes(data)
        return ''.join(f'load({name},"{path}");\n' for name, path in zip(("a", "b", "c"), paths))

    def test_distinct_handles_repeated_alias_science_and_source_free_result(self):
        with tempfile.TemporaryDirectory(prefix="ogi-prepared-science-") as temporary:
            exports = []
            for storage, workers in (("chain", 1), ("cdra", 4)):
                root = Path(temporary) / storage
                root.mkdir()
                serial, prepared = root / "serial.pb", root / "prepared.pb"
                script = (self.sources(root) + 'const unrelated="not-a-graph-alias"; help;\n'
                          'merge(control,a,b,c,a);\n' + f'save(control,"{serial}"); drop(control);\n'
                          'merge_prepared(\njoined, /* actual names, not constant aliases */ a,b,c,a);\n'
                          'drop(a); drop(b); drop(c); validate(joined);\n' + f'save(joined,"{prepared}");\n'
                          'stats(joined); drop(joined); objects; quit;\n')
                # 64 MAIN +32 MERGE +32 OUTPUT +32 controller +3*8 prepare.
                actual = self.invoke(script, ("--storage", storage, "--workers", str(workers),
                                             "--prepare-bytes", str(8*MIB), "--aggregate-bytes", str(184*MIB)))
                self.success(actual)
                self.assertIn("merge_prepared(OUT, INPUT0", actual.stdout)
                self.assertIn("opt-in private preparation, ordered serial import", actual.stdout)
                old = self.rows(actual, "merged")
                self.assertEqual(len(old), 1)
                self.assertEqual(set(old[0]), COMMON)
                numbers(self, old[0], count=4, added=4, published=1, workers_used=1, graphs_added=4,
                        source_nodes=24, source_edges=20, duplicate_nodes=13, duplicate_edges=10,
                        output_nodes=8, output_edges=10, output_mutations=8, projection_edges=20, projection_mutations=18)
                for row in self.rows(actual, "merge_input"):
                    self.assertEqual(set(row), INPUT_FIELDS)
                self.check_prepared(actual, workers)
                self.assertEqual(serial.read_bytes(), prepared.read_bytes())
                graph, nodes, edges = actual_projection(prepared)
                self.assertEqual((len(graph["nodes"]), len(graph["edges"]), sum(len(e["mutations"]) for e in graph["edges"])), (8, 10, 8))
                self.assertEqual((nodes, edges), expected_union())
                numbers(self, self.rows(actual, "objects")[-1], graphs=0, main_owned_bytes=192)
                exports.append(prepared.read_bytes())
            self.assertEqual(exports[0], exports[1])

    def check_prepared(self, actual, workers):
        summaries = self.rows(actual, "merge_prepared")
        self.assertEqual(len(summaries), 1)
        row = summaries[0]
        self.assertEqual(set(row), COMMON | PREPARED_EXTRA)
        self.assertEqual(row["handle"], "3:2")  # old serial result explicitly retired
        numbers(self, row, count=4, added=4, published=1, workers_requested=workers, workers_used=1,
                unique_sources=3, preparation_started=1, preparation_workers_requested=workers,
                preparation_workers_used=min(3, workers), preparation_submitted=3, preparation_succeeded=3,
                preparation_failed=0, preparation_cancelled=0, graphs_added=4, source_nodes=24, source_edges=20,
                duplicate_nodes=13, duplicate_edges=10, output_nodes=8, output_edges=10, output_mutations=8,
                output_alleles=8, snapshot_attempted=1, snapshot_complete=1, validated=1, cancelled=0,
                reserved_bytes=184*MIB, projection_edges=0, projection_mutations=0, alternative_checks=0,
                merger_current_bytes=0, controller_current_bytes=0)
        source_current, controller_current = (int(row[k]) for k in
                                             ("preparation_source_current_bytes", "preparation_controller_current_bytes"))
        self.assertGreater(source_current, 0)
        self.assertGreater(controller_current, 0)
        self.assertEqual(int(row["preparation_aggregate_reserved_bytes"]), source_current + controller_current + 3*8*MIB)
        self.assertLessEqual(controller_current, int(row["controller_peak_bytes"]))
        self.assertLessEqual(int(row["controller_peak_bytes"]), int(row["controller_limit_bytes"]))
        self.assertLessEqual(int(row["preparation_total_ns"]), int(row["total_ns"]))
        inputs = self.rows(actual, "merge_prepared_input")
        jobs = self.rows(actual, "merge_prepared_job")
        imports = self.rows(actual, "merge_prepared_import")
        self.assertEqual((len(inputs), len(jobs), len(imports)), (4, 3, 4))
        for index, (value, imported) in enumerate(zip(inputs, imports)):
            self.assertEqual(set(value), INPUT_FIELDS | {"preparation_index"})
            self.assertEqual(set(imported), IMPORT_FIELDS)
            preparation = (0, 1, 2, 0)[index]
            for item in (value, imported):
                numbers(self, item, index=index, preparation_index=preparation, attempted=1, added=1, problem=0, problem_offset=0)
                self.assertEqual(item["source"], f"{preparation}:1")
            numbers(self, imported, source_nodes=6, source_edges=5, transfer_roots=5)
            self.assertLessEqual(int(imported["transfer_ns"]), int(imported["total_ns"]))
            self.assertLessEqual(int(imported["total_ns"]), int(value["add_ns"]))
        for index, job in enumerate(jobs):
            self.assertEqual(set(job), JOB_FIELDS)
            numbers(self, job, index=index, input_index=index, status=2, attempted=1, prepared=1, cancelled=0,
                    source_nodes=6, source_edges=5, alternative_scanned_edges=5, alternative_checks=0,
                    projection_edges=5, projection_mutations=(5, 5, 3)[index],
                    projection_alleles=(5, 5, 3)[index], projection_shared_updates=(5, 5, 3)[index],
                    projection_copied_materializations=0, projection_copied_builds=0,
                    alternative_projection_edges=0, alternative_projection_mutations=0, alternative_projection_alleles=0,
                    problem=0, problem_offset=0, owner_current_bytes=0, owner_limit_bytes=8*MIB)
            self.assertEqual(job["source"], f"{index}:1")
            self.assertGreater(int(job["payload_bytes"]), 0)
            self.assertLessEqual(int(job["payload_bytes"]), int(job["native_budget_current_bytes"]))
            self.assertLessEqual(int(job["native_budget_current_bytes"]), int(job["native_budget_peak_bytes"]))
            self.assertLessEqual(int(job["native_budget_peak_bytes"]), int(job["owner_peak_bytes"]))
            self.assertLessEqual(int(job["owner_peak_bytes"]), 8*MIB)
            self.assertLessEqual(int(job["projection_ns"]) + int(job["alternative_ns"]), int(job["total_ns"]))

    def test_new_positive_flag_help_and_preopen_errors(self):
        actual = self.invoke(flags=("--prepare-bytes", "1", "--help"))
        self.success(actual)
        self.assertIn("--prepare-bytes N", actual.stdout)
        self.assertIn("default 128 MiB", actual.stdout)
        self.assertIn("merge_prepared(OUT,INPUT0", actual.stdout)
        self.assertIn("Ordinary merge stays serial", actual.stdout)
        with tempfile.TemporaryDirectory(prefix="ogi-prepare-flags-") as temporary:
            missing = Path(temporary) / "missing.l3"
            for tail in (("0",), ("-1",), ("+1",), ("18446744073709551616",), ()):
                actual = self.invoke(flags=("--script", str(missing), "--prepare-bytes", *tail))
                self.assertEqual(actual.returncode, 2, actual.stderr)
                self.assertEqual(actual.stdout, "")
                self.assertIn("usage: larch3", actual.stderr)
                self.assertNotIn("cannot open script", actual.stderr)

    def test_three_whole_grammars_and_name_prefix_boundaries(self):
        with tempfile.TemporaryDirectory(prefix="ogi-prepared-grammar-") as temporary:
            root = Path(temporary)
            path = root / "check.l3"
            program = 'const named="not-a-graph-alias";\n'
            for verb in ("merge", "merge_prepared", "fitch"):
                for count in range(1, 5):
                    program += verb + '(out,' + ','.join(("named", "b", "c", "named")[:count]) + ');\n'
            program += 'merge_prepared(' + 'g'*63 + ',named); fitch(' + 'p'*61 + ',named);\n'
            path.write_text(program, encoding="ascii")
            flags = ("--script", str(path), "--script-mode", "submission", "--check")
            actual = self.invoke(flags=flags)
            self.success(actual)
            self.assertEqual(actual.stdout, "")
            cases = []
            for verb in ("merge", "merge_prepared", "fitch"):
                cases.extend((verb+'(out);', verb+'(out,a,b,c,d,e);', verb+'(out,a+1);'))
            cases += ['fitch('+'p'*62+',a);', 'merge_prepared('+'g'*64+',a);']
            for source in cases:
                path.write_text(source, encoding="ascii")
                actual = self.invoke(flags=flags)
                self.rejected(actual, 0)
                self.assertEqual(actual.stdout, "")
                if source.startswith('fitch('+'p'*62):
                    self.assertIn("PREFIX exceeds 61 bytes", actual.stderr)
                elif source.startswith('merge_prepared('+'g'*64):
                    self.assertIn("object name exceeds 63 bytes", actual.stderr)
                else:
                    self.assertIn("expected "+source.split('(')[0]+"(", actual.stderr)

    def test_real_quota_failures_and_serial_ignores_preparation_limits(self):
        with tempfile.TemporaryDirectory(prefix="ogi-prepared-quota-") as temporary:
            root = Path(temporary)
            load = self.sources(root)
            old = self.invoke(load+'merge(control,a,b,c,a); drop(control); drop(a); drop(b); drop(c); objects; quit;\n',
                              ("--controller-bytes", "1", "--prepare-bytes", "1"))
            self.success(old)
            numbers(self, self.rows(old, "merged")[0], count=4, graphs_added=4, workers_used=1)
            for case, flags in enumerate((("--aggregate-bytes", str(184*MIB-1)), ("--prepare-bytes", "1"), ("--controller-bytes", "1"))):
                never = root / f"never-{case}.pb"
                actual = self.invoke(load+f'merge_prepared(joined,a,b,c,a); save(a,"{never}");\n',
                                     ("--prepare-bytes", str(8*MIB), *flags))
                self.rejected(actual, 3)
                self.assertFalse(self.rows(actual, "merge_prepared"))
                self.assertFalse(never.exists())
            never = root / "never-missing.pb"
            actual = self.invoke(load+f'const absent="a"; merge_prepared(joined,a,absent); save(a,"{never}");\n', ("--prepare-bytes", str(8*MIB)))
            self.rejected(actual, 3)
            self.assertIn("unknown workspace object or wrong object kind", actual.stderr)
            self.assertFalse(never.exists())

    def test_real_fitch_max_arity_stream_resume_and_epipe_once(self):
        with tempfile.TemporaryDirectory(prefix="ogi-prepared-stream-") as temporary:
            root = Path(temporary)
            source = root / "source.pb"
            source.write_bytes(fixture())
            assigned = root / "fitch.pb"
            prefix = "p"*61
            script = (f'load(a,"{source}"); sample(tree,a,1979,12); fitch({prefix},tree,tree,tree,tree);\n'
                      f'save({prefix}_0,"{assigned}"); drop(a); drop(tree); validate({prefix}_0,{prefix}_1,{prefix}_2,{prefix}_3);\n'
                      + ''.join(f'drop({prefix}_{i});' for i in range(4)) + 'objects; quit;\n')
            actual = self.invoke(script)
            self.success(actual)
            graph = parse_native(assigned)
            self.assertEqual((len(graph["nodes"]), len(graph["edges"]), sum(len(e["mutations"]) for e in graph["edges"])), (6, 5, 2))
            self.assertEqual({name: graph["states"][n] for n, name in graph["nodes"].items() if name is not None}, {b"a": (0,), b"b": (1,), b"c": (2,)})
            for epipe in (False, True):
                output = root / ("never.pb" if epipe else "resumed.pb")
                type(self).processes += 1
                process = subprocess.Popen([str(OPTIONS.larch3), *LIMITS, "--prepare-bytes", str(8*MIB)],
                                           stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                                           text=True, restore_signals=False)
                try:
                    process.stdin.write(f'load(a,"{source}");\n')
                    process.stdin.flush()
                    self.assertTrue(process.stdout.readline().startswith("loaded a "))
                    process.stdin.write("merge_prepared(joined,\n")
                    process.stdin.flush()
                    if epipe:
                        process.stdout.close()
                        process.stdout = None
                        _, error = process.communicate(f'a); save(a,"{output}");\n', timeout=30)
                        self.assertEqual(process.returncode, 1)
                        self.assertIn("committed_commands=2;", error)
                        self.assertIn("command output failed", error)
                        self.assertFalse(output.exists())
                    else:
                        stdout, error = process.communicate(f'a); drop(a); validate(joined); save(joined,"{output}"); drop(joined); objects; quit;\n', timeout=30)
                        actual = subprocess.CompletedProcess(process.args, process.returncode, stdout, error)
                        self.success(actual)
                        self.assertEqual(len(self.rows(actual, "merge_prepared")), 1)
                        numbers(self, self.rows(actual, "objects")[-1], graphs=0, main_owned_bytes=192)
                        self.assertEqual(sum(len(e["mutations"]) for e in parse_native(output)["edges"]), 5)
                finally:
                    if process.poll() is None:
                        process.kill()
                        process.communicate()


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
