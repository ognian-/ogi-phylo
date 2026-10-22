#!/usr/bin/env python3
"""Retained prepared ingestion and migrated controls through the actual CLI."""
import argparse
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

import test_larch3_merge_prepared_cli as wire
from test_larch3_genome_access_cli import feedback_fixture
from test_larch3_merger_cli import STATUS

MIB = wire.MIB
SUMMARY_FIELDS = set("count added unique_sources reserved_bytes cancelled total_ns preparation_started preparation_workers_requested preparation_workers_used preparation_submitted preparation_succeeded preparation_failed preparation_cancelled preparation_aggregate_reserved_bytes preparation_total_ns preparation_source_current_bytes preparation_controller_current_bytes controller_limit_bytes controller_current_bytes controller_peak_bytes controller_scratch_peak_bytes controller_allocations controller_tracked_copy_bytes".split()) | {"cumulative_"+key for key in "graphs_added source_nodes source_edges duplicate_nodes duplicate_edges add_calls add_successes add_failures add_attempt_ns projection_edges projection_mutations projection_alleles projection_shared_updates projection_copied_materializations projection_copied_builds alternative_scanned_edges alternative_checks snapshot_calls snapshot_failures snapshot_clade_assignments snapshot_ns".split()}


def reference_twin(payload):
    header = wire.message(3, b"independent-prepared-cli") + wire.message(4, b"A")
    assert payload.startswith(header)
    # A second unchanged reference site makes this input individually valid,
    # but incompatible with the retained owner's one-site reference at import.
    return wire.message(3, b"independent-prepared-cli") + wire.message(4, b"AA") + payload[len(header):]


class RetainedPreparedCli(unittest.TestCase):
    processes = 0

    @classmethod
    def tearDownClass(cls):
        print(f"merger_add_prepared_cli actual_subprocesses={cls.processes}")

    def invoke(self, source="", flags=()):
        type(self).processes += 1
        return subprocess.run([str(OPTIONS.larch3), *wire.LIMITS, "--prepare-bytes", str(8*MIB), *flags],
                              input=source, text=True, capture_output=True, timeout=30)

    rows = staticmethod(wire.MergePreparedCli.rows)

    def okay(self, actual):
        self.assertEqual((actual.returncode, actual.stderr), (0, ""), actual.stderr)

    def rejected(self, actual, count):
        self.assertEqual(actual.returncode, 1, actual.stderr)
        self.assertIn(f"committed_commands={count};", actual.stderr)
        self.assertNotIn("ownership imbalance", actual.stderr)

    @staticmethod
    def inputs(root):
        paths = [root / (name+".pb") for name in ("base", "b", "c")]
        for path, payload in zip(paths, (wire.fixture(), wire.fixture(weight=0.), wire.fixture(True, 1.25))):
            path.write_bytes(payload)
        return paths

    def test_equivalent_retained_order_no_hidden_publication_and_sourcefree_result(self):
        with tempfile.TemporaryDirectory(prefix="ogi-retained-prep-science-") as temporary:
            exports = []
            for prepared, storage, workers in ((False, "chain", 1), (True, "cdra", 4)):
                root = Path(temporary) / storage
                root.mkdir()
                base, b, c = self.inputs(root)
                saved = root / "result.pb"
                operation = ('merger_add_prepared(grow,b,\n/* repeat is an occurrence */c,b);\n' if prepared else
                             'merger_add(grow,b); merger_add(grow,c); merger_add(grow,b);\n')
                source = (f'load(base,"{base}"); merger_begin(grow,base); drop(base);\n'
                          f'load(b,"{b}"); load(c,"{c}"); objects;\n'+operation+
                          'objects; drop(b); drop(c); objects; merger_publish_prepared(result,grow);\n'
                          f'merger_retire(grow); validate(result); save(result,"{saved}");\n'
                          'drop(result); objects; quit;\n')
                actual = self.invoke(source, ("--storage", storage, "--workers", str(workers),
                                             "--aggregate-bytes", str(144*MIB)))
                self.okay(actual)
                graph, nodes, arcs = wire.actual_projection(saved)
                self.assertEqual((nodes, arcs), wire.expected_union())
                self.assertEqual((len(graph["nodes"]), len(graph["edges"]), sum(len(e["mutations"]) for e in graph["edges"])), (8, 10, 8))
                inventory = self.rows(actual, "objects")
                self.assertEqual([row["graphs"] for row in inventory], ["2", "2", "0", "0"])
                self.assertTrue(all(len(row) == 13 for row in inventory))
                self.assertEqual(inventory[0]["reserved_bytes"], str(96*MIB))
                self.assertEqual(inventory[1]["reserved_bytes"], str(96*MIB))
                self.assertEqual(inventory[-1]["main_owned_bytes"], "192")
                publication = self.rows(actual, "merger_publish_prepared")
                self.assertEqual(len(publication), 1)
                wire.numbers(self, publication[0], published=1, validated=1, output_nodes=8, output_edges=10,
                             output_mutations=8, plan_built=1, plan_hit=0, snapshot_attempted=1)
                self.assertEqual(publication[0]["result"], "0:3")  # BASE then donor reused this slot
                self.assertEqual(len(self.rows(actual, "merger_begin")), 1)
                self.assertEqual(len(self.rows(actual, "merger_retire")), 1)
                if prepared:
                    self.check_batch(actual, workers)
                else:
                    self.assertEqual(len(self.rows(actual, "merger_add")), 3)
                exports.append(saved.read_bytes())
            self.assertEqual(exports[0], exports[1])

    def check_batch(self, actual, workers):
        summaries = self.rows(actual, "merger_add_prepared")
        self.assertEqual(len(summaries), 1)
        row = summaries[0]
        self.assertEqual(set(row), SUMMARY_FIELDS)
        wire.numbers(self, row, count=3, added=3, unique_sources=2, reserved_bytes=144*MIB,
                     cancelled=0, preparation_started=1, preparation_workers_requested=workers,
                     preparation_workers_used=min(2, workers), preparation_submitted=2,
                     preparation_succeeded=2, preparation_failed=0, preparation_cancelled=0,
                     controller_limit_bytes=32*MIB, controller_current_bytes=0,
                     cumulative_graphs_added=4, cumulative_source_nodes=24, cumulative_source_edges=20,
                     cumulative_duplicate_nodes=13, cumulative_duplicate_edges=10,
                     cumulative_add_calls=4, cumulative_add_successes=4, cumulative_add_failures=0,
                     cumulative_projection_edges=5, cumulative_projection_mutations=5,
                     cumulative_projection_alleles=5, cumulative_projection_shared_updates=5,
                     cumulative_projection_copied_materializations=0, cumulative_projection_copied_builds=0,
                     cumulative_alternative_scanned_edges=5, cumulative_alternative_checks=0,
                     cumulative_snapshot_calls=0, cumulative_snapshot_failures=0,
                     cumulative_snapshot_clade_assignments=0, cumulative_snapshot_ns=0)
        source, control = (int(row[key]) for key in ("preparation_source_current_bytes", "preparation_controller_current_bytes"))
        self.assertGreater(source, 0)
        self.assertLessEqual(source, 64*MIB)
        self.assertGreater(control, 0)
        self.assertLessEqual(control, int(row["controller_peak_bytes"]))
        wire.numbers(self, row, preparation_aggregate_reserved_bytes=source+control+2*8*MIB)
        for suffix, nodes, edges in (("_before", 6, 5), ("_after", 8, 10)):
            values = self.rows(actual, "merger_add_prepared"+suffix)
            self.assertEqual(len(values), 1)
            self.assertEqual(set(values[0]), set(STATUS))
            self.assertEqual(values[0]["phase"], "ready")
            wire.numbers(self, values[0], generation=1, nodes=nodes, edges=edges, dirty=0,
                         intent_count=0, merger_limit_bytes=32*MIB, workspace_reserved_bytes=96*MIB)
        inputs = self.rows(actual, "merger_add_prepared_input")
        jobs = self.rows(actual, "merger_add_prepared_job")
        imports = self.rows(actual, "merger_add_prepared_import")
        self.assertEqual((len(inputs), len(jobs), len(imports)), (3, 2, 3))
        for i, (item, imported) in enumerate(zip(inputs, imports)):
            self.assertEqual(set(item), wire.INPUT_FIELDS | {"preparation_index"})
            self.assertEqual(set(imported), wire.IMPORT_FIELDS)
            for value in (item, imported):
                wire.numbers(self, value, index=i, preparation_index=(0,1,0)[i], attempted=1, added=1, problem=0, problem_offset=0)
                self.assertEqual(value["source"], ("0:2", "1:1", "0:2")[i])
            wire.numbers(self, imported, source_nodes=6, source_edges=5, transfer_roots=5)
            self.assertLessEqual(int(imported["transfer_ns"]), int(imported["total_ns"]))
            self.assertLessEqual(int(imported["total_ns"]), int(item["add_ns"]))
        for i, job in enumerate(jobs):
            self.assertEqual(set(job), wire.JOB_FIELDS)
            wire.numbers(self, job, index=i, input_index=i, status=2, attempted=1, prepared=1, cancelled=0,
                         source_nodes=6, source_edges=5, alternative_scanned_edges=5, alternative_checks=0,
                         projection_edges=5, projection_mutations=(5,3)[i], projection_alleles=(5,3)[i],
                         projection_shared_updates=(5,3)[i], projection_copied_materializations=0,
                         projection_copied_builds=0, alternative_projection_edges=0,
                         alternative_projection_mutations=0, alternative_projection_alleles=0,
                         owner_limit_bytes=8*MIB, owner_current_bytes=0, problem=0, problem_offset=0)
            self.assertEqual(job["source"], ("0:2", "1:1")[i])
            self.assertGreater(int(job["payload_bytes"]), 0)
            self.assertLessEqual(int(job["payload_bytes"]), int(job["native_budget_current_bytes"]))
            self.assertLessEqual(int(job["native_budget_current_bytes"]), int(job["native_budget_peak_bytes"]))
            self.assertLessEqual(int(job["native_budget_peak_bytes"]), int(job["owner_peak_bytes"]))
            self.assertLessEqual(int(job["projection_ns"])+int(job["alternative_ns"]), int(job["total_ns"]))
        self.assertLessEqual(int(row["preparation_total_ns"])+sum(int(i["add_ns"]) for i in inputs), int(row["total_ns"]))

    def test_all_graph_slots_and_one_byte_output_are_not_batch_resources(self):
        with tempfile.TemporaryDirectory(prefix="ogi-retained-prep-slots-") as temporary:
            path = Path(temporary) / "tree.pb"
            path.write_bytes(wire.fixture())
            source = ''.join(f'load(g{i},"{path}");\n' for i in range(16))
            source += 'merger_begin(grow,g0); objects; merger_add_prepared(grow,g1,g2,g1); objects; merger_retire(grow);\n'
            source += ''.join(f'drop(g{i});' for i in range(16)) + 'objects; quit;\n'
            actual = self.invoke(source, ("--output-bytes", "1", "--aggregate-bytes", str(144*MIB)))
            self.okay(actual)
            self.assertEqual([r["graphs"] for r in self.rows(actual, "objects")], ["16", "16", "0"])
            row = self.rows(actual, "merger_add_prepared")[0]
            self.assertEqual(set(row), SUMMARY_FIELDS)
            wire.numbers(self, row, count=3, added=3, unique_sources=2, reserved_bytes=144*MIB,
                         cumulative_graphs_added=4, cumulative_snapshot_calls=0)
            self.assertFalse(self.rows(actual, "merger_publish_prepared"))
            self.assertEqual(self.rows(actual, "objects")[-1]["main_owned_bytes"], "192")

    def test_whole_controls_and_prepared_name_lists_check_only(self):
        with tempfile.TemporaryDirectory(prefix="ogi-retained-prep-grammar-") as temporary:
            path = Path(temporary) / "check.l3"
            flags = ("--script", str(path), "--script-mode", "submission", "--check")
            source = 'const name="not-an-object-alias"; help; help(); objects; objects(); advance(name); inspect(name); retire(name); finish(result,name);\n'
            for count in range(1, 5):
                source += 'merger_add_prepared(grow,' + ','.join(("name", "b", "c", "name")[:count]) + ');\n'
            source += 'finish('+'g'*63+','+'r'*63+'); quit; quit();\n'
            path.write_text(source)
            actual = self.invoke(flags=flags)
            self.okay(actual)
            self.assertEqual(actual.stdout, "")
            malformed = ("help(a);", "quit(1);", "objects(a);", "advance();", "inspect(a+1);",
                         "retire(a,b);", "finish(a);", "merger_add_prepared(grow);",
                         "merger_add_prepared(grow,a,b,c,d,e);", "merger_add_prepared(grow,a+1);",
                         "finish("+'g'*64+",run);")
            for source in malformed:
                path.write_text(source)
                actual = self.invoke(flags=flags)
                self.rejected(actual, 0)
                self.assertEqual(actual.stdout, "")

    def test_real_run_controls_and_bare_empty_zero_argument_forms(self):
        with tempfile.TemporaryDirectory(prefix="ogi-retained-prep-controls-") as temporary:
            source = Path(temporary) / "source.pb"
            saved = Path(temporary) / "finished.pb"
            never = Path(temporary) / "after-quit.pb"
            source.write_bytes(feedback_fixture())
            script = (f'load(dag,"{source}"); sample(tree,dag,1979,12);\n'
                      'begin(run,tree,1,2,3,1,1,1,2718); inspect(run); advance(run); inspect(run);\n'
                      'finish(result,run); retire(run); drop(tree); drop(dag); validate(result);\n'
                      f'save(result,"{saved}"); drop(result); objects; objects(); help; help(); quit(); save(result,"{never}");\n')
            actual = self.invoke(script)
            self.okay(actual)
            self.assertEqual(len(self.rows(actual, "advanced")), 1)
            self.assertEqual(len(self.rows(actual, "inspect")), 2)
            self.assertEqual(len(self.rows(actual, "finished")), 1)
            self.assertEqual(len(self.rows(actual, "retired")), 1)
            self.assertEqual([r["graphs"] for r in self.rows(actual, "objects")], ["0", "0"])
            self.assertTrue(saved.exists())
            self.assertFalse(never.exists())
            self.assertIn("merger_add_prepared(", actual.stdout)

    def test_preparation_failure_vs_attempted_native_import_counts(self):
        with tempfile.TemporaryDirectory(prefix="ogi-retained-prep-failure-") as temporary:
            root = Path(temporary)
            base, b, c = self.inputs(root)
            bad = root / "different-reference.pb"
            bad.write_bytes(reference_twin(wire.fixture()))
            never = root / "never.pb"
            for donors, operation, flags, committed, message in (
                    ((b,), 'merger_add_prepared(grow,d0);', ("--prepare-bytes", "1"), 3, None),
                    ((b,), 'merger_add_prepared(grow,missing);', (), 3, "unknown workspace object"),
                    ((bad,), 'merger_add_prepared(grow,d0);', (), 4, "merge reference sequences differ"),
                    ((b,bad), 'merger_add_prepared(grow,d0,d1);', (), 5, "merge reference sequences differ"),
                    ((b,c), 'merger_add_prepared(grow,d0,d1,d0);', ("--aggregate-bytes", str(144*MIB-1)), 4, "aggregate")):
                setup = f'load(base,"{base}"); merger_begin(grow,base);\n'
                setup += ''.join(f'load(d{i},"{path}");\n' for i,path in enumerate(donors))
                actual = self.invoke(setup+operation+f' save(base,"{never}");\n', flags)
                self.rejected(actual, committed)
                if message:
                    self.assertIn(message, actual.stderr)
                self.assertFalse(self.rows(actual, "merger_add_prepared"))
                self.assertFalse(never.exists())

    def test_split_command_output_failure_is_consumed_once(self):
        with tempfile.TemporaryDirectory(prefix="ogi-retained-prep-epipe-") as temporary:
            source = Path(temporary) / "source.pb"
            never = Path(temporary) / "never.pb"
            source.write_bytes(wire.fixture())
            type(self).processes += 1
            process = subprocess.Popen([str(OPTIONS.larch3), *wire.LIMITS, "--prepare-bytes", str(8*MIB)],
                                       stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                                       text=True, restore_signals=False)
            try:
                process.stdin.write(f'load(base,"{source}"); merger_begin(grow,base);\n')
                process.stdin.flush()
                for prefix in ("loaded base ", "merger_begin grow "):
                    self.assertTrue(process.stdout.readline().startswith(prefix))
                process.stdin.write('merger_add_prepared(grow,\n')
                process.stdin.flush()
                process.stdout.close()
                process.stdout = None
                _, error = process.communicate(f'base,base); save(base,"{never}");\n', timeout=30)
                self.assertEqual(process.returncode, 1, error)
                self.assertIn("committed_commands=3;", error)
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
