#!/usr/bin/env python3
"""Generate deterministic native DAG or UShER protobuf benchmarks without protoc.

These are synthetic trees, not evidence about real dataset distributions.
Every leaf carries two sparse mutations relative to a common reference;
internal edges carry none, keeping inherited compact-genome growth bounded.
The native graph has sparse source IDs and an explicit UA-to-tree-root edge.
UShER mutation lists follow the binary Newick tree's exact preorder.

Additional native scenarios exercise shared inherited prefixes, recurrent
mutations/reversions, repeated genomes, and quartet topology alternatives.
`overlap --variant 0|1` produces compatible overlapping inputs with identical
sample genomes but distinct quartet partitions; variant 2 includes both.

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


def write_campaign_native(destination, leaves, workload, reference, inherited_sites,
                          variant, sample_offset, source_id_seed=None):
    """Return exact source counts; no library/importer code is reused here."""
    edges, names = [], {}
    next_node = 2  # UA 0, root 1.
    genomes = {0: {}, 1: {}}

    def identifier(value):
        ordinal = value + variant * 10_000_000
        if source_id_seed is not None:
            # Odd multiplication is a bijection modulo 2**32, unlike truncating
            # a hash. It changes dense import order without changing identities.
            ordinal = (ordinal * 2_654_435_761 + source_id_seed) & 0xffffffff
        return 1_000_000_007 + ordinal * 104_729

    def add(parent, clade, child, changes=()):
        # Generator states are immutable after insertion. Broad unchanged
        # branches need not inflate generator RAM with repeated prefix copies.
        state = dict(genomes[parent]) if changes else genomes[parent]
        records = []
        for position, allele in changes:
            reference_base = position % 4
            old = state.get(position, reference_base)
            records.append(integer(1, position + 1) + integer(2, old) + message(3, varint(allele))
                           + text(5, "chromosome_1"))
            if allele == reference_base:
                state.pop(position, None)
            else:
                state[position] = allele
        if child in genomes and genomes[child] and genomes[child] != state:
            raise ValueError("generator created inconsistent incoming genomes")
        genomes[child] = state
        # Variants differ in source identifiers and weights as well as topology.
        # Exact merging must select minimum duplicate and synthesized-root weights.
        weight = 3.0 - variant * 0.5 + (len(edges) % 3) * 0.25
        encoded = (integer(1, 8_000_000_011 + len(edges) * 130_363)
                   + integer(2, identifier(parent)) + integer(3, clade)
                   + integer(4, identifier(child)))
        encoded += b"".join(message(5, record) for record in records)
        encoded += varint((6 << 3) | 5) + struct.pack("<f", weight)
        edges.append((encoded, len(records)))

    prefix = [(position, (position % 4 + 1) % 4) for position in range(inherited_sites)]
    add(0, 0, 1, prefix)
    if workload == "inheritance":
        parent = 1
        for leaf in range(leaves - 1):
            side = next_node
            next_node += 1
            add(parent, 0, side)
            names[side] = sample_name(sample_offset + leaf)
            child = next_node
            next_node += 1
            position = inherited_sites + leaf % (len(reference) - inherited_sites)
            old = genomes[parent].get(position, position % 4)
            changes = [(position, (old + 1) % 4)]
            if leaf % 5 == 0 and inherited_sites:
                # Explicit repeated positions plus recurrent states and reversions.
                final = (leaf // 5) % 4
                changes += [(0, (final + 1) % 4), (0, final)]
            add(parent, 1, child, changes)
            if leaf == leaves - 2:
                names[child] = sample_name(sample_offset + leaves - 1)
            else:
                parent = child
    elif workload == "fanout":
        for leaf in range(leaves):
            child = next_node
            next_node += 1
            position = inherited_sites + leaf % min(32, len(reference) - inherited_sites)
            allele = (position % 4 + 1 + (sample_offset + leaf) % 3) % 4
            add(1, leaf, child, [(position, allele)])
            names[child] = sample_name(sample_offset + leaf)
    elif workload == "repeated":
        ordinal_to_id = {0: 1}
        for ordinal, first, end, parent, clade in nodes(leaves, "balanced"):
            if ordinal:
                current = next_node
                next_node += 1
                ordinal_to_id[ordinal] = current
                add(ordinal_to_id[parent], clade, current)
            if end - first == 1:
                names[ordinal_to_id[ordinal]] = sample_name(sample_offset + first)
    else:
        partitions = (((0, 1), (2, 3)), ((0, 2), (1, 3)))
        for first in range(0, leaves, 4):
            leaf_ids = list(range(next_node, next_node + 4))
            next_node += 4
            for offset, leaf in enumerate(leaf_ids):
                names[leaf] = sample_name(sample_offset + first + offset)
            alternatives = (0, 1) if workload == "alternatives" or variant == 2 else (variant,)
            for alternative in alternatives:
                motif = next_node
                next_node += 1
                add(1, first // 4, motif)
                for clade, pair in enumerate(partitions[alternative]):
                    inner = next_node
                    next_node += 1
                    add(motif, clade, inner)
                    for slot, offset in enumerate(pair):
                        position = inherited_sites
                        allele = (position % 4 + 1 + (sample_offset + first + offset) % 3) % 4
                        add(inner, slot, leaf_ids[offset], [(position, allele)])
    for encoded, _ in reversed(edges):  # Decoder must not depend on source order.
        destination.write(message(1, encoded))
    for node, name in sorted(names.items(), reverse=True):
        destination.write(message(2, integer(1, identifier(node)) + text(2, name)))
    destination.write(text(3, "synthetic-reference"))
    destination.write(message(4, reference))
    distinct_states = {id(state): state for state in genomes.values()}
    return {"nodes_including_ua": len(genomes), "edges": len(edges),
            "mutations": sum(count for _, count in edges),
            "alleles": sum(count for _, count in edges), "samples": len(names),
            "source_genome_entries": sum(len(state) for state in genomes.values()),
            "distinct_source_genomes": len({tuple(sorted(state.items())) for state in distinct_states.values()})}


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
    parser.add_argument("--workload", choices=("terminal", "inheritance", "repeated", "alternatives", "overlap", "fanout"), default="terminal")
    parser.add_argument("--inherited-sites", type=int, default=256)
    parser.add_argument("--variant", type=int, choices=(0, 1, 2), default=0)
    parser.add_argument("--sample-offset", type=int, default=0)
    parser.add_argument("--source-id-seed", type=int,
                        help="permute nonterminal source IDs bijectively using this unsigned 32-bit seed")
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
    if args.workload != "terminal" and (args.format != "native" or args.shape != "balanced"):
        parser.error("nonterminal workloads require native format and the default shape")
    if args.workload in ("alternatives", "overlap") and args.leaves % 4:
        parser.error("quartet scenarios require a multiple of four leaves")
    if args.workload != "terminal" and (args.inherited_sites < 0 or args.inherited_sites >= args.reference_bases):
        parser.error("--inherited-sites must be in 0..reference-bases-1")
    if args.sample_offset < 0:
        parser.error("--sample-offset must be nonnegative")
    if args.source_id_seed is not None and (args.workload == "terminal" or not 0 <= args.source_id_seed <= 0xffffffff):
        parser.error("--source-id-seed requires a nonterminal workload and a value in 0..2**32-1")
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
            counts = None
            if args.workload != "terminal":
                counts = write_campaign_native(destination, args.leaves, args.workload, reference,
                                               args.inherited_sites, args.variant, args.sample_offset, args.source_id_seed)
            elif args.format == "native":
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
    if counts is not None:
        metadata.update(counts)
        metadata.update(schema="ogi-phylo-synthetic-workload-v2", workload=args.workload,
                        shape=("caterpillar" if args.workload == "inheritance" else
                               "balanced" if args.workload == "repeated" else "quartet_fanout"),
                        inherited_sites=args.inherited_sites, variant=args.variant,
                        sample_offset=args.sample_offset,
                        mutation_distribution=("inherited root prefix; cumulative lineage changes, repeated positions and reversions"
                            if args.workload == "inheritance" else
                            "inherited root prefix; unchanged branches" if args.workload == "repeated" else
                            "inherited root prefix; high-fanout clades and sparse terminal changes" if args.workload == "fanout" else
                            "inherited root prefix; quartet alternatives with consistent terminal genomes"))
        if args.source_id_seed is not None:
            metadata["source_id_seed"] = args.source_id_seed
        if args.workload == "fanout":
            metadata["shape"] = "star"
    with metadata_path.open("x") as destination:
        json.dump(metadata, destination, indent=2, sort_keys=True)
        destination.write("\n")
    print(json.dumps(metadata, sort_keys=True))


if __name__ == "__main__":
    main()
