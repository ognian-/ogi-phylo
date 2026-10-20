#!/usr/bin/env python3
"""Campaign28: finite retained-topology SPR trials, controls and publications.

Tiny proofs cover P1/P4. Real10k proofs/timing cover P4 only: both allocators,
both score paths, one warmup and two measured repetitions. Actual sparse
initial/final natives and complete journals prove topology/RNG/undo independently;
tiny four-state Sankoff additionally proves every evaluated score.
"""
import argparse
import copy
import csv
from datetime import datetime, timezone
import io
from itertools import product
import json
import os
from pathlib import Path
import platform
import re
import struct
import sys
import traceback

from benchmark_anchor import scalar_stream
from benchmark_loaders import build_identity, source_identity
from benchmark_sampling_session import digest_signature, durations, require_ints
from benchmark_sampling_view import CONSUMER_FIELDS, SCIENCE_FIELDS
from benchmark_scored_spr import same_sources, validate_native_measurements
from benchmark_spr import files_equal, identity, run_command
from benchmark_working_fitch import check_fitch_output, parse_sparse_tree
from scored_spr_evidence import GOLDEN, MASK, draw, keyed_seed

SCHEMA = "ogi-phylo-retained-spr-measurement-v1"
TINY_CONFIGURATIONS = [{"mode": mode, "storage": pool, "workers": workers}
                       for pool in ("chain", "cdra") for workers in (1, 4)
                       for mode in ("snapshot", "direct")]
CONFIGURATIONS = [item for item in TINY_CONFIGURATIONS if item["workers"] == 4]
NONE = (1 << 64) - 1
TRIAL_FIELDS = ("state_before", "state_after", "attempts", "invalid_proposals",
    "incumbent_score", "incumbent_ua_score", "candidate_score", "candidate_ua_score", "accepted",
    "src", "dst", "old_parent", "old_destination_parent", "new_parent", "bridge_child",
    "suppressed", "removed_count", "new_count",
    *(f"removed_edge_{i}" for i in range(4)), *(f"new_edge_{i}" for i in range(4)),
    "node_slots", "edge_slots", "candidate_nodes", "candidate_edges", "retained_nodes", "retained_edges")
JOURNAL_FIELDS = ("id", "trial", *TRIAL_FIELDS)


def fixed_recipe():
    return {"count": 4, "start": 12, "seed": 1979, "genomes": "shared",
        "trials": 8, "spr_seed": 2718, "attempts": 1000,
        "source_bytes": 512 << 20, "working_bytes": 128 << 20,
        "score_bytes": 512 << 20, "controller_bytes": 64 << 20,
        "merge_bytes": 512 << 20, "output_bytes": 512 << 20, "aggregate_bytes": 5 << 30,
        "max_nodes": 100000, "max_leaves": 10000, "tile_sites": 16,
        "max_active_sites": 1000000, "max_node_site_work": 1000000000,
        "address_space_bytes": 256 << 30, "timeout_seconds": 3600, "warmups": 1, "rounds": 2}


def logical_ids(recipe):
    return range(recipe["start"], recipe["start"] + recipe["count"])


def command_for(executable, source, config, recipe, prefix=None):
    command = [str(executable), "--mode", config["mode"], "--storage", config["storage"],
               "--genomes", recipe["genomes"], "--workers", str(config["workers"])]
    for name in ("source_bytes", "working_bytes", "score_bytes", "controller_bytes", "merge_bytes", "output_bytes",
                 "aggregate_bytes", "max_nodes", "max_leaves", "tile_sites", "max_active_sites", "max_node_site_work"):
        command += ["--" + name.replace("_", "-"), str(recipe[name])]
    for name, flag in (("count", "samples"), ("start", "sample-start"), ("seed", "sample-seed"),
                       ("trials", "trials"), ("spr_seed", "spr-seed"), ("attempts", "attempts")):
        command += ["--" + flag, str(recipe[name])]
    if prefix is not None:
        command += ["--save-prefix", str(prefix)]
    return [*command, str(source)]


def immediate_binding(path):
    """Bind only the immediate manifest and actual source bytes, no lineage walk."""
    prior = json.loads(path.read_text())
    if prior.get("schema") != "ogi-phylo-working-fitch-measurement-v1" or prior.get("status") != "complete":
        raise ValueError("complete immediate C27 manifest required")
    result = {"proof_manifest": identity(path), "datasets": {}}
    for label in ("tiny", "real10k"):
        old = prior["input_binding"]["datasets"][label]
        actual = identity(Path(old["source"]["path"]))
        if actual != old["source"]:
            raise ValueError("actual immediate source bytes changed")
        common = {key: value for key, value in old.get("common_signature", {}).items()
                  if any(key == f"sample_{logical}_{suffix}" for logical in range(12, 16)
                         for suffix in (*SCIENCE_FIELDS, *("consumer_" + field for field in CONSUMER_FIELDS)))}
        result["datasets"][label] = {"source": actual, "common_signature": common,
            **{key: old[key] for key in ("nodes", "edges", "leaves")}}
    return result


def trial_rows(values, recipe):
    return [{"id": logical, "trial": trial,
             **{field: int(values[f"sample_{logical}_trial_{trial}_{field}"]) for field in TRIAL_FIELDS}}
            for logical in logical_ids(recipe) for trial in range(1, recipe["trials"] + 1)]


def journal_text(rows):
    stream = io.StringIO(newline="")
    writer = csv.DictWriter(stream, JOURNAL_FIELDS, delimiter="\t", lineterminator="\n")
    writer.writeheader(); writer.writerows(rows)
    return stream.getvalue()


def initial_state(path, root_state=None):
    tree = parse_sparse_tree(path, root_state)
    ids = sorted(tree["nodes"])
    if ids != list(range(len(ids))) or tree["root"] != 0:
        raise ValueError("initial proof must retain dense BFS working IDs")
    edges = {edge.get(1, 0): (edge[2], edge[4], edge.get(6, struct.pack("<f", 0.0))) for edge in tree["edges"]}
    if sorted(edges) != list(range(len(edges))):
        raise ValueError("initial proof must retain dense working edge IDs")
    children = {node: [edge.get(1, 0) for edge in tree["outgoing"][node]] for node in ids}
    return {"tree": tree, "active": set(ids), "inventory": ids,
            "nodes": dict(tree["nodes"]), "genomes": copy.deepcopy(tree["genomes"]),
            "children": children, "edges": edges, "node_slots": len(ids), "edge_slots": len(edges)}


def prove_initial_tiny(source_path, initial_path, seed, logical):
    """Replay source clade choices, independently of any exported provenance map."""
    if source_path.stat().st_size > 1 << 20:
        raise ValueError("independent tiny source byte cap exceeded")
    from test_sampling_campaign import parse_native
    source = parse_native(source_path)
    if len(source["nodes"]) > 24 or len(source["reference"]) > 8:
        raise ValueError("independent tiny source node/reference cap exceeded")

    def mix(value):
        value = ((value ^ (value >> 30)) * 0xBF58476D1CE4E5B9) & MASK
        value = ((value ^ (value >> 27)) * 0x94D049BB133111EB) & MASK
        return value ^ (value >> 31)

    rng = seed ^ mix((logical + GOLDEN) & MASK)
    selected_nodes, selected_edges = [source["root"]], []
    for node in selected_nodes:
        groups = {}
        for edge in source["outgoing"][node]:
            groups.setdefault(source["edges"][edge].get(3, 0), []).append(edge)
        for clade in sorted(groups):
            choices = sorted(groups[clade]); offset = 0
            if len(choices) > 1:
                while True:
                    rng = (rng + GOLDEN) & MASK; choice = mix(rng)
                    if choice >= ((-len(choices)) & MASK) % len(choices):
                        offset = choice % len(choices); break
            edge = choices[offset]; selected_edges.append(edge); selected_nodes.append(source["edges"][edge][4])
    if len(set(selected_nodes)) != len(selected_nodes):
        raise ValueError("independent tiny choices are not a tree")
    actual = parse_sparse_tree(initial_path); runtime = {node: index for index, node in enumerate(selected_nodes)}
    if (actual["reference"], actual["reference_id"], actual["root"]) != (source["reference"], source["reference_id"], 0):
        raise ValueError("initial tiny sampled reference/root differs from actual source")
    expected_names = {index: source["nodes"][node] for index, node in enumerate(selected_nodes)}
    if actual["nodes"] != expected_names:
        raise ValueError("initial tiny sampled names/working IDs differ from independent source choices")
    expected_genomes = {index: {position: base for position, base in enumerate(source["states"][node], 1)
                               if base != actual["refs"][position - 1]} for index, node in enumerate(selected_nodes)}
    if actual["genomes"] != expected_genomes:
        raise ValueError("initial tiny sampled genomes differ from actual source states")
    child_counts = {}; expected_edges = {}
    for index, edge_id in enumerate(selected_edges):
        edge = source["edges"][edge_id]; parent, child = runtime[edge[2]], runtime[edge[4]]
        clade = child_counts.get(parent, 0); child_counts[parent] = clade + 1
        expected_edges[index] = (parent, child, clade, edge.get(6, struct.pack("<f", 0.0)))
    actual_edges = {edge.get(1, 0): (edge[2], edge[4], edge.get(3, 0), edge.get(6, struct.pack("<f", 0.0))) for edge in actual["edges"]}
    if actual_edges != expected_edges:
        raise ValueError("initial tiny sampled edges/order/weight bits differ from independent source choices")
    return {"status": "independent_splitmix_clade_choices_and_exact_initial_science", "selected_nodes": len(selected_nodes), "selected_edges": len(selected_edges)}


def parent_edges(state):
    return {child: edge for edge, (_, child, _) in state["edges"].items()}


def rejection(state, src, dst):
    root = state["tree"]["root"]; parents = parent_edges(state)
    tree_root = state["edges"][state["children"][root][0]][1]
    if src not in state["active"] or dst not in state["active"] or src in (root, dst, tree_root) or dst == root:
        return True
    old = state["edges"][parents[src]][0]; destination_parent = state["edges"][parents[dst]][0]
    if len(state["children"][old]) == 2 and (dst == old or destination_parent == old):
        return True
    current = dst
    while current != root:
        if current == src:
            return True
        current = state["edges"][parents[current]][0]
    return False


def apply_trial(state, src, dst):
    """Independent parent/ordered-child edits, not a port of the mutable journal."""
    parents = parent_edges(state); source_edge = parents[src]; destination_edge = parents[dst]
    old = state["edges"][source_edge][0]; destination_parent = state["edges"][destination_edge][0]
    suppress = len(state["children"][old]) == 2; bridge = NONE
    removed = [source_edge]; additions = []
    if suppress:
        parent_edge = parents[old]
        sibling_edge = next(edge for edge in state["children"][old] if edge != source_edge)
        bridge = state["edges"][sibling_edge][1]
        removed += [parent_edge, sibling_edge]
        additions.append((state["edges"][parent_edge][0], bridge))
    removed.append(destination_edge)
    graft = state["node_slots"]; first_edge = state["edge_slots"]
    additions += [(destination_parent, graft), (graft, dst), (graft, src)]
    for edge in removed:
        parent, _, _ = state["edges"].pop(edge); state["children"][parent].remove(edge)
    if suppress:
        state["active"].remove(old)
        position = state["inventory"].index(old)
        state["inventory"][position] = state["inventory"][-1]; state["inventory"].pop()
    state["active"].add(graft); state["inventory"].append(graft)
    state["nodes"][graft] = None; state["genomes"][graft] = state["genomes"][destination_parent].copy()
    state["children"][graft] = []
    for offset, (parent, child) in enumerate(additions):
        edge = first_edge + offset
        state["edges"][edge] = (parent, child, struct.pack("<f", 1.0)); state["children"][parent].append(edge)
    state["node_slots"] += 1; state["edge_slots"] += len(additions)
    return {"src": src, "dst": dst, "old_parent": old, "old_destination_parent": destination_parent,
        "new_parent": graft, "bridge_child": bridge, "removed_count": len(removed), "new_count": len(additions),
        "suppressed": int(suppress), **{f"removed_edge_{i}": removed[i] if i < len(removed) else 0 for i in range(4)},
        **{f"new_edge_{i}": first_edge + i if i < len(additions) else 0 for i in range(4)}}


def tiny_score(state):
    """Independent four-state DP and exhaustive interior assignments per trial."""
    tree = state["tree"]; root = tree["root"]; order = [root]
    for node in order:
        order.extend(state["edges"][edge][1] for edge in state["children"][node])
    inner = [node for node in order if node != root and state["children"][node]]
    if len(order) > 24 or len(tree["refs"]) > 8 or len(inner) > 8:
        raise ValueError("independent tiny score cap exceeded")
    total = ua = 0; chosen = {node: {} for node in order}
    for position, reference in enumerate(tree["refs"], 1):
        boundary = state["genomes"][root].get(position, reference); costs, masks = {}, {}
        for node in reversed(order):
            children = [state["edges"][edge][1] for edge in state["children"][node]]
            if children:
                costs[node] = [sum(min(costs[child][other] + (base != other) for other in range(4))
                                         for child in children) for base in range(4)]
            else:
                observed = state["genomes"][node].get(position, reference)
                costs[node] = [0 if base == observed else 10**9 for base in range(4)]
            masks[node] = [base for base in range(4) if costs[node][base] == min(costs[node])]
        optimum = costs[root][boundary]; exhaustive = 10**9
        leaves = {node: state["genomes"][node].get(position, reference) for node in order if not state["children"][node]}
        for combination in product(range(4), repeat=len(inner)):
            assignment = {root: boundary, **leaves, **dict(zip(inner, combination))}
            exhaustive = min(exhaustive, sum(assignment[parent] != assignment[child]
                                           for parent, child, _ in state["edges"].values()))
        if optimum != exhaustive:
            raise ValueError("independent Sankoff differs from exhaustive assignments")
        selected = {root: boundary}; parents = parent_edges(state)
        for node in order[1:]:
            parent = state["edges"][parents[node]][0]
            selected[node] = selected[parent] if selected[parent] in masks[node] else min(masks[node])
        observed = sum(selected[parent] != selected[child] for parent, child, _ in state["edges"].values())
        if observed != optimum:
            raise ValueError("independent deterministic assignment is not optimal")
        total += optimum
        ua += sum(selected[root] != selected[state["edges"][edge][1]] for edge in state["children"][root])
        for node, base in selected.items():
            if base != reference:
                chosen[node][position] = base
    return total, ua, chosen


def check_final_working(state, path, root_state=None):
    actual = parse_sparse_tree(path, root_state); original = state["tree"]
    if (actual["reference"], actual["reference_id"], actual["root"]) != (original["reference"], original["reference_id"], original["root"]):
        raise ValueError("chosen working reference/root changed")
    if actual["nodes"] != {node: state["nodes"][node] for node in state["active"]}:
        raise ValueError("chosen working active IDs or sample names differ from independent replay")
    if actual["genomes"] != {node: state["genomes"][node] for node in state["active"]}:
        raise ValueError("chosen working inherited node genomes differ from independent replay")
    expected = {}
    for parent in state["active"]:
        for clade, edge in enumerate(state["children"][parent]):
            a, b, weight = state["edges"][edge]; expected[edge] = (a, b, clade, weight)
    observed = {edge.get(1, 0): (edge[2], edge[4], edge.get(3, 0), edge.get(6, struct.pack("<f", 0.0))) for edge in actual["edges"]}
    if observed != expected:
        raise ValueError("chosen working edge IDs/order/clades/weight bits differ from independent replay")
    # Also prove canonical mutation fields, not just decoded endpoint states.
    for edge in actual["edges"]:
        before, after = actual["genomes"][edge[2]], actual["genomes"][edge[4]]
        changes = [(position, before.get(position, actual["refs"][position - 1]),
                    (after.get(position, actual["refs"][position - 1]),), b"")
                   for position in sorted(before.keys() | after.keys())
                   if before.get(position, actual["refs"][position - 1]) != after.get(position, actual["refs"][position - 1])]
        if edge["mutations"] != changes:
            raise ValueError("chosen working mutations differ from canonical endpoint changes")


def replay(initial, rows, values, logical, recipe, tiny=False, root_state=None):
    state = initial_state(initial, root_state); prefix = f"sample_{logical}_"
    if len(rows) != recipe["trials"]:
        raise ValueError("retained trial journal omits or adds a prescribed valid trial")
    rng = keyed_seed(recipe["spr_seed"], logical)
    score, ua = int(values[prefix + "initial_score"]), int(values[prefix + "initial_ua_score"])
    require_ints(values, {prefix + "initial_rng_state": rng,
                         prefix + "initial_node_slots": state["node_slots"], prefix + "initial_edge_slots": state["edge_slots"]})
    if tiny and (score, ua) != tiny_score(state)[:2]:
        raise ValueError("initial retained score differs from independent tiny optimum")
    accepted = ties = worse = invalid = 0
    for ordinal, row in enumerate(rows, 1):
        if row["id"] != logical or row["trial"] != ordinal or row["state_before"] != rng:
            raise ValueError("trial logical ID/order/RNG start differs")
        valid = False
        for attempt in range(1, recipe["attempts"] + 1):
            rng, draw_src = draw(rng); rng, draw_dst = draw(rng)
            src = state["inventory"][draw_src % len(state["inventory"])]; dst = state["inventory"][draw_dst % len(state["inventory"])]
            if not rejection(state, src, dst):
                valid = True; break
        if not valid or (row["attempts"], row["invalid_proposals"], row["state_after"], row["src"], row["dst"]) != (attempt, attempt - 1, rng, src, dst):
            raise ValueError("complete independent active-ID RNG/rejection replay differs")
        if (row["incumbent_score"], row["incumbent_ua_score"]) != (score, ua):
            raise ValueError("trial incumbent does not retain the preceding chosen score")
        preimage = {key: copy.deepcopy(state[key]) for key in ("active", "inventory", "children", "edges")}
        result = apply_trial(state, src, dst)
        if any(row[key] != value for key, value in result.items()):
            raise ValueError("trial SPR endpoints, suppression or appended stable IDs differ")
        if (row["node_slots"], row["edge_slots"], row["candidate_nodes"], row["candidate_edges"]) != (
                state["node_slots"], state["edge_slots"], len(state["active"]), len(state["edges"])):
            raise ValueError("candidate live counts/stable tombstone slots differ")
        candidate = row["candidate_score"], row["candidate_ua_score"]
        if tiny and candidate != tiny_score(state)[:2]:
            raise ValueError("trial candidate score differs from independent tiny optimum")
        improves = candidate[0] < score
        if row["accepted"] != int(improves):
            raise ValueError("strict improvement / incumbent-on-tie decision differs")
        invalid += attempt - 1
        if improves:
            score, ua = candidate; accepted += 1
        else:
            ties += int(candidate[0] == score); worse += int(candidate[0] > score)
            for key, item in preimage.items():
                state[key] = item
        if (row["retained_nodes"], row["retained_edges"]) != (len(state["active"]), len(state["edges"])):
            raise ValueError("rollback did not retain independent active topology")
    require_ints(values, {prefix + "final_score": score, prefix + "final_ua_score": ua,
        prefix + "final_rng_state": rng, prefix + "completed_trials": recipe["trials"],
        prefix + "accepted": accepted, prefix + "ties": ties, prefix + "worse": worse})
    return state, {"logical_id": logical, "trials": len(rows), "accepted": accepted,
        "ties": ties, "worse": worse, "invalid_proposals": invalid,
        "final_score": score, "final_ua_score": ua,
        "status": "exact_ordered_topology_inventory_rng_tombstones_and_tiny_sankoff" if tiny else
                  "exact_ordered_topology_inventory_rng_tombstones_and_control_scores"}


def check_observation(record, config, recipe, binding):
    validate_native_measurements(record); scalar_stream(record)
    values = record["metrics"]; durations(values); p = "retained_spr_"; count = recipe["count"]
    for field in ("mode", "storage", "genomes"):
        if values[p + field] != (recipe[field] if field == "genomes" else config[field]):
            raise ValueError("requested retained SPR mode/backing was not executed")
    exact = {"workers_requested": config["workers"], "workers_used": config["workers"], "samples": count,
        "sample_start": recipe["start"], "sample_seed": recipe["seed"], "trials_per_sample": recipe["trials"],
        "spr_seed": recipe["spr_seed"], "attempts": recipe["attempts"], "decoder_workers": 1,
        "source_preparations": 1, "executor_preparations": 1, "warmup_moves": 0,
        "valid_trials": count * recipe["trials"], "query_count": count * (recipe["trials"] + 1),
        "merge_graphs_added": count,
        **{stage + "_" + status: count if status in ("submitted", "succeeded") else 0
           for stage in ("initialization", "trajectory", "publication")
           for status in ("submitted", "succeeded", "failed", "cancelled")},
        **{f"source_{field}": binding[field] for field in ("nodes", "edges", "leaves")},
        **{name.replace("_bytes", "_limit_bytes"): recipe[name] for name in
           ("source_bytes", "working_bytes", "score_bytes", "controller_bytes", "merge_bytes", "output_bytes", "aggregate_bytes")},
        **{name: recipe[name] for name in ("max_nodes", "max_leaves", "tile_sites", "max_active_sites", "max_node_site_work")}}
    exact["aggregate_reserved_bytes"] = recipe["source_bytes"] + recipe["controller_bytes"] + recipe["merge_bytes"] + recipe["output_bytes"] + count * (recipe["working_bytes"] + recipe["score_bytes"])
    if "source" in binding:
        exact["source_encoded_bytes"] = binding["source"]["bytes"]
    require_ints(values, {p + key: wanted for key, wanted in exact.items()})
    if exact["aggregate_reserved_bytes"] > recipe["aggregate_bytes"]:
        raise ValueError("unique-owner quotas exceed complete aggregate admission")
    common = {}; rows = trial_rows(values, recipe)
    for key in values:
        match = re.match(r"sample_(\d+)_(?:trial_(\d+)_)?", key)
        if match and (int(match[1]) not in logical_ids(recipe) or match[2] is not None and not 1 <= int(match[2]) <= recipe["trials"]):
            raise ValueError("scalar journal contains an unexpected sample/trial identity")
    job_times = []; publication_times = []
    totals = {field: 0 for field in ("accepted", "ties", "worse", "score", "ua_score", "proposal_attempts", "invalid_proposals")}
    work_sums = {field: 0.0 for field in ("trajectory", "query", "proposal", "decision")}

    def check_query(prefix, n, e, score, ua):
        require_ints(values, {prefix + "nodes": n, prefix + "edges": e, prefix + "leaves": binding["leaves"],
                             prefix + "score": score, prefix + "ua_score": ua})
        sites = int(values[prefix + "active_sites"]); passes = 1 if config["mode"] == "direct" else 2
        if (n != e + 1 or n > recipe["max_nodes"] or binding["leaves"] > recipe["max_leaves"]
                or not 0 <= ua <= score or not 0 <= sites <= recipe["max_active_sites"]
                or n * sites > recipe["max_node_site_work"]):
            raise ValueError("individual query exceeds topology/site/work/score bounds")
        require_ints(values, {prefix + "dp_passes": passes,
            prefix + "tiles": passes * ((sites + recipe["tile_sites"] - 1) // recipe["tile_sites"]),
            prefix + "node_site_cells": passes * n * sites, prefix + "edge_site_cells": passes * e * sites,
            prefix + "leaf_lookups": passes * binding["leaves"] * sites})
        verification = {"nodes": n, "edges": e, "leaves": binding["leaves"], "active_sites": sites,
            "score": score, "ua_score": ua, "tiles": (sites + recipe["tile_sites"] - 1) // recipe["tile_sites"],
            "node_site_cells": n * sites, "edge_site_cells": e * sites}
        require_ints(values, {prefix + "verification_" + field: value if config["mode"] == "snapshot" else 0
                             for field, value in verification.items()})
        phases = [float(values[prefix + stage + "_seconds"]) for stage in ("snapshot", "verification", "initialize", "score")]
        elapsed = float(values[prefix + "total_seconds"])
        if sum(phases) > elapsed + 6e-9:
            raise ValueError("query phases exceed synchronous time including control destruction")
        for owner in ("projection", "output"):
            planned, reserved = (int(values[prefix + owner + "_" + field]) for field in ("planned_bytes", "reserved_bytes"))
            if not 0 <= planned <= reserved:
                raise ValueError("individual query geometry exceeds allocator reservation")
            if config["mode"] == "direct":
                require_ints(values, {prefix + owner + "_" + field: 0
                    for field in ("planned_bytes", "reserved_bytes", "index_bytes", "virtual_bytes")})
            else:
                require_ints(values, {prefix + owner + "_virtual_bytes": (4 << 30) if config["storage"] == "cdra" else 0})
        if config["mode"] == "direct" and any(phases[:3]):
            raise ValueError("direct scalar query performed hidden snapshot/reassignment setup")
        work_sums["query"] += elapsed
        return elapsed

    for logical in logical_ids(recipe):
        job = f"sample_{logical}_"
        if values[job + "status"] != "succeeded":
            raise ValueError("trajectory sibling did not successfully join")
        for suffix in (*SCIENCE_FIELDS, *("consumer_" + field for field in CONSUMER_FIELDS)):
            key = job + suffix
            if key in binding.get("common_signature", {}) and values[key] != binding["common_signature"][key]:
                raise ValueError("same-ID initial sampled science differs from immediate proof")
            common[key] = values[key]
        for field in ("initial_score", "initial_ua_score", "final_score", "final_ua_score", "completed_trials",
                      "accepted", "ties", "worse", "initial_rng_state", "final_rng_state", "initial_node_slots", "initial_edge_slots"):
            common[job + field] = values[job + field]
        require_ints(values, {job + "completed_trials": recipe["trials"], job + "initial_rng_state": keyed_seed(recipe["spr_seed"], logical),
            job + "query_count": recipe["trials"] + 1, job + "trial_pending": 0,
            job + "working_trial_started": recipe["trials"], job + "working_trial_committed": int(values[job + "accepted"]),
            job + "working_trial_rolled_back": int(values[job + "ties"]) + int(values[job + "worse"]),
            job + "working_accepted": recipe["trials"], job + "working_budget_failures": 0, job + "working_exhausted": 0,
            job + "working_planned_additional_node_slots": recipe["trials"],
            job + "working_snapshot_calls": (recipe["trials"] + 2) if config["mode"] == "snapshot" else 1,
            job + "working_snapshot_failures": 0})
        if sum(int(values[job + field]) for field in ("accepted", "ties", "worse")) != recipe["trials"]:
            raise ValueError("retained trajectory drops an evaluated trial decision")
        query_work = check_query(job + "initial_query_", int(values[job + "initial_node_slots"]),
            int(values[job + "initial_edge_slots"]), int(values[job + "initial_score"]), int(values[job + "initial_ua_score"]))
        for row in (item for item in rows if item["id"] == logical):
            if not 1 <= row["attempts"] <= recipe["attempts"] or row["invalid_proposals"] != row["attempts"] - 1:
                raise ValueError("valid proposal attempt/rejection bounds differ")
            if not 0 <= row["candidate_ua_score"] <= row["candidate_score"] or row["accepted"] != int(row["candidate_score"] < row["incumbent_score"]):
                raise ValueError("trial score/UA or strict accept/reject policy differs")
            trial = job + f"trial_{row['trial']}_"
            query_work += check_query(trial + "query_", row["candidate_nodes"], row["candidate_edges"], row["candidate_score"], row["candidate_ua_score"])
            work_sums["proposal"] += float(values[trial + "proposal_seconds"])
            work_sums["decision"] += float(values[trial + "decision_seconds"])
            totals["proposal_attempts"] += row["attempts"]; totals["invalid_proposals"] += row["invalid_proposals"]
        job_time = float(values[job + "total_seconds"]); job_times.append(job_time); work_sums["trajectory"] += job_time
        if query_work > job_time + (recipe["trials"] + 2) * 1e-9:
            raise ValueError("summed individual score queries exceed retained synchronous job time")
        if sum(float(values[job + phase + "_seconds"]) for phase in ("initial_score", "trials", "validation")) > job_time + 5e-9:
            raise ValueError("retained job phases exceed its synchronous total")
        require_ints(values, {job + "publication_score": int(values[job + "final_score"]),
                             job + "publication_ua_score": int(values[job + "final_ua_score"])})
        for field in ("score", "ua_score", "active_sites", "node_site_cells", "edge_site_cells"):
            actual = int(values[job + "publication_" + field])
            expected = actual // 2 if field.endswith("_cells") else actual
            require_ints(values, {job + "publication_verification_" + field: expected})
        publication_time = float(values[job + "publication_total_seconds"]); publication_times.append(publication_time)
        if sum(float(values[job + "publication_" + phase + "_seconds"]) for phase in ("snapshot", "verification", "initialize", "score")) > publication_time + 6e-9:
            raise ValueError("chosen publication phases exceed synchronous time")
        for field in ("accepted", "ties", "worse"):
            totals[field] += int(values[job + field])
        totals["score"] += int(values[job + "final_score"]); totals["ua_score"] += int(values[job + "final_ua_score"])
        common[job + "trials"] = [row for row in rows if row["id"] == logical]
    require_ints(values, {p + field: value for field, value in totals.items()})
    for field, total in work_sums.items():
        if abs(total - float(values[p + field + "_work_seconds"])) > (count * (recipe["trials"] + 2) + 1) * 1e-9:
            raise ValueError("complete per-job/query work does not sum to global journal")
    for stage, times in (("trajectory", job_times), ("publication", publication_times)):
        wall = float(values[p + stage + "_seconds"])
        if max(times) > wall + 2e-9 or sum(times) > config["workers"] * wall + (count + 1) * 1e-9:
            raise ValueError("private synchronous work exceeds parallel wall envelope")
    phases = ("source_load", "source_prepare", "runtime_prepare", "sampling", "working_initialize", "trajectory", "publication", "merge", "snapshot", "validation", "consumer")
    if abs(sum(float(values[p + phase + "_seconds"]) for phase in phases) - float(values[p + "total_seconds"])) > 15e-9:
        raise ValueError("disjoint whole-operation phases do not partition measured wall")
    # Full exact journal and complete published consumer are scientific identity;
    # allocations/layout/work counters remain exact only within a configuration.
    for field in CONSUMER_FIELDS:
        key = p + "consumer_" + field
        common[key] = values[key]
    owners = {"source_budget": recipe["source_bytes"], "controller_budget": recipe["controller_bytes"],
        "merge_budget": recipe["merge_bytes"], "output_budget": recipe["output_bytes"],
        **{f"job_{logical}_working_budget": recipe["working_bytes"] for logical in logical_ids(recipe)},
        **{f"job_{logical}_score_budget": recipe["score_bytes"] for logical in logical_ids(recipe)}}
    for owner, limit in owners.items():
        require_ints(values, {p + owner + "_limit_bytes": limit})
        live, peak, scratch = (int(values[p + owner + "_" + field]) for field in ("owned_live_bytes", "owned_peak_bytes", "scratch_peak_bytes"))
        if not 0 <= live <= peak <= limit or not 0 <= scratch <= peak:
            raise ValueError("unique owner current/peak/scratch exceeds quota")
    for summary, field in (("owned_live_bytes", "owned_live_bytes"), ("owned_peak_upper_bound_bytes", "owned_peak_bytes"),
        ("scratch_peak_upper_bound_bytes", "scratch_peak_bytes"), ("allocation_count", "allocation_count"), ("tracked_copy_bytes", "tracked_copy_bytes")):
        require_ints(values, {p + summary: sum(int(values[p + owner + "_" + field]) for owner in owners)})
    if not 0 < int(values[p + "owned_live_bytes"]) <= int(values[p + "owned_peak_upper_bound_bytes"]) <= exact["aggregate_reserved_bytes"]:
        raise ValueError("complete owner current/peak/quota envelope differs")
    require_ints(values, {p + "runtime_virtual_bytes": int(values[p + "queue_bytes"])})
    if (int(values[p + "queue_bytes"]) <= 0 or int(values[p + "worker_stack_bytes"]) < config["workers"] * (256 << 10)
            or min(int(values[p + field]) for field in ("frame_bytes", "scope_bytes", "runtime_control_bytes")) <= 0):
        raise ValueError("prepared runtime omitted bounded queue/frame/scope/stack storage")
    for owner in ("source", "view", "working", "projection", "publication", "merge", "output"):
        planned, reserved = (int(values[p + owner + "_" + field]) for field in ("planned_bytes", "reserved_bytes"))
        if not 0 <= planned <= reserved:
            raise ValueError("retained/final geometry exceeds allocator reservation")
        expected_arenas = count if owner in ("view", "working", "projection", "publication") else 1
        require_ints(values, {p + owner + "_virtual_bytes": expected_arenas * (4 << 30) if config["storage"] == "cdra" else 0})
    stable = {key: value for key, value in values.items()
              if not key.endswith(("_seconds", "_rss_kib", "_faults", "_context_switches"))}
    return common, stable


def audit_artifacts(prefix, config, recipe, values, binding, tiny=False):
    expected = {Path(str(prefix) + ".trials.tsv"), Path(str(prefix) + ".merged.pb")}
    rows = trial_rows(values, recipe)
    if Path(str(prefix) + ".trials.tsv").read_text() != journal_text(rows):
        raise ValueError("actual complete trial ledger differs from timed scalar journal")
    artifacts = [{"kind": "trials", **identity(Path(str(prefix) + ".trials.tsv"))},
                 {"kind": "merged", **identity(Path(str(prefix) + ".merged.pb"))}]
    checks = []
    for logical in logical_ids(recipe):
        paths = {kind: Path(f"{prefix}.{logical}.{kind}.pb") for kind in ("initial", "working", "fitch")}
        expected.update(paths.values())
        state, checked = replay(paths["initial"], [row for row in rows if row["id"] == logical], values, logical, recipe, tiny)
        if tiny:
            checked["initial_sampling"] = prove_initial_tiny(Path(binding["source"]["path"]), paths["initial"], recipe["seed"], logical)
        check_final_working(state, paths["working"])
        checked["assignment"] = check_fitch_output(paths["working"], paths["fitch"], checked["final_score"], checked["final_ua_score"])
        if tiny and parse_sparse_tree(paths["fitch"])["genomes"] != tiny_score(state)[2]:
            raise ValueError("chosen Fitch states differ from independent tiny deterministic assignment")
        checks.append(checked)
        artifacts.extend({"kind": kind, "logical_id": logical, **identity(path)} for kind, path in paths.items())
    if set(prefix.parent.glob(prefix.name + ".*")) != expected:
        raise ValueError("missing or unexpected retained SPR proof export")
    return artifacts, checks


def observation(record):
    result = {key: float(value) if key.endswith("_seconds") else int(value)
              for key, value in record["metrics"].items()
              if key.endswith(("_seconds", "_bytes", "_count", "_score", "_sites", "_cells"))}
    result.update({key: float(value) if key.endswith("_seconds") else int(value)
        for key, value in record["native_measurements"].items()
        if key in ("process_wall_seconds", "user_seconds", "system_seconds", "peak_rss_kib")})
    result["total_seconds"] = float(record["metrics"]["retained_spr_total_seconds"])
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("workload", "input-proof-manifest", "output", "evidence-directory"):
        parser.add_argument("--" + name, type=Path, required=True)
    parser.add_argument("--runner", type=Path)
    parser.add_argument("--source", type=Path, default=Path(__file__).resolve().parents[1])
    parser.add_argument("--libogi-source", type=Path, default=Path("/home/ogi-agent/github/libogi"))
    parser.add_argument("--phase", choices=("prepare", "measure"), required=True)
    args = parser.parse_args(); recipe = fixed_recipe()
    output, evidence, prior = args.output.resolve(), args.evidence_directory.resolve(), args.input_proof_manifest.resolve()
    manifest_path, raw_path, failure_path = (Path(str(output) + suffix) for suffix in (".manifest.json", ".runs.jsonl", ".failure.json"))
    programs = {"workload": args.workload.resolve(), "runner": args.runner.resolve() if args.runner else args.workload.resolve().parent / "ogi_phylo_measure"}
    directories = {"ogi_phylo": args.source.resolve(), "libogi": args.libogi_source.resolve()}
    manifest = raw = None; sequence = 0; owned = False

    def save():
        manifest_path.write_text(json.dumps(manifest, indent=2, sort_keys=True) + "\n")

    def invoke(command, phase, config, **extra):
        nonlocal sequence
        packet = run_command(command, programs["runner"], recipe["timeout_seconds"], recipe["address_space_bytes"])
        sequence += 1
        raw.write(json.dumps({"raw_sequence": sequence, "phase": phase, "configuration": config,
            "execution_limits": {key: recipe[key] for key in ("timeout_seconds", "address_space_bytes")}, **extra, **packet}, sort_keys=True) + "\n")
        raw.flush(); validate_native_measurements(packet); scalar_stream(packet)
        return packet, sequence

    def identities():
        return ({name: identity(path) | {"build": build_identity(path)} for name, path in programs.items()},
                {name: source_identity(path) for name, path in directories.items()}, immediate_binding(prior))

    try:
        if args.phase == "prepare":
            if any(path.exists() for path in (output, manifest_path, raw_path, failure_path, evidence)):
                raise ValueError("exclusive epoch exists; retain it and choose new paths")
            output.parent.mkdir(parents=True, exist_ok=True); evidence.mkdir(parents=True)
            manifest = {"schema": SCHEMA, "status": "initializing", "started_utc": datetime.now(timezone.utc).isoformat(),
                "platform": platform.platform(), "python": sys.version, "cpu_affinity": sorted(os.sched_getaffinity(0)),
                "recipe": recipe, "configurations": CONFIGURATIONS, "tiny_configurations": TINY_CONFIGURATIONS, "prevalidation": []}
            with manifest_path.open("x") as stream:
                stream.write(json.dumps(manifest, indent=2, sort_keys=True) + "\n")
            owned = True; raw = raw_path.open("x")
        else:
            manifest = json.loads(manifest_path.read_text())
            if (manifest.get("schema") != SCHEMA or manifest.get("status") != "prepared" or manifest.get("recipe") != recipe
                    or manifest.get("configurations") != CONFIGURATIONS or manifest.get("tiny_configurations") != TINY_CONFIGURATIONS):
                raise ValueError("complete matching separate preparation required")
            if output.exists() or failure_path.exists() or identity(raw_path) != manifest["raw_preparation_identity"]:
                raise ValueError("completed/failed/modified epoch cannot restart")
            sequence = manifest["raw_records"]; owned = True; raw = raw_path.open("a")
        executable_binding, source_binding, inputs = identities()
        sys.path.insert(0, str(args.source.resolve() / "tests"))

        def recheck():
            current_programs, current_sources, current_inputs = identities()
            if executable_binding != current_programs or not same_sources(source_binding, current_sources) or inputs != current_inputs:
                raise ValueError("frozen program/source/actual immediate input changed")
            for proof in manifest["prevalidation"]:
                for artifact in proof["artifacts"]:
                    if identity(Path(artifact["path"])) != {key: artifact[key] for key in ("path", "bytes", "sha256")}:
                        raise ValueError("prepared actual proof artifact changed")

        if args.phase == "prepare":
            manifest.update(status="prevalidating", executables=executable_binding, sources=source_binding, input_binding=inputs,
                comparison_policy="same four retained sampled trajectories/eight valid trials; direct scalar score versus snapshot and old verified ancestral reassignment; both publish all chosen states with reassignment",
                proof_policy="complete sparse initial/final native bytes; independent every-draw RNG, ordered topology/inventory/tombstone replay and strict decisions; tiny every-score Sankoff/exhaustive optimum; exact chosen ancestral outputs/merged bytes across configurations",
                timing_policy="no exports; includes input/preparation/sampling/retained trial scores and chosen assignment/serial merge/final snapshot validation consumer; separate trajectory wall; reporting/exports/final owner destruction excluded",
                failure_policy="append every terminal child before checking; retain failures/outliers; no restart/redraw",
                order="snapshot/direct within backing; tiny P1/P4 and real P4 proofs; P4 timing second measured round reversed",
                cache_policy="ordinary warm filesystem cache on shared development host; no speed/host/allocator-win gate",
                not_claimed="P1 performance/scaling, real10k independent global optimum, full20B dense scoring, rolling controller, source evolution or production qualification")
            save()
            for label, binding in inputs["datasets"].items():
                canonical_common = canonical_artifacts = None
                for config in TINY_CONFIGURATIONS if label == "tiny" else CONFIGURATIONS:
                    prefix = evidence / f"{label}-{config['storage']}-workers-{config['workers']}-{config['mode']}"
                    packet, raw_id = invoke(command_for(programs["workload"], Path(binding["source"]["path"]), config, recipe, prefix), "prevalidation", config, dataset=label)
                    common, stable = check_observation(packet, config, recipe, binding)
                    if canonical_common is not None and common != canonical_common:
                        raise ValueError("exact trials/scores/decisions/published science differ across modes/backings/workers")
                    canonical_common = common
                    artifacts, checks = audit_artifacts(prefix, config, recipe, packet["metrics"], binding, label == "tiny")
                    actual = {(item["kind"], item.get("logical_id")): Path(item["path"]) for item in artifacts}
                    if canonical_artifacts is not None and any(not files_equal(path, canonical_artifacts[key]) for key, path in actual.items()):
                        raise ValueError("actual initial/chosen/assigned/merged native or complete trial bytes differ")
                    canonical_artifacts = actual
                    manifest["prevalidation"].append({"dataset": label, "configuration": config, "raw_sequence": raw_id,
                        "common_signature": common, "work_signature": stable,
                        "common_signature_sha256": digest_signature(common), "work_signature_sha256": digest_signature(stable),
                        "artifacts": artifacts, "actual_output_checks": checks})
                    save(); print("prevalidated " + prefix.name, file=sys.stderr, flush=True)
            recheck()
            if sequence != 12 or sum(len(item["artifacts"]) for item in manifest["prevalidation"]) != 168:
                raise ValueError("frozen preparation child/artifact coverage differs")
            manifest.update(status="prepared", prepared_utc=datetime.now(timezone.utc).isoformat(), raw_records=sequence,
                raw_preparation_identity=identity(raw_path), proof_artifacts=168)
            save(); return 0
        if (manifest["executables"] != executable_binding or not same_sources(manifest["sources"], source_binding)
                or manifest["input_binding"] != inputs or sequence != 12 or len(manifest["prevalidation"]) != 12):
            raise ValueError("measurement program/source/input/preparation coverage changed")
        recheck(); manifest.update(status="measuring", measuring_utc=datetime.now(timezone.utc).isoformat()); save()
        binding = inputs["datasets"]["real10k"]

        def observe(config, phase, **order):
            packet, raw_id = invoke(command_for(programs["workload"], Path(binding["source"]["path"]), config, recipe), phase, config, **order)
            common, stable = check_observation(packet, config, recipe, binding)
            proof = next(item for item in manifest["prevalidation"] if item["dataset"] == "real10k" and item["configuration"] == config)
            if common != proof["common_signature"] or stable != proof["work_signature"]:
                raise ValueError("timed exact journal/science/work differs from prepared proof")
            return {**config, "raw_sequence": raw_id, **observation(packet)}

        for config in CONFIGURATIONS:
            observe(config, "warmup", warmup=1)
        measured = []
        for repetition in range(1, recipe["rounds"] + 1):
            ordered = CONFIGURATIONS if repetition % 2 else list(reversed(CONFIGURATIONS))
            for order, config in enumerate(ordered, 1):
                row = observe(config, "measured", round=repetition, order=order)
                measured.append({"round": repetition, "order": order, "input_sha256": binding["source"]["sha256"],
                    "executable_sha256": executable_binding["workload"]["sha256"], **row})
                print(f"repetition {repetition}: {config}: whole {row['total_seconds']:.6f}s", file=sys.stderr, flush=True)
        manifest.update(timing_finished_utc=datetime.now(timezone.utc).isoformat()); save(); recheck()
        leading = ["round", "order", "mode", "storage", "workers", "total_seconds", "process_wall_seconds", "peak_rss_kib"]
        columns = leading + sorted(set().union(*(row.keys() for row in measured)) - set(leading))
        with output.open("x", newline="") as stream:
            writer = csv.DictWriter(stream, columns, delimiter="\t", lineterminator="\n"); writer.writeheader(); writer.writerows(measured)
        if sequence != 24:
            raise ValueError("frozen complete native child coverage differs")
        manifest.update(status="complete", finished_utc=datetime.now(timezone.utc).isoformat(), measured_rows=8,
            warmup_rows=4, raw_records=sequence, timed_artifacts=0, total_new_artifacts=168,
            raw_final_identity=identity(raw_path), output_identity=identity(output))
        save(); return 0
    except Exception as failure:
        if owned:
            manifest.update(status="failed", error=str(failure), error_type=type(failure).__name__,
                traceback=traceback.format_exc(), failed_utc=datetime.now(timezone.utc).isoformat(), raw_records=sequence)
            save()
            with failure_path.open("x") as stream:
                stream.write(json.dumps(manifest, indent=2, sort_keys=True) + "\n")
        print(str(failure), file=sys.stderr); return 1
    finally:
        if raw:
            raw.close()


if __name__ == "__main__":
    raise SystemExit(main())
