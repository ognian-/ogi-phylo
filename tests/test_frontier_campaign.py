#!/usr/bin/env python3
"""Independent ordering, high-fanout and lineage frontier regressions."""

import argparse
from io import BytesIO
from pathlib import Path
import random
import struct
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
sys.path.insert(0, str(Path(__file__).resolve().parent))
from compare_loaders import Graph, compare
from generate_workloads import integer, message, reference_sequence, text, varint, write_campaign_native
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


def candidate_bytes(inputs, backend, genomes, extra=()):
    arguments = command(OPTIONS.ogi, inputs,
                        extra=("--storage", backend, "--genomes", genomes, "--validate", *extra))
    process = subprocess.run(arguments, capture_output=True, timeout=60)
    if process.returncode:
        raise AssertionError(f"{' '.join(arguments)}\n{process.stderr.decode(errors='replace')}")
    return process.stdout


class FrontierCampaign(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temporary = tempfile.TemporaryDirectory(prefix="ogi-phylo-frontier-")
        cls.directory = Path(cls.temporary.name)

    @classmethod
    def tearDownClass(cls):
        cls.temporary.cleanup()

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


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--ogi", type=Path, required=True)
    parser.add_argument("--larch2", type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
