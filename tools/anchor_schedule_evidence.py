#!/usr/bin/env python3
"""Freeze explicit clades using source topology only, before candidate work.

This parser skips mutation messages and never reconstructs source genomes.
The native source-bound proofs subsequently check every frozen attachment and
DFS interval; this planning inventory is not itself a genome/scoring oracle.
"""
import argparse
import json
from pathlib import Path

from benchmark_spr import identity
from scored_spr_evidence import fields

SCHEMA = "ogi-phylo-anchor-schedule-plan-v1"
TARGETS = (288, 480, 704, 960)
REPEATED_ROOTS = (2770, 4163, 6936, 8212)
METADATA_FIELDS = ("anchor", "parent", "edge", "begin", "end", "subtree_nodes", "leaves")


def signed_id(value):
    if not isinstance(value, int) or not 0 <= value < 1 << 64:
        raise ValueError("invalid native int64 source ID")
    return value if value < 1 << 63 else value - (1 << 64)


def structural_inventory(path):
    """O(N+E) topology, ordered exactly like native IDs and atlas adjacency."""
    source_ids, edges = set(), []
    for field, payload in fields(Path(path).read_bytes()):
        if field == 2:
            record = dict(fields(payload))
            node = signed_id(record.get(1, 0))
            if node in source_ids:
                raise ValueError("duplicate native source node ID")
            source_ids.add(node)
        elif field == 1:
            # Mutation payloads are skipped by the envelope parser, not decoded.
            record = {k: v for k, v in fields(payload) if k in (2, 3, 4)}
            edges.append((signed_id(record.get(2, 0)), signed_id(record.get(4, 0)), record.get(3, 0)))
    order = sorted(source_ids)
    runtime = {node: index for index, node in enumerate(order)}
    count = len(order)
    if not count or len(edges) + 1 != count:
        raise ValueError("schedule source is not a complete tree")
    children = [[] for _ in order]
    parents, incoming = [None] * count, [None] * count
    for index, (parent_id, child_id, clade) in enumerate(edges):
        if parent_id not in runtime or child_id not in runtime or not isinstance(clade, int):
            raise ValueError("invalid source endpoint or clade")
        parent, child = runtime[parent_id], runtime[child_id]
        if incoming[child] is not None:
            raise ValueError("schedule source has an alternative parent")
        parents[child], incoming[child] = parent, index
        children[parent].append((clade, index, child))
    roots = [node for node in range(count) if incoming[node] is None]
    if len(roots) != 1 or len(children[roots[0]]) != 1:
        raise ValueError("schedule source lacks a unique unary UA")
    for outgoing in children:
        outgoing.sort()
        if [item[0] for item in outgoing] != list(range(len(outgoing))):
            raise ValueError("source tree has invalid or alternative clades")
    root, preorder, pending = roots[0], [], [roots[0]]
    ranks = [None] * count
    while pending:
        node = pending.pop()
        if ranks[node] is not None:
            raise ValueError("schedule source has a cycle")
        ranks[node] = len(preorder)
        preorder.append(node)
        pending.extend(item[2] for item in reversed(children[node]))
    if len(preorder) != count:
        raise ValueError("schedule source has unreachable nodes")
    sizes, leaves = [1] * count, [0] * count
    for node in reversed(preorder):
        leaves[node] = sum(leaves[child] for _, _, child in children[node]) if children[node] else 1
        if parents[node] is not None:
            sizes[parents[node]] += sizes[node]
    metadata = [{"anchor": node, "source_id": order[node], "parent": parents[node], "edge": incoming[node],
                 "begin": ranks[node], "end": ranks[node] + sizes[node], "subtree_nodes": sizes[node],
                 "leaves": leaves[node]} for node in range(count) if node != root and children[node]]
    return {"nodes": count, "edges": len(edges), "leaves": leaves[root], "metadata": metadata}


def freeze_plan(path, generation=1, min_leaves=256, max_leaves=1024):
    if not 0 <= generation < 1 << 64 or not 1 <= min_leaves <= max_leaves:
        raise ValueError("invalid generation or clade bounds")
    source = identity(Path(path).resolve())
    inventory = structural_inventory(path)
    candidates = [row for row in inventory["metadata"] if min_leaves <= row["leaves"] <= max_leaves]
    selected = []
    for index in range(16):
        begin, end = index * inventory["nodes"] // 16, (index + 1) * inventory["nodes"] // 16
        target = TARGETS[index % 4]
        available = [row for row in candidates if all(row["end"] <= old["begin"] or old["end"] <= row["begin"] for old in selected)]
        within = [row for row in available if begin <= row["begin"] < end]
        if not available:
            raise ValueError("source lacks sixteen disjoint clades in the frozen bounds")
        pool = within or available
        def preference(row):
            leaf_distance, rank_distance = abs(row["leaves"] - target), abs(2 * row["begin"] - begin - end)
            return (leaf_distance, rank_distance, row["anchor"]) if within else (rank_distance, leaf_distance, row["anchor"])
        chosen = min(pool, key=preference)
        selected.append({**chosen, "wave": index // 4, "slot": index % 4, "band_begin": begin,
                         "band_end": end, "target_leaves": target, "within_band": bool(within)})
    if identity(Path(path).resolve()) != source:
        raise ValueError("source changed during topology planning")
    by_root = {row["anchor"]: row for row in inventory["metadata"]}
    return {"schema": SCHEMA, "input_identity": source, "generation": generation, "waves": 4, "width": 4,
            "min_leaves": min_leaves, "max_leaves": max_leaves,
            **{k: inventory[k] for k in ("nodes", "edges", "leaves")},
            "selection_policy": "sixteen equal preorder bands; cyclic leaf targets; nearest global nonoverlap fallback; topology only",
            "leaf_targets": list(TARGETS), "anchors": selected, "roots": [row["anchor"] for row in selected],
            "covered_leaves": sum(row["leaves"] for row in selected),
            "repeated_control_anchors": [by_root[node] for node in REPEATED_ROOTS if node in by_root]}


def validate_plan(plan, binding, generation=1):
    if (plan.get("schema") != SCHEMA or plan.get("input_identity") != binding["identity"]
            or plan.get("generation") != generation or plan.get("waves") != 4 or plan.get("width") != 4
            or any(plan.get(k) != binding[k] for k in ("nodes", "edges", "leaves"))):
        raise ValueError("schedule plan differs from the frozen source/generation")
    rows = plan.get("anchors", [])
    roots = [row["anchor"] for row in rows]
    if len(rows) != 16 or len(set(roots)) != 16 or roots != plan.get("roots"):
        raise ValueError("schedule does not contain sixteen distinct explicit roots")
    for index, row in enumerate(rows):
        if (row["wave"] != index // 4 or row["slot"] != index % 4
                or not 0 <= row["parent"] < binding["nodes"] or not 0 <= row["edge"] < binding["edges"]
                or not 0 <= row["begin"] < row["end"] <= binding["nodes"]
                or row["end"] - row["begin"] != row["subtree_nodes"]
                or not 256 <= row["leaves"] <= 1024
                or any(row["begin"] < old["end"] and old["begin"] < row["end"] for old in rows[:index])):
            raise ValueError("invalid, overlapping or misordered frozen clade metadata")
    if plan.get("covered_leaves") != sum(row["leaves"] for row in rows):
        raise ValueError("frozen coverage does not equal distinct disjoint clade leaves")
    return roots


def check_frozen_map(metadata, mapping, leaves):
    expected = {key: metadata[key] for key in ("anchor", "parent", "edge", "begin", "end")}
    expected.update(nodes=metadata["subtree_nodes"] + 1, edges=metadata["subtree_nodes"])
    if any(mapping[key] != value for key, value in expected.items()) or leaves != metadata["leaves"]:
        raise ValueError("native source-bound proof differs from frozen structural schedule metadata")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("command", choices=("plan",))
    parser.add_argument("input", type=Path)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--generation", type=int, default=1)
    args = parser.parse_args()
    if args.output.exists():
        raise ValueError("schedule destination exists; preserve the frozen plan")
    plan = freeze_plan(args.input, args.generation)
    with args.output.open("x") as stream:
        stream.write(json.dumps(plan, indent=2, sort_keys=True) + "\n")
    print(json.dumps({"roots": plan["roots"], "leaves": [row["leaves"] for row in plan["anchors"]],
                      "covered_leaves": plan["covered_leaves"], "within_bands": sum(row["within_band"] for row in plan["anchors"])}))


if __name__ == "__main__":
    main()
