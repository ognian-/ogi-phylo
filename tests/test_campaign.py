#!/usr/bin/env python3
"""End-to-end import/transport/resource and independent-reference regressions."""

import argparse
import gzip
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import threading
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from compare_loaders import Graph, compare, loader_dump


def varint(value):
    result = bytearray()
    value &= (1 << 64) - 1
    while value > 127:
        result.append((value & 127) | 128)
        value >>= 7
    result.append(value)
    return bytes(result)


def integer(field, value):
    return varint(field << 3) + varint(value)


def blob(field, value):
    if isinstance(value, str):
        value = value.encode()
    return varint((field << 3) | 2) + varint(len(value)) + value


def native_mutation(position, parent, alleles, packed=False):
    encoded = integer(1, position) + integer(2, parent)
    encoded += blob(3, b"".join(varint(base) for base in alleles)) if packed else b"".join(integer(3, base) for base in alleles)
    return encoded + blob(5, "chromosome-1")


def native_edge(identifier, parent, clade, child, mutations=(), weight=0.0):
    # Deliberately reordered fields and an unknown extension.
    return (b"".join(blob(5, mutation) for mutation in mutations) + integer(4, child)
            + integer(2, parent) + integer(1, identifier) + integer(3, clade)
            + varint((6 << 3) | 5) + struct.pack("<f", weight) + integer(91, 777))


def native_fixture():
    changed = native_mutation(1, 0, (1, 2), packed=True)
    superseded_leaf_a = native_mutation(2, 1, (2,))
    leaf_a = native_mutation(2, 1, (3,))
    leaf_b = native_mutation(3, 2, (0,))
    edges = [native_edge(201, 0, 0, 10, (changed,), 1.5),
             native_edge(202, 0, 0, 20, (changed,), 2.5),
             native_edge(203, 10, 0, 30, (superseded_leaf_a, leaf_a)),
             native_edge(204, 10, 1, 40, (leaf_b,)),
             native_edge(205, 20, 0, 30, (superseded_leaf_a, leaf_a)),
             native_edge(206, 20, 1, 40, (leaf_b,))]
    names_a = blob(2, "sample-A") + integer(1, 30) + blob(2, "sample-A-preserved")
    names_b = integer(1, 40) + blob(2, "sample-B")
    return (blob(4, "ACGT") + blob(2, names_a)
            + b"".join(blob(1, edge) for edge in reversed(edges))
            + blob(3, "reference-id") + blob(2, names_b) + blob(94, b"unknown"))


def usher_fixture():
    def mutation(position, reference, parent, alternatives):
        return (integer(1, position) + integer(2, reference) + integer(3, parent)
                + blob(4, b"".join(varint(base) for base in alternatives)) + blob(5, "chr1"))
    condensed = blob(2, "s1") + blob(1, "node_1") + blob(2, "s2") + blob(2, "s3")
    return (blob(1, "(A,node_1)root;\n") + blob(2, b"")
            + blob(2, blob(1, mutation(1, 0, 0, (1, 2))))
            + blob(2, blob(1, mutation(4, 3, 3, (2,)))) + blob(3, condensed)
            + blob(4, blob(1, "root-annotation")) + blob(4, b"")
            + blob(4, blob(1, "leaf-annotation")))


def parallel_fixture(leaves=1024):
    result = [blob(4, "ACGT"), blob(1, native_edge(1, 0, 0, 1))]
    for index in range(leaves):
        mutation = native_mutation(index % 4 + 1, index % 4, ((index + 1) % 4,))
        result.append(blob(1, native_edge(index + 2, 1, index, index + 2, (mutation,))))
        result.append(blob(2, integer(1, index + 2) + blob(2, f"sample-{index}")))
    return b"".join(result)


class Campaign(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temporary = tempfile.TemporaryDirectory(prefix="ogi-phylo-campaign-")
        cls.directory = Path(cls.temporary.name)
        cls.native = cls.directory / "native.pb"
        cls.native.write_bytes(native_fixture())
        cls.usher = cls.directory / "usher.pb"
        cls.usher.write_bytes(usher_fixture())
        cls.reference = cls.directory / "reference.fa"
        cls.reference.write_text(">reference\nAC\nGT\n")

    @classmethod
    def tearDownClass(cls):
        cls.temporary.cleanup()

    def command(self, path, format_name="native", extra=()):
        command = [str(OPTIONS.ogi), "--format", format_name, *extra]
        if format_name == "usher":
            command += ["--reference", str(self.reference)]
        return command + [str(path)]

    def invoke(self, path, format_name="native", extra=(), input_bytes=None, okay=True):
        result = subprocess.run(self.command(path, format_name, extra), input=input_bytes,
                                capture_output=True, timeout=30)
        if okay:
            self.assertEqual(result.returncode, 0, result.stderr.decode(errors="replace"))
        else:
            self.assertNotEqual(result.returncode, 0, "invalid input unexpectedly loaded")
            self.assertTrue(result.stderr, "failure must explain itself")
        return result

    def differential(self, path, format_name="native", reference=None):
        oracle = Graph(loader_dump(OPTIONS.larch2, format_name, path, reference))
        for storage in ("chain", "cdra"):
            for workers in (1, 4):
                with self.subTest(path=path.name, storage=storage, workers=workers):
                    candidate = loader_dump(OPTIONS.ogi, format_name, path, reference,
                                            ("--storage", storage, "--workers", str(workers), "--validate"))
                    compare(Graph(candidate), oracle)

    def test_controlled_dag_differential(self):
        self.differential(self.native)

    def test_condensed_tree_differential(self):
        self.differential(self.usher, "usher", self.reference)

    def test_real_native_fixtures(self):
        fixtures = [OPTIONS.larch2_source / "data/test_5_trees/tree_0.pb.gz",
                    OPTIONS.larch2_source / "data/test_5_trees/tree_1.pb.gz",
                    OPTIONS.larch2_source / "data/testcase/full_dag.pb.gz"]
        for fixture in fixtures:
            self.assertTrue(fixture.is_file(), f"required local reference fixture missing: {fixture}")
            self.differential(fixture)

    def test_real_usher_fixture_and_matching_reference(self):
        # This exact pairing is used in larch2/test/merge_test.cpp:test_case_20d.
        fixture = OPTIONS.larch2_source / "data/20D_from_fasta/1final-tree-1.nh1.pb.gz"
        reference = OPTIONS.larch2_source / "data/20D_from_fasta/refseq.txt"
        self.assertTrue(fixture.is_file() and reference.is_file())
        oracle = Graph(loader_dump(OPTIONS.larch2, "usher", fixture, reference))
        for storage in ("chain", "cdra"):
            with self.subTest(storage=storage):
                candidate = loader_dump(OPTIONS.ogi, "usher", fixture, reference,
                                        ("--storage", storage, "--validate"))
                compare(Graph(candidate), oracle)

    def test_real_inconsistent_dag_is_rejected_by_semantic_validation(self):
        # larch2/trim_clade_edges_test.cpp deliberately uses this graph to
        # reproduce inconsistent alternatives. Its genomes depend on which
        # incoming path a traversal chooses, so it is not an equality oracle.
        fixture = OPTIONS.larch2_source / "data/madag/fluC_PB2_10taxa.pb"
        self.assertTrue(fixture.is_file())
        for storage in ("chain", "cdra"):
            with self.subTest(storage=storage):
                result = self.invoke(fixture, extra=("--storage", storage, "--validate"), okay=False)
                self.assertIn(b"inconsistent genome across incoming edges", result.stderr)

    def test_actual_parallel_decode_and_stack_budget(self):
        path = self.directory / "parallel.pb"
        path.write_bytes(parallel_fixture())
        oracle = Graph(loader_dump(OPTIONS.larch2, "native", path))
        serial = self.invoke(path, extra=("--dump", "--validate", "--workers", "1"))
        serial_graph = Graph(serial.stdout.decode())
        compare(serial_graph, oracle)
        serial_metrics = dict(line.split("\t", 1) for line in serial.stderr.decode().splitlines() if "\t" in line)
        for storage in ("chain", "cdra"):
            result = self.invoke(path, extra=("--dump", "--validate", "--workers", "4", "--storage", storage))
            metrics = dict(line.split("\t", 1) for line in result.stderr.decode().splitlines() if "\t" in line)
            self.assertEqual(int(metrics["workers_used"]), 4)
            self.assertEqual(int(metrics["worker_stack_bytes"]), 3 * 256 * 1024)
            compare(Graph(result.stdout.decode()), serial_graph)
        # Enough owned memory for the serial graph, but less than the extra
        # three bounded worker stacks required by the parallel materializer.
        limit = int(serial_metrics["owned_peak_bytes"]) + 256 * 1024
        self.invoke(path, extra=("--workers", "1", "--memory-bytes", str(limit)))
        failure = self.invoke(path, extra=("--workers", "4", "--memory-bytes", str(limit)), okay=False)
        self.assertIn(b"owned-memory budget", failure.stderr)

    def test_stdio_fifo_and_gzip_content_detection(self):
        baseline = Graph(self.invoke(self.native, extra=("--dump",)).stdout.decode())
        encoded = self.native.read_bytes()
        compare(Graph(self.invoke("-", extra=("--dump",), input_bytes=encoded).stdout.decode()), baseline)
        for name, contents in (("compressed.without-gz-suffix", gzip.compress(encoded, mtime=0)),
                               ("plain.pb.gz", encoded),
                               ("concatenated", gzip.compress(encoded[:25], mtime=0) + gzip.compress(encoded[25:], mtime=0))):
            path = self.directory / name
            path.write_bytes(contents)
            compare(Graph(self.invoke(path, extra=("--dump",)).stdout.decode()), baseline)
        compare(Graph(self.invoke("-", extra=("--dump",), input_bytes=gzip.compress(encoded, mtime=0)).stdout.decode()), baseline)
        fifo = self.directory / "native.fifo"
        os.mkfifo(fifo)
        errors = []
        def feed():
            try:
                with fifo.open("wb", buffering=0) as output:
                    for offset in range(0, len(encoded), 3):
                        output.write(encoded[offset:offset + 3])
            except Exception as failure:
                errors.append(failure)
        writer = threading.Thread(target=feed, daemon=True)
        writer.start()
        result = self.invoke(fifo, extra=("--dump",))
        writer.join(timeout=5)
        self.assertFalse(writer.is_alive(), "FIFO writer did not finish")
        self.assertFalse(errors)
        compare(Graph(result.stdout.decode()), baseline)

    def test_resource_failures_and_codec_errors(self):
        for extra in (("--memory-bytes", "1024"), ("--max-input-bytes", "2"),
                      ("--max-record-bytes", "2"), ("--max-nodes", "2"), ("--max-edges", "2")):
            self.invoke(self.native, extra=extra, okay=False)
        compressed = gzip.compress(self.native.read_bytes(), mtime=0)
        for number, content in enumerate((compressed[:-1], compressed[:2], compressed + b"junk",
                                          compressed[:-8] + bytes([compressed[-8] ^ 1]) + compressed[-7:])):
            path = self.directory / f"bad-gzip-{number}"
            path.write_bytes(content)
            self.invoke(path, okay=False)
        path = self.directory / "spool-limit"
        path.write_bytes(compressed)
        self.invoke(path, extra=("--max-spool-bytes", "10"), okay=False)
        self.invoke("-", extra=("--max-spool-bytes", "10"), input_bytes=self.native.read_bytes(), okay=False)

    def test_malformed_wire_and_graph(self):
        bad_inputs = [b"\x0a\x80", b"\x00", b"\x0a\xff" + b"\xff" * 10,
                      blob(1, integer(2, 1) + integer(4, 1)),  # self loop
                      blob(4, "ACGT") + blob(1, native_edge(1, 1, 2, 2)),  # sparse clade indices
                      blob(4, "ACGT") + blob(1, native_edge(1, 1, 0, 2))
                      + blob(1, native_edge(2, 3, 0, 4))]  # two roots
        for number, content in enumerate(bad_inputs):
            path = self.directory / f"malformed-{number}"
            path.write_bytes(content)
            self.invoke(path, okay=False)

    def test_newick_extensions_and_depth(self):
        quoted = self.directory / "quoted.pb"
        quoted.write_bytes(blob(1, "[comment]('a''b':-2.5E+4,B)'inner label';"))
        dump = Graph(self.invoke(quoted, "usher", ("--dump", "--validate")).stdout.decode())
        self.assertIn(b"a'b", [label[1] for label in dump.labels.values() if label[0] == "leaf"])
        deep = self.directory / "deep.pb"
        deep.write_bytes(blob(1, "(" * 4096 + "A" + ")" * 4096 + ";"))
        self.invoke(deep, "usher")
        malformed = self.directory / "bad-newick.pb"
        for content in ("(A,);", "(A,B)", "A:NaN;", "A;B;", "'unterminated;"):
            malformed.write_bytes(blob(1, content))
            self.invoke(malformed, "usher", okay=False)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--ogi", required=True, type=Path)
    parser.add_argument("--larch2", required=True, type=Path)
    parser.add_argument("--larch2-source", required=True, type=Path)
    OPTIONS, remaining = parser.parse_known_args()
    OPTIONS.ogi = OPTIONS.ogi.resolve()
    OPTIONS.larch2 = OPTIONS.larch2.resolve()
    unittest.main(argv=[sys.argv[0], *remaining])
