#!/usr/bin/env python3
"""Generate deterministic native DAG or UShER protobuf benchmarks without protoc.

These are synthetic trees, not evidence about real dataset distributions.
Every leaf carries two sparse mutations relative to a common reference;
internal edges carry none, keeping inherited compact-genome growth bounded.
The native graph has sparse source IDs and an explicit UA-to-tree-root edge.
UShER mutation lists follow the binary Newick tree's exact preorder.

The command creates OUTPUT, OUTPUT.json, and (for UShER) OUTPUT.reference.fa.
Existing files are never overwritten. Gzip headers have a fixed timestamp.
"""

import argparse
import gzip
import hashlib
import json
from pathlib import Path
import struct


def varint(value):
    result = bytearray()
    while value > 127:
        result.append((value & 127) | 128)
        value >>= 7
    result.append(value)
    return bytes(result)


def integer(field, value):
    return varint(field << 3) + varint(value)


def message(field, value):
    return varint((field << 3) | 2) + varint(len(value)) + value


def text(field, value):
    return message(field, value.encode("ascii"))


def splitmix64(value):
    mask = (1 << 64) - 1
    value = (value + 0x9E3779B97F4A7C15) & mask
    value = ((value ^ (value >> 30)) * 0xBF58476D1CE4E5B9) & mask
    value = ((value ^ (value >> 27)) * 0x94D049BB133111EB) & mask
    return value ^ (value >> 31)


def nodes(leaves, shape):
    """Yield (preorder ordinal, first leaf, leaf end, parent ordinal, clade)."""
    if shape == "star":
        yield 0, 0, leaves, None, 0
        for leaf in range(leaves):
            yield leaf + 1, leaf, leaf + 1, 0, leaf
        return
    stack = [(0, leaves, None, 0)]
    ordinal = 0
    while stack:
        first, end, parent, clade = stack.pop()
        current = ordinal
        ordinal += 1
        yield current, first, end, parent, clade
        if end - first > 1:
            middle = (first + end) // 2
            stack.append((middle, end, current, 1))
            stack.append((first, middle, current, 0))


def sample_name(index):
    return f"sample_{index:09d}"


def leaf_mutations(sample, reference_bases, seed, usher):
    random_bits = splitmix64(sample ^ seed)
    first = random_bits % reference_bases
    second = (first + 1 + ((random_bits >> 32) % (reference_bases - 1))) % reference_bases
    result = []
    for position in sorted((first, second)):
        parent = position % 4
        allele = (parent + 1 + ((random_bits >> (position % 31)) & 1)) % 4
        encoded = integer(1, position + 1)
        if usher:
            encoded += integer(2, parent) + integer(3, parent)
            encoded += message(4, varint(allele))
        else:
            encoded += integer(2, parent) + message(3, varint(allele))
        encoded += text(5, "chromosome_1")
        result.append(encoded)
    return result


def reference_sequence(length):
    return (b"ACGT" * ((length + 3) // 4))[:length]


def write_native(destination, leaves, shape, reference, seed):
    def source_id(ordinal):
        return 1_000_000_007 + ordinal * 104_729

    for ordinal, first, end, parent, clade in nodes(leaves, shape):
        child_id = source_id(ordinal + 1)
        parent_id = source_id(0 if parent is None else parent + 1)
        encoded = (integer(1, 8_000_000_011 + ordinal * 130_363)
                   + integer(2, parent_id) + integer(3, clade)
                   + integer(4, child_id))
        is_leaf = end - first == 1
        if is_leaf:
            for mutation in leaf_mutations(first, len(reference), seed, False):
                encoded += message(5, mutation)
        encoded += varint((6 << 3) | 5) + struct.pack("<f", 1.0)
        destination.write(message(1, encoded))
        if is_leaf:
            destination.write(message(2, integer(1, child_id) + text(2, sample_name(first))))
    destination.write(text(3, "synthetic-reference"))
    destination.write(message(4, reference))


def newick(leaves):
    ordinal = 0

    def subtree(first, end):
        nonlocal ordinal
        current = ordinal
        ordinal += 1
        if end - first == 1:
            return sample_name(first)
        middle = (first + end) // 2
        return f"({subtree(first, middle)},{subtree(middle, end)})node_{current}"

    return subtree(0, leaves) + ";"


def write_usher(destination, leaves, reference, seed, metadata):
    destination.write(text(1, newick(leaves)))
    for _, first, end, _, _ in nodes(leaves, "balanced"):
        mutations = b""
        if end - first == 1:
            mutations = b"".join(message(1, mutation) for mutation in
                                 leaf_mutations(first, len(reference), seed, True))
        destination.write(message(2, mutations))
    if metadata:
        for ordinal, first, end, _, _ in nodes(leaves, "balanced"):
            annotation = text(1, f"clade_{ordinal}") if end - first > 1 and ordinal % 97 == 0 else b""
            destination.write(message(4, annotation))


def sha256(path):
    digest = hashlib.sha256()
    with path.open("rb") as source:
        while block := source.read(1024 * 1024):
            digest.update(block)
    return digest.hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--format", required=True, choices=("native", "usher"))
    parser.add_argument("--leaves", required=True, type=int)
    parser.add_argument("--output", required=True, type=Path)
    parser.add_argument("--gzip", action="store_true")
    parser.add_argument("--shape", choices=("balanced", "star"), default="balanced")
    parser.add_argument("--reference-bases", type=int, default=30_000)
    parser.add_argument("--seed", type=int, default=1979)
    parser.add_argument("--metadata", action="store_true", help="include sparse UShER annotations")
    args = parser.parse_args()
    if args.leaves < 2 or args.leaves > 100_000_000:
        parser.error("--leaves must be in 2..100000000")
    if args.reference_bases < 2 or args.reference_bases > 10_000_000:
        parser.error("--reference-bases must be in 2..10000000")
    if not 0 <= args.seed < (1 << 64):
        parser.error("--seed must be an unsigned 64-bit integer")
    if args.format == "usher" and args.shape != "balanced":
        parser.error("UShER workloads use the balanced shape")
    if args.format == "native" and args.metadata:
        parser.error("--metadata is specific to UShER")
    metadata_path = Path(str(args.output) + ".json")
    reference_path = Path(str(args.output) + ".reference.fa") if args.format == "usher" else None
    targets = [args.output, metadata_path] + ([reference_path] if reference_path else [])
    for target in targets:
        if target.exists():
            parser.error(f"output already exists: {target}")
        if not target.parent.is_dir():
            parser.error(f"output directory does not exist: {target.parent}")
    reference = reference_sequence(args.reference_bases)
    with args.output.open("xb") as raw:
        destination = gzip.GzipFile(filename="", fileobj=raw, mode="wb", mtime=0) if args.gzip else raw
        try:
            if args.format == "native":
                write_native(destination, args.leaves, args.shape, reference, args.seed)
            else:
                write_usher(destination, args.leaves, reference, args.seed, args.metadata)
        finally:
            if args.gzip:
                destination.close()
    if reference_path:
        with reference_path.open("xb") as destination:
            destination.write(b">synthetic-reference\n")
            for begin in range(0, len(reference), 80):
                destination.write(reference[begin:begin + 80] + b"\n")
    tree_nodes = 2 * args.leaves - 1 if args.shape == "balanced" else args.leaves + 1
    metadata = {
        "schema": "ogi-phylo-synthetic-workload-v1", "synthetic": True,
        "format": args.format, "shape": args.shape, "leaves": args.leaves,
        "nodes_including_ua": tree_nodes + 1, "edges": tree_nodes,
        "mutations": 2 * args.leaves, "alleles": 2 * args.leaves,
        "samples": args.leaves, "reference_bases": len(reference), "seed": args.seed,
        "mutation_distribution": "two terminal mutations per leaf; none on internal edges",
        "gzip": args.gzip, "metadata": args.metadata,
        "input_bytes": args.output.stat().st_size, "input_sha256": sha256(args.output),
        "reference_sequence_sha256": hashlib.sha256(reference).hexdigest(),
        "reference_file": str(reference_path) if reference_path else None,
        "reference_file_sha256": sha256(reference_path) if reference_path else None,
    }
    with metadata_path.open("x") as destination:
        json.dump(metadata, destination, indent=2, sort_keys=True)
        destination.write("\n")
    print(json.dumps(metadata, sort_keys=True))


if __name__ == "__main__":
    main()
