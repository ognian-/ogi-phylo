#!/usr/bin/env python3
"""Generate a bounded exact-order fixture with reused internal keys.

Every internal binary clade has two C/G genome alternatives and one repeated
partition. Leaves share the A reference state but have distinct binary names.
The two internal genomes share a long C prefix and differ at its last site.
Seeds change only source IDs, clade numbers and wire order, not scientific data.
Output and metadata are exclusive; previous campaign inputs are never touched.
"""

import argparse
import hashlib
import json
from pathlib import Path
import random
import struct
import sys

from generate_workloads import integer, message, varint


def sample_names(leaves, prefix_bytes):
    prefix = b"snapshot-keys-" + b"x" * prefix_bytes
    special = (b"a", b"aa", b"a\0b", b"A", b"\0", b"z", "é".encode("utf-8"))
    return [prefix + (special[i] if i < len(special) else f"leaf-{i:08d}".encode("ascii"))
            for i in range(leaves)]


def tied_fixture(leaves=256, inherited_sites=128, prefix_bytes=192, seed=1979):
    if not 2 <= leaves <= 1024 or leaves & (leaves - 1):
        raise ValueError("leaves must be a power of two in 2..1024")
    if not 1 <= inherited_sites <= 1024 or not 0 <= prefix_bytes <= 4096:
        raise ValueError("inherited sites or name prefix exceeds the bounded fixture limits")
    if not 0 <= seed < 1 << 32:
        raise ValueError("seed must fit an unsigned 32-bit integer")
    rng = random.Random(seed)
    names = sample_names(leaves, prefix_bytes)
    # Logical nodes carry one of three explicit states: reference=0, C=1, G=2.
    states, leaf_records, edges = [0], [], []

    def subtree(first, end):
        if end - first == 1:
            node = len(states)
            states.append(0)
            leaf_records.append((node, names[first]))
            return [node]
        middle = (first + end) // 2
        children = subtree(first, middle), subtree(middle, end)
        alternatives = []
        for state in (1, 2):
            node = len(states)
            states.append(state)
            alternatives.append(node)
            clades = [0, 1]
            rng.shuffle(clades)
            for clade, group in zip(clades, children):
                edges.extend((node, child, clade) for child in group)
        return alternatives

    roots = subtree(0, leaves)
    edges.extend((0, child, 0) for child in roots)
    node_ids = rng.sample(range(100, 1 << 31), len(states))
    edge_ids = rng.sample(range(100, 1 << 31), len(edges))

    def base(state, position):
        return state if position == inherited_sites or not state else 1

    records, mutations = [], 0
    for identifier, (parent, child, clade) in zip(edge_ids, edges):
        encoded = integer(1, identifier) + integer(2, node_ids[parent])
        encoded += integer(3, clade) + integer(4, node_ids[child])
        for position in range(1, inherited_sites + 1):
            before, after = base(states[parent], position), base(states[child], position)
            if before == after:
                continue
            change = integer(1, position) + integer(2, before) + message(3, varint(after))
            encoded += message(5, change)
            mutations += 1
        encoded += varint((6 << 3) | 5) + struct.pack("<f", 1.0)
        records.append(message(1, encoded))
    records.extend(message(2, integer(1, node_ids[node]) + message(2, name)) for node, name in leaf_records)
    reference = b"A" * (inherited_sites + 16)
    records += [message(3, b"snapshot-key-reference"), message(4, reference)]
    rng.shuffle(records)
    payload = b"".join(records)
    assert len(states) == 3 * leaves - 1 and len(edges) == 6 * leaves - 6
    assert mutations == 2 * (leaves + 1) * inherited_sites + 2 * leaves - 4
    return payload, {
        "schema": "ogi-phylo-snapshot-key-workload-v1", "synthetic": True, "format": "native",
        "workload": "balanced-C-G-alternatives", "leaves": leaves, "nodes_including_ua": len(states),
        "edges": len(edges), "mutations": mutations, "samples": leaves, "inherited_sites": inherited_sites,
        "name_prefix_bytes": prefix_bytes, "seed": seed, "reference_bases": len(reference),
        "reference_sequence_sha256": hashlib.sha256(reference).hexdigest(),
        "distinct_source_genomes": 3, "internal_genome_keys": 2,
        "internal_references_per_genome": leaves - 1, "reused_partition_keys": leaves - 1,
        "internal_references_per_partition": 2, "encoded_tree_count_power_of_two": leaves - 1,
        "source_genome_entries": 2 * (leaves - 1) * inherited_sites,
        "mutation_distribution": "fixed endpoint states; C/G differ at last site; A-state shared leaves",
        "sample_policy": "distinct binary/UTF-8/NUL/proper-prefix names with a long common prefix",
        "seed_policy": "source IDs, clade labels and wire order only; no scientific changes",
        "input_bytes": len(payload), "input_sha256": hashlib.sha256(payload).hexdigest(),
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--metadata", type=Path)
    parser.add_argument("--leaves", type=int, default=256)
    parser.add_argument("--inherited-sites", type=int, default=128)
    parser.add_argument("--name-prefix-bytes", type=int, default=192)
    parser.add_argument("--seed", type=int, default=1979)
    args = parser.parse_args()
    metadata_path = args.metadata or Path(str(args.output) + ".json")
    try:
        for path in (args.output, metadata_path):
            if path.exists() or not path.parent.is_dir():
                raise ValueError(f"output already exists or parent is missing: {path}")
        if args.output.resolve() == metadata_path.resolve():
            raise ValueError("output and metadata must be distinct files")
        payload, metadata = tied_fixture(args.leaves, args.inherited_sites, args.name_prefix_bytes, args.seed)
        metadata["generator_command"] = [sys.executable, str(Path(__file__).resolve()), *sys.argv[1:]]
        metadata["generator_sources"] = {name: hashlib.sha256(Path(__file__).with_name(name).read_bytes()).hexdigest()
                                         for name in ("generate_snapshot_keys.py", "generate_workloads.py")}
        with args.output.open("xb") as destination:
            destination.write(payload)
        with metadata_path.open("x") as destination:
            json.dump(metadata, destination, indent=2, sort_keys=True)
            destination.write("\n")
        print(json.dumps(metadata, sort_keys=True))
        return 0
    except (OSError, ValueError) as failure:
        print(f"snapshot-key fixture failed: {failure}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
