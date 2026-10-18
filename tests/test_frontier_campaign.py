#!/usr/bin/env python3
"""Independent ordering, high-fanout and lineage frontier regressions."""

import argparse
from collections import Counter
from contextlib import redirect_stderr
import csv
from io import BytesIO, StringIO
import json
import math
from pathlib import Path
import random
import struct
import subprocess
import sys
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
sys.path.insert(0, str(Path(__file__).resolve().parent))
import benchmark_frontier
from compare_loaders import Graph, compare
from generate_workloads import integer, message, reference_sequence, text, varint, write_campaign_native
from generate_snapshot_keys import sample_names, tied_fixture
from test_merge_campaign import command, dump, tree_count_and_validate


NAMES = (b"a", b"aa", b"a\x00b", b"A", b"leaf-2", b"leaf-10", b"z", "é".encode("utf-8"))


def lexical_fixture(seed, variant):
    """Same biological star, unrelated source IDs/order and clade numbers."""
    random_source = random.Random(seed)
    node_ids = random_source.sample(range(100, 100_000), len(NAMES) + 2)
    clades = list(range(len(NAMES)))
    random_source.shuffle(clades)
    prefix = [integer(1, position + 1) + integer(2, position % 4)
              + message(3, varint((position % 4 + 1) % 4)) for position in range(8)]
    records = []

    def edge(index, parent, clade, child, changes):
        encoded = (integer(1, seed * 100 + index) + integer(2, node_ids[parent])
                   + integer(3, clade) + integer(4, node_ids[child]))
        encoded += b"".join(message(5, mutation) for mutation in changes)
        encoded += varint((6 << 3) | 5) + struct.pack("<f", index + 1.0 + variant * 0.25)
        records.append(message(1, encoded))

    edge(0, 0, 0, 1, prefix)
    for index, name in enumerate(NAMES):
        position = 12 + index % 5
        mutation = integer(1, position + 1) + integer(2, position % 4)
        mutation += message(3, varint((position % 4 + 1 + index % 3) % 4))
        edge(index + 1, 1, clades[index], index + 2, [mutation])
        records.append(message(2, integer(1, node_ids[index + 2]) + message(2, name)))
    random_source.shuffle(records)
    return message(4, reference_sequence(64)) + b"".join(records)


def candidate_result(inputs, backend, genomes, extra=()):
    arguments = command(OPTIONS.ogi, inputs,
                        extra=("--storage", backend, "--genomes", genomes, "--validate", *extra))
    process = subprocess.run(arguments, capture_output=True, timeout=60)
    if process.returncode:
        raise AssertionError(f"{' '.join(arguments)}\n{process.stderr.decode(errors='replace')}")
    return process


def candidate_bytes(inputs, backend, genomes, extra=()):
    return candidate_result(inputs, backend, genomes, extra).stdout


class FrontierCampaign(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temporary = tempfile.TemporaryDirectory(prefix="ogi-phylo-frontier-")
        cls.directory = Path(cls.temporary.name)

    @classmethod
    def tearDownClass(cls):
        cls.temporary.cleanup()

    def test_harness_rechecks_acquisition_identities_and_retains_exclusive_evidence(self):
        for mutation in (None, "executable", "input", "reference"):
            with self.subTest(mutation=mutation):
                directory = self.directory / f"harness-{mutation}"
                directory.mkdir()
                baseline, current, runner, source, reference = [directory / name for name in
                    ("baseline", "current", "runner", "input.pb", "reference.txt")]
                for path in (baseline, current, runner, source, reference):
                    path.write_bytes(f"initial {path.name}\n".encode())
                original = {path: benchmark_frontier.file_sha256(path)
                            for path in (baseline, current, runner, source, reference)}
                output = directory / "measurement.tsv"
                manifest = Path(str(output) + ".manifest.json")
                raw = Path(str(output) + ".runs.jsonl")
                failure = Path(str(output) + ".failure.json")
                arguments = ["benchmark_frontier.py", "--baseline", str(baseline), "--current", str(current),
                    "--runner", str(runner), "--baseline-source", str(directory), "--current-source", str(directory),
                    "--format", "native", "--storage", "chain", "--genomes", "shared", "--workers", "1",
                    "--rounds", "1", "--warmups", "1", "--reference", str(reference),
                    "--output", str(output), str(source)]
                calls = []

                def measure(command, helper):
                    calls.append(command)
                    if len(calls) == 1 and mutation:
                        target = {"executable": current, "input": source, "reference": reference}[mutation]
                        target.write_bytes(target.read_bytes() + b"changed\n")
                    metrics = {"nodes": "2", "edges": "1", "total_seconds": "0.1"}
                    if command[0] == str(current):
                        metrics["snapshot_sort_primary_writes"] = "7"
                    return 0.1, SimpleNamespace(ru_maxrss=42, ru_utime=0.05, ru_stime=0.01), metrics

                with patch.object(sys, "argv", arguments), \
                     patch.object(benchmark_frontier, "graph_dump", return_value=(object(), b"canonical\n")), \
                     patch.object(benchmark_frontier, "compare", side_effect=lambda *_: {"exact": True}), \
                     patch.object(benchmark_frontier, "source_identity", return_value={"commit": "mock"}), \
                     patch.object(benchmark_frontier, "build_identity", return_value={}), \
                     patch.object(benchmark_frontier, "measure", side_effect=measure), redirect_stderr(StringIO()):
                    self.assertEqual(benchmark_frontier.main(), int(mutation is not None))
                    self.assertEqual(len(calls), 4)
                    self.assertTrue(manifest.is_file())
                    observations = [json.loads(line) for line in raw.read_text().splitlines()]
                    self.assertEqual([row["phase"] for row in observations], ["warmup"] * 2 + ["measured"] * 2)
                    recorded = json.loads(manifest.read_text())
                    self.assertEqual(recorded["input_identities"][0]["sha256"], original[source])
                    self.assertEqual(recorded["reference"]["sha256"], original[reference])
                    self.assertEqual(recorded["executables"][str(current)]["sha256"], original[current])
                    if mutation:
                        self.assertFalse(output.exists())
                        rejected = json.loads(failure.read_text())
                        category = "executable" if mutation == "executable" else "input"
                        self.assertIn(f"an {category} changed during acquisition", rejected["error"])
                        self.assertEqual(rejected["input_identities"], recorded["input_identities"])
                        self.assertEqual(rejected["reference"], recorded["reference"])
                    else:
                        self.assertFalse(failure.exists())
                        with output.open(newline="") as stream:
                            rows = list(csv.DictReader(stream, delimiter="\t"))
                        self.assertEqual(len(rows), 2)
                        self.assertEqual([row["snapshot_sort_primary_writes"] for row in rows], ["", "7"])
                    retained = {path: path.read_bytes() for path in (output, manifest, raw, failure) if path.exists()}
                    self.assertEqual(benchmark_frontier.main(), 1)
                    self.assertEqual(len(calls), 4)
                    self.assertEqual({path: path.read_bytes() for path in retained}, retained)

    def test_lexical_sample_clades_ignore_source_ids_clades_and_addition_order(self):
        paths = []
        for variant, seed in enumerate((7, 1979, 99823)):
            path = self.directory / f"lexical-{seed}.pb"
            path.write_bytes(lexical_fixture(seed, variant))
            paths.append(path)
        oracle, _ = dump(OPTIONS.larch2, paths)
        self.assertEqual(tree_count_and_validate(oracle), 1)
        first = None
        for backend in ("chain", "cdra"):
            for genomes in ("copied", "shared"):
                for order in (paths, paths[::-1], paths[1:] + paths[:1]):
                    with self.subTest(backend=backend, genomes=genomes, order=order):
                        result = candidate_bytes(order, backend, genomes, ("--snapshot-each",))
                        graph = Graph(result.decode("ascii"))
                        compare(graph, oracle)
                        self.assertEqual(tree_count_and_validate(graph), 1)
                        if first is None:
                            first = result
                        self.assertEqual(result, first)
                        ua = next(node for node, label in graph.labels.items() if label[0] == "ua")
                        root_group = next(iter(graph.out[ua]))
                        root = next(iter(graph.out[root_group]))
                        observed = []
                        for clade in sorted(graph.out[root], key=lambda item: item[2]):
                            leaf = next(iter(graph.out[clade]))
                            observed.append(graph.labels[leaf][1])
                        self.assertEqual(observed, sorted(NAMES))

    def test_permuted_overlapping_quartets_match_actual_merge(self):
        paths = []
        for variant, seed in ((0, 27), (1, 318), (0, 0xffffffff)):
            output = BytesIO()
            write_campaign_native(output, 16, "overlap", reference_sequence(128), 32, variant, 0, seed)
            path = self.directory / f"quartets-{seed}.pb"
            path.write_bytes(output.getvalue())
            paths.append(path)
        oracle, _ = dump(OPTIONS.larch2, paths)
        self.assertEqual(tree_count_and_validate(oracle), 16)
        results = []
        for backend in ("chain", "cdra"):
            for order in (paths, paths[::-1]):
                result = candidate_bytes(order, backend, "shared")
                compare(Graph(result.decode("ascii")), oracle)
                results.append(result)
        self.assertTrue(all(result == results[0] for result in results))

    def test_high_fanout_with_long_shared_prefix(self):
        output = BytesIO()
        counts = write_campaign_native(output, 257, "fanout", reference_sequence(1024), 512, 0, 0, 17)
        self.assertEqual(counts["nodes_including_ua"], 259)
        self.assertEqual(counts["edges"], 258)
        path = self.directory / "fanout.pb"
        path.write_bytes(output.getvalue())
        oracle, _ = dump(OPTIONS.larch2, [path, path])
        self.assertEqual(tree_count_and_validate(oracle), 1)
        for backend in ("chain", "cdra"):
            for genomes in ("copied", "shared"):
                compare(Graph(candidate_bytes([path, path], backend, genomes).decode("ascii")), oracle)

    def test_lineage_size_series_matches_actual_merge(self):
        for leaves in (8, 31, 64):
            with self.subTest(leaves=leaves):
                output = BytesIO()
                write_campaign_native(output, leaves, "inheritance", reference_sequence(256), 64, 0, 0, leaves)
                path = self.directory / f"lineage-{leaves}.pb"
                path.write_bytes(output.getvalue())
                oracle, _ = dump(OPTIONS.larch2, [path, path])
                self.assertEqual(tree_count_and_validate(oracle), 1)
                for backend in ("chain", "cdra"):
                    compare(Graph(candidate_bytes([path, path], backend, "shared").decode("ascii")), oracle)

    def test_reused_internal_genomes_and_partitions_have_independent_exact_order(self):
        leaves, sites, prefix = 32, 16, 128
        paths = []
        for seed in (1979, 2718):
            payload, metadata = tied_fixture(leaves, sites, prefix, seed)
            self.assertEqual((metadata["nodes_including_ua"], metadata["edges"]), (3 * leaves - 1, 6 * leaves - 6))
            self.assertEqual(metadata["reused_partition_keys"], leaves - 1)
            self.assertEqual(tied_fixture(leaves, sites, prefix, seed)[0], payload)
            path = self.directory / f"tied-{seed}.pb"
            path.write_bytes(payload)
            paths.append(path)
        self.assertNotEqual(paths[0].read_bytes(), paths[1].read_bytes())
        oracle, _ = dump(OPTIONS.larch2, paths)
        self.assertEqual(tree_count_and_validate(oracle), 1 << (leaves - 1))
        expected_genomes = [tuple((position, 1 if position < sites else final)
                                 for position in range(1, sites + 1)) for final in (1, 2)]
        internal_genomes = Counter(label[2] for label in oracle.labels.values() if label[0] == "inner")
        self.assertEqual(internal_genomes, Counter({genome: leaves - 1 for genome in expected_genomes}))
        names = sample_names(leaves, prefix)
        self.assertEqual({label[1] for label in oracle.labels.values() if label[0] == "leaf"}, set(names))
        self.assertTrue(all(not label[2] for label in oracle.labels.values() if label[0] == "leaf"))
        first = None
        for backend in ("chain", "cdra"):
            for genomes in ("copied", "shared"):
                for order in (paths, paths[::-1]):
                    with self.subTest(backend=backend, genomes=genomes, order=order):
                        result = candidate_bytes(order, backend, genomes, ("--snapshot-each",))
                        graph = Graph(result.decode("ascii"))
                        compare(graph, oracle)
                        self.assertEqual(tree_count_and_validate(graph), 1 << (leaves - 1))
                        ordered_names = [label[1] for _, label in sorted(graph.labels.items()) if label[0] == "leaf"]
                        self.assertEqual(ordered_names, sorted(names))
                        if first is None:
                            first = result
                        self.assertEqual(result, first)

    def test_tied_fixture_generator_outputs_are_exclusive_and_bounded(self):
        output = self.directory / "generated-tied.pb"
        metadata = self.directory / "generated-tied.json"
        command = [sys.executable, str(Path(__file__).resolve().parents[1] / "tools/generate_snapshot_keys.py"),
            "--output", str(output), "--metadata", str(metadata), "--leaves", "8",
            "--inherited-sites", "3", "--name-prefix-bytes", "4", "--seed", "13"]
        generated = subprocess.run(command, capture_output=True, text=True, timeout=30)
        self.assertEqual(generated.returncode, 0, generated.stderr)
        self.assertEqual(output.read_bytes(), tied_fixture(8, 3, 4, 13)[0])
        recorded = json.loads(metadata.read_text())
        self.assertEqual(recorded["internal_references_per_partition"], 2)
        self.assertIn("generate_snapshot_keys.py", recorded["generator_sources"])
        before = output.read_bytes(), metadata.read_bytes()
        rejected = subprocess.run(command, capture_output=True, text=True, timeout=30)
        self.assertNotEqual(rejected.returncode, 0)
        self.assertEqual((output.read_bytes(), metadata.read_bytes()), before)
        for invalid in ((3, 16, 0, 1), (2, 0, 0, 1), (2, 1, 4097, 1), (2, 1, 0, -1)):
            with self.subTest(invalid=invalid), self.assertRaises(ValueError):
                tied_fixture(*invalid)

    def test_snapshot_phase_metrics_reconcile_single_and_repeated_materialization(self):
        leaves = 8
        paths = []
        for seed in (13, 29):
            path = self.directory / f"metric-tied-{seed}.pb"
            path.write_bytes(tied_fixture(leaves, 7, 96, seed)[0])
            paths.append(path)
        phases = ("key", "order", "clade", "edge_sort", "mutation_count", "emit", "mutation_write")
        work_phases = ("key", "order", "mutation_count", "mutation_write")
        work_fields = ("branch_visits", "leaf_visits", "shared_subtrees_skipped", "shared_entries_skipped")
        transfer_fields = ("calls", "failures", "roots", "source_branches", "map_slots", "map_bytes",
                           "zeroed_bytes", "branches", "memo_hits", "intern_attempts", "intern_hits", "new_branches")
        retained_fields = ("snapshot_output_genome_branches", "snapshot_output_genome_branch_bytes",
                           "snapshot_output_genome_index_bytes")
        observed = {}
        for backend in ("chain", "cdra"):
            for genomes in ("copied", "shared"):
                for extra, calls in (((), 1), (("--snapshot-each",), 3)):
                    with self.subTest(backend=backend, genomes=genomes, calls=calls):
                        process = candidate_result(paths, backend, genomes, extra)
                        report = dict(line.split("\t", 1) for line in process.stderr.decode().splitlines() if "\t" in line)
                        self.assertEqual(int(report["snapshot_calls"]), calls)
                        self.assertEqual(int(report["snapshot_failures"]), 0)
                        self.assertEqual(int(report["snapshot_leaf_placements"]), calls * leaves)
                        for phase in phases:
                            value = float(report[f"snapshot_{phase}_seconds"])
                            self.assertTrue(math.isfinite(value) and value >= 0)
                        for field in work_fields:
                            total = sum(int(report[f"snapshot_{phase}_genome_{field}"]) for phase in work_phases)
                            self.assertEqual(total, int(report[f"genome_{field}"]))
                        self.assertEqual(report["snapshot_mutation_count_edges"], report["snapshot_mutation_write_edges"])
                        self.assertEqual(report["snapshot_mutation_count"], report["snapshot_mutation_write"])
                        transfer = {field: int(report[f"snapshot_transfer_{field}"]) for field in transfer_fields}
                        retained = tuple(int(report[field]) for field in retained_fields)
                        times = {field: float(report[field]) for field in
                                 ("snapshot_transfer_seconds", "snapshot_transfer_plan_seconds", "snapshot_seed_check_seconds")}
                        self.assertTrue(all(value >= 0 for value in (*transfer.values(), *retained)))
                        self.assertTrue(all(math.isfinite(value) and value >= 0 for value in times.values()))
                        self.assertLessEqual(times["snapshot_transfer_plan_seconds"], times["snapshot_transfer_seconds"])
                        self.assertEqual(transfer["failures"], 0)
                        if genomes == "shared":
                            self.assertEqual(float(report["snapshot_genome_seconds"]), 0)
                            self.assertEqual(transfer["calls"], calls)
                            self.assertEqual(transfer["roots"], calls * int(report["nodes"]))
                            self.assertEqual(transfer["map_bytes"], transfer["map_slots"] * 8)
                            self.assertLessEqual(transfer["map_slots"], transfer["source_branches"])
                            self.assertGreater(transfer["branches"], 0)
                            self.assertEqual(transfer["branches"], transfer["intern_attempts"])
                            self.assertEqual(transfer["intern_attempts"], transfer["new_branches"] + transfer["intern_hits"])
                            self.assertEqual(transfer["zeroed_bytes"] % 8, 0)
                            self.assertLessEqual(transfer["branches"], transfer["zeroed_bytes"] // 8)
                            self.assertLessEqual(transfer["map_bytes"], transfer["zeroed_bytes"])
                            self.assertLessEqual(transfer["zeroed_bytes"], calls * transfer["map_bytes"])
                            self.assertTrue(all(value > 0 for value in retained))
                            if calls == 1:
                                self.assertEqual(retained[0], transfer["new_branches"])
                        else:
                            self.assertTrue(all(value == 0 for value in (*transfer.values(), *times.values(), *retained)))
                        observed[backend, genomes, calls] = transfer, retained
        for backend in ("chain", "cdra"):
            for genomes in ("copied", "shared"):
                single, retained = observed[backend, genomes, 1]
                repeated, repeated_retained = observed[backend, genomes, 3]
                # The tied inputs have the same genome universe. Retained
                # output values describe the last result, not all three calls.
                self.assertEqual(repeated_retained, retained)
                for field in ("source_branches", "map_slots", "map_bytes"):
                    self.assertEqual(repeated[field], single[field])
                for field in ("roots", "zeroed_bytes", "branches", "memo_hits", "intern_attempts", "intern_hits", "new_branches"):
                    self.assertEqual(repeated[field], 3 * single[field])


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--ogi", type=Path, required=True)
    parser.add_argument("--larch2", type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
