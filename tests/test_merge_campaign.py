#!/usr/bin/env python3
"""Independent complete-input merge and inherited-genome campaign checks.

The hosted oracle calls larch2's actual merge implementation, not an ogi-phylo
model. Exact graph comparison retains sharing, clades, mutations and weights.
Small graph checks separately compute leaf sets and represented-tree counts.
"""

import argparse
from collections import deque
from io import BytesIO
import math
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from compare_loaders import Graph, compare
from generate_workloads import integer, message, reference_sequence, text, varint, write_campaign_native


def assert_merge_add_metrics(test, values, calls, genomes, source_nodes=None, source_edges=None,
                             source_leaves=None, leaf_reuse=None, unique_samples=None):
    """Check successful current-CLI observations, not invented baseline fields."""
    phases = ("setup", "projection", "alternative", "samples", "ranks", "canonical", "edges", "cycle", "statistics")
    times = {phase: float(values[f"merge_add_{phase}_seconds"]) for phase in (*phases, "attempt")}
    test.assertTrue(all(math.isfinite(value) and value >= 0 for value in times.values()))
    test.assertLessEqual(sum(times[phase] for phase in phases), times["attempt"] + 1e-6)
    fields = ("calls", "successes", "failures", "alternative_scanned_edges", "alternative_checks",
              "genome_intern_attempts", "samples", "generated_names", "rank_builds", "rank_reuses",
              "canonical_nodes", "clade_edges", "edge_intern_attempts", "cycle_checks", "statistics_leaf_sets",
              "leaf_reuse_hits", "leaf_reuse_fallbacks")
    paths = ("edges", "mutation_records", "allele_values", "shared_updates", "copied_materializations", "copied_builds")
    counts = {field: int(values[f"merge_add_{field}"]) for field in fields}
    work = {path: {field: int(values[f"merge_add_{path}_{field}"]) for field in paths}
            for path in ("projection", "alternative")}
    sort = {field: int(values[f"merge_add_rank_sort_{field}"]) for field in
            ("calls", "failures", "passes", "comparisons", "primary_writes", "auxiliary_writes",
             "copyback_writes", "workspace_bytes")}
    test.assertTrue(all(value >= 0 for value in (*counts.values(), *sort.values(),
                                               *(v for p in work.values() for v in p.values()))))
    test.assertEqual((counts["calls"], counts["successes"], counts["failures"]), (calls, calls, 0))
    if not calls:
        test.assertTrue(all(value == 0 for value in (*times.values(), *counts.values(), *sort.values(),
                            *(v for p in work.values() for v in p.values()))))
        return
    test.assertEqual(counts["alternative_checks"], work["alternative"]["edges"])
    test.assertEqual(counts["alternative_scanned_edges"], sum(path["edges"] for path in work.values()))
    test.assertEqual(counts["genome_intern_attempts"], work["projection"]["edges"])
    test.assertEqual(counts["canonical_nodes"], work["projection"]["edges"] + calls)
    test.assertEqual(counts["clade_edges"], counts["alternative_scanned_edges"])
    test.assertEqual(counts["edge_intern_attempts"], counts["alternative_scanned_edges"])
    test.assertEqual((counts["rank_builds"], counts["rank_reuses"], counts["cycle_checks"]), (1, calls - 1, calls))
    test.assertEqual((sort["calls"], sort["failures"]), (1, 0))
    if unique_samples is not None:
        # Derive movement independently from the unique name count, not source
        # leaf occurrences, repeated additions, or the CLI's own sort metrics.
        passes = (unique_samples - 1).bit_length() if unique_samples > 1 else 0
        copyback = unique_samples if passes % 2 else 0
        test.assertEqual(sort["passes"], passes)
        test.assertEqual(sort["primary_writes"], passes // 2 * unique_samples + copyback)
        test.assertEqual(sort["auxiliary_writes"], (passes + 1) // 2 * unique_samples)
        test.assertEqual(sort["copyback_writes"], copyback)
        test.assertEqual(sort["workspace_bytes"], 8 * unique_samples if unique_samples > 1 else 0)
        test.assertLessEqual(sort["comparisons"], unique_samples * passes)
        if unique_samples > 1:
            test.assertGreater(sort["comparisons"], 0)
    test.assertGreaterEqual(counts["samples"], calls)
    test.assertEqual(counts["leaf_reuse_hits"] + counts["leaf_reuse_fallbacks"], counts["samples"])
    if source_leaves is not None:
        test.assertEqual(counts["samples"], source_leaves)
    if leaf_reuse is not None:
        test.assertEqual((counts["leaf_reuse_hits"], counts["leaf_reuse_fallbacks"]), leaf_reuse)
    test.assertLessEqual(counts["generated_names"], counts["samples"])
    test.assertGreaterEqual(counts["statistics_leaf_sets"], calls)
    if source_nodes is not None:
        test.assertEqual(counts["canonical_nodes"], source_nodes)
    if source_edges is not None:
        test.assertEqual(counts["alternative_scanned_edges"], source_edges)
    for path in work.values():
        if genomes == "shared":
            test.assertEqual(path["shared_updates"], path["mutation_records"])
            test.assertEqual((path["copied_materializations"], path["copied_builds"]), (0, 0))
        else:
            test.assertEqual(path["shared_updates"], 0)
            test.assertEqual(path["copied_materializations"], path["copied_builds"])
            test.assertLessEqual(path["copied_builds"], min(path["edges"], path["mutation_records"]))
            test.assertEqual(path["copied_builds"] == 0, path["mutation_records"] == 0)


def tree_count_and_validate(graph):
    """Exact bounded-fixture validator independent of either C++ implementation."""
    pending = {node: len(graph.out[node]) for node in graph.labels}
    ready = deque(node for node, degree in pending.items() if not degree)
    leaves, counts = {}, {}
    for node in ready:
        if graph.labels[node][0] != "leaf":
            raise AssertionError("non-leaf terminal")
    processed = 0
    while ready:
        node = ready.popleft()
        processed += 1
        kind = graph.labels[node][0]
        children = list(graph.out[node])
        if kind == "leaf":
            leaves[node], counts[node] = frozenset((graph.labels[node][1],)), 1
        elif kind == "clade":
            alternatives = [leaves[child] for child in children]
            if not alternatives or any(value != alternatives[0] for value in alternatives):
                raise AssertionError("clade alternatives have different complete leaf sets")
            leaves[node] = alternatives[0]
            counts[node] = sum(counts[child] * sum(graph.out[node][child].values()) for child in children)
        else:
            accumulated, count = set(), 1
            for child in children:
                if accumulated.intersection(leaves[child]):
                    raise AssertionError("different clades overlap sample identities")
                accumulated.update(leaves[child])
                count *= counts[child]
            leaves[node], counts[node] = frozenset(accumulated), count
        for parent in graph.inc[node]:
            pending[parent] -= 1
            if not pending[parent]:
                ready.append(parent)
    if processed != len(graph.labels):
        raise AssertionError("cycle")
    root = next(node for node, label in graph.labels.items() if label[0] == "ua")
    return counts[root]


def command(executable, inputs, *, merge=True, format_name="native", reference=None, extra=(), dump=True):
    result = [str(executable), "--format", format_name]
    if merge:
        result.append("--merge")
    if dump:
        result.append("--dump")
    if reference:
        result.extend(("--reference", str(reference)))
    return result + list(extra) + list(map(str, inputs))


def dump(executable, inputs, **kwargs):
    arguments = command(executable, inputs, **kwargs)
    process = subprocess.run(arguments, capture_output=True, text=True, timeout=60)
    if process.returncode:
        raise AssertionError(f"command failed ({process.returncode}): {' '.join(arguments)}\n{process.stderr}")
    return Graph(process.stdout), dict(line.split("\t", 1) for line in process.stderr.splitlines() if "\t" in line)


def convergent_fixture(weight=1.0):
    """Different incoming histories converge to equal states, including reverts."""
    def mutation(parent, allele):
        return integer(1, 1) + integer(2, parent) + message(3, varint(allele))

    edges = ((0, 0, 1, ()), (1, 0, 2, (mutation(0, 1),)),
             (1, 0, 3, (mutation(0, 2),)), (2, 0, 4, (mutation(1, 3),)),
             (2, 1, 5, (mutation(1, 0),)), (3, 0, 4, (mutation(2, 3),)),
             (3, 1, 5, (mutation(2, 0),)))
    encoded = bytearray(message(4, b"ACGT"))
    for index, (parent, clade, child, changes) in enumerate(edges):
        edge = integer(1, index) + integer(2, parent) + integer(3, clade) + integer(4, child)
        edge += b"".join(message(5, change) for change in changes)
        edge += varint((6 << 3) | 5) + struct.pack("<f", weight)
        encoded.extend(message(1, edge))
    for node, name in ((4, "sample-changed"), (5, "sample-reference")):
        encoded.extend(message(2, integer(1, node) + text(2, name)))
    return bytes(encoded)


def aliased_leaf_fixture():
    """One valid clade has identical named leaf alternatives, not sibling clades."""
    encoded = bytearray(message(4, b"ACGT"))
    for index, (parent, child, weight) in enumerate(((0, 1, 1.0), (1, 2, 3.0), (1, 3, 2.0))):
        edge = integer(1, index) + integer(2, parent) + integer(3, 0) + integer(4, child)
        edge += varint((6 << 3) | 5) + struct.pack("<f", weight)
        encoded.extend(message(1, edge))
    for node in (2, 3):
        encoded.extend(message(2, integer(1, node) + text(2, "alias")))
    return bytes(encoded)


def unnamed_star_fixture(leaves):
    """Distinct leaves with identical empty genomes need generated name suffixes."""
    encoded = bytearray(message(4, b"ACGT"))
    for index in range(leaves + 1):
        parent, clade, child = (0, 0, 1) if not index else (1, index - 1, index + 1)
        edge = integer(1, index) + integer(2, parent) + integer(3, clade) + integer(4, child)
        edge += varint((6 << 3) | 5) + struct.pack("<f", 1.0)
        encoded.extend(message(1, edge))
    return bytes(encoded)


class MergeCampaign(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temporary = tempfile.TemporaryDirectory(prefix="ogi-phylo-merge-campaign-")
        cls.directory = Path(cls.temporary.name)
        cls.inputs = {}
        for workload in ("inheritance", "repeated", "alternatives", "overlap"):
            for variant in ((0, 1) if workload in ("overlap", "repeated") else (0,)):
                output = BytesIO()
                write_campaign_native(output, 12, workload, reference_sequence(128), 8, variant, 0)
                path = cls.directory / f"{workload}-{variant}.pb"
                path.write_bytes(output.getvalue())
                cls.inputs[workload, variant] = path

    @classmethod
    def tearDownClass(cls):
        cls.temporary.cleanup()

    def differential(self, inputs, expected_trees=None, **kwargs):
        oracle, _ = dump(OPTIONS.larch2, inputs, **kwargs)
        count = tree_count_and_validate(oracle)
        if expected_trees is not None:
            self.assertEqual(count, expected_trees)
        for backend in ("chain", "cdra"):
            for genomes in ("copied", "shared"):
                with self.subTest(backend=backend, genomes=genomes, inputs=inputs):
                    candidate, report = dump(OPTIONS.ogi, inputs,
                        extra=("--storage", backend, "--genomes", genomes, "--validate"), **kwargs)
                    compare(candidate, oracle)
                    self.assertEqual(tree_count_and_validate(candidate), count)
                    if kwargs.get("merge", True):
                        assert_merge_add_metrics(self, report, len(inputs), genomes,
                            int(report["source_nodes"]), int(report["source_edges"]),
                            unique_samples=sum(label[0] == "leaf" for label in oracle.labels.values()))
                    else:
                        self.assertFalse(any(key.startswith("merge_add_") for key in report))
        return oracle

    def test_ingestion_tree_dag_and_copied_batch_scopes(self):
        diamond = self.directory / "metric-diamond.pb"
        diamond.write_bytes(convergent_fixture())
        tree = self.inputs["repeated", 0]
        for path, nodes, edges, records, alternatives, batches in (
                (tree, 24, 23, 8, 0, 1), (diamond, 6, 7, 6, 2, 6)):
            source, _ = dump(OPTIONS.larch2, [path], merge=False)
            self.assertEqual((source.original_nodes, source.original_edges), (nodes, edges))
            leaves = sum(label[0] == "leaf" for label in source.labels.values())
            for backend in ("chain", "cdra"):
                for genomes in ("copied", "shared"):
                    with self.subTest(path=path, backend=backend, genomes=genomes):
                        graph, report = dump(OPTIONS.ogi, [path, path],
                            extra=("--storage", backend, "--genomes", genomes, "--validate"))
                        compare(graph, source)
                        assert_merge_add_metrics(self, report, 2, genomes, 2 * nodes, 2 * edges,
                                                 2 * leaves, (leaves, leaves), unique_samples=leaves)
                        self.assertEqual(int(report["merge_add_alternative_checks"]), 2 * alternatives)
                        self.assertEqual(int(report["merge_add_samples"]), 2 * leaves)
                        self.assertEqual(report["merge_add_generated_names"], "0")
                        self.assertGreater(int(report["duplicate_nodes"]), 0)
                        self.assertGreater(int(report["duplicate_edges"]), 0)
                        self.assertEqual(int(report["merge_add_statistics_leaf_sets"]), 2 * int(report["unique_leaf_sets"]))
                        for field in ("mutation_records", "allele_values"):
                            self.assertEqual(sum(int(report[f"merge_add_{p}_{field}"]) for p in ("projection", "alternative")),
                                             2 * records)
                        if genomes == "copied":
                            self.assertEqual(sum(int(report[f"merge_add_{p}_copied_builds"]) for p in ("projection", "alternative")),
                                             2 * batches)
                            if path == tree:
                                self.assertNotEqual(report["merge_add_projection_copied_builds"],
                                                    report["merge_add_projection_mutation_records"])

    def test_leaf_reuse_unique_first_repeated_and_first_input_aliases(self):
        tree = self.inputs["repeated", 0]
        tree_oracle, _ = dump(OPTIONS.larch2, [tree])
        alias = self.directory / "aliased-leaves.pb"
        alias.write_bytes(aliased_leaf_fixture())
        # An independent explicit graph checks duplicate leaf/edge collapse and
        # the minimum weight, rather than deriving expectations from the cache.
        # Actual larch2 cannot supply this particular oracle: merging identical
        # leaf aliases emits an orphan UA/root-index mismatch, even with distinct
        # internal genomes. Keep exact comparison here, using the explicit graph;
        # the ordinary unique/repeated inputs still use actual larch2 above.
        alias_oracle = Graph("R\t41434754\nN\t0\tua\t\t\nN\t1\tinner\t\t\n"
                             "N\t2\tleaf\t616c696173\t\nE\t0\t0\t1\t3f800000\t\n"
                             "E\t1\t0\t2\t40000000\t\n")
        for inputs, oracle, nodes, edges, leaves, reuse in (
                ([tree], tree_oracle, 24, 23, 12, (0, 12)),
                ([tree, tree, tree], tree_oracle, 72, 69, 36, (24, 12)),
                ([alias], alias_oracle, 4, 3, 2, (1, 1)),
                ([alias, alias], alias_oracle, 8, 6, 4, (3, 1))):
            for backend in ("chain", "cdra"):
                for genomes in ("copied", "shared"):
                    with self.subTest(inputs=inputs, backend=backend, genomes=genomes):
                        graph, report = dump(OPTIONS.ogi, inputs,
                            extra=("--storage", backend, "--genomes", genomes, "--validate"))
                        compare(graph, oracle)
                        self.assertEqual(tree_count_and_validate(graph), 1)
                        assert_merge_add_metrics(self, report, len(inputs), genomes, nodes, edges, leaves, reuse,
                            unique_samples=sum(label[0] == "leaf" for label in oracle.labels.values()))
                        self.assertEqual(report["merge_add_generated_names"], "0")
                        self.assertEqual(int(report["source_nodes"]), nodes)
                        self.assertEqual(int(report["source_edges"]), edges)
                        if inputs[0] == alias:
                            self.assertEqual(int(report["duplicate_nodes"]), leaves - 1 + len(inputs) - 1)
                            self.assertEqual(int(report["duplicate_edges"]), edges - 2)

    def test_generated_sample_ranks_are_lexical_and_sort_once(self):
        path = self.directory / "unnamed-star.pb"
        path.write_bytes(unnamed_star_fixture(12))
        # Explicit byte order puts #10 and #11 before #2, not insertion/numeric
        # suffix order. All genomes are empty; identities must remain distinct.
        names = (b"<>", b"<>#1", b"<>#10", b"<>#11",
                 b"<>#2", b"<>#3", b"<>#4", b"<>#5", b"<>#6", b"<>#7", b"<>#8", b"<>#9")
        records = ["R\t41434754", "N\t0\tua\t\t", "N\t1\tinner\t\t"]
        records.extend(f"N\t{rank + 2}\tleaf\t{name.hex()}\t" for rank, name in enumerate(names))
        records.append("E\t0\t0\t1\t3f800000\t")
        records.extend(f"E\t1\t{rank}\t{rank + 2}\t3f800000\t" for rank in range(12))
        oracle = Graph("\n".join(records) + "\n")
        self.assertEqual(tree_count_and_validate(oracle), 1)
        for calls in (1, 2):
            for backend in ("chain", "cdra"):
                for genomes in ("copied", "shared"):
                    with self.subTest(calls=calls, backend=backend, genomes=genomes):
                        graph, report = dump(OPTIONS.ogi, [path] * calls,
                            extra=("--storage", backend, "--genomes", genomes, "--validate"))
                        compare(graph, oracle)
                        self.assertEqual([graph.labels["N", rank + 2][1] for rank in range(12)], list(names))
                        assert_merge_add_metrics(self, report, calls, genomes, 14 * calls, 13 * calls,
                                                 12 * calls, (12 * (calls - 1), 12), unique_samples=12)
                        self.assertEqual(int(report["merge_add_generated_names"]), 12 * calls)

    def test_inherited_cumulative_recurrent_reversions_and_repeated_positions(self):
        path = self.inputs["inheritance", 0]
        self.differential([path], expected_trees=1, merge=False)
        self.differential([path, path], expected_trees=1)

    def test_repeated_genomes_do_not_collapse_samples(self):
        paths = [self.inputs["repeated", variant] for variant in (0, 1)]
        graph = self.differential(paths, expected_trees=1)
        labels = [label for label in graph.labels.values() if label[0] == "leaf"]
        self.assertEqual(len(labels), 12)
        self.assertEqual(len({label[1] for label in labels}), 12)
        self.assertEqual(len({label[2] for label in labels}), 1)

    def test_distinct_incoming_histories_converge_and_revert(self):
        path = self.directory / "convergent.pb"
        path.write_bytes(convergent_fixture())
        self.differential([path], expected_trees=2, merge=False)
        self.differential([path, path], expected_trees=2)

    def test_alternative_motifs_and_exact_tree_counts(self):
        path = self.inputs["alternatives", 0]
        self.differential([path], expected_trees=8, merge=False)
        self.differential([path, path], expected_trees=8)

    def test_overlapping_and_disjoint_topology_edges_order_idempotence(self):
        left, right = (self.inputs["overlap", variant] for variant in (0, 1))
        oracle = self.differential([left, right], expected_trees=8)
        for inputs in ([right, left], [left, right, left, right]):
            actual = self.differential(inputs, expected_trees=8)
            compare(actual, oracle)

    def test_minimum_duplicate_and_synthesized_root_edge_weights(self):
        first, second = (self.inputs["repeated", variant] for variant in (0, 1))
        graph = self.differential([first, second], expected_trees=1)
        root = next(node for node, label in graph.labels.items() if label[0] == "ua")
        group = next(iter(graph.out[root]))
        root_payloads = next(iter(graph.out[group].values()))
        root_weight = next(iter(root_payloads))[0]
        self.assertEqual(root_weight, struct.unpack("<I", struct.pack("<f", 2.5))[0])
        # Every duplicate edge in this pair has a source weight lower by 0.5.
        lower, _ = dump(OPTIONS.larch2, [second])
        compare(graph, lower)

    def test_equal_signed_zero_weights_retain_first_source_bits_like_larch2(self):
        positive, negative = (self.directory / name for name in ("plus-zero.pb", "minus-zero.pb"))
        positive.write_bytes(convergent_fixture(0.0))
        negative.write_bytes(convergent_fixture(-0.0))
        for inputs, expected in (([positive, negative], 0), ([negative, positive], 0x80000000)):
            graph = self.differential(inputs, expected_trees=2)
            weights = {payload[0] for node, label in graph.labels.items() if label[0] == "clade"
                       for payloads in graph.out[node].values() for payload in payloads}
            self.assertEqual(weights, {expected})

    def test_append_after_snapshot(self):
        paths = [self.inputs["overlap", variant] for variant in (0, 1)]
        oracle, _ = dump(OPTIONS.larch2, paths, extra=("--snapshot-each",))
        for backend in ("chain", "cdra"):
            actual, _ = dump(OPTIONS.ogi, paths,
                extra=("--snapshot-each", "--storage", backend, "--validate"))
            compare(actual, oracle)

    def test_snapshots_are_byte_deterministic_across_addition_orders(self):
        first, second = (self.inputs["overlap", variant] for variant in (0, 1))
        for backend in ("chain", "cdra"):
            for genomes in ("copied", "shared"):
                outputs = []
                for inputs in ([first, second], [second, first], [first, second, first]):
                    process = subprocess.run(command(OPTIONS.ogi, inputs,
                        extra=("--storage", backend, "--genomes", genomes, "--snapshot-each")),
                        capture_output=True, timeout=30)
                    self.assertEqual(process.returncode, 0, process.stderr.decode())
                    outputs.append(process.stdout)
                self.assertEqual(outputs[0], outputs[1])
                self.assertEqual(outputs[0], outputs[2])

    def test_real_native_merges(self):
        directory = OPTIONS.larch2_source / "data/test_5_trees"
        tree = directory / "tree_0.pb.gz"
        self.differential([tree, tree], expected_trees=1)
        full = OPTIONS.larch2_source / "data/testcase/full_dag.pb.gz"
        self.differential([full, full])

    def test_real_native_conflicting_named_samples(self):
        # larch2's merge test coerces these fixture labels to genome strings.
        # Without that identity-changing step, 17 shared names disagree in CG.
        directory = OPTIONS.larch2_source / "data/test_5_trees"
        self.assert_rejected([directory / f"tree_{index}.pb.gz" for index in (0, 1)], b"sample")

    def test_real_usher_merges(self):
        directory = OPTIONS.larch2_source / "data/20D_from_fasta"
        paths = [directory / f"1final-tree-{index}.nh1.pb.gz" for index in (1, 2)]
        self.differential(paths, format_name="usher", reference=directory / "refseq.txt")

    def assert_rejected(self, paths, needle):
        for executable in (OPTIONS.ogi, OPTIONS.larch2):
            process = subprocess.run(command(executable, paths), capture_output=True, timeout=30)
            self.assertNotEqual(process.returncode, 0, process.stdout.decode())
            self.assertIn(needle, process.stderr.lower())

    def test_reference_and_sample_genome_conflicts(self):
        original = self.inputs["repeated", 0]
        encoded = original.read_bytes()
        old_reference = message(4, reference_sequence(128))
        other_reference = message(4, b"T" + reference_sequence(128)[1:])
        mismatch = self.directory / "reference-mismatch.pb"
        mismatch.write_bytes(encoded.replace(old_reference, other_reference))
        self.assert_rejected([original, mismatch], b"reference")
        output = BytesIO()
        write_campaign_native(output, 12, "repeated", reference_sequence(128), 9, 0, 0)
        conflict = self.directory / "sample-conflict.pb"
        conflict.write_bytes(output.getvalue())
        self.assert_rejected([original, conflict], b"sample")

    def test_disjoint_and_partial_sample_universes_are_not_valid_ua_alternatives(self):
        original = self.inputs["overlap", 0]
        for offset in (4, 12):
            output = BytesIO()
            write_campaign_native(output, 12, "overlap", reference_sequence(128), 8, 1, offset)
            mismatch = self.directory / f"sample-universe-{offset}.pb"
            mismatch.write_bytes(output.getvalue())
            self.assert_rejected([original, mismatch], b"sample")
            # Diagnostic bypass exposes actual larch2 behavior: all true roots
            # enter UA clade 0, despite representing different leaf universes.
            raw, _ = dump(OPTIONS.larch2, [original, mismatch],
                extra=("--allow-incompatible-sample-universes",))
            with self.assertRaisesRegex(AssertionError, "different complete leaf sets"):
                tree_count_and_validate(raw)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--ogi", type=Path, required=True)
    parser.add_argument("--larch2", type=Path, required=True)
    parser.add_argument("--larch2-source", type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
