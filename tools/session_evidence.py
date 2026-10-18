#!/usr/bin/env python3
"""Independent every-round scored-SPR journals and actual scientific proofs.

The timed checker independently replays proposal streams and parent-only SPR
topologies. The export prover additionally checks every actual native/map with
the independent SPR/Sankoff programs and compares the complete accumulated DAG
with larch2. Neither counts nor fingerprints replace those scientific checks.
"""
import math
from pathlib import Path
import re
import struct

from benchmark_spr import files_equal, identity
from compare_loaders import Graph, compare
from scored_spr_evidence import (MASK, PROPOSAL_FIELDS, SELECTION_FIELDS, keyed_seed,
                                 proposal_rejection, table, tree_topology, verify_proposals, verify_proposal_records)

SESSION_FIELDS = ("round", "previous_generation", "generation", "incumbent_score", "improved",
                  "selected_id", "selected_slot", "selected_score", "committed", "error_code", "error_offset")
REPLAY_FIELDS = ("step", "src", "dst", "old_parent", "old_destination_parent", "new_parent", "bridge_child", "suppressed")
FITCH_FIELDS = ("nodes", "edges", "leaves", "active_sites", "tiles", "dp_passes", "node_site_cells",
                "edge_site_cells", "leaf_lookups", "source_score", "source_ua_score", "score", "ua_score",
                "mutations", "alleles", "workspace_bytes", "payload_copied_bytes", "genome_branch_visits",
                "genome_leaf_visits", "genome_shared_subtrees_skipped", "genome_shared_entries_skipped",
                "validation_nodes", "validation_edges", "validation_leaves", "validation_active_sites",
                "validation_score", "validation_ua_score", "validation_tiles", "validation_node_site_cells",
                "validation_edge_site_cells", "validation_workspace_bytes", "validation_genome_branch_visits",
                "validation_genome_leaf_visits", "validation_genome_shared_subtrees_skipped",
                "validation_genome_shared_entries_skipped")
WORK_FIELDS = ("attempted", "accepted", "rejected", "exhausted", "local_checks", "ancestor_steps",
               "initial_nodes", "initial_edges", "live_nodes", "live_edges", "node_slots", "edge_slots",
               "planned_additional_node_slots", "inventory_growths", "inventory_copied_bytes", "snapshot_calls",
               "snapshot_failures", "snapshot_plan_bytes", "snapshot_mutation_count_edges", "snapshot_mutation_write_edges",
               "snapshot_mutation_count", "snapshot_mutation_write", "snapshot_transfer_roots",
               "snapshot_transfer_source_branches", "snapshot_transfer_map_slots", "snapshot_transfer_map_bytes")
BUDGET_FIELDS = ("owned_live_bytes", "owned_peak_bytes", "scratch_owned_peak_bytes", "allocation_count", "tracked_copy_bytes")


def candidate_prefix(round_index, logical_id):
    return f"session_round_{round_index}_scored_spr_{logical_id}_"


def replay_topology(source, move):
    """Parent/edge-ID SPR replay, independent of production working_tree."""
    n, e = source["nodes"], source["edges"]
    src, dst = move["src"], move["dst"]
    if proposal_rejection(source, src, dst)[0]:
        raise ValueError("reported accepted session move is independently invalid")
    parents, edges = list(source["parents"]), list(source["parent_edges"])
    ordered_children = [list(children) for children in source["children"]] + [[]]
    old, destination = parents[src], parents[dst]
    suppressed = len(source["children"][old]) == 2
    bridge = next((x for x in source["children"][old] if x != src), MASK) if suppressed else MASK
    expected = {"old_parent": old, "old_destination_parent": destination, "new_parent": n,
                "suppressed": int(suppressed), "bridge_child": bridge}
    if any(move[key] != value for key, value in expected.items()):
        raise ValueError("round candidate move differs from independent parent-only replay")
    active = set(range(n + 1))
    removed = [edges[src]]
    ordered_children[old].remove(src)
    ordered_children[destination].remove(dst)
    if suppressed:
        removed += [edges[old], edges[bridge]]
        ordered_children[parents[old]].remove(old)
        ordered_children[parents[old]].append(bridge)
        ordered_children[old].remove(bridge)
        parents[bridge], edges[bridge] = parents[old], e
        active.remove(old)
    removed.append(edges[dst])
    if "removed_count" in move:
        if move["removed_count"] != len(removed) or move["new_count"] != 3 + int(suppressed):
            raise ValueError("SPR removed/new edge dimensions differ")
        if any(move[f"removed_edge_{i}"] != edge for i, edge in enumerate(removed)):
            raise ValueError("SPR removed edge provenance differs")
        if any(move[f"new_edge_{i}"] != e + i for i in range(3 + int(suppressed))):
            raise ValueError("SPR appended edge provenance differs")
    parents.append(destination); edges.append(e + int(suppressed))
    parents[src] = parents[dst] = n
    edges[dst], edges[src] = e + int(suppressed) + 1, e + int(suppressed) + 2
    ordered_children[destination].append(n)
    ordered_children[n] = [dst, src]
    remap = {working: runtime for runtime, working in enumerate(sorted(active))}
    parent = [None if parents[x] is None else remap[parents[x]] for x in sorted(active)]
    # Native snapshot edges are grouped by ascending surviving parent runtime
    # ID, then by its preserved clade order. Stable WORKING edge provenance is
    # distinct from this fresh runtime edge inventory. New attachments follow
    # retained children; the graft's destination precedes its pruned source.
    children = [[remap[child] for child in ordered_children[x]] for x in sorted(active)]
    parent_edges, edge_index = [None] * len(parent), 0
    for siblings in children:
        for child in siblings:
            parent_edges[child] = edge_index
            edge_index += 1
    root = remap[source["root"]]
    return {"nodes": len(parent), "edges": len(parent) - 1, "parents": parent, "parent_edges": parent_edges,
            "children": children, "root": root, "tree_root": children[root][0], "leaves": source["leaves"]}


def identity_map(path, native, logical_id=0):
    topology = tree_topology(native)
    n, e = topology["nodes"], topology["edges"]
    data = Path(path).read_bytes()
    if (data[:8] != b"OGIFMAP1" or len(data) != 48 + 8 * (n + e)
            or struct.unpack_from("<5Q", data, 8) != (logical_id, n, e, n, e)
            or tuple(x[0] for x in struct.iter_unpack("<Q", data[48:])) != tuple(range(n)) + tuple(range(e))):
        raise ValueError("round source map is not the exact runtime identity binding")
    return topology


def verify_session_exports(prefix, recipe, proven_scores=None):
    """Check complete real ledgers and exact predecessor/winner native bytes."""
    prefix = Path(prefix)
    rows = table(Path(f"{prefix}.session.tsv"), SESSION_FIELDS)
    if len(rows) != recipe["search_rounds"] or [r["round"] for r in rows] != list(range(recipe["search_rounds"])):
        raise ValueError("session journal omits, duplicates or reorders bounded rounds")
    previous = Path(f"{prefix}.normalized.pb")
    generation, score, verified = 0, None, []
    for round_index, row in enumerate(rows):
        round_prefix = Path(f"{prefix}.round-{round_index}")
        incumbent = Path(f"{round_prefix}.incumbent.pb")
        if not files_equal(previous, incumbent):
            raise ValueError("actual round source is not the previous strict winner/incumbent")
        identity_map(Path(f"{round_prefix}.incumbent.map"), incumbent)
        proven = None if proven_scores is None else proven_scores[round_index]
        selection = verify_proposals(round_prefix, incumbent, keyed_seed(recipe["seed"], round_index),
                                     recipe["count"], recipe["max_attempts"], proven)
        if score is None:
            score = selection["incumbent_score"]
        next_generation = generation + int(selection["improved"])
        expected = {"previous_generation": generation, "generation": next_generation, "incumbent_score": score,
                    "improved": int(selection["improved"]), "selected_id": selection["selected_id"],
                    "selected_slot": selection["selected_id"] if selection["improved"] else 0,
                    "selected_score": selection["selected_score"], "committed": 1, "error_code": 0, "error_offset": 0}
        if selection["incumbent_score"] != score or any(row[key] != value for key, value in expected.items()):
            raise ValueError("session strict selection, predecessor, generation or commit journal differs")
        if selection["improved"]:
            previous = Path(f"{round_prefix}.candidate-{selection['selected_id']}.fitch.pb")
        generation, score = next_generation, selection["selected_score"]
        verified.append({"round": round_index, "journal": row, "source": str(incumbent), "proposal_selection": selection})
    return {"rounds": verified, "promotions": generation, "score": score}


def check_session(values, config, recipe, binding):
    """Complete timed science/work plus independently summed persistent budgets."""
    signature = {}

    def number(key):
        value = int(values[key])
        if value < 0:
            raise ValueError(f"negative unsigned session metric {key}")
        return value

    def equals(key, expected, deterministic=False):
        if number(key) != expected:
            raise ValueError(f"session metric {key} differs: {values[key]} != {expected}")
        if deterministic:
            signature[key] = str(expected)

    count, rounds, workers = recipe["count"], recipe["search_rounds"], config["scored_spr_workers"]
    if any(values[key] != expected for key, expected in {"operation": "scored_spr_session", "format": "native",
                                                       "storage": config["storage"], "genomes": config["genomes"]}.items()):
        raise ValueError("child did not execute the requested native session policy")
    exact = {"session_rounds": rounds, "session_candidates": count, "session_seed": recipe["seed"],
             "session_max_attempts": recipe["max_attempts"], "session_job_budget_bytes": recipe["job_bytes"],
             "session_merge_budget_bytes": recipe["merge_bytes"], "session_aggregate_budget_bytes": recipe["aggregate_bytes"],
             "session_tile_sites": recipe["tile_sites"], "session_max_active_sites": recipe["max_active_sites"],
             "session_max_node_site_work": recipe["max_node_site_work"], "session_normalization_count": 1,
             "session_attempted_rounds": rounds, "session_completed_rounds": rounds,
             "session_output_owner_slots": count + 1, "session_work_owner_slots": count,
             "session_workers_requested": workers, "session_workers_used": workers,
             "workers_requested": 1, "workers_used": 1, "merge_workers_used": 1,
             "baseline_nodes": binding["nodes"], "baseline_edges": binding["edges"], "baseline_leaves": binding["leaves"],
             "leaves": recipe["expected_leaves"], "session_initial_score": binding["score"], "session_source_budget_is_controller": 1}
    for key, expected in exact.items():
        equals(key, expected)

    def fitch(prefix, n, e):
        sites = number(prefix + "active_sites")
        if sites > recipe["max_active_sites"] or n * sites > recipe["max_node_site_work"]:
            raise ValueError("session Fitch work exceeds frozen admission bounds")
        tiles = (sites + recipe["tile_sites"] - 1) // recipe["tile_sites"]
        expected = {"nodes": n, "edges": e, "leaves": binding["leaves"], "dp_passes": 2, "tiles": 2 * tiles,
                    "node_site_cells": 2 * n * sites, "edge_site_cells": 2 * e * sites, "leaf_lookups": 2 * binding["leaves"] * sites,
                    "validation_nodes": n, "validation_edges": e, "validation_leaves": binding["leaves"],
                    "validation_active_sites": sites, "validation_tiles": tiles, "validation_node_site_cells": n * sites,
                    "validation_edge_site_cells": e * sites}
        for key, value in expected.items():
            equals(prefix + key, value)
        score, ua = number(prefix + "score"), number(prefix + "ua_score")
        if not ua <= score <= number(prefix + "source_score") or number(prefix + "source_ua_score") > number(prefix + "source_score"):
            raise ValueError("session Fitch endpoint/UA bounds differ")
        for key, value in (("mutations", score), ("alleles", score), ("validation_score", score), ("validation_ua_score", ua)):
            equals(prefix + key, value)
        for field in FITCH_FIELDS:
            signature[prefix + field] = str(number(prefix + field))

    fitch("session_normalization_", binding["nodes"], binding["edges"])
    equals("session_normalization_score", binding["score"])
    equals("session_normalization_ua_score", binding["ua_score"])
    topology, score, generation, additions = binding["topology"], binding["score"], 0, 1
    round_admissions = []
    expected_proposal_keys = set()
    last_output_budgets, last_work_budgets = {0: "session_normalization_"}, {}
    source_budget = "session_normalization_"
    incumbent_slot, output_graphs, work_graphs = 0, {0: "session_normalized_graph_"}, {}
    initial_graphs = ["session_source_graph_", "session_normalized_graph_", "session_merge_"]
    acquired = {field: sum(number(p + field) for p in initial_graphs + ["session_final_graph_"])
                for field in ("planned_bytes", "reserved_bytes", "metadata_bytes", "virtual_bytes")}
    stage_virtual = [sum(number(p + "virtual_bytes") for p in initial_graphs)]
    runtime_virtual = 0
    graph_fields = ("nodes", "edges", "mutations", "alleles", "planned_bytes", "reserved_bytes", "metadata_bytes", "index_bytes", "virtual_bytes")
    for round_index in range(rounds):
        rp = f"session_round_{round_index}_"
        for field in graph_fields:
            equals(rp + "source_" + field, number(output_graphs[incumbent_slot] + field))
        output_graphs = {incumbent_slot: output_graphs[incumbent_slot]}
        work_graphs = {}
        destinations = [slot for slot in range(count + 1) if slot != incumbent_slot]
        candidate_virtual = number("session_source_graph_virtual_bytes") + number("session_merge_virtual_bytes") + number(rp + "source_virtual_bytes")
        round_graphs = [rp + "source_"]
        for field, expected in (("previous_generation", generation), ("incumbent_score", score), ("committed", 1),
                                ("error_code", 0), ("error_offset", 0), ("submitted", count), ("succeeded", count),
                                ("failed", 0), ("cancelled", 0), ("workers_requested", workers), ("workers_used", workers),
                                ("merge_graphs_before", additions)):
            equals(rp + field, expected)
        outcomes, proposals, candidates = [], [], {}
        scored = exhausted = 0
        for logical_id in range(count):
            p = candidate_prefix(round_index, logical_id)
            status = values[p + "status"]
            if status not in ("scored", "exhausted"):
                raise ValueError("successful session hides a failed/cancelled/nonterminal candidate")
            scored += status == "scored"; exhausted += status == "exhausted"
            outcome = {key: number(p + key) for key in ("initial_state", "final_state", "attempted", "rejected", "accepted",
                       "src", "dst", "source_score", "score", "ua_score", "error_code", "error_offset")}
            outcome.update(id=logical_id, status=status, campaign_seed=keyed_seed(recipe["seed"], round_index),
                           selected=int(number(rp + "improved") and number(rp + "selected_id") == logical_id),
                           incumbent_score=score, improved=number(rp + "improved"), selected_id=number(rp + "selected_id"),
                           selected_slot=number(rp + "selected_slot"), selected_score=number(rp + "selected_score"))
            if not 1 <= outcome["attempted"] <= recipe["max_attempts"]:
                raise ValueError("session proposal count exceeds the bounded journal")
            outcomes.append(outcome)
            for key, value in outcome.items():
                signature[p + key] = str(value)
            for attempt in range(1, outcome["attempted"] + 1):
                pp = p + f"proposal_{attempt}_"
                proposal = {key: number(pp + key) for key in PROPOSAL_FIELDS if key not in ("id", "attempt")}
                proposal.update(id=logical_id, attempt=attempt); proposals.append(proposal)
                signature.update((pp + key, str(value)) for key, value in proposal.items())
                expected_proposal_keys.update(pp + key for key in PROPOSAL_FIELDS if key not in ("id", "attempt"))
            for kind, slot, observations in (("work_", logical_id, last_work_budgets),
                                             ("output_", destinations[logical_id], last_output_budgets)):
                bp = p + kind
                live, peak, scratch = (number(bp + field) for field in BUDGET_FIELDS[:3])
                if not live <= peak <= recipe["job_bytes"] or scratch > peak:
                    raise ValueError("historical candidate private budget exceeds its persistent cap")
                previous_observation = observations.get(slot)
                if previous_observation:
                    for field in BUDGET_FIELDS[1:]:
                        if number(bp + field) < number(previous_observation + field):
                            raise ValueError("persistent slot cumulative peak/copy/allocation counters went backwards")
                observations[slot] = bp
            for field in WORK_FIELDS:
                signature[p + "working_" + field] = str(number(p + "working_" + field))
            for field, expected in (("attempted", outcome["attempted"]), ("accepted", outcome["accepted"]),
                                    ("rejected", outcome["rejected"]), ("exhausted", int(status == "exhausted")),
                                    ("initial_nodes", topology["nodes"]), ("initial_edges", topology["edges"]),
                                    ("planned_additional_node_slots", 1), ("inventory_growths", 0), ("inventory_copied_bytes", 0),
                                    ("snapshot_calls", int(status == "scored")), ("snapshot_failures", 0), ("local_checks", int(status == "scored"))):
                equals(p + "working_" + field, expected)
            if status == "scored":
                move = {key: number(p + key) for key in ("src", "dst", "old_parent", "old_destination_parent", "new_parent",
                                                        "bridge_child", "suppressed", "removed_count", "new_count")}
                if move["removed_count"] not in (2, 4) or move["new_count"] not in (3, 4):
                    raise ValueError("session SPR edge journal count is impossible")
                for kind in ("removed", "new"):
                    for i in range(move[kind + "_count"]):
                        move[kind + f"_edge_{i}"] = number(p + kind + f"_edge_{i}")
                candidate = replay_topology(topology, move); candidates[logical_id] = candidate
                for field, value in move.items():
                    signature[p + field] = str(value)
                n, e = candidate["nodes"], candidate["edges"]
                equals(p + "snapshot_nodes", n); equals(p + "snapshot_edges", e)
                fitch(p, n, e)
                output_graphs[destinations[logical_id]], work_graphs[logical_id] = p + "output_", p + "snapshot_"
                for phase in ("count", "write"):
                    equals(p + "working_snapshot_mutation_" + phase + "_edges", e)
                    equals(p + "working_snapshot_mutation_" + phase, outcome["source_score"])
            else:
                for field in ("nodes", "edges", "snapshot_nodes", "snapshot_edges", "score", "ua_score", "source_score"):
                    equals(p + field, 0)
            expected_arena = (4 << 30) if config["storage"] == "cdra" else 0
            equals(p + "working_virtual_bytes", expected_arena)
            for kind in ("snapshot_", "output_"):
                equals(p + kind + "virtual_bytes", expected_arena if status == "scored" else 0)
            candidate_virtual += max(number(p + "working_virtual_bytes") + number(p + "snapshot_virtual_bytes"),
                                     number(p + "snapshot_virtual_bytes") + number(p + "output_virtual_bytes"))
            for kind in ("working_", "snapshot_", "output_"):
                round_graphs.append(p + kind)
                for field in acquired:
                    acquired[field] += number(p + kind + field)
        selection = verify_proposal_records(topology, proposals, outcomes, keyed_seed(recipe["seed"], round_index), count, recipe["max_attempts"])
        equals(rp + "scored", scored); equals(rp + "exhausted", exhausted)
        improved = int(selection["improved"])
        score = selection["selected_score"]; generation += improved; additions += improved
        if improved:
            topology = candidates[selection["selected_id"]]
            incumbent_slot = destinations[selection["selected_id"]]
        for field, expected in (("generation", generation), ("score", score), ("promoted", improved), ("merge_graphs_after", additions)):
            equals(rp + field, expected, True)
        for field in ("previous_generation", "incumbent_score", "committed", "improved", "selected_id", "selected_slot", "selected_score"):
            signature[rp + field] = str(number(rp + field))
        reservation = number(rp + "aggregate_reserved_bytes")
        if reservation != number(rp + "batch_aggregate_reserved_bytes") + recipe["merge_bytes"] or reservation > recipe["aggregate_bytes"]:
            raise ValueError("session batch admission omits fixed merge LIMIT reservation")
        round_admissions.append(reservation)
        expected_batch = (number("session_controller_owned_live_bytes") + number(source_budget + "owned_live_bytes")
                          + 2 * count * recipe["job_bytes"] + number(rp + "control_bytes"))
        equals(rp + "batch_aggregate_reserved_bytes", expected_batch)
        if improved:
            source_budget = candidate_prefix(round_index, selection["selected_id"]) + "output_"
        queue = number(rp + "queue_bytes")
        if not queue or number(rp + "queue_capacity") != queue or number(rp + "stack_bytes") < workers * (256 << 10):
            raise ValueError("session executor queue/stack admission differs")
        if any(not number(rp + field) for field in ("frame_bytes", "scope_bytes", "control_bytes")):
            raise ValueError("session executor roots have missing finite backing")
        for field in acquired:
            runtime = number(rp + field) - sum(number(p + field) for p in round_graphs)
            if runtime < 0:
                raise ValueError("session acquired geometry is smaller than its actual graph owners")
            acquired[field] += runtime
            if field == "virtual_bytes":
                if runtime != queue:
                    raise ValueError("session runtime acquired arena differs from planned queue backing")
                runtime_virtual += runtime
        retained = sum(number(p + "virtual_bytes") for p in ["session_source_graph_", "session_merge_"] + list(output_graphs.values()) + list(work_graphs.values()))
        equals(rp + "retained_virtual_bytes", retained)
        stage_virtual += [candidate_virtual + queue, retained]
        if number(rp + "owned_live_bytes") > recipe["aggregate_bytes"]:
            raise ValueError("round retained current exceeds aggregate cap")
    for key, expected in (("session_promotions", generation), ("session_generation", generation), ("session_score", score),
                          ("merge_graphs_added", additions), ("merge_add_calls", additions), ("merge_add_successes", additions),
                          ("merge_add_failures", 0), ("merge_add_samples", additions * binding["leaves"]),
                          ("merge_add_generated_names", 0), ("merge_add_rank_builds", 1), ("merge_add_rank_reuses", additions - 1),
                          ("merge_add_cycle_checks", additions), ("snapshot_calls", 1), ("snapshot_failures", 0)):
        equals(key, expected, True)
    actual_proposal_keys = {key for key in values if key.startswith("session_round_") and "_proposal_" in key and not key.endswith("_seconds")}
    if actual_proposal_keys != expected_proposal_keys:
        raise ValueError("session metric stream contains missing/extra/unknown proposal records")
    actual_statuses = {key for key in values if re.fullmatch(r"session_round_\d+_scored_spr_\d+_status", key)}
    expected_statuses = {candidate_prefix(r, i) + "status" for r in range(rounds) for i in range(count)}
    if actual_statuses != expected_statuses:
        raise ValueError("session metric stream contains unknown/missing candidate outcomes")
    # CLI admits a fresh final budget with exactly all remaining capacity. Its
    # LIMIT admission reaches the aggregate cap even though actual allocation
    # is much smaller; it is distinct from every per-round batch reservation.
    equals("session_aggregate_admission_bytes", recipe["aggregate_bytes"])
    equals("aggregate_reserved_bytes", recipe["aggregate_bytes"])
    budgets = ["session_controller_", "session_merge_", "session_final_", "session_export_"]
    budgets += [f"session_output_slot_{i}_" for i in range(count + 1)] + [f"session_work_slot_{i}_" for i in range(count)]
    for p in budgets:
        live, peak, scratch = (number(p + field) for field in BUDGET_FIELDS[:3])
        cap = recipe["job_bytes"] if "_slot_" in p else recipe["merge_bytes"] if p == "session_merge_" else recipe["aggregate_bytes"]
        if not live <= peak <= cap or scratch > peak:
            raise ValueError("session persistent budget current/peak/scratch violates its quota")
        if "_slot_" in p:
            equals(p + "limit_bytes", recipe["job_bytes"])
    for total, field in (("owned_live_bytes", "owned_live_bytes"), ("owned_peak_upper_bound_bytes", "owned_peak_bytes"),
                         ("scratch_peak_upper_bound_bytes", "scratch_owned_peak_bytes"), ("allocation_count", "allocation_count"),
                         ("tracked_copy_bytes", "tracked_copy_bytes")):
        equals(total, sum(number(p + field) for p in budgets))
    equals("session_merge_limit_bytes", recipe["merge_bytes"])
    equals("session_export_owned_live_bytes", 0)
    if number("owned_live_bytes") > recipe["aggregate_bytes"] or number("owned_live_bytes") > number("owned_peak_upper_bound_bytes"):
        raise ValueError("session aggregate retained current exceeds cap/independent peaks")
    retained_without_final = number("owned_live_bytes") - number("session_final_owned_live_bytes")
    equals("session_final_budget_bytes", recipe["aggregate_bytes"] - retained_without_final)
    equals("session_final_limit_bytes", number("session_final_budget_bytes"))
    if number("session_final_owned_peak_bytes") > number("session_final_budget_bytes"):
        raise ValueError("session final graph peak exceeds its actual fresh quota")
    global_export_fields = ("session_initial_export_budget_bytes", "session_final_export_budget_bytes",
                            "session_export_limit_bytes") + tuple("session_export_" + field for field in BUDGET_FIELDS)
    if any(key not in values for key in global_export_fields):
        raise ValueError("session omits mandatory global export accounting")
    expected_round_quotas = {f"session_round_{r}_export_budget_bytes" for r in range(rounds)}
    actual_round_quotas = {key for key in values if key.startswith("session_round_") and key.endswith("_export_budget_bytes")}
    no_exports = all(number(key) == 0 for key in global_export_fields)
    if no_exports:
        if actual_round_quotas:
            raise ValueError("session without exports invents per-round export quotas")
        export_quotas = [0]
    else:
        if actual_round_quotas != expected_round_quotas:
            raise ValueError("proof-export session omits or invents a per-round export quota")
        export_quotas = [number("session_initial_export_budget_bytes"), number("session_final_export_budget_bytes")]
        export_quotas += [number(f"session_round_{r}_export_budget_bytes") for r in range(rounds)]
        if not all(export_quotas):
            raise ValueError("proof-export session has incomplete initial/round/final export accounting")
    equals("session_export_limit_bytes", max(export_quotas))
    if number("session_export_owned_peak_bytes") > max(export_quotas):
        raise ValueError("session disjoint export peak exceeds its actual maximum phase quota")
    if not max(export_quotas):
        for field in BUDGET_FIELDS:
            equals("session_export_" + field, 0)
    for kind, observations in (("output", last_output_budgets), ("work", last_work_budgets)):
        for slot, previous_observation in observations.items():
            for field in BUDGET_FIELDS:
                equals(f"session_{kind}_slot_{slot}_" + field, number(previous_observation + field))
    for field in graph_fields:
        equals("session_incumbent_graph_" + field, number(output_graphs[incumbent_slot] + field))
    retained_graphs = ["session_source_graph_", "session_merge_", "session_final_graph_"] + list(output_graphs.values()) + list(work_graphs.values())
    for total, field in (("index_bytes", "index_bytes"), ("virtual_arena_bytes", "virtual_bytes")):
        equals(total, sum(number(p + field) for p in retained_graphs))
    for total, field in (("planned_bytes", "planned_bytes"), ("reserved_bytes", "reserved_bytes"),
                         ("metadata_bytes", "metadata_bytes"), ("acquired_virtual_arena_bytes", "virtual_bytes")):
        equals(total, acquired[field])
    equals("session_runtime_virtual_bytes", runtime_virtual)
    stage_virtual.append(number("virtual_arena_bytes"))
    equals("virtual_arena_peak_upper_bound_bytes", max(stage_virtual))
    if max(stage_virtual) > recipe.get("address_space_bytes", 96 << 30):
        raise ValueError("session live-stage arena envelope exceeds process address-space cap")
    for key, value in values.items():
        if key.endswith("_seconds") and (not math.isfinite(float(value)) or float(value) < 0):
            raise ValueError("invalid session phase duration")
        if (key.startswith("merge_add_") or key.startswith("snapshot_")) and not key.endswith("_seconds"):
            signature[key] = str(number(key))
    for key in ("nodes", "edges", "leaves", "duplicate_nodes", "duplicate_edges"):
        signature[key] = str(number(key))
    def seconds(key):
        return float(values[key])
    tolerance = 2e-7
    round_seconds = sum(seconds(f"session_round_{r}_total_seconds") for r in range(rounds))
    for r in range(rounds):
        rp = f"session_round_{r}_"
        contained = sum(seconds(rp + phase + "_seconds") for phase in ("retirement", "selection", "merge", "executor_prepare", "batch"))
        if contained > seconds(rp + "total_seconds") + tolerance:
            raise ValueError("session round synchronous phases exceed containing wall time")
        for i in range(count):
            cp = candidate_prefix(r, i)
            candidate_phases = ("initialize", "proposal", "snapshot", "snapshot_verify", "snapshot_semantics", "fitch_prepare", "total", "validation_total")
            if sum(seconds(cp + phase + "_seconds") for phase in candidate_phases) > seconds(cp + "candidate_total_seconds") + tolerance:
                raise ValueError("session candidate synchronous phases exceed its containing wall time")
    batch_min = sum(seconds(f"session_round_{r}_{phase}_seconds") for r in range(rounds) for phase in ("executor_prepare", "batch"))
    batch_max = round_seconds - sum(seconds(f"session_round_{r}_{phase}_seconds") for r in range(rounds) for phase in ("retirement", "selection", "merge"))
    if not batch_min - tolerance <= seconds("session_candidate_seconds") <= batch_max + tolerance:
        raise ValueError("session candidate batch cost differs from disjoint synchronous round phases")
    round_merge = sum(seconds(f"session_round_{r}_merge_seconds") for r in range(rounds))
    initial_merge = seconds("session_merge_seconds") - round_merge
    source_parts = sum(seconds(key) for key in ("input_seconds", "load_seconds", "session_normalization_seconds")) + initial_merge
    if initial_merge < -tolerance or source_parts > seconds("source_stage_seconds") + tolerance:
        raise ValueError("session source/initial merge phases exceed their wall envelope")
    retirement = sum(seconds(f"session_round_{r}_retirement_seconds") for r in range(rounds))
    if abs(retirement - seconds("session_retirement_seconds")) > tolerance:
        raise ValueError("session retirement time repeats or loses a round")
    disjoint = sum(seconds(key) for key in ("source_stage_seconds", "session_merge_snapshot_seconds",
                   "session_final_validation_seconds", "export_seconds", "session_controller_overhead_seconds")) + round_seconds
    if abs(disjoint - seconds("total_seconds")) > tolerance:
        raise ValueError("session disjoint phases do not partition whole wall time")
    return signature


def prove_session_exports(source, prefix, values, executables, invoke, recipe):
    """Fresh independent proofs for all actual candidates and accumulated DAG."""
    source, prefix = Path(source), Path(prefix)
    proof = {"artifacts": [], "normalization": None, "rounds": [], "independent_larch2_comparison": None}

    def checked(command, phase, logical_id=None, dump=False, round_index=None):
        record = invoke(command, phase, logical_id=logical_id, dump=dump, round_index=round_index)
        if record["returncode"] or record["timed_out"]:
            raise RuntimeError(f"independent session {phase} failed: {record.get('stderr', '')}")
        return record

    def fitch(before, after, provenance, logical_id, metric_prefix, phase, round_index=None):
        record = checked([str(executables["fitch_verifier"]), "--source", str(before), "--candidate", str(after),
                          "--map", str(provenance), "--id", str(logical_id), "--memory-bytes", str(recipe["aggregate_bytes"])],
                         phase, logical_id, round_index=round_index)
        if record["metrics"].get("verified") != "exact_fitch_sankoff":
            raise ValueError("session native/map proof did not establish exact Sankoff")
        for field in ("nodes", "edges", "leaves", "active_sites", "source_score", "source_ua_score", "score", "ua_score"):
            if int(record["metrics"][field]) != int(values[metric_prefix + field]):
                raise ValueError("actual session Fitch science differs from complete in-memory observation")
        if int(record["metrics"]["mutation_entries"]) != int(values[metric_prefix + "mutations"]):
            raise ValueError("actual session canonical mutation inventory differs")
        return record

    normalized, mapping = Path(f"{prefix}.normalized.pb"), Path(f"{prefix}.normalized.map")
    proof["normalization"] = fitch(source, normalized, mapping, 0, "session_normalization_", "independent_normalization")
    proof["artifacts"] += [identity(normalized), identity(mapping), identity(Path(f"{prefix}.session.tsv"))]
    preliminary = verify_session_exports(prefix, recipe)
    if int(proof["normalization"]["metrics"]["score"]) != preliminary["rounds"][0]["journal"]["incumbent_score"]:
        raise ValueError("session initial incumbent differs from independently normalized optimum")
    winners, proven_scores = [normalized], {}
    for row in preliminary["rounds"]:
        round_index, selection = row["round"], row["proposal_selection"]
        rp, incumbent = Path(f"{prefix}.round-{round_index}"), Path(row["source"])
        current = {"round": round_index, "source": identity(incumbent), "journal": row["journal"],
                   "independent_fitch": [], "independent_replay": [], "proposal_selection": None}
        proof["artifacts"] += [identity(incumbent), identity(Path(f"{rp}.incumbent.map")),
                               identity(Path(f"{rp}.proposals.tsv")), identity(Path(f"{rp}.selection.tsv"))]
        scores = {}
        for outcome in selection["outcomes"]:
            logical_id = outcome["id"]
            cp = Path(f"{rp}.candidate-{logical_id}")
            snapshot, replay = Path(f"{cp}.snapshot.pb"), Path(f"{cp}.spr.tsv")
            output, provenance = Path(f"{cp}.fitch.pb"), Path(f"{cp}.fitch.map")
            artifacts = (snapshot, replay, output, provenance)
            if outcome["status"] == "exhausted":
                if any(path.exists() for path in artifacts):
                    raise ValueError("exhausted session candidate invents exported scientific artifacts")
                continue
            moves = table(replay, REPLAY_FIELDS)
            if len(moves) != 1 or moves[0]["step"] != 1 or (moves[0]["src"], moves[0]["dst"]) != (outcome["src"], outcome["dst"]):
                raise ValueError("actual accepted session move differs from proposal ledger")
            checked_replay = checked([str(executables["spr_verifier"]), "--memory-bytes", str(recipe["aggregate_bytes"]),
                                      "--replay-log", str(replay), "--replay-step", "1", str(incumbent), str(snapshot)],
                                     "independent_spr_replay", logical_id, round_index=round_index)
            if checked_replay["metrics"].get("verified") != "exact_spr_replay" or int(checked_replay["metrics"]["replayed_moves"]) != 1:
                raise ValueError("actual session pre-Fitch snapshot lacks complete SPR replay proof")
            for field in ("nodes", "edges"):
                if int(checked_replay["metrics"][field]) != int(values[candidate_prefix(round_index, logical_id) + "snapshot_" + field]):
                    raise ValueError("actual session snapshot dimensions differ")
            current["independent_replay"].append({"logical_id": logical_id, "run": checked_replay})
            independent = fitch(snapshot, output, provenance, logical_id, candidate_prefix(round_index, logical_id),
                                "independent_candidate_fitch", round_index)
            current["independent_fitch"].append({"logical_id": logical_id, "run": independent})
            scores[logical_id] = independent["metrics"]
            proof["artifacts"] += [identity(path) for path in artifacts]
        proven_scores[round_index] = scores
        checked_selection = verify_proposals(rp, incumbent, keyed_seed(recipe["seed"], round_index),
                                            recipe["count"], recipe["max_attempts"], scores)
        current["proposal_selection"] = {**checked_selection,
            "topology": {key: checked_selection["topology"][key] for key in ("nodes", "edges", "leaves", "root", "tree_root")}}
        if checked_selection["improved"]:
            winners.append(Path(f"{rp}.candidate-{checked_selection['selected_id']}.fitch.pb"))
        proof["rounds"].append(current)
    complete = verify_session_exports(prefix, recipe, proven_scores)
    if complete["promotions"] != int(values["session_promotions"]) or complete["score"] != int(values["session_score"]):
        raise ValueError("independently proven session promotion chain differs from CLI")
    merged = Path(f"{prefix}.merged.pb")
    oracle = checked([str(executables["larch2"]), "--format", "native", "--merge", "--dump", *map(str, winners)],
                     "independent_actual_larch2_merge", dump=True)
    actual = checked([str(executables["ogi"]), "--format", "native", "--memory-bytes", str(recipe["aggregate_bytes"]),
                      "--validate", "--dump", str(merged)], "independent_final_merged_dump", dump=True)
    proof["independent_larch2_comparison"] = compare(Graph(actual["stdout"]), Graph(oracle["stdout"]))
    proof["accumulated_inputs"] = [identity(path) for path in winners]
    proof["promotions"], proof["score"] = complete["promotions"], complete["score"]
    proof["artifacts"].append(identity(merged))
    return proof
