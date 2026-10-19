#!/usr/bin/env python3
"""Independent bounded anchored-clade science and native proof artifacts.

Python graph reconstruction is deliberately bounded; full20B proofs use the
native independent verifier and its sparse source inventory, not this helper's
whole-source dictionaries. No production anchor/Fitch implementation is called.
"""
import csv
from itertools import product
from pathlib import Path
import struct

from generate_workloads import integer, message, varint
from scored_spr_evidence import fields, keyed_seed, draw

JOBS_FIELDS = ("id", "anchor", "generation", "status", "candidate_status", "original_score",
               "normalized_score", "candidate_score", "selected_score", "selected_candidate", "improved",
               "committed", "initial_state", "final_state", "attempted", "rejected", "accepted", "src", "dst")
MOVE_FIELDS = ("step", "src", "dst", "old_parent", "old_destination_parent", "new_parent", "bridge_child", "suppressed")
MAP_FIELDS = ("id", "generation", "source_nodes", "source_edges", "anchor", "parent", "edge", "begin", "end", "nodes", "edges")


def projection(reference):
    return tuple({65: 0, 67: 1, 71: 2, 84: 3}.get(c, 0) for c in reference.upper())


def read_anchor_map(path):
    data = Path(path).read_bytes()
    if len(data) < 96 or data[:8] != b"OGIAMAP1":
        raise ValueError("invalid anchor map magic/header")
    result = dict(zip(MAP_FIELDS, struct.unpack_from("<11Q", data, 8)))
    n, e = result["nodes"], result["edges"]
    if n < 2 or e + 1 != n or len(data) != 96 + 8 * (n + e):
        raise ValueError("anchor map dimensions/span differ")
    values = struct.unpack_from(f"<{n + e}Q", data, 96)
    result["node_map"], result["edge_map"] = values[:n], values[n:]
    if len(set(result["node_map"])) != n or len(set(result["edge_map"])) != e:
        raise ValueError("anchor map is not injective")
    return result


def read_jobs(path):
    with Path(path).open() as stream:
        reader = csv.DictReader(stream, delimiter="\t")
        if tuple(reader.fieldnames or ()) != JOBS_FIELDS:
            raise ValueError("unknown anchored jobs ledger header")
        rows = list(reader)
    if any(None in row or any(value is None for value in row.values()) for row in rows):
        raise ValueError("ragged anchored jobs ledger")
    result = [{k: v if k in ("status", "candidate_status") else int(v) for k, v in row.items()} for row in rows]
    ids = [row["id"] for row in result]
    if ids != sorted(set(ids)):
        raise ValueError("anchored jobs IDs are not unique and ordered")
    return result


def parse_tree(path, root_state=None, max_nodes=50000):
    nodes, edges, reference_id, reference = {}, [], b"", b""
    for field, value in fields(Path(path).read_bytes()):
        if field == 1:
            edge = {"mutations": [], "weight": struct.pack("<f", 1.0)}
            for key, item in fields(value):
                if key == 5:
                    mutation = dict(fields(item))
                    packed = mutation.get(3, b"")
                    if not isinstance(packed, bytes) or any(a > 3 for a in packed):
                        raise ValueError("invalid concrete native allele")
                    edge["mutations"].append((mutation.get(1, 0), mutation.get(2, 0), tuple(packed), mutation.get(5, b"")))
                elif key == 6:
                    edge["weight"] = item
                else:
                    edge[key] = item
            edges.append(edge)
        elif field == 2:
            node = dict(fields(value))
            ident = node.get(1, 0)
            if ident in nodes:
                raise ValueError("duplicate native node")
            nodes[ident] = node.get(2)
            if len(nodes) > max_nodes:
                raise ValueError("bounded Python anchored oracle node cap exceeded")
        elif field == 3:
            reference_id = value
        elif field == 4:
            reference = value
    if not nodes or len(edges) + 1 != len(nodes):
        raise ValueError("anchored proof is not a complete tree")
    runtime_nodes = sorted(nodes)
    runtime = {node: i for i, node in enumerate(runtime_nodes)}
    incoming, outgoing = {n: [] for n in nodes}, {n: [] for n in nodes}
    for i, edge in enumerate(edges):
        parent, child = edge.get(2, 0), edge.get(4, 0)
        if parent not in nodes or child not in nodes:
            raise ValueError("missing native endpoint")
        edge[2], edge[4], edge[3] = parent, child, edge.get(3, 0)
        incoming[child].append(i)
        outgoing[parent].append(i)
    roots = [n for n in nodes if not incoming[n]]
    if len(roots) != 1 or any(len(incoming[n]) != 1 for n in nodes if incoming[n]):
        raise ValueError("native proof lacks a unique tree root")
    root = roots[0]
    for node in outgoing:
        outgoing[node].sort(key=lambda e: (edges[e][3], e))
    ref = projection(reference)
    initial = dict(root_state or {})
    if any(not 1 <= p <= len(ref) or not 0 <= b <= 3 or b == ref[p - 1] for p, b in initial.items()):
        raise ValueError("invalid external boundary genome")
    genomes, order = {root: initial}, [root]
    for node in order:
        for ei in outgoing[node]:
            edge = edges[ei]
            child = edge[4]
            if child in genomes:
                raise ValueError("native proof has a cycle or shared child")
            genome = dict(genomes[node])
            for p, _, alleles, _ in edge["mutations"]:
                if not 1 <= p <= len(ref):
                    raise ValueError("native mutation outside reference")
                b = alleles[0] if alleles else 0
                if b == ref[p - 1]:
                    genome.pop(p, None)
                else:
                    genome[p] = b
            genomes[child] = genome
            order.append(child)
    if len(order) != len(nodes):
        raise ValueError("native proof has unreachable nodes")
    return dict(nodes=nodes, edges=edges, incoming=incoming, outgoing=outgoing, root=root,
                order=order, genomes=genomes, reference=reference, reference_id=reference_id,
                runtime_nodes=runtime_nodes, runtime=runtime, projection=ref)


def descendants(tree, node):
    result, stack = [], [node]
    while stack:
        current = stack.pop()
        result.append(current)
        stack.extend(tree["edges"][e][4] for e in reversed(tree["outgoing"][current]))
    return result


def base(tree, node, p):
    return tree["genomes"][node].get(p, tree["projection"][p - 1])


def score(tree):
    answer = 0
    for edge in tree["edges"]:
        a, b = tree["genomes"][edge[2]], tree["genomes"][edge[4]]
        answer += sum(a.get(p, tree["projection"][p - 1]) != b.get(p, tree["projection"][p - 1]) for p in a.keys() | b.keys())
    return answer


def exact_extraction(source, fragment, mapping):
    n, e = len(source["nodes"]), len(source["edges"])
    if mapping["source_nodes"] != n or mapping["source_edges"] != e:
        raise ValueError("anchor source dimensions differ")
    anchor = source["runtime_nodes"][mapping["anchor"]]
    if anchor == source["root"] or len(source["incoming"][anchor]) != 1:
        raise ValueError("anchor is not an attached complete clade")
    incoming = source["incoming"][anchor][0]
    parent = source["edges"][incoming][2]
    included = descendants(source, anchor)
    preorder = descendants(source, source["root"])
    begin = preorder.index(anchor)
    expected_nodes = tuple(source["runtime"][v] for v in [parent, *included])
    expected_edges = tuple(source["incoming"][v][0] for v in included)
    if (mapping["parent"] != source["runtime"][parent] or mapping["edge"] != incoming
            or mapping["begin"] != begin or mapping["end"] != begin + len(included)
            or mapping["node_map"] != expected_nodes or mapping["edge_map"] != expected_edges):
        raise ValueError("anchor attachment/DFS/source maps differ")
    if fragment["runtime_nodes"] != list(range(len(included) + 1)) or fragment["root"] != 0:
        raise ValueError("fragment lacks dense synthetic UA0")
    if fragment["reference"] != source["reference"] or fragment["reference_id"] != source["reference_id"]:
        raise ValueError("fragment reference differs")
    local = {old: i + 1 for i, old in enumerate(included)}
    local[parent] = 0
    for node, old in enumerate([parent, *included]):
        if fragment["genomes"][node] != source["genomes"][old]:
            raise ValueError("fragment source genome differs")
        if node and fragment["nodes"][node] != source["nodes"][old]:
            raise ValueError("fragment source sample differs")
    if len(fragment["edges"]) != len(included):
        raise ValueError("fragment edge count differs")
    for i, old_edge in enumerate(expected_edges):
        old, edge = source["edges"][old_edge], fragment["edges"][i]
        if ((edge[2], edge[4], edge[3]) != (local[old[2]], i + 1, 0 if not i else old[3])
                or edge["weight"] != old["weight"] or edge["mutations"] != old["mutations"]):
            raise ValueError("fragment source edge payload differs")
    return parent, included


def sankoff(source, candidate, exhaustive=False):
    if (source["nodes"] != candidate["nodes"] or source["root"] != candidate["root"]
            or source["reference"] != candidate["reference"] or source["reference_id"] != candidate["reference_id"]):
        raise ValueError("anchored Fitch identity/reference differs")
    for a, b in zip(source["edges"], candidate["edges"]):
        if (a[2], a[4], a[3], a["weight"]) != (b[2], b[4], b[3], b["weight"]):
            raise ValueError("anchored Fitch topology/weight differs")
    if len(source["edges"]) != len(candidate["edges"]):
        raise ValueError("anchored Fitch dimensions differ")
    n = len(source["nodes"])
    expected = {node: {} for node in source["nodes"]}
    sites = sorted(set().union(*(g.keys() for g in source["genomes"].values())))
    root, total, ua = source["root"], 0, 0
    internals = [node for node in source["order"] if node != root and source["outgoing"][node]]
    if exhaustive and len(internals) > 8:
        raise ValueError("tiny exhaustive oracle internal-node cap exceeded")
    for p in sites:
        costs, masks = {}, {}
        for node in reversed(source["order"]):
            if not source["outgoing"][node]:
                costs[node] = [0 if b == base(source, node, p) else 10**12 for b in range(4)]
            else:
                costs[node] = [sum(min(costs[source["edges"][e][4]][d] + (b != d) for d in range(4))
                                   for e in source["outgoing"][node]) for b in range(4)]
            masks[node] = {b for b in range(4) if costs[node][b] == min(costs[node])}
        boundary = base(source, root, p)
        optimum = costs[root][boundary]
        chosen = {root: boundary}
        for node in source["order"]:
            if node == root:
                continue
            parent = source["edges"][source["incoming"][node][0]][2]
            chosen[node] = chosen[parent] if chosen[parent] in masks[node] else min(masks[node])
        if exhaustive:
            best = 10**12
            for combination in product(range(4), repeat=len(internals)):
                assignment = dict(zip(internals, combination))
                assignment[root] = boundary
                assignment.update((v, base(source, v, p)) for v in source["nodes"] if not source["outgoing"][v])
                best = min(best, sum(assignment[e[2]] != assignment[e[4]] for e in source["edges"]))
            if best != optimum:
                raise ValueError("independent exhaustive/Sankoff anchored optima disagree")
        if sum(chosen[e[2]] != chosen[e[4]] for e in source["edges"]) != optimum:
            raise ValueError("canonical anchored assignment is not optimal")
        total += optimum
        for node, state in chosen.items():
            if state != source["projection"][p - 1]:
                expected[node][p] = state
        ua += sum(chosen[e[2]] != chosen[e[4]] for e in source["edges"] if e[2] == root)
    if expected != candidate["genomes"]:
        raise ValueError("anchored deterministic ancestral/leaf state differs")
    for edge in candidate["edges"]:
        positions = sorted(expected[edge[2]].keys() | expected[edge[4]].keys())
        mutations = [(p, expected[edge[2]].get(p, source["projection"][p - 1]),
                      (expected[edge[4]].get(p, source["projection"][p - 1]),), b"")
                     for p in positions if expected[edge[2]].get(p, source["projection"][p - 1]) != expected[edge[4]].get(p, source["projection"][p - 1])]
        if edge["mutations"] != mutations:
            raise ValueError("anchored canonical mutation stream differs")
    return {"score": total, "ua_score": ua, "active_sites": len(sites), "nodes": n}


def replay_snapshot(source, snapshot, log_path):
    with Path(log_path).open() as stream:
        reader = csv.DictReader(stream, delimiter="\t")
        if tuple(reader.fieldnames or ()) != MOVE_FIELDS:
            raise ValueError("unknown anchored SPR log header")
        rows = [{k: int(v) for k, v in row.items()} for row in reader]
    if len(rows) != 1 or rows[0]["step"] != 1:
        raise ValueError("anchored SPR needs exactly one accepted move")
    move = rows[0]
    n = len(source["nodes"])
    if source["runtime_nodes"] != list(range(n)) or move["new_parent"] != n:
        raise ValueError("SPR working IDs differ")
    parents = {node: None if node == source["root"] else source["edges"][source["incoming"][node][0]][2] for node in source["nodes"]}
    src, dst = move["src"], move["dst"]
    if reject_pair(source, src, dst):
        raise ValueError("accepted anchored SPR is illegal")
    parent, dp = parents[src], parents[dst]
    if move["old_parent"] != parent or move["old_destination_parent"] != dp:
        raise ValueError("SPR old attachment differs")
    suppressed = len(source["outgoing"][parent]) == 2
    active = set(source["nodes"])
    genomes = {node: dict(g) for node, g in source["genomes"].items()}
    if bool(move["suppressed"]) != suppressed:
        raise ValueError("SPR suppression differs")
    if suppressed:
        sibling = next(source["edges"][e][4] for e in source["outgoing"][parent] if source["edges"][e][4] != src)
        if move["bridge_child"] != sibling:
            raise ValueError("SPR bridge child differs")
        parents[sibling] = parents[parent]
        active.remove(parent)
    active.add(n)
    genomes[n], parents[n] = dict(genomes[dp]), dp
    parents[src] = parents[dst] = n
    ordered = sorted(active)
    remap = {node: i for i, node in enumerate(ordered)}
    if snapshot["runtime_nodes"] != list(range(len(ordered))):
        raise ValueError("SPR snapshot dense IDs differ")
    actual = {(e[2], e[4]) for e in snapshot["edges"]}
    expected = {(remap[parents[node]], remap[node]) for node in ordered if parents[node] is not None}
    if (actual != expected or snapshot["reference"] != source["reference"]
            or snapshot["reference_id"] != source["reference_id"]):
        raise ValueError("parent-only SPR replay topology differs")
    for old in ordered:
        if snapshot["genomes"][remap[old]] != genomes[old] or snapshot["nodes"][remap[old]] != (source["nodes"][old] if old < n else None):
            raise ValueError("SPR replay genome/sample differs")
        local = remap[old]
        if old != source["root"]:
            edge = snapshot["edges"][snapshot["incoming"][local][0]]
            created = old in (n, src, dst) or (suppressed and old == move["bridge_child"])
            weight = struct.pack("<f", 1.0) if created else source["edges"][source["incoming"][old][0]]["weight"]
            if edge["weight"] != weight:
                raise ValueError("SPR replay edge weight differs")
        if [snapshot["edges"][e][3] for e in snapshot["outgoing"][local]] != list(range(len(snapshot["outgoing"][local]))):
            raise ValueError("SPR replay dense clade indices differ")
    for edge in snapshot["edges"]:
        a, b = snapshot["genomes"][edge[2]], snapshot["genomes"][edge[4]]
        expected_mutations = [(p, a.get(p, snapshot["projection"][p - 1]),
                               (b.get(p, snapshot["projection"][p - 1]),), b"")
                              for p in sorted(a.keys() | b.keys())
                              if a.get(p, snapshot["projection"][p - 1]) != b.get(p, snapshot["projection"][p - 1])]
        if edge["mutations"] != expected_mutations:
            raise ValueError("SPR replay canonical endpoint mutations differ")
    return move


def reject_pair(tree, src, dst):
    root, nodes = tree["root"], tree["nodes"]
    if src not in nodes or dst not in nodes or src == root or dst == root or src == dst:
        return True
    parent = tree["edges"][tree["incoming"][src][0]][2]
    if parent == root:
        return True
    dp = tree["edges"][tree["incoming"][dst][0]][2]
    if len(tree["outgoing"][parent]) == 2 and (dst == parent or dp == parent):
        return True
    node = dst
    while node != root:
        if node == src:
            return True
        node = tree["edges"][tree["incoming"][node][0]][2]
    return False


def verify_job(row, fragment, normalized, candidate=None, seed=1979, max_attempts=64):
    if row["status"] != "succeeded" or row["candidate_status"] not in ("scored", "exhausted"):
        raise ValueError("anchored job is not successful")
    old, normal = score(fragment), score(normalized)
    if (row["original_score"], row["normalized_score"]) != (old, normal) or normal > old:
        raise ValueError("anchored source/normalized score differs")
    state = keyed_seed(seed, row["id"])
    if row["initial_state"] != state:
        raise ValueError("anchored keyed seed differs")
    accepted = None
    n = len(normalized["nodes"])
    for attempt in range(1, max_attempts + 1):
        state, a = draw(state)
        state, b = draw(state)
        src, dst = a % n, b % n
        if not reject_pair(normalized, src, dst):
            accepted = (src, dst)
            break
    if (row["attempted"] != attempt or row["rejected"] != attempt - bool(accepted)
            or row["accepted"] != bool(accepted) or row["final_state"] != state):
        raise ValueError("anchored complete proposal RNG/rejection replay differs")
    if accepted is None:
        if row["candidate_status"] != "exhausted" or candidate is not None:
            raise ValueError("anchored exhaustion differs")
        selected, use_candidate = normal, False
    else:
        if row["candidate_status"] != "scored" or candidate is None or accepted != (row["src"], row["dst"]):
            raise ValueError("anchored accepted move differs")
        candidate_score = score(candidate)
        if row["candidate_score"] != candidate_score:
            raise ValueError("anchored candidate score differs")
        use_candidate = candidate_score < normal
        selected = candidate_score if use_candidate else normal
    if (row["selected_score"] != selected or row["selected_candidate"] != use_candidate
            or row["improved"] != (selected < old) or row["committed"] != row["improved"]):
        raise ValueError("anchored strict selection/publication differs")
    return candidate if use_candidate else normalized


def encode_tree(tree, path):
    result = bytearray()
    for i, edge in enumerate(tree["edges"]):
        record = integer(1, i) + integer(2, edge[2]) + integer(3, edge[3]) + integer(4, edge[4])
        for p, parent, alleles, chrom in edge["mutations"]:
            mutation = integer(1, p) + integer(2, parent) + message(3, b"".join(varint(a) for a in alleles))
            if chrom:
                mutation += message(5, chrom)
            record += message(5, mutation)
        record += b"\x35" + edge["weight"]
        result += message(1, record)
    for node, sample in sorted(tree["nodes"].items()):
        record = integer(1, node)
        if sample is not None:
            record += message(2, sample)
        result += message(2, record)
    result += message(3, tree["reference_id"]) + message(4, tree["reference"])
    Path(path).write_bytes(result)


def full_variant(source, source_anchor_runtime, replacement, destination):
    """Build source[anchor:=replacement] independently, with exterior fixed."""
    anchor = source["runtime_nodes"][source_anchor_runtime]
    if anchor == source["root"]:
        raise ValueError("cannot replace UA")
    removed = set(descendants(source, anchor))
    attachment = source["edges"][source["incoming"][anchor][0]]
    parent = attachment[2]
    if replacement["genomes"][replacement["root"]] != source["genomes"][parent]:
        raise ValueError("replacement boundary differs from source parent")
    selected_leaves = {(replacement["nodes"][n], tuple(sorted(replacement["genomes"][n].items())))
                       for n in replacement["nodes"] if not replacement["outgoing"][n]}
    original_leaves = {(source["nodes"][n], tuple(sorted(source["genomes"][n].items())))
                       for n in removed if not source["outgoing"][n]}
    if selected_leaves != original_leaves:
        raise ValueError("replacement exact sample subset/genomes differ")
    nodes = {n: sample for n, sample in source["nodes"].items() if n not in removed}
    genomes = {n: dict(g) for n, g in source["genomes"].items() if n not in removed}
    remap = {replacement["root"]: parent}
    next_id = max(source["nodes"]) + 1
    for node in replacement["runtime_nodes"]:
        if node != replacement["root"]:
            remap[node] = next_id
            nodes[next_id], genomes[next_id] = replacement["nodes"][node], dict(replacement["genomes"][node])
            next_id += 1
    edges = [dict(edge) for edge in source["edges"] if edge[2] not in removed and edge[4] not in removed]
    for edge in replacement["edges"]:
        new = dict(edge)
        new[2], new[4] = remap[edge[2]], remap[edge[4]]
        if edge[2] == replacement["root"]:
            new[3] = attachment[3]
        edges.append(new)
    result = dict(nodes=nodes, edges=edges, genomes=genomes, reference=source["reference"],
                  reference_id=source["reference_id"], projection=source["projection"], root=source["root"])
    encode_tree(result, destination)
    checked = parse_tree(destination)
    if checked["genomes"] != genomes:
        raise ValueError("independent full-variant rehydration changed endpoint genomes")
    exterior = score(source) - sum(sum(base(source, e[2], p) != base(source, e[4], p)
                                    for p in source["genomes"][e[2]].keys() | source["genomes"][e[4]].keys())
                                   for e in source["edges"] if e[4] in removed)
    if score(checked) != exterior + score(replacement):
        raise ValueError("whole-tree fixed-exterior/local score decomposition differs")
    return checked


def prove_bounded_exports(source_path, prefix, seed=1979, max_attempts=64, generation=1, exhaustive=False, variant_directory=None):
    source = parse_tree(source_path)
    proofs, variants = [], []
    for row in read_jobs(Path(f"{prefix}.jobs.tsv")):
        cp = f"{prefix}.job-{row['id']}"
        mapping = read_anchor_map(cp + ".anchor.map")
        if (mapping["id"], mapping["generation"], mapping["anchor"]) != (row["id"], generation, row["anchor"]) or row["generation"] != generation:
            raise ValueError("job/anchor provenance binding differs")
        parent = source["runtime_nodes"][mapping["parent"]]
        boundary = source["genomes"][parent]
        fragment = parse_tree(cp + ".fragment.pb", boundary)
        exact_extraction(source, fragment, mapping)
        normalized = parse_tree(cp + ".normalized.pb", boundary)
        normal = sankoff(fragment, normalized, exhaustive)
        candidate, candidate_proof = None, None
        if row["candidate_status"] == "scored":
            snapshot = parse_tree(cp + ".snapshot.pb", boundary)
            replay_snapshot(normalized, snapshot, cp + ".spr.tsv")
            candidate = parse_tree(cp + ".fitch.pb", boundary)
            candidate_proof = sankoff(snapshot, candidate, exhaustive)
        else:
            if any(Path(cp + suffix).exists() for suffix in (".snapshot.pb", ".spr.tsv", ".fitch.pb")):
                raise ValueError("exhausted job exported a candidate")
        selected = verify_job(row, fragment, normalized, candidate, seed, max_attempts)
        if row["improved"] and variant_directory is not None:
            path = Path(variant_directory) / f"variant-{row['id']}.pb"
            full_variant(source, row["anchor"], selected, path)
            variants.append(path)
        proofs.append({"id": row["id"], "anchor": row["anchor"], "normalization": normal,
                       "candidate": candidate_proof, "selected_score": row["selected_score"], "improved": row["improved"]})
    return proofs, variants
