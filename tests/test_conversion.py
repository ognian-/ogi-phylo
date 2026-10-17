#!/usr/bin/env python3
"""Neutral MAT conversion and streamed exact-inventory regression tests."""

import argparse
import gzip
import hashlib
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from compare_loaders import Graph, compare, loader_dump
from generate_workloads import integer, message, text, varint


def mutation(position, reference, parent, allele):
    return (integer(1, position) + integer(2, reference) + integer(3, parent)
            + message(4, varint(allele)) + text(5, "chromosome-1"))


def mat_fixture():
    records = [text(1, "(A,(B,C)inner)root;")]
    changes = ([mutation(1, 0, 0, 1)], [], [mutation(2, 1, 1, 3)],
               [mutation(1, 0, 1, 2)], [mutation(1, 0, 1, 0)])
    records.extend(message(2, b"".join(message(1, change) for change in node)) for node in changes)
    return b"".join(records)


def metrics(output):
    return dict(line.split("\t", 1) for line in output.splitlines() if "\t" in line)


class Conversion(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temporary = tempfile.TemporaryDirectory(prefix="ogi-phylo-conversion-")
        cls.directory = Path(cls.temporary.name)
        cls.reference = cls.directory / "reference.txt"
        cls.reference.write_text("ACGT")
        cls.mat = cls.directory / "source.pb.gz"
        cls.mat.write_bytes(gzip.compress(mat_fixture(), mtime=0))

    @classmethod
    def tearDownClass(cls):
        cls.temporary.cleanup()

    def convert(self, name, source=None, extra=(), okay=True):
        native, inventory = (self.directory / (name + suffix) for suffix in (".pb", ".bin"))
        command = [str(OPTIONS.converter), "--reference", str(self.reference), "--output", str(native),
                   "--inventory", str(inventory), *extra, str(source or self.mat)]
        process = subprocess.run(command, text=True, capture_output=True, timeout=60)
        if okay:
            self.assertEqual(process.returncode, 0, process.stderr)
        else:
            self.assertNotEqual(process.returncode, 0)
        return native, inventory, process

    def verify(self, native, inventory, extra=(), okay=True):
        process = subprocess.run([str(OPTIONS.verifier), *extra, str(native), str(inventory)],
                                 text=True, capture_output=True, timeout=60)
        if okay:
            self.assertEqual(process.returncode, 0, process.stderr)
            self.assertEqual(metrics(process.stdout)["verified"], "exact")
        else:
            self.assertNotEqual(process.returncode, 0)
            self.assertTrue(process.stderr)
        return process

    def test_full_neutral_conversion_exact_science_on_both_backends_and_modes(self):
        source_hash = hashlib.sha256(self.mat.read_bytes()).hexdigest()
        native, inventory, process = self.convert("full")
        values = metrics(process.stdout)
        self.assertEqual((int(values["nodes"]), int(values["edges"]), int(values["leaves"])), (6, 5, 3))
        self.assertEqual(inventory.read_bytes()[:8], b"OGISCI01")
        oracle = Graph(loader_dump(OPTIONS.larch2, "usher", self.mat, self.reference))
        for backend in ("chain", "cdra"):
            for mode in ("shared", "copied"):
                with self.subTest(backend=backend, mode=mode):
                    self.verify(native, inventory, ("--storage", backend, "--genomes", mode))
                    candidate = Graph(loader_dump(OPTIONS.ogi, "native", native,
                        extra=("--storage", backend, "--genomes", mode, "--validate")))
                    compare(candidate, oracle)
        self.assertEqual(hashlib.sha256(self.mat.read_bytes()).hexdigest(), source_hash)

    def test_complete_subtree_preserves_original_sample_genomes_and_reversion(self):
        native, inventory, process = self.convert("subtree", extra=("--subtree-leaves", "2"))
        values = metrics(process.stdout)
        self.assertEqual((int(values["nodes"]), int(values["edges"]), int(values["leaves"])), (4, 3, 2))
        self.verify(native, inventory)
        source = Graph(loader_dump(OPTIONS.larch2, "usher", self.mat, self.reference))
        candidate = Graph(loader_dump(OPTIONS.ogi, "native", native, extra=("--validate",)))
        old = {label[1]: label[2] for label in source.labels.values() if label[0] == "leaf"}
        new = {label[1]: label[2] for label in candidate.labels.values() if label[0] == "leaf"}
        self.assertEqual(new, {name: old[name] for name in (b"B", b"C")})
        ua = next(node for node, label in candidate.labels.items() if label[0] == "ua")
        clade = next(iter(candidate.out[ua])); root = next(iter(candidate.out[clade]))
        self.assertEqual(candidate.labels[root][2], ((1, 1), (2, 3)))
        self.assertEqual(new[b"C"], ((2, 3),))

    def test_no_implicit_merge_trim_or_unary_normalization(self):
        source = self.directory / "unary-source.pb"
        source.write_bytes(text(1, "(((A,B)x)b)a;"))
        native, inventory, process = self.convert("unary", source)
        self.assertEqual((int(metrics(process.stdout)["nodes"]), int(metrics(process.stdout)["edges"])), (6, 5))
        self.verify(native, inventory)
        compare(Graph(loader_dump(OPTIONS.ogi, "native", native, extra=("--validate",))),
                Graph(loader_dump(OPTIONS.larch2, "usher", source, self.reference)))

    def test_inventory_truncation_trailing_corruption_and_caps(self):
        native, inventory, _ = self.convert("corrupt")
        original = inventory.read_bytes()
        for index, value in enumerate((original[:19], original[:-1], original + b"junk",
                                       b"BADSCI01" + original[8:], original[:8] + bytes([original[8] ^ 1]) + original[9:])):
            bad = self.directory / f"bad-inventory-{index}.bin"
            bad.write_bytes(value)
            self.verify(native, bad, okay=False)
        # Mutate an actual genome allele while preserving all envelope lengths.
        changed = bytearray(original)
        nodes, _, reference_bytes = struct.unpack_from("<QQQ", changed, 8)
        offset = 32 + reference_bytes
        for _ in range(nodes):
            _, _, _, sample_bytes = struct.unpack_from("<QQIQ", changed, offset)
            offset += 28 + sample_bytes
            entries, = struct.unpack_from("<Q", changed, offset)
            offset += 8
            if entries:
                allele, = struct.unpack_from("<I", changed, offset + 4)
                struct.pack_into("<I", changed, offset + 4, (allele + 1) % 4)
                break
            offset += entries * 8
        else:
            self.fail("fixture must contain a nonempty reconstructed genome")
        bad = self.directory / "bad-genome.bin"
        bad.write_bytes(changed)
        failure = self.verify(native, bad, okay=False)
        self.assertIn("genome", failure.stderr)
        self.verify(native, inventory, ("--max-inventory-bytes", "64"), okay=False)
        self.verify(native, inventory, ("--memory-bytes", "1024"), okay=False)

    def test_native_sample_corruption_and_exclusive_outputs(self):
        native, inventory, _ = self.convert("sample-corrupt")
        encoded = native.read_bytes()
        self.assertIn(b"\x12\x01A", encoded)
        bad = self.directory / "bad-sample.pb"
        bad.write_bytes(encoded.replace(b"\x12\x01A", b"\x12\x01Z", 1))
        self.verify(bad, inventory, okay=False)
        bad_reference = self.directory / "bad-reference-id.pb"
        bad_reference.write_bytes(encoded + text(3, "unexpected-reference"))
        failure = self.verify(bad_reference, inventory, okay=False)
        self.assertIn("reference ID", failure.stderr)
        previous = native.read_bytes()
        _, _, process = self.convert("sample-corrupt", okay=False)
        self.assertIn("exclusively", process.stderr)
        self.assertEqual(native.read_bytes(), previous)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--converter", required=True, type=Path)
    parser.add_argument("--verifier", required=True, type=Path)
    parser.add_argument("--ogi", required=True, type=Path)
    parser.add_argument("--larch2", required=True, type=Path)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
