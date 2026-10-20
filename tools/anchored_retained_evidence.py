#!/usr/bin/env python3
"""Independent bounded clade science over compact whole-source topology.

Only source topology is global (packed integer arrays). Names, edge payloads
and sparse genomes are reconstructed for the selected clades and their root
ancestry, never for every source node and never as a node-by-reference matrix.
"""
from array import array
from bisect import bisect_left
import csv
from pathlib import Path
import struct

from anchor_evidence import parse_tree, read_anchor_map, sankoff
import benchmark_retained_spr as retained
from benchmark_working_fitch import check_fitch_output, parse_sparse_tree
from scored_spr_evidence import fields

NONE = (1 << 64) - 1


def source_clades(path, roots, max_nodes=1000000, max_local_nodes=4096):
    """Read actual protobuf bytes, retaining only compact whole-source topology."""
    data = Path(path).read_bytes()
    ids, parent_ids, child_ids, clades = (array("Q") for _ in range(4))
    reference = reference_id = b""
    for field, value in fields(data):
        if field == 1:
            edge = {key: item for key, item in fields(value) if key != 5}
            parent_ids.append(edge.get(2, 0)); child_ids.append(edge.get(4, 0)); clades.append(edge.get(3, 0))
        elif field == 2:
            ids.append(dict(fields(value)).get(1, 0))
            if len(ids) > max_nodes:
                raise ValueError("source topology exceeds frozen global node cap")
        elif field == 3:
            reference_id = value
        elif field == 4:
            reference = value
    ids = array("Q", sorted(ids)); n, e = len(ids), len(parent_ids)
    if not n or e + 1 != n or any(a == b for a, b in zip(ids, ids[1:])):
        raise ValueError("source is not a unique-node complete tree")
    dense = all(index == ident for index, ident in enumerate(ids))

    def runtime(ident):
        result = ident if dense else bisect_left(ids, ident)
        if result >= n or ids[result] != ident:
            raise ValueError("source native edge has missing endpoint")
        return result

    parents, incoming, degree = array("Q", [NONE]) * n, array("Q", [NONE]) * n, array("Q", [0]) * n
    for edge in range(e):
        parent, child = runtime(parent_ids[edge]), runtime(child_ids[edge])
        parent_ids[edge], child_ids[edge] = parent, child
        if incoming[child] != NONE:
            raise ValueError("source is not singly parented")
        parents[child], incoming[child] = parent, edge; degree[parent] += 1
    global_roots = [node for node in range(n) if parents[node] == NONE]
    if len(global_roots) != 1:
        raise ValueError("source lacks unique UA")
    root = global_roots[0]
    offsets = array("Q", [0]) * (n + 1)
    for node in range(n):
        offsets[node + 1] = offsets[node] + degree[node]
    positions = array("Q", offsets[:-1]); outgoing = array("Q", [0]) * e
    for edge, parent in enumerate(parent_ids):
        outgoing[positions[parent]] = edge; positions[parent] += 1
    for node in range(n):
        begin, end = offsets[node], offsets[node + 1]
        if end - begin > 1:
            outgoing[begin:end] = array("Q", sorted(outgoing[begin:end], key=lambda edge: (clades[edge], edge)))
    del positions, degree
    rank, endrank = array("Q", [NONE]) * n, array("Q", [0]) * n
    stack, preorder = [(root, False)], array("Q")
    while stack:
        node, leaving = stack.pop()
        if leaving:
            endrank[node] = len(preorder); continue
        if rank[node] != NONE:
            raise ValueError("source contains a cycle or repeated node")
        rank[node] = len(preorder); preorder.append(node); stack.append((node, True))
        stack.extend((child_ids[outgoing[index]], False)
                     for index in range(offsets[node + 1] - 1, offsets[node] - 1, -1))
    if len(preorder) != n:
        raise ValueError("source is disconnected")
    selected, included = set(), {}
    for anchor in roots:
        if not 0 <= anchor < n or anchor == root:
            raise ValueError("requested anchor is not attached to source")
        local = list(preorder[rank[anchor]:endrank[anchor]])
        if len(local) + 1 > max_local_nodes:
            raise ValueError("source clade exceeds frozen local node cap")
        included[anchor] = local; selected.update(local)
        node = parents[anchor]
        while node != NONE:
            selected.add(node); node = parents[node]
    needed_edges = {incoming[node] for node in selected if incoming[node] != NONE}
    names, payloads = {}, {}; edge_index = 0
    for field, value in fields(data):
        if field == 2:
            node = dict(fields(value)); current = runtime(node.get(1, 0))
            if current in selected:
                names[current] = node.get(2)
        elif field == 1:
            if edge_index in needed_edges:
                edge = {"mutations": []}
                for key, item in fields(value):
                    if key == 5:
                        mutation = dict(fields(item)); alleles = mutation.get(3, b"")
                        if not isinstance(alleles, bytes) or any(base > 3 for base in alleles):
                            raise ValueError("source has nonconcrete allele")
                        edge["mutations"].append((mutation.get(1, 0), mutation.get(2, 0), tuple(alleles), mutation.get(5, b"")))
                    else:
                        edge[key] = item
                edge[2], edge[4] = parent_ids[edge_index], child_ids[edge_index]
                edge[3] = edge.get(3, 0); edge[6] = edge.get(6, struct.pack("<f", 0.0))
                payloads[edge_index] = edge
            edge_index += 1
    refs = tuple({65: 0, 67: 1, 71: 2, 84: 3}.get(base, 0) for base in reference.upper())
    genomes = {root: {}}
    for node in preorder:
        if node not in selected or node == root:
            continue
        genome = genomes[parents[node]].copy()
        for position, before, alleles, _ in payloads[incoming[node]]["mutations"]:
            if not 1 <= position <= len(refs) or before != genome.get(position, refs[position - 1]):
                raise ValueError("source mutation parent state/coordinate differs")
            base = alleles[0] if alleles else 0
            if base == refs[position - 1]:
                genome.pop(position, None)
            else:
                genome[position] = base
        genomes[node] = genome
    result = {}
    for anchor, nodes in included.items():
        parent = parents[anchor]; mapping = [parent, *nodes]
        result[anchor] = {"nodes": n, "edges": e, "leaves": sum(offsets[node] == offsets[node + 1] for node in range(n)),
            "anchor": anchor, "parent": parent, "edge": incoming[anchor],
            "begin": rank[anchor], "end": endrank[anchor], "node_map": tuple(mapping),
            "edge_map": tuple(incoming[node] for node in nodes), "names": {node: names[node] for node in mapping},
            "genomes": {node: genomes[node] for node in mapping}, "payloads": {incoming[node]: payloads[incoming[node]] for node in nodes},
            "reference": reference, "reference_id": reference_id, "boundary": genomes[parent]}
    return result


def boundary_rows(path):
    with Path(path).open() as stream:
        reader = csv.DictReader(stream, delimiter="\t")
        if tuple(reader.fieldnames or ()) != ("position", "base"):
            raise ValueError("unknown boundary seed grammar")
        rows = list(reader)
    if any(set(row) != {"position", "base"} or None in row.values() for row in rows):
        raise ValueError("ragged boundary seed")
    entries = [(int(row["position"]), int(row["base"])) for row in rows]
    if any(a[0] >= b[0] for a, b in zip(entries, entries[1:])) or any(p <= 0 or not 0 <= b <= 3 for p, b in entries):
        raise ValueError("boundary seed is not a canonical sparse genome")
    return dict(entries)


def check_initial(source, path, mapping, boundary, logical, generation):
    if boundary != source["boundary"]:
        raise ValueError("exported fixed boundary differs from actual source-parent genome")
    expected = {"id": logical, "generation": generation, "source_nodes": source["nodes"],
        "source_edges": source["edges"], **{field: source[field] for field in ("anchor", "parent", "edge", "begin", "end", "node_map", "edge_map")},
        "nodes": len(source["node_map"]), "edges": len(source["edge_map"])}
    if mapping != expected:
        raise ValueError("complete source clade/attachment/provenance differs")
    actual = parse_sparse_tree(path, boundary); local = {node: index for index, node in enumerate(source["node_map"])}
    if (actual["root"], actual["reference"], actual["reference_id"]) != (0, source["reference"], source["reference_id"]):
        raise ValueError("initial fragment UA/reference differs")
    expected_names = {index: source["names"][node] if index else None for index, node in enumerate(source["node_map"])}
    expected_genomes = {index: source["genomes"][node] for index, node in enumerate(source["node_map"])}
    if actual["nodes"] != expected_names or actual["genomes"] != expected_genomes:
        raise ValueError("initial fragment payload/genome differs from source closure")
    for index, old in enumerate(source["edge_map"]):
        edge, original = actual["edges"][index], source["payloads"][old]
        if ((edge.get(1, 0), edge[2], edge[4], edge.get(3, 0), edge.get(6, struct.pack("<f", 0.0))) !=
                (index, local[original[2]], local[original[4]], 0 if not index else original[3], original[6])
                or edge["mutations"] != original["mutations"]):
            raise ValueError("initial clade edge IDs/order/clades/weights/mutations differ")
    leaves = [node for node in actual["nodes"] if not actual["outgoing"][node]]
    sites = set(boundary)
    for node in leaves:
        sites.update(actual["genomes"][node])
    return {"leaves": len(leaves), "active_sites": len(sites),
        "sparse_entries": sum(len(actual["genomes"][node]) for node in leaves),
        "nonempty_leaf_genomes": sum(bool(actual["genomes"][node]) for node in leaves)}


def chosen_assignment(working, assigned, boundary, score, ua_score, tiny=False):
    basic = check_fitch_output(working, assigned, score, ua_score, root_state=boundary)
    source = parse_tree(working, root_state=boundary, max_nodes=4096)
    candidate = parse_tree(assigned, root_state=boundary, max_nodes=4096)
    proof = sankoff(source, candidate, exhaustive=tiny)
    if (proof["score"], proof["ua_score"]) != (score, ua_score):
        raise ValueError("chosen compact publication differs from independent fixed-boundary optimum")
    return {**basic, "optimum": proof, "status": "independent_bounded_sparse_sankoff_and_all_chosen_states"}


def check_compact_final_working(state, path, boundary):
    """Prove the documented dense serialization of the stable retained owner.

    Compact graph publication retains stable working IDs as source_id fields,
    while native protobuf serialization deliberately emits dense graph IDs.
    Nodes rank by active stable ID; edges rank by that parent order and each
    parent's exact retained sibling order. Neither archival field is serialized.
    """
    actual = parse_sparse_tree(path, boundary); original = state["tree"]
    ordered = sorted(state["active"]); remap = {node: index for index, node in enumerate(ordered)}
    if (actual["root"], actual["reference"], actual["reference_id"]) != (remap[original["root"]], original["reference"], original["reference_id"]):
        raise ValueError("compact chosen working root/reference differs")
    if actual["nodes"] != {remap[node]: state["nodes"][node] for node in ordered}:
        raise ValueError("compact chosen working active-ID rank/sample payload differs")
    if actual["genomes"] != {remap[node]: state["genomes"][node] for node in ordered}:
        raise ValueError("compact chosen working inherited genomes differ")
    expected = []
    for parent in ordered:
        for clade, edge_id in enumerate(state["children"][parent]):
            before, after, weight = state["edges"][edge_id]
            expected.append((len(expected), remap[before], remap[after], clade, weight))
    observed = [(edge.get(1, 0), edge[2], edge[4], edge.get(3, 0), edge.get(6, struct.pack("<f", 0.0))) for edge in actual["edges"]]
    if observed != expected:
        raise ValueError("compact chosen working dense IDs/exact ordered edges/clades/weight bits differ")
    for edge in actual["edges"]:
        before, after = actual["genomes"][edge[2]], actual["genomes"][edge[4]]
        expected_mutations = [(position, before.get(position, actual["refs"][position - 1]),
            (after.get(position, actual["refs"][position - 1]),), b"") for position in sorted(before.keys() | after.keys())
            if before.get(position, actual["refs"][position - 1]) != after.get(position, actual["refs"][position - 1])]
        if edge["mutations"] != expected_mutations:
            raise ValueError("compact chosen working mutations differ from canonical endpoint changes")
