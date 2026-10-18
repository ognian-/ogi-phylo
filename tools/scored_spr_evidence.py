#!/usr/bin/env python3
"""Independent bounded one-round scored-SPR proof and ledger helpers.

Independent proposal replay below uses a parent-only tree, not the mutable SPR
implementation. Independent native SPR/Sankoff and actual larch2 merge proofs
remain separate required acquisition steps, never replaced by fingerprints.
"""
import argparse
import csv
from datetime import datetime, timezone
import json
import math
import os
from pathlib import Path
import platform
import resource
import struct
import sys

from benchmark_fitch import input_binding as sampling_input_binding
from benchmark_loaders import build_identity, file_sha256, measure, source_identity
from benchmark_spr import files_equal, identity, run_command
from compare_loaders import Graph, compare

MASK = (1 << 64) - 1
GOLDEN = 0x9E3779B97F4A7C15
PROPOSAL_FIELDS = ("id", "attempt", "state_before", "state_after", "src", "dst", "code", "offset", "accepted")
SELECTION_FIELDS = ("id", "status", "campaign_seed", "initial_state", "final_state", "attempted", "rejected", "accepted",
                    "src", "dst", "source_score", "score", "ua_score", "selected", "incumbent_score", "improved",
                    "selected_id", "selected_slot", "selected_score", "error_code", "error_offset")


def fields(data):
    """Small independent protobuf envelope parser; no hosted graph loader."""
    def varint(at):
        value = shift = 0
        while at < len(data) and shift < 70:
            byte = data[at]
            at += 1
            value |= (byte & 127) << shift
            if byte < 128:
                return value, at
            shift += 7
        raise ValueError("truncated or oversized protobuf varint")
    at = 0
    while at < len(data):
        key, at = varint(at)
        field, wire = key >> 3, key & 7
        if not field:
            raise ValueError("zero protobuf field")
        if wire == 0:
            value, at = varint(at)
        elif wire in (1, 2, 5):
            if wire == 2:
                count, at = varint(at)
            else:
                count = 8 if wire == 1 else 4
            value = data[at:at + count]
            at += count
        else:
            raise ValueError("unsupported protobuf wire kind")
        if at > len(data):
            raise ValueError("truncated protobuf field")
        yield field, value


def tree_topology(path):
    """O(N+E) only: do not materialize a dense node-by-reference matrix."""
    nodes, edges, names = set(), [], {}
    for field, data in fields(path.read_bytes()):
        if field == 1:
            edge = {k: v for k, v in fields(data) if k != 5}
            edges.append((edge.get(2, 0), edge.get(4, 0)))
        elif field == 2:
            node = dict(fields(data))
            node_id = node.get(1, 0)
            if node_id in nodes:
                raise ValueError("duplicate native node ID")
            nodes.add(node_id)
            names[node_id] = node.get(2, b"")
    order = sorted(nodes)
    runtime = {node: i for i, node in enumerate(order)}
    parent, parent_edges, children = [None] * len(nodes), [None] * len(nodes), [[] for _ in nodes]
    for edge_index, (a, b) in enumerate(edges):
        a, b = runtime[a], runtime[b]
        if parent[b] is not None:
            raise ValueError("proposal source is not a tree")
        parent[b] = a
        parent_edges[b] = edge_index
        children[a].append(b)
    roots = [i for i, p in enumerate(parent) if p is None]
    if len(roots) != 1 or len(edges) + 1 != len(nodes) or len(children[roots[0]]) != 1:
        raise ValueError("proposal source lacks a unique unary UA")
    root = roots[0]
    visited, queue = set(), [root]
    for node in queue:
        if node in visited:
            raise ValueError("proposal source contains a cycle")
        visited.add(node)
        queue.extend(children[node])
        if node != root and len(children[node]) == 1:
            raise ValueError("proposal source has a unary inner node")
    leaf_names = [names[order[i]] for i in range(len(order)) if not children[i]]
    if len(visited) != len(nodes) or not all(leaf_names) or len(set(leaf_names)) != len(leaf_names):
        raise ValueError("proposal source is disconnected or has duplicate/empty sample names")
    return {"nodes": len(nodes), "edges": len(edges), "root": root, "tree_root": children[root][0],
            "parents": parent, "parent_edges": parent_edges, "children": children, "leaves": len(leaf_names)}


def keyed_seed(campaign, logical_id):
    value = (campaign + GOLDEN * ((logical_id + 1) & MASK)) & MASK
    value = ((value ^ (value >> 30)) * 0xBF58476D1CE4E5B9) & MASK
    value = ((value ^ (value >> 27)) * 0x94D049BB133111EB) & MASK
    return value ^ (value >> 31)


def draw(state):
    state = state or GOLDEN
    state ^= state >> 12
    state ^= (state << 25) & MASK
    state ^= state >> 27
    return state, (state * 2685821657736338717) & MASK


def proposal_rejection(topology, src, dst):
    n, root = topology["nodes"], topology["root"]
    if src >= n or dst >= n or src == root or dst == root or src == dst or src == topology["tree_root"]:
        return 6, src
    parent, children = topology["parents"], topology["children"]
    old_parent = parent[src]
    if len(children[old_parent]) == 2 and (dst == old_parent or parent[dst] == old_parent):
        return 6, dst
    node = dst
    while node != root:
        if node == src:
            return 6, dst
        node = parent[node]
    return 0, 0


def table(path, columns):
    with path.open(newline="") as source:
        reader = csv.DictReader(source, delimiter="\t")
        if tuple(reader.fieldnames or ()) != tuple(columns):
            raise ValueError(f"unknown ledger header: {path}")
        rows = list(reader)
    if any(None in row or any(value is None for value in row.values()) for row in rows):
        raise ValueError("ragged proof ledger")
    return [{key: value if key == "status" else int(value) for key, value in row.items()} for row in rows]


def verify_proposals(prefix, incumbent, campaign_seed, count, max_attempts, proven_scores=None):
    """Prove EVERY generated pair/rejection and strict selection from actual files.

    proven_scores, when supplied, contains independent Sankoff observations for
    every scored ID. A caller must not call this an independent score proof when
    it has only read the CLI's own claimed scores.
    """
    topology = tree_topology(incumbent)
    proposals = table(Path(f"{prefix}.proposals.tsv"), PROPOSAL_FIELDS)
    outcomes = table(Path(f"{prefix}.selection.tsv"), SELECTION_FIELDS)
    return verify_proposal_records(topology, proposals, outcomes, campaign_seed, count, max_attempts, proven_scores)


def verify_proposal_records(topology, proposals, outcomes, campaign_seed, count, max_attempts, proven_scores=None):
    """Same complete independent check for actual proof files or timed CLI rows."""
    if len(outcomes) != count or [r["id"] for r in outcomes] != list(range(count)):
        raise ValueError("outcome ledger omits/duplicates/reorders prescribed logical IDs")
    if any(r["id"] < 0 or r["id"] >= count for r in proposals):
        raise ValueError("proposal ledger contains an unknown logical ID")
    if [(row["id"], row["attempt"]) for row in proposals] != sorted((row["id"], row["attempt"]) for row in proposals):
        raise ValueError("proposal ledger is not in stable logical-ID/attempt order")
    baseline = outcomes[0]["incumbent_score"]
    winners = []
    for logical_id, outcome in enumerate(outcomes):
        rows = [row for row in proposals if row["id"] == logical_id]
        if not 1 <= len(rows) <= max_attempts or outcome["campaign_seed"] != campaign_seed:
            raise ValueError("proposal attempt bound or campaign seed differs")
        state = keyed_seed(campaign_seed, logical_id)
        if outcome["initial_state"] != state:
            raise ValueError("initial keyed SplitMix state differs")
        accepted = False
        for ordinal, row in enumerate(rows, 1):
            if accepted or row["attempt"] != ordinal or row["state_before"] != state:
                raise ValueError("proposal order/starting state differs or continues after acceptance")
            state, src = draw(state)
            state, dst = draw(state)
            src, dst = src % topology["nodes"], dst % topology["nodes"]
            code, offset = proposal_rejection(topology, src, dst)
            accepted = code == 0
            if (row["src"], row["dst"], row["state_after"], row["code"], row["offset"], row["accepted"]) != (
                    src, dst, state, code, offset, int(accepted)):
                raise ValueError("independent xorshift pair/topology rejection differs")
        if (outcome["status"] != ("scored" if accepted else "exhausted") or outcome["final_state"] != state
                or outcome["attempted"] != len(rows) or outcome["accepted"] != int(accepted)
                or outcome["rejected"] != len(rows) - int(accepted) or outcome["error_code"] or outcome["error_offset"]
                or (not accepted and len(rows) != max_attempts)):
            raise ValueError("outcome silently discards attempts, errors, exhaustion or RNG state")
        if accepted:
            if (outcome["src"], outcome["dst"]) != (rows[-1]["src"], rows[-1]["dst"]):
                raise ValueError("accepted outcome pair differs from actual last proposal")
            if proven_scores is not None:
                checked = proven_scores[logical_id]
                for field in ("score", "ua_score", "source_score"):
                    if outcome[field] != int(checked[field]):
                        raise ValueError("selection ledger score differs from independent actual-native Sankoff")
            winners.append((outcome["score"], logical_id, logical_id))
        elif any(outcome[field] for field in ("source_score", "score", "ua_score", "src", "dst")):
            raise ValueError("exhausted job invents a candidate or science")
    best = min(winners, default=(baseline, 0, 0))
    improved = best[0] < baseline
    chosen = best if improved else (baseline, 0, 0)
    for outcome in outcomes:
        if (outcome["incumbent_score"] != baseline or outcome["improved"] != int(improved)
                or (outcome["selected_score"], outcome["selected_id"], outcome["selected_slot"]) != chosen
                or outcome["selected"] != int(improved and outcome["id"] == chosen[1])):
            raise ValueError("strict-improvement/minimum-score/minimum-logical-ID selection differs")
    return {"topology": topology, "proposals": proposals, "outcomes": outcomes,
            "incumbent_score": baseline, "improved": improved, "selected_score": chosen[0], "selected_id": chosen[1]}


def check_scored_spr(values, config, recipe, binding):
    """Validate complete successful CLI work, budgets, phases and every proposal.

    binding contains nodes/edges/leaves/score/ua_score and the O(N+E) topology
    independently parsed from the frozen actual source native. Returned exact
    signature deliberately excludes timings and allocation/layout quantities;
    those are validated independently below and remain in every raw/TSV row.
    """
    def number(key):
        value = int(values[key])
        if value < 0:
            raise ValueError(f"negative unsigned metric {key}")
        return value

    def equals(key, expected):
        if number(key) != expected:
            raise ValueError(f"scored SPR {key} differs: {values[key]} != {expected}")

    if (values["operation"] != "scored_spr" or values["format"] != "native"
            or values["storage"] != config["storage"] or values["genomes"] != config["genomes"]):
        raise ValueError("child did not execute the requested native scored-SPR policy")
    count, workers = recipe["count"], config["scored_spr_workers"]
    exact = {"scored_spr_candidates": count, "scored_spr_seed": recipe["seed"], "scored_spr_max_attempts": recipe["max_attempts"],
             "scored_spr_job_budget_bytes": recipe["job_bytes"], "scored_spr_aggregate_budget_bytes": recipe["aggregate_bytes"],
             "scored_spr_tile_sites": recipe["tile_sites"], "scored_spr_max_active_sites": recipe["max_active_sites"],
             "scored_spr_max_node_site_work": recipe["max_node_site_work"], "workers_requested": 1, "workers_used": 1,
             "scored_spr_workers_requested": workers, "scored_spr_workers_used": workers,
             "scored_spr_submitted": count, "scored_spr_succeeded": count, "scored_spr_failed": 0, "scored_spr_cancelled": 0,
             "scored_spr_incumbent_score": binding["score"], "leaves": recipe["expected_leaves"],
             "baseline_nodes": binding["nodes"], "baseline_edges": binding["edges"], "baseline_leaves": binding["leaves"], "merge_workers_used": 1}
    for key, expected in exact.items():
        equals(key, expected)
    signature = {}
    fitch_fields = ("nodes", "edges", "leaves", "active_sites", "tiles", "dp_passes", "node_site_cells", "edge_site_cells",
                    "leaf_lookups", "source_score", "source_ua_score", "score", "ua_score", "mutations", "alleles",
                    "validation_nodes", "validation_edges", "validation_leaves", "validation_active_sites", "validation_score",
                    "validation_ua_score", "validation_tiles", "validation_node_site_cells", "validation_edge_site_cells",
                    "workspace_bytes", "payload_copied_bytes", "genome_branch_visits", "genome_leaf_visits",
                    "genome_shared_subtrees_skipped", "genome_shared_entries_skipped", "validation_workspace_bytes",
                    "validation_genome_branch_visits", "validation_genome_leaf_visits", "validation_genome_shared_subtrees_skipped",
                    "validation_genome_shared_entries_skipped")
    working_fields = ("attempted", "accepted", "rejected", "exhausted", "local_checks", "ancestor_steps", "initial_nodes", "initial_edges",
                      "live_nodes", "live_edges", "node_slots", "edge_slots", "planned_additional_node_slots", "inventory_growths",
                      "inventory_copied_bytes", "snapshot_calls", "snapshot_failures", "snapshot_plan_bytes", "snapshot_mutation_count_edges",
                      "snapshot_mutation_write_edges", "snapshot_mutation_count", "snapshot_mutation_write", "snapshot_transfer_roots",
                      "snapshot_transfer_source_branches", "snapshot_transfer_map_slots", "snapshot_transfer_map_bytes")

    def fitch_work(prefix, n, e):
        sites = number(prefix + "active_sites")
        leaves = recipe["expected_leaves"]
        if sites > recipe["max_active_sites"] or n * sites > recipe["max_node_site_work"]:
            raise ValueError("Fitch discovery exceeds the checked site/one-pass node-site bounds")
        tiles = (sites + recipe["tile_sites"] - 1) // recipe["tile_sites"]
        expected = {"nodes": n, "edges": e, "leaves": leaves, "dp_passes": 2, "tiles": 2 * tiles,
                    "node_site_cells": 2 * n * sites, "edge_site_cells": 2 * e * sites, "leaf_lookups": 2 * leaves * sites,
                    "validation_nodes": n, "validation_edges": e, "validation_leaves": leaves, "validation_active_sites": sites,
                    "validation_tiles": tiles, "validation_node_site_cells": n * sites, "validation_edge_site_cells": e * sites}
        for key, expected_value in expected.items():
            equals(prefix + key, expected_value)
        score, ua = number(prefix + "score"), number(prefix + "ua_score")
        if not ua <= score <= number(prefix + "source_score") or number(prefix + "source_ua_score") > number(prefix + "source_score"):
            raise ValueError("Fitch score/canonical endpoint bounds differ")
        for key, expected_value in (("mutations", score), ("alleles", score), ("validation_score", score), ("validation_ua_score", ua)):
            equals(prefix + key, expected_value)
        signature.update((prefix + field, values[prefix + field]) for field in fitch_fields)

    normalization = "scored_spr_normalization_"
    fitch_work(normalization, binding["nodes"], binding["edges"])
    equals(normalization + "score", binding["score"])
    equals(normalization + "ua_score", binding["ua_score"])
    budgets = ["scored_spr_controller_", normalization, "scored_spr_merge_", "scored_spr_export_"]
    outcomes, proposals = [], []
    scored = exhausted = working_virtual = snapshot_virtual = output_virtual = candidate_private_virtual = 0
    for logical_id in range(count):
        prefix = f"scored_spr_{logical_id}_"
        status = values[prefix + "status"]
        if status not in ("scored", "exhausted"):
            raise ValueError("successful round silently discarded a nonterminal/error/cancelled contender")
        scored += status == "scored"
        exhausted += status == "exhausted"
        for kind in ("work_", "output_"):
            budget_prefix = prefix + kind
            live, peak, scratch = (number(budget_prefix + field) for field in ("owned_live_bytes", "owned_peak_bytes", "scratch_owned_peak_bytes"))
            if not live <= peak <= recipe["job_bytes"] or scratch > peak or (status == "scored" and not live):
                raise ValueError("candidate private live/peak/scratch accounting violates its independent cap")
            budgets.append(budget_prefix)
        wv, sv, ov = (number(prefix + kind + "virtual_bytes") for kind in ("working_", "snapshot_", "output_"))
        expected_va = 4 << 30 if config["storage"] == "cdra" else 0
        if wv != expected_va or sv != (expected_va if status == "scored" else 0) or ov != (expected_va if status == "scored" else 0):
            raise ValueError("working versus retained snapshot/output graph arena geometry differs")
        working_virtual += wv
        snapshot_virtual += sv
        output_virtual += ov
        candidate_private_virtual += max(wv + sv, sv + ov)
        if status == "scored":
            suppressed = number(prefix + "suppressed")
            if suppressed not in (0, 1):
                raise ValueError("SPR suppression is not boolean")
            n = binding["nodes"] + 1 - suppressed
            equals(prefix + "new_parent", binding["nodes"])
            equals(prefix + "snapshot_nodes", n)
            equals(prefix + "snapshot_edges", n - 1)
            fitch_work(prefix, n, n - 1)
        else:
            for field in ("nodes", "edges", "score", "ua_score", "source_score", "snapshot_nodes", "snapshot_edges"):
                equals(prefix + field, 0)
        outcome = {key: number(prefix + key) for key in ("initial_state", "final_state", "attempted", "rejected", "accepted", "src", "dst", "source_score", "score", "ua_score", "error_code", "error_offset")}
        outcome.update(id=logical_id, status=status, campaign_seed=recipe["seed"],
                       selected=int(number("scored_spr_improved") and number("scored_spr_selected_id") == logical_id),
                       incumbent_score=number("scored_spr_incumbent_score"), improved=number("scored_spr_improved"),
                       selected_id=number("scored_spr_selected_id"), selected_slot=number("scored_spr_selected_slot"),
                       selected_score=number("scored_spr_selected_score"))
        outcomes.append(outcome)
        signature.update((prefix + field, str(value)) for field, value in outcome.items())
        for attempt in range(1, outcome["attempted"] + 1):
            p = prefix + f"proposal_{attempt}_"
            row = {key: number(p + key) for key in PROPOSAL_FIELDS if key not in ("id", "attempt")}
            row.update(id=logical_id, attempt=attempt)
            proposals.append(row)
            signature.update((p + key, str(value)) for key, value in row.items())
        for field in working_fields:
            number(prefix + "working_" + field)
            signature[prefix + "working_" + field] = values[prefix + "working_" + field]
        for field in ("old_parent", "old_destination_parent", "new_parent", "bridge_child", "suppressed", "removed_count", "new_count"):
            number(prefix + field)
            signature[prefix + field] = values[prefix + field]
        for kind in ("removed", "new"):
            for index in range(number(prefix + kind + "_count")):
                key = prefix + kind + f"_edge_{index}"
                number(key)
                signature[key] = values[key]
        for field, expected in (("attempted", outcome["attempted"]), ("accepted", outcome["accepted"]), ("rejected", outcome["rejected"]),
                                ("exhausted", int(status == "exhausted")), ("initial_nodes", binding["nodes"]), ("initial_edges", binding["edges"]),
                                ("planned_additional_node_slots", 1), ("inventory_growths", 0), ("inventory_copied_bytes", 0),
                                ("snapshot_calls", int(status == "scored")), ("snapshot_failures", 0), ("local_checks", int(status == "scored"))):
            equals(prefix + "working_" + field, expected)
        topology = binding["topology"]
        parents, children, parent_edges, root = (topology[key] for key in ("parents", "children", "parent_edges", "root"))
        ancestor_steps = 0
        for row in (row for row in proposals if row["id"] == logical_id):
            src, dst = row["src"], row["dst"]
            if (src >= binding["nodes"] or dst >= binding["nodes"] or src == root or dst == root or src == dst or src == topology["tree_root"]
                    or (len(children[parents[src]]) == 2 and (dst == parents[src] or parents[dst] == parents[src]))):
                continue
            ancestor = dst
            while ancestor != root:
                ancestor_steps += 1
                if ancestor == src:
                    break
                ancestor = parents[ancestor]
        equals(prefix + "working_ancestor_steps", ancestor_steps)
        if status == "scored":
            src, dst = outcome["src"], outcome["dst"]
            parent, destination_parent = parents[src], parents[dst]
            suppress = len(children[parent]) == 2
            bridge = next((child for child in children[parent] if child != src), MASK) if suppress else MASK
            for field, expected in (("old_parent", parent), ("old_destination_parent", destination_parent),
                                    ("new_parent", binding["nodes"]), ("bridge_child", bridge), ("suppressed", int(suppress)),
                                    ("removed_count", 4 if suppress else 2), ("new_count", 4 if suppress else 3)):
                equals(prefix + field, expected)
            removed = [parent_edges[src]] + ([parent_edges[parent], parent_edges[bridge]] if suppress else []) + [parent_edges[dst]]
            for index, edge_id in enumerate(removed):
                equals(prefix + f"removed_edge_{index}", edge_id)
            for index in range(4 if suppress else 3):
                equals(prefix + f"new_edge_{index}", binding["edges"] + index)
            for field, expected in (("live_nodes", binding["nodes"] + 1 - int(suppress)), ("live_edges", binding["edges"] + 1 - int(suppress)),
                                    ("node_slots", binding["nodes"] + 1), ("edge_slots", binding["edges"] + (4 if suppress else 3))):
                equals(prefix + "working_" + field, expected)
            for phase in ("count", "write"):
                equals(prefix + "working_snapshot_mutation_" + phase + "_edges", number(prefix + "snapshot_edges"))
                equals(prefix + "working_snapshot_mutation_" + phase, number(prefix + "source_score"))
    equals("scored_spr_scored", scored)
    equals("scored_spr_exhausted", exhausted)
    verify_proposal_records(binding["topology"], proposals, outcomes, recipe["seed"], count, recipe["max_attempts"])
    additions = 1 + number("scored_spr_improved")
    for key, expected in (("merge_graphs_added", additions), ("merge_add_calls", additions), ("merge_add_successes", additions),
                          ("merge_add_failures", 0), ("merge_add_samples", additions * recipe["expected_leaves"]),
                          ("merge_add_generated_names", 0), ("merge_add_rank_builds", 1), ("merge_add_rank_reuses", additions - 1),
                          ("merge_add_cycle_checks", additions), ("snapshot_calls", 1), ("snapshot_failures", 0),
                          ("snapshot_mutation_count_edges", number("edges")), ("snapshot_mutation_write_edges", number("edges"))):
        equals(key, expected)
    for key, value in values.items():
        if ((key.startswith("merge_add_") or key.startswith("snapshot_")) and not key.endswith("_seconds")
                and key not in ("snapshot_output_genome_branch_bytes", "snapshot_output_genome_index_bytes")):
            number(key)
            signature[key] = value
    for key in ("nodes", "edges", "leaves", "merge_graphs_added", "duplicate_nodes", "duplicate_edges"):
        signature[key] = str(number(key))
    for total, field in (("owned_live_bytes", "owned_live_bytes"), ("owned_peak_upper_bound_bytes", "owned_peak_bytes"),
                         ("scratch_peak_upper_bound_bytes", "scratch_owned_peak_bytes"), ("allocation_count", "allocation_count"),
                         ("tracked_copy_bytes", "tracked_copy_bytes")):
        equals(total, sum(number(prefix + field) for prefix in budgets))
    if number("owned_live_bytes") > number("owned_peak_upper_bound_bytes") or number("scratch_peak_upper_bound_bytes") > number("owned_peak_upper_bound_bytes"):
        raise ValueError("retained live or conservative scratch envelope exceeds independent-peak envelope")
    if number(normalization + "owned_peak_bytes") > recipe["normalization_bytes"]:
        raise ValueError("normalization exceeds its separately owned cap")
    equals("scored_spr_batch_controller_live_bytes", number("scored_spr_controller_owned_live_bytes"))
    equals("scored_spr_normalization_admission_bytes", number("scored_spr_controller_owned_live_bytes") + recipe["normalization_bytes"])
    retained_before_merge = sum(number(prefix + "owned_live_bytes") for prefix in budgets if prefix not in ("scored_spr_merge_", "scored_spr_export_"))
    equals("scored_spr_merge_budget_bytes", recipe["aggregate_bytes"] - retained_before_merge)
    equals("scored_spr_export_budget_bytes", recipe["aggregate_bytes"] - retained_before_merge - number("scored_spr_merge_owned_live_bytes"))
    equals("scored_spr_export_owned_live_bytes", 0)
    for stage in ("merge", "export"):
        if number(f"scored_spr_{stage}_owned_peak_bytes") > number(f"scored_spr_{stage}_budget_bytes"):
            raise ValueError("serial merge/export peak exceeds its residual budget cap")
    if number("owned_live_bytes") > recipe["aggregate_bytes"]:
        raise ValueError("actual aggregate retained live exceeds aggregate owned-memory cap")
    admission = (number("scored_spr_batch_controller_live_bytes") + number(normalization + "owned_live_bytes")
                 + 2 * count * recipe["job_bytes"] + number("scored_spr_control_bytes"))
    equals("aggregate_reserved_bytes", admission)
    if admission > recipe["aggregate_bytes"]:
        raise ValueError("round exceeded aggregate admission cap")
    queue = number("scored_spr_queue_bytes")
    if not queue or number("scored_spr_queue_capacity") != queue or number("scored_spr_runtime_virtual_bytes") != queue:
        raise ValueError("planned queue backing/capacity/virtual byte spans differ")
    for key in ("scored_spr_frame_bytes", "scored_spr_scope_bytes", "scored_spr_control_bytes"):
        if not number(key):
            raise ValueError("finite executor root backing is missing")
    if number("scored_spr_stack_bytes") < workers * (256 << 10):
        raise ValueError("worker stack backing omits admitted workers")
    source_incumbent = 2 * (4 << 30) if config["storage"] == "cdra" else 0
    retained = 2 * source_incumbent + snapshot_virtual + output_virtual
    candidate = source_incumbent + candidate_private_virtual + queue
    equals("virtual_arena_bytes", retained)
    equals("acquired_virtual_arena_bytes", retained + working_virtual + queue)
    equals("scored_spr_candidate_virtual_upper_bound_bytes", candidate)
    equals("virtual_arena_peak_upper_bound_bytes", max(candidate, retained))
    for key, value in values.items():
        if key.endswith("_seconds") and (not math.isfinite(float(value)) or float(value) < 0):
            raise ValueError(f"invalid nonnegative phase duration {key}")
    if (float(values["scored_spr_executor_prepare_seconds"]) + float(values["scored_spr_batch_seconds"])
            > float(values["scored_spr_dispatch_seconds"]) + 2e-8):
        raise ValueError("executor prepare/batch exceed containing dispatch wall time")
    if sum(float(values[key]) for key in ("input_seconds", "load_seconds", "scored_spr_normalization_seconds")) > float(values["source_stage_seconds"]) + 2e-8:
        raise ValueError("serial input/load/normalization exceed source-stage wall envelope")
    disjoint = ("source_stage_seconds", "scored_spr_dispatch_seconds", "scored_spr_reduction_seconds", "scored_spr_merge_seconds",
                "scored_spr_merge_snapshot_seconds", "scored_spr_final_validation_seconds", "export_seconds")
    if abs(sum(float(values[key]) for key in disjoint) - float(values["total_seconds"])) > 3e-8:
        raise ValueError("source/dispatch/reduction/merge/snapshot/validation/export do not partition whole wall time")
    return signature


def prove_exports(source, prefix, values, executables, invoke, recipe):
    """Actual complete SPR/Sankoff/selection/larch2 proofs, never hash-only.

    invoke(command,phase,logical_id=None,dump=False) must retain EVERY attempted
    child, including failures. It returns a run_command-compatible record.
    Large graph dumps may be retained outside tracked raw JSONL, but returned
    stdout must remain available until exact Graph comparison finishes.
    """
    source, prefix = Path(source), Path(prefix)
    incumbent, mapping = Path(f"{prefix}.incumbent.pb"), Path(f"{prefix}.incumbent.map")
    proof = {"artifacts": [], "normalization": None, "independent_replay": [], "independent_fitch": [],
             "proposal_selection": None, "independent_larch2_comparison": None}

    def checked(command, phase, logical_id=None, dump=False):
        record = invoke(command, phase, logical_id=logical_id, dump=dump)
        if record["returncode"] or record["timed_out"]:
            raise RuntimeError(f"independent {phase} failed: {record.get('stderr', '')}")
        return record

    def fitch(before, after, provenance, logical_id, phase):
        record = checked([str(executables["fitch_verifier"]), "--source", str(before), "--candidate", str(after),
                          "--map", str(provenance), "--id", str(logical_id), "--memory-bytes", str(recipe["aggregate_bytes"])],
                         phase, logical_id)
        if record["metrics"].get("verified") != "exact_fitch_sankoff":
            raise ValueError("independent native/map proof did not establish exact four-state Sankoff")
        prefix = "scored_spr_normalization_" if phase == "independent_normalization" else f"scored_spr_{logical_id}_"
        for field in ("nodes", "edges", "leaves", "active_sites", "source_score", "source_ua_score", "score", "ua_score"):
            if int(record["metrics"][field]) != int(values[prefix + field]):
                raise ValueError(f"independent actual-native {field} differs from in-memory {prefix}")
        if int(record["metrics"]["mutation_entries"]) != int(values[prefix + "mutations"]):
            raise ValueError("independent actual-native canonical mutation count differs")
        return record

    # Read the actual proposal/outcome files first, then cross-check their science
    # with every independently computed score below.
    selection = verify_proposals(prefix, incumbent, recipe["seed"], recipe["count"], recipe["max_attempts"])
    proof["artifacts"] += [identity(incumbent), identity(mapping), identity(Path(f"{prefix}.proposals.tsv")),
                           identity(Path(f"{prefix}.selection.tsv"))]
    proof["normalization"] = fitch(source, incumbent, mapping, 0, "independent_normalization")
    if int(proof["normalization"]["metrics"]["score"]) != selection["incumbent_score"]:
        raise ValueError("round baseline differs from independent normalized-source optimum")
    scores = {}
    for outcome in selection["outcomes"]:
        logical_id = outcome["id"]
        candidate_prefix = f"{prefix}.candidate-{logical_id}"
        snapshot, replay_log = Path(candidate_prefix + ".snapshot.pb"), Path(candidate_prefix + ".spr.tsv")
        native, provenance = Path(candidate_prefix + ".fitch.pb"), Path(candidate_prefix + ".fitch.map")
        artifacts = [snapshot, replay_log, native, provenance]
        if outcome["status"] == "exhausted":
            if any(path.exists() for path in artifacts):
                raise ValueError("exhausted proposal unexpectedly exports a candidate")
            continue
        replay_rows = table(replay_log, ("step", "src", "dst", "old_parent", "old_destination_parent", "new_parent", "bridge_child", "suppressed"))
        if len(replay_rows) != 1 or replay_rows[0]["step"] != 1 or (replay_rows[0]["src"], replay_rows[0]["dst"]) != (outcome["src"], outcome["dst"]):
            raise ValueError("accepted one-move replay differs from independently replayed proposal")
        replay = checked([str(executables["spr_verifier"]), "--memory-bytes", str(recipe["aggregate_bytes"]),
                          "--replay-log", str(replay_log), "--replay-step", "1", str(incumbent), str(snapshot)],
                         "independent_spr_replay", logical_id)
        if replay["metrics"].get("verified") != "exact_spr_replay" or int(replay["metrics"]["replayed_moves"]) != 1:
            raise ValueError("independent replay did not establish the complete one-move snapshot")
        for field in ("nodes", "edges"):
            if int(replay["metrics"][field]) != int(values[f"scored_spr_{logical_id}_snapshot_{field}"]):
                raise ValueError("independent pre-Fitch snapshot topology differs from CLI observations")
        proof["independent_replay"].append({"logical_id": logical_id, "run": replay})
        independent = fitch(snapshot, native, provenance, logical_id, "independent_candidate_fitch")
        scores[logical_id] = independent["metrics"]
        proof["independent_fitch"].append({"logical_id": logical_id, "run": independent})
        proof["artifacts"] += [identity(path) for path in artifacts]
    proof["proposal_selection"] = verify_proposals(prefix, incumbent, recipe["seed"], recipe["count"], recipe["max_attempts"], scores)
    # Parent/child arrays are reconstructed and completely checked, but need not
    # be copied into every manifest: actual native bytes remain the authority.
    proof["proposal_selection"]["topology"] = {key: selection["topology"][key] for key in ("nodes", "edges", "leaves", "root", "tree_root")}
    merged = Path(f"{prefix}.merged.pb")
    selected = [] if not selection["improved"] else [Path(f"{prefix}.candidate-{selection['selected_id']}.fitch.pb")]
    oracle = checked([str(executables["larch2"]), "--format", "native", "--merge", "--dump", str(incumbent), *map(str, selected)],
                     "independent_actual_larch2_merge", dump=True)
    actual = checked([str(executables["ogi"]), "--format", "native", "--memory-bytes", str(recipe["aggregate_bytes"]),
                      "--validate", "--dump", str(merged)], "independent_final_merged_dump", dump=True)
    proof["independent_larch2_comparison"] = compare(Graph(actual["stdout"]), Graph(oracle["stdout"]))
    proof["artifacts"].append(identity(merged))
    return proof

