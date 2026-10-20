#!/usr/bin/env python3
"""Campaign32: sixteen immutable-source trajectories using four live owners.

Twelve exact-byte proof children precede four warmups and eight export-free
measurements. P1/P4 compare identical bounded science, not different coverage.
Every terminal observation is retained in compressed JSONL before validation.
"""
import argparse
import csv
from datetime import datetime, timezone
import gzip
import json
import math
import os
from pathlib import Path
import platform
import re
import sys
import traceback

from anchor_evidence import read_anchor_map
from anchored_retained_evidence import (boundary_rows, check_compact_final_working,
    check_initial, chosen_assignment, source_clades)
from anchored_retained_groups_evidence import (AssignmentCache, TRIAL_FIELDS, WAVE_FIELDS,
    all_trials, all_waves, begin_trajectory, journal_text, replay_group_wave,
    root_geometry, sample_prefix, steps, trajectory_ids, trial_rows, publication_requested, publications)
import benchmark_anchored_retained_session as session
import benchmark_anchored_retained_spr as anchored
import benchmark_retained_spr as retained
from benchmark_loaders import build_identity, source_identity
from benchmark_sampling_session import digest_signature, require_ints
from benchmark_sampling_view import CONSUMER_FIELDS
from benchmark_scored_spr import same_sources, validate_native_measurements
from benchmark_spr import files_equal, identity, run_command
from benchmark_streaming_fitch import check_projection
from benchmark_working_fitch import parse_sparse_tree
from scored_spr_evidence import keyed_seed

SCHEMA = "ogi-phylo-anchored-retained-groups-measurement-v1"
P = "anchored_retained_groups_"
CONFIGURATIONS = [dict(storage=pool, workers=workers, leaf_access="stream")
    for pool in ("chain", "cdra") for workers in (1, 4)]
# Frozen before acquisition. Original four roots come first. Real roots are
# distinct; 175 is nested in8 and2141 in2770. Tiny repetition is intentional.
ROOTS = {"tiny": [1, 2] * 8,
    "real10k": [8, 10, 13, 17, 175, 188, 193, 491, 2675, 7781, 308, 5478, 5463, 4767, 5932, 5464],
    "full20b": [2770, 4163, 6936, 8212, 2141, 318, 177, 10326, 109794, 146334, 33690,
        268521, 76202, 560825, 164037, 469489]}
ASSIGNMENTS = AssignmentCache()
configure_oracles = session.configure_oracles


def fixed_recipe():
    return {**session.fixed_recipe(), "groups": 4, "width": 4, "count": 16}


def command_for(executable, source, config, recipe, roots, prefix=None):
    command = [str(executable), "--initialization", "borrowed", "--leaf-access", config["leaf_access"],
        "--storage", config["storage"], "--genomes", recipe["genomes"], "--workers", str(config["workers"]),
        "--roots", ",".join(map(str, roots))]
    if "publication_stride" in config:
        command += ["--publication-stride", str(config["publication_stride"])]
    for name in ("source_bytes", "controller_bytes", "seed_bytes", "working_bytes", "score_bytes", "merge_bytes", "output_bytes",
            "aggregate_bytes", "source_max_nodes", "source_max_leaves", "max_nodes", "max_leaves", "tile_sites",
            "max_active_sites", "max_node_site_work", "generation", "waves", "trials", "spr_seed", "attempts"):
        command += ["--" + name.replace("_", "-"), str(recipe[name])]
    if prefix is not None:
        command += ["--save-prefix", str(prefix)]
    return [*command, str(source)]


def immediate_binding(path):
    """Bind only immediate complete C31 actual TREE bytes; never walk history."""
    prior = json.loads(Path(path).read_text())
    if prior.get("schema") != session.SCHEMA or prior.get("status") != "complete":
        raise ValueError("complete immediate C31 manifest required")
    result = {"proof_manifest": identity(Path(path)), "datasets": {}}
    recipe = fixed_recipe()
    for label, roots in ROOTS.items():
        old = prior["input_binding"]["datasets"][label]
        actual = identity(Path(old["source"]["path"]))
        if actual != old["source"] or old["roots"] != session.ROOTS[label]:
            raise ValueError("actual immediate source TREE bytes or original roots changed")
        clades = source_clades(Path(actual["path"]), roots, recipe["source_max_nodes"], recipe["max_nodes"])
        if any(any(clade[field] != old[field] for field in ("nodes", "edges", "leaves")) for clade in clades.values()):
            raise ValueError("actual packed source TREE dimensions differ")
        geometry = root_geometry(clades, roots, recipe)
        if label != "tiny" and (geometry["unique_roots"] != 16 or not geometry["nested_root_index_pairs"]):
            raise ValueError("real root recipe lacks sixteen distinct roots and explicit nesting")
        result["datasets"][label] = {"source": actual, "roots": roots, "root_geometry": geometry,
            **{field: old[field] for field in ("nodes", "edges", "leaves")}}
    return result


def _query_prefixes(prefix, recipe):
    return session._query_prefixes(prefix, recipe)


def check_resources(values, config, recipe, binding):
    ep = "epoch_0_"
    quota = sum(recipe[name + "_bytes"] for name in ("source", "controller", "merge", "output"))
    quota += recipe["width"] * sum(recipe[name + "_bytes"] for name in ("seed", "working", "score"))
    if quota > recipe["aggregate_bytes"]:
        raise ValueError("four physical-owner quotas exceed aggregate admission")
    for prefix in (P, ep):
        require_ints(values, {prefix + "aggregate_reserved_bytes": quota,
            prefix + "aggregate_limit_bytes": recipe["aggregate_bytes"]})
    require_ints(values, {ep + "source_" + field: binding[field] for field in ("nodes", "edges", "leaves")})
    require_ints(values, {ep + "source_encoded_bytes": binding["source"]["bytes"]})
    owners = {name + "_budget": recipe[name + "_bytes"] for name in ("source", "controller", "merge", "output")}
    owners.update({f"physical_slot_{slot}_{phase}_budget": recipe[phase + "_bytes"]
        for slot in range(recipe["width"]) for phase in ("seed", "working", "score")})
    summaries = {"owned_live_bytes": "owned_live_bytes", "owned_peak_upper_bound_bytes": "owned_peak_bytes",
        "scratch_peak_upper_bound_bytes": "scratch_peak_bytes", "allocation_count": "allocation_count", "tracked_copy_bytes": "tracked_copy_bytes"}
    for owner, limit in owners.items():
        prefix = ep + owner + "_"
        require_ints(values, {prefix + "limit_bytes": limit})
        live, peak, scratch = (int(values[prefix + field]) for field in ("owned_live_bytes", "owned_peak_bytes", "scratch_peak_bytes"))
        if not 0 <= live <= peak <= limit or not 0 <= scratch <= peak:
            raise ValueError("one cumulative physical owner exceeds live/peak/scratch quota")
        if "_seed_budget" in owner:
            require_ints(values, {prefix + field: 0 for field in summaries.values()})
    for summary, field in summaries.items():
        expected = sum(int(values[ep + owner + "_" + field]) for owner in owners)
        require_ints(values, {ep + summary: expected, P + summary: expected})
    if not 0 < int(values[ep + "owned_live_bytes"]) <= int(values[ep + "owned_peak_upper_bound_bytes"]) <= quota:
        raise ValueError("whole physical-owner envelope exceeds complete quota")
    if not 0 < int(values[ep + "aggregate_admission_bytes"]) <= recipe["aggregate_bytes"]:
        raise ValueError("actual aggregate admission exceeds cap")
    for slot in range(recipe["width"]):
        for phase in ("seed", "working", "score"):
            previous = None
            for wave, group, local in steps(recipe):
                logical = recipe["start"] + group * recipe["width"] + slot
                prefix = sample_prefix(0, wave, logical) + phase + "_budget_"
                require_ints(values, {prefix + "limit_bytes": recipe[phase + "_bytes"]})
                current = {field: int(values[prefix + field]) for field in ("allocation_count", "tracked_copy_bytes", "owned_peak_bytes", "scratch_peak_bytes")}
                live = int(values[prefix + "owned_live_bytes"])
                if not 0 <= live <= current["owned_peak_bytes"] <= recipe[phase + "_bytes"] or not 0 <= current["scratch_peak_bytes"] <= current["owned_peak_bytes"]:
                    raise ValueError("one wave exceeds its physical private quota")
                before = {field: current[field] - int(values[prefix + delta]) for field, delta in
                    (("allocation_count", "allocation_delta"), ("tracked_copy_bytes", "tracked_copy_delta_bytes"))}
                if any(value < 0 for value in before.values()):
                    raise ValueError("wave allocation/copy delta exceeds cumulative history")
                if previous is not None:
                    # The baseline precedes group replacement: all later
                    # initialization work belongs to the next wave's delta.
                    if any(before[field] != previous[field] for field in before):
                        raise ValueError("physical-slot history reset or per-wave delta skipped work")
                    if any(current[field] < previous[field] for field in ("owned_peak_bytes", "scratch_peak_bytes")):
                        raise ValueError("physical-slot high-water marks reset across groups")
                if phase == "seed":
                    require_ints(values, {prefix + field: 0 for field in (*summaries.values(), "allocation_delta", "tracked_copy_delta_bytes")})
                previous = current
            final = ep + f"physical_slot_{slot}_{phase}_budget_"
            require_ints(values, {final + field: value for field, value in previous.items()})
    # Each working owner is acquired once per trajectory, not once per wave;
    # every projection/publication is acquired, but only the last group's last
    # wave remains retained at the final observation. Retired owners are not
    # silently subtracted from acquisition history or summed into live peaks.
    for field in ("planned_bytes", "reserved_bytes", "metadata_bytes", "index_bytes", "virtual_bytes"):
        base = sum(int(values[ep + owner + "_" + field]) for owner in ("source", "merge", "output"))
        base += int(values[ep + ("atlas_index_bytes" if field == "index_bytes" else "runtime_" + field)])
        acquired = retained_geometry = base
        for group in range(recipe["groups"]):
            last = group * recipe["waves"] + recipe["waves"] - 1
            for logical in trajectory_ids(recipe, group):
                final_job = sample_prefix(0, last, logical)
                working = "working_working_index_bytes" if field == "index_bytes" else "working_" + field
                owned = int(values[final_job + "seed_" + field]) + int(values[final_job + working])
                acquired += owned
                if group + 1 == recipe["groups"]:
                    retained_geometry += owned
                for local in range(recipe["waves"]):
                    prefix = sample_prefix(0, group * recipe["waves"] + local, logical)
                    disposable = sum(int(values[prefix + name + "_" + field]) for name in ("projection", "publication"))
                    acquired += disposable
                    if group + 1 == recipe["groups"] and local + 1 == recipe["waves"]:
                        retained_geometry += disposable
                    for name in ("seed", "projection", "publication"):
                        planned, reserved = (int(values[prefix + name + "_" + geometry]) for geometry in ("planned_bytes", "reserved_bytes"))
                        if not 0 <= planned <= reserved:
                            raise ValueError("private graph plan exceeds its reservation")
                require_ints(values, {final_job + "seed_" + field: 0})
        require_ints(values, {ep + "acquired_" + field: acquired, P + "acquired_" + field: acquired})
        if field in ("index_bytes", "virtual_bytes"):
            require_ints(values, {ep + "retained_" + field: retained_geometry, P + "retained_" + field: retained_geometry})
    working_index = sum(int(values[sample_prefix(0, group * recipe["waves"] + recipe["waves"] - 1, logical) + "working_working_index_bytes"])
        for group in range(recipe["groups"]) for logical in trajectory_ids(recipe, group))
    require_ints(values, {ep + "acquired_working_index_bytes": working_index, P + "acquired_working_index_bytes": working_index})
    for field in ("aggregate_admission_bytes", "virtual_peak_upper_bound_bytes"):
        require_ints(values, {P + field: int(values[ep + field])})
    if int(values[ep + "retained_virtual_bytes"]) > int(values[ep + "virtual_peak_upper_bound_bytes"]):
        raise ValueError("retained virtual ownership exceeds actual high-water envelope")
    disjoint = ("source_load", "session_initialize", "wave", "snapshot", "validation", "consumer", "epoch_retirement")
    phases = (*disjoint, "source_prepare", "merge_bind", "slot_prepare", "runtime_prepare", "group_prepare", "group_retirement",
        "trajectory_batch", "publication_batch", "merge", "wave_retirement", "phase_accounted", "phase_residual", "total")
    for stage in phases:
        if abs(float(values[P + stage + "_seconds"]) - float(values[ep + stage + "_seconds"])) > 1e-9:
            raise ValueError("single-epoch complete phase differs from global observation")
    accounted = sum(float(values[ep + stage + "_seconds"]) for stage in disjoint)
    if abs(accounted - float(values[ep + "phase_accounted_seconds"])) > 10e-9 or abs(
            accounted + float(values[ep + "phase_residual_seconds"]) - float(values[ep + "total_seconds"])) > 12e-9:
        raise ValueError("disjoint complete phases/residual do not cover measured wall")
    if sum(float(values[ep + stage + "_seconds"]) for stage in ("source_prepare", "merge_bind", "slot_prepare", "runtime_prepare")) > float(values[ep + "session_initialize_seconds"]) + 5e-9:
        raise ValueError("initial source/merger/slot/runtime phases exceed initialization")
    if sum(float(values[ep + stage + "_seconds"]) for stage in ("trajectory_batch", "publication_batch", "merge", "wave_retirement", "group_prepare", "group_retirement")) > float(values[ep + "wave_seconds"]) + 25e-9:
        raise ValueError("group replacement and joined work exceed complete wave wall")


def check_observation(record, config, recipe, binding):
    recipe = {**recipe, "publication_stride": config.get("publication_stride", 1)}
    validate_native_measurements(record); retained.scalar_stream(record)
    values = record["metrics"]
    for key, value in values.items():
        if key.endswith("_seconds") and (not math.isfinite(float(value)) or float(value) < 0):
            raise ValueError("invalid grouped-session duration")
    for name, expected in (("execution", "grouped-persistent"), ("initialization", "borrowed"),
            ("leaf_access", config["leaf_access"]), ("storage", config["storage"]), ("genomes", recipe["genomes"]),
            ("mode", "direct"), ("publication_policy", "all-chosen-experiment")):
        if values[P + name] != expected:
            raise ValueError("requested grouped-session policy differs")
    nsteps, jobs = recipe["groups"] * recipe["waves"], recipe["count"] * recipe["waves"]
    published = publications(recipe)
    exact = {"waves": nsteps, "waves_per_trajectory": recipe["waves"], "groups": recipe["groups"], "width": recipe["width"],
        "trajectories": recipe["count"], "sample_start": recipe["start"], "workers_requested": config["workers"],
        "workers_used": min(config["workers"], recipe["width"]), "epochs": 1, "trials_per_wave": recipe["trials"],
        "spr_seed": recipe["spr_seed"], "attempts": recipe["attempts"], "generation": recipe["generation"],
        "useful_valid_trials": jobs * recipe["trials"], "executed_valid_trials": jobs * recipe["trials"],
        "useful_query_count": jobs * (recipe["trials"] + 1), "executed_query_count": jobs * (recipe["trials"] + 1),
        "executed_waves": nsteps, "replayed_valid_trials": 0, "replayed_query_count": 0,
        "source_preparations": 1, "executor_preparations": 1, "finalizations": 1,
        "current_group": recipe["groups"] - 1, "initialized_trajectories": recipe["count"],
        "retired_working_owners": recipe["count"] - recipe["width"], "live_working_owners": recipe["width"],
        "peak_live_working_owners": recipe["width"], "merge_graphs_added": published + 1, "merge_graphs_added_sum": published + 1}
    require_ints(values, {P + key: expected for key, expected in exact.items()})
    if "publication_stride" in config:
        require_ints(values, {P + "publication_stride": recipe["publication_stride"],
            P + "planned_publications": published, P + "requested_publications": published,
            P + "skipped_publications": jobs - published, P + "committed_publications": published,
            "epoch_0_publication_stride": recipe["publication_stride"], "epoch_0_planned_publications": published,
            "epoch_0_requested_publications": published, "epoch_0_skipped_publications": jobs - published})
    proof_limit = (128 << 20) if "--save-prefix" in record.get("command", []) else 0
    require_ints(values, {P + "proof_reserved_bytes": proof_limit, P + "proof_limit_bytes": proof_limit,
        P + "proof_owned_live_bytes": 0})
    peak, scratch = (int(values[P + "proof_" + field]) for field in ("owned_peak_bytes", "scratch_peak_bytes"))
    if not 0 <= scratch <= peak <= proof_limit or int(values[P + "aggregate_reserved_bytes"]) + proof_limit > recipe["aggregate_bytes"]:
        raise ValueError("separate proof-only owner exceeds complete aggregate or private quota")
    if not proof_limit:
        require_ints(values, {P + "proof_" + field: 0 for field in ("owned_peak_bytes", "scratch_peak_bytes", "allocation_count", "tracked_copy_bytes")})
        if float(values[P + "export_seconds"]) != 0:
            raise ValueError("export-free measurement reports hidden proof work")
    ep = "epoch_0_"
    require_ints(values, {ep + key: expected for key, expected in {
        "waves": nsteps, "planned_waves": nsteps, "waves_per_trajectory": recipe["waves"], "groups": recipe["groups"],
        "width": recipe["width"], "planned_trials_per_slot": recipe["waves"] * recipe["trials"],
        "workers_requested": config["workers"], "workers_used": min(config["workers"], recipe["width"]),
        "samples": recipe["count"], "sample_start": recipe["start"], "source_preparations": 1,
        "executor_preparations": 1, "finalizations": 1, "decoder_workers": 1, "warmup_moves": 0,
        **{key: exact[key] for key in ("current_group", "initialized_trajectories", "retired_working_owners", "live_working_owners", "peak_live_working_owners")},
        **{field: recipe[field] for field in ("source_max_nodes", "source_max_leaves", "max_nodes", "max_leaves", "tile_sites", "max_active_sites", "max_node_site_work")}}.items()})
    if int(values[ep + "queue_bytes"]) <= 0 or int(values[ep + "worker_stack_bytes"]) < config["workers"] * (256 << 10) or any(
            int(values[ep + field]) <= 0 for field in ("frame_bytes", "scope_bytes", "runtime_control_bytes")):
        raise ValueError("prepared executor omitted runtime ownership")
    allowed = {(wave, logical) for wave, group, _ in steps(recipe) for logical in trajectory_ids(recipe, group)}
    for key in values:
        match = re.match(r"epoch_(\d+)_wave_(\d+)_sample_(\d+)_(?:trial_(\d+)_)?", key)
        if match and (int(match[1]) != 0 or tuple(map(int, match.group(2, 3))) not in allowed or
                match[4] is not None and not 1 <= int(match[4]) <= recipe["trials"]):
            raise ValueError("unexpected group/wave/trajectory/trial scalar identity")
    check_resources(values, config, recipe, binding)
    totals = {key: 0 for key in ("accepted", "ties", "worse", "proposal_attempts", "invalid_proposals")}
    work = {key: 0.0 for key in ("trajectory", "publication", "query", "proposal", "decision")}
    local_nodes = local_edges = outside_nodes = outside_edges = 0
    common = {"trajectories": []}; phases = {key: 0.0 for key in ("group_prepare", "group_retirement", "retirement", "dispatch", "publication", "commit", "total")}
    merged = 1
    for wave, group, local in steps(recipe):
        requested = publication_requested(recipe, local)
        times = {"dispatch": [], "publication": []}
        for slot, logical in enumerate(trajectory_ids(recipe, group)):
            prefix = sample_prefix(0, wave, logical)
            if values[prefix + "status"] != "succeeded":
                raise ValueError("one grouped private trajectory failed")
            require_ints(values, {prefix + "source_node": binding["roots"][logical - recipe["start"]],
                prefix + "generation": recipe["generation"], prefix + "completed_trials": recipe["trials"],
                prefix + "query_count": recipe["trials"] + 1, prefix + "trial_pending": 0, prefix + "wave": wave,
                prefix + "group": group, prefix + "trajectory_wave": local, prefix + "physical_slot": slot,
                prefix + "event_id": wave * recipe["width"] + slot, prefix + "trajectory_id": logical,
                prefix + "working_planned_additional_node_slots": recipe["waves"] * recipe["trials"],
                prefix + "working_inventory_growths": 0, prefix + "working_inventory_copied_bytes": 0,
                prefix + "publication_eligible": int(requested), prefix + "committed": int(requested), prefix + "exhausted": 0,
                prefix + "trial_begin": (wave * recipe["width"] + slot) * recipe["trials"], prefix + "trial_capacity": recipe["trials"]})
            if "publication_stride" in config:
                require_ints(values, {prefix + "publication_requested": int(requested)})
                if values[prefix + "publication_status"] != ("succeeded" if requested else "not-requested"):
                    raise ValueError("publication phase does not describe requested versus skipped work")
            if not requested:
                for key, value in values.items():
                    if key.startswith((prefix + "publication_", prefix + "compact_")) and key not in (
                            prefix + "publication_requested", prefix + "publication_status", prefix + "publication_eligible") and float(value) != 0:
                        raise ValueError("skipped checkpoint reports hidden publication work")
                for graph in ("projection", "publication"):
                    require_ints(values, {prefix + graph + "_" + field: 0 for field in
                        ("planned_bytes", "reserved_bytes", "metadata_bytes", "index_bytes", "virtual_bytes")})
            if int(values[prefix + "initial_score"]) > int(values[prefix + "original_score"]):
                raise ValueError("minimum exceeds original frozen stored assignment")
            if local:
                previous = sample_prefix(0, wave - 1, logical)
                require_ints(values, {prefix + name: int(values[previous + prior]) for name, prior in (
                    ("initial_rng_state", "final_rng_state"), ("initial_score", "final_score"), ("initial_ua_score", "final_ua_score"),
                    ("initial_node_slots", "node_slots"), ("initial_edge_slots", "edge_slots"), ("prior_score", "final_score"), ("prior_ua_score", "final_ua_score"))})
            else:
                require_ints(values, {prefix + "initial_rng_state": keyed_seed(recipe["spr_seed"], logical), prefix + "prior_score": 0, prefix + "prior_ua_score": 0})
            rows = trial_rows(values, recipe, wave, logical)
            leaves = int(values[prefix + "initial_query_leaves"])
            adapted = {**values, anchored.P + "genomes": values[P + "genomes"]}
            anchored.check_query(adapted, prefix + "initial_query_", config, recipe, leaves,
                int(values[prefix + "initial_query_nodes"]), int(values[prefix + "initial_query_edges"]),
                int(values[prefix + "initial_score"]), int(values[prefix + "initial_ua_score"]))
            for row in rows:
                if not 1 <= row["attempts"] <= recipe["attempts"] or row["invalid_proposals"] != row["attempts"] - 1 or row["accepted"] != int(row["candidate_score"] < row["incumbent_score"]):
                    raise ValueError("grouped valid-trial/rejection/strict-decision scalar differs")
                anchored.check_query(adapted, prefix + f"trial_{row['trial']}_query_", config, recipe,
                    leaves, row["candidate_nodes"], row["candidate_edges"], row["candidate_score"], row["candidate_ua_score"])
            require_ints(values, {prefix + "node_slots": int(values[prefix + "initial_node_slots"]) + recipe["trials"],
                prefix + "edge_slots": int(values[prefix + "initial_edge_slots"]) + sum(row["new_count"] for row in rows),
                prefix + "accepted": sum(row["accepted"] for row in rows),
                prefix + "ties": sum(row["candidate_score"] == row["incumbent_score"] for row in rows),
                prefix + "worse": sum(row["candidate_score"] > row["incumbent_score"] for row in rows)})
            accepted = sum(int(values[sample_prefix(0, group * recipe["waves"] + earlier, logical) + "accepted"]) for earlier in range(local + 1))
            require_ints(values, {prefix + "working_trial_started": (local + 1) * recipe["trials"],
                prefix + "working_trial_committed": accepted, prefix + "working_trial_rolled_back": (local + 1) * recipe["trials"] - accepted})
            query_time = sum(float(values[query + "total_seconds"]) for query in _query_prefixes(prefix, recipe))
            trajectory_time, publication_time = (float(values[prefix + name + "_seconds"]) for name in ("trajectory", "publication"))
            if query_time > trajectory_time + (recipe["trials"] + 2) * 1e-9 or abs(trajectory_time + publication_time - float(values[prefix + "total_seconds"])) > 3e-9:
                raise ValueError("private trajectory/query/publication work exceeds job wall")
            times["dispatch"].append(trajectory_time); times["publication"].append(publication_time)
            work["trajectory"] += trajectory_time; work["publication"] += publication_time; work["query"] += query_time
            for name in ("accepted", "ties", "worse"):
                totals[name] += int(values[prefix + name])
            for row in rows:
                totals["proposal_attempts"] += row["attempts"]; totals["invalid_proposals"] += row["invalid_proposals"]
                trial = prefix + f"trial_{row['trial']}_"
                work["proposal"] += float(values[trial + "proposal_seconds"]); work["decision"] += float(values[trial + "decision_seconds"])
            if requested:
                pn, pe = session._check_publication(values, prefix, recipe, leaves)
                local_nodes += pn; local_edges += pe
                initial = sample_prefix(0, group * recipe["waves"], logical)
                original_clade = int(values[initial + "initial_node_slots"]) - 1
                outside_nodes += binding["nodes"] - original_clade; outside_edges += binding["edges"] - original_clade
            common["trajectories"].append({"wave": wave, "group": group, "trajectory_wave": local,
                "physical_slot": slot, "id": logical, **session._job_science(values, prefix), "trials": rows})
        wp = ep + f"wave_{wave}_"
        require_ints(values, {wp + "wave": wave, wp + "group": group, wp + "trajectory_wave": local,
            wp + "generation": recipe["generation"], wp + "first_trajectory": recipe["start"] + group * recipe["width"],
            wp + "trajectory_count": recipe["width"], wp + "completed": 1, wp + "committed": recipe["width"] if requested else 0,
            wp + "merge_graphs_before": merged, wp + "merge_graphs_after": merged + (recipe["width"] if requested else 0),
            **{wp + owner + name: recipe["width"] if name in ("submitted", "succeeded") and (owner == "batch_" or requested) else 0 for owner in ("batch_", "publication_batch_")
               for name in ("submitted", "succeeded", "failed", "cancelled")}})
        if "publication_stride" in config:
            require_ints(values, {wp + "publication_requested": int(requested)})
        merged += recipe["width"] if requested else 0
        for name, job_times in times.items():
            wall = float(values[wp + name + "_seconds"])
            if max(job_times) > wall + 2e-9 or sum(job_times) > config["workers"] * wall + 5e-9:
                raise ValueError("joined grouped jobs exceed worker wall envelope")
        for name in phases:
            phases[name] += float(values[wp + name + "_seconds"])
        if sum(float(values[wp + name + "_seconds"]) for name in phases if name != "total") > float(values[wp + "total_seconds"]) + 8e-9:
            raise ValueError("replacement/retirement/joined/commit phases exceed whole wave")
        if local or not group:
            if any(float(values[wp + name + "_seconds"]) != 0 for name in ("group_prepare", "group_retirement")):
                raise ValueError("group replacement occurred outside a group boundary")
    for name, amount in totals.items():
        require_ints(values, {ep + name: amount, P + name: amount})
    require_ints(values, {ep + "batch_submitted": jobs, ep + "batch_succeeded": jobs, ep + "batch_failed": 0, ep + "batch_cancelled": 0,
        ep + "valid_trials": jobs * recipe["trials"], ep + "query_count": jobs * (recipe["trials"] + 1),
        ep + "publication_eligible": published, ep + "committed": published,
        ep + "merge_graphs_added": published + 1, ep + "merge_anchored_calls": published, ep + "merge_anchored_successes": published,
        ep + "merge_anchored_failures": 0, ep + "merge_anchored_local_nodes": local_nodes, ep + "merge_anchored_local_edges": local_edges,
        ep + "merge_anchored_outside_nodes": outside_nodes, ep + "merge_anchored_outside_edges": outside_edges,
        ep + "merge_anchored_outside_node_scans": published * binding["nodes"], ep + "merge_anchored_outside_edge_scans": published * binding["edges"],
        ep + "merge_source_nodes": binding["nodes"] + local_nodes + outside_nodes,
        ep + "merge_source_edges": binding["edges"] + local_edges + outside_edges})
    for stage, amount in work.items():
        for prefix in (ep, P):
            if abs(amount - float(values[prefix + stage + "_work_seconds"])) > (jobs * (recipe["trials"] + 1) + 1) * 1e-9:
                raise ValueError("complete private work does not sum to grouped ledger")
    for name, field in (("group_prepare", "group_prepare"), ("group_retirement", "group_retirement"), ("retirement", "wave_retirement"),
            ("dispatch", "trajectory_batch"), ("publication", "publication_batch"), ("commit", "merge"), ("total", "wave")):
        if abs(phases[name] - float(values[ep + field + "_seconds"])) > (nsteps + 1) * 1e-9:
            raise ValueError("wave phase ledger does not sum to complete epoch")
    for name in ("score", "ua_score", "original_score", "original_ua_score"):
        suffix = {"score": "final_score", "ua_score": "final_ua_score"}.get(name, name)
        expected = sum(int(values[sample_prefix(0, group * recipe["waves"] + recipe["waves"] - 1, logical) + suffix])
            for group in range(recipe["groups"]) for logical in trajectory_ids(recipe, group))
        require_ints(values, {ep + name: expected, P + name: expected})
    for field in CONSUMER_FIELDS:
        common["consumer_" + field] = values[ep + "consumer_" + field]
    stable = {key: value for key, value in values.items()
        if not key.endswith(("_seconds", "_rss_kib", "_faults", "_context_switches")) and not key.startswith(P + "proof_")}
    return common, stable


def audit_artifacts(prefix, config, recipe, values, binding, clades, tiny=False):
    recipe = {**recipe, "publication_stride": config.get("publication_stride", 1)}
    expected = {Path(str(prefix) + suffix) for suffix in (".trials.tsv", ".waves.tsv", ".merged.pb")}
    rows = all_trials(values, recipe)
    if Path(str(prefix) + ".trials.tsv").read_text() != journal_text(rows, TRIAL_FIELDS) or Path(str(prefix) + ".waves.tsv").read_text() != journal_text(all_waves(values, recipe), WAVE_FIELDS):
        raise ValueError("actual grouped trial/wave TSV differs from complete scalar ledger")
    artifacts = [{"kind": kind, **identity(Path(str(prefix) + suffix))}
        for kind, suffix in (("trials", ".trials.tsv"), ("waves", ".waves.tsv"), ("merged", ".merged.pb"))]
    checks = []
    for index, logical in enumerate(trajectory_ids(recipe)):
        group = index // recipe["width"]
        paths = {kind: Path(f"{prefix}.{logical}.{suffix}") for kind, suffix in
            (("initial", "initial.pb"), ("anchor_map", "anchor.map"), ("boundary", "boundary.tsv"))}
        expected.update(paths.values()); source = clades[binding["roots"][index]]
        boundary = boundary_rows(paths["boundary"])
        projection = check_initial(source, paths["initial"], read_anchor_map(paths["anchor_map"]), boundary, logical, recipe["generation"])
        initial = parse_sparse_tree(paths["initial"], boundary)
        original = original_ua = 0
        for edge in initial["edges"]:
            before, after = initial["genomes"][edge[2]], initial["genomes"][edge[4]]
            changes = sum(before.get(position, initial["refs"][position - 1]) != after.get(position, initial["refs"][position - 1])
                for position in before.keys() | after.keys())
            original += changes; original_ua += changes if edge[2] == initial["root"] else 0
        trajectory = begin_trajectory(paths["initial"], boundary)
        artifacts.extend({"kind": kind, "logical_id": logical, **identity(path)} for kind, path in paths.items())
        for local in range(recipe["waves"]):
            wave = group * recipe["waves"] + local; current = sample_prefix(0, wave, logical)
            current_rows = [row for row in rows if row["wave"] == wave and row["id"] == logical]
            checked = replay_group_wave(trajectory, current_rows, values, current, logical, wave, recipe, tiny)
            chosen = {}
            if publication_requested(recipe, local):
                chosen = {kind: Path(f"{prefix}.wave-{wave}.{logical}.{suffix}") for kind, suffix in
                    (("working", "working.pb"), ("assigned", "fitch.pb"))}
                expected.update(chosen.values()); check_compact_final_working(trajectory["state"], chosen["working"], boundary)
                checked["assignment"], checked["assignment_proof_reused"] = ASSIGNMENTS.check(chosen["working"], chosen["assigned"], boundary,
                    checked["final_score"], checked["final_ua_score"], tiny, chosen_assignment)
            checked["publication_requested"] = publication_requested(recipe, local)
            require_ints(values, {current + "original_score": original, current + "original_ua_score": original_ua})
            for query in _query_prefixes(current, recipe):
                check_projection({**values, "retained_spr_genomes": values[P + "genomes"]}, query, config, projection)
            checked.update(boundary_entries=len(boundary), leaf_projection=projection,
                source_embedding="actual_immutable_source_complete_clade_and_parent_seed_payload_edge_maps",
                continuation="original_frozen_genomes_ordered_inventory_and_tombstones_not_assigned_or_previous_group_reseed")
            checks.append(checked)
            artifacts.extend({"kind": kind, "logical_id": logical, "wave": wave, **identity(path)} for kind, path in chosen.items())
    if set(prefix.parent.glob(prefix.name + ".*")) != expected or len(artifacts) != 3 + 3 * recipe["count"] + 2 * publications(recipe) or len(checks) != recipe["count"] * recipe["waves"]:
        raise ValueError("missing/unexpected/overwritten grouped proof artifact")
    return artifacts, checks


def observation(record):
    result = {key: float(value) if key.endswith("_seconds") else int(value) for key, value in record["metrics"].items()
        if key.endswith(("_seconds", "_bytes", "_count", "_score", "_sites", "_cells", "_lookups", "_entries", "_advances", "_initializations", "_capacity", "_visits"))}
    result.update({key: float(value) if key.endswith("_seconds") else int(value) for key, value in record["native_measurements"].items()
        if key in ("process_wall_seconds", "user_seconds", "system_seconds", "peak_rss_kib")})
    result["total_seconds"] = float(record["metrics"][P + "total_seconds"])
    return result


def main():
    global ASSIGNMENTS
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("workload", "input-proof-manifest", "output", "evidence-directory"):
        parser.add_argument("--" + name, type=Path, required=True)
    parser.add_argument("--runner", type=Path)
    parser.add_argument("--source", type=Path, default=Path(__file__).resolve().parents[1])
    parser.add_argument("--libogi-source", type=Path, default=Path("/home/ogi-agent/github/libogi"))
    parser.add_argument("--phase", choices=("prepare", "measure"), required=True)
    args = parser.parse_args(); recipe = fixed_recipe()
    output, evidence, prior = args.output.resolve(), args.evidence_directory.resolve(), args.input_proof_manifest.resolve()
    manifest_path, raw_path, failure_path = (Path(str(output) + suffix) for suffix in (".manifest.json", ".runs.jsonl.gz", ".failure.json"))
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
        raw.flush(); validate_native_measurements(packet); retained.scalar_stream(packet)
        if float(packet["metrics"][P + "total_seconds"]) > float(packet["native_measurements"]["process_wall_seconds"]) + 1e-6:
            raise ValueError("complete native work wall exceeds measured child process wall")
        return packet, sequence

    def identities():
        return ({name: identity(path) | {"build": build_identity(path)} for name, path in programs.items()},
            {name: source_identity(path) for name, path in directories.items()}, immediate_binding(prior))

    try:
        # Resolve same-checkout independent oracles before exclusive outputs,
        # subprocesses, or acquisition state. CTest cwd must not hide bootstrap.
        configure_oracles(args.source)
        if args.phase == "prepare":
            if any(path.exists() for path in (output, manifest_path, raw_path, failure_path, evidence)):
                raise ValueError("exclusive epoch exists; retain it and choose new paths")
            output.parent.mkdir(parents=True, exist_ok=True); evidence.mkdir(parents=True)
            manifest = {"schema": SCHEMA, "status": "initializing", "started_utc": datetime.now(timezone.utc).isoformat(),
                "platform": platform.platform(), "python": sys.version, "cpu_affinity": sorted(os.sched_getaffinity(0)),
                "recipe": recipe, "configurations": CONFIGURATIONS, "prevalidation": [],
                "raw_format": "gzip concatenated members, UTF-8 JSONL; every complete original terminal packet retained"}
            with manifest_path.open("x") as stream:
                stream.write(json.dumps(manifest, indent=2, sort_keys=True) + "\n")
            owned = True; raw = gzip.open(raw_path, "xt", encoding="utf-8")
        else:
            manifest = json.loads(manifest_path.read_text())
            if manifest.get("schema") != SCHEMA or manifest.get("status") != "prepared" or manifest.get("recipe") != recipe or manifest.get("configurations") != CONFIGURATIONS:
                raise ValueError("complete matching separate preparation required")
            if output.exists() or failure_path.exists() or identity(raw_path) != manifest["raw_preparation_identity"]:
                raise ValueError("completed/failed/modified epoch cannot restart")
            sequence = manifest["raw_records"]; owned = True; raw = gzip.open(raw_path, "at", encoding="utf-8")
        executable_binding, source_binding, inputs = identities()

        def recheck():
            current_programs, current_sources, current_inputs = identities()
            if executable_binding != current_programs or not same_sources(source_binding, current_sources) or inputs != current_inputs:
                raise ValueError("frozen program/source/actual immediate TREE input changed")
            for proof in manifest["prevalidation"]:
                for artifact in proof["artifacts"]:
                    if identity(Path(artifact["path"])) != {key: artifact[key] for key in ("path", "bytes", "sha256")}:
                        raise ValueError("prepared actual proof artifact changed")

        if args.phase == "prepare":
            ASSIGNMENTS = AssignmentCache()
            manifest.update(status="prevalidating", executables=executable_binding, sources=source_binding, input_binding=inputs,
                comparison_policy="same sixteen frozen attached clades, four continued eight-trial waves each, four reusable physical slots; P1/P4 identical science; chain/CDRA same algorithm",
                proof_policy="all actual source maps/parent seeds; every pair draw/stable ID/inventory/tombstone/frozen-genome continuation; tiny576queries Sankoff; all64chosen independent bounded Sankoff/states; all179bytes acrossbackings/workers",
                timing_policy="no exports; actual one-source/atlas/merger/runtime initialization, all16trajectory preparations/12ownerretirements, all576scores/64assignments/serialadds, final snapshot/validation/consumer/destruction; grouping included in wave wall",
                work_policy="fourgroups×fourtrajectories×fourwaves×eightvalidtrials=512trials/576queries/64publications; sourceonce+64independentvariants=65occurrences; no prefix replay or cumulative source evolution",
                export_policy="179 actual artifacts perchild; initial16clades/maps/boundaries from immutable atlas; actualchosen exports before retirement; separate128MiBproofbudget/exportwall excluded; timingexportsnone",
                failure_policy="append every terminal original packet before checking, gzip lossless JSONL; retain failures/outliers; no restart/redraw/speedgate",
                order="tiny/real10k/full20b allchain/CDRA×P1/P4 proofs; full20b samefourconfig warmups; twomeasuredrounds secondreverse",
                cache_policy="ordinary warm filesystem cache on shareddevelopmenthost; exactfullcontent chosenDPproofreuse only, allactualbytes/RNGhistories checked; countsreported",
                not_claimed="full20B canonical-union independent Python proof/per-node multiplicity; dense globalDP/globaloptimum/cumulative optimization; productionqualification; purekernel/allocatorwin; peakmemoryreduction or biologicalimprovement")
            save()
            for label, binding in inputs["datasets"].items():
                clades = source_clades(Path(binding["source"]["path"]), binding["roots"], recipe["source_max_nodes"], recipe["max_nodes"])
                if binding.get("root_geometry") is not None and root_geometry(clades, binding["roots"], recipe) != binding["root_geometry"]:
                    raise ValueError("frozen selected-source geometry changed")
                canonical_common = canonical_artifacts = None
                for config in CONFIGURATIONS:
                    prefix = evidence / f"{label}-{config['storage']}-workers-{config['workers']}"
                    packet, raw_id = invoke(command_for(programs["workload"], Path(binding["source"]["path"]), config, recipe, binding["roots"], prefix), "prevalidation", config, dataset=label)
                    common, stable = check_observation(packet, config, recipe, binding)
                    if canonical_common is not None and common != canonical_common:
                        raise ValueError("exact continued trials/scores/decisions/science differ acrossworkers/backings")
                    canonical_common = common
                    artifacts, checks = audit_artifacts(prefix, config, recipe, packet["metrics"], binding, clades, label == "tiny")
                    actual = {(item["kind"], item.get("logical_id"), item.get("wave")): Path(item["path"]) for item in artifacts}
                    if canonical_artifacts is not None and (actual.keys() != canonical_artifacts.keys() or any(not files_equal(path, canonical_artifacts[key]) for key, path in actual.items())):
                        raise ValueError("actual initial/chosen/assigned/maps/seeds/finalunion/journal bytes differ")
                    canonical_artifacts = actual
                    manifest["prevalidation"].append({"dataset": label, "configuration": config, "raw_sequence": raw_id,
                        "common_signature": common, "work_signature": stable,
                        "common_signature_sha256": digest_signature(common), "work_signature_sha256": digest_signature(stable),
                        "artifacts": artifacts, "actual_output_checks": checks})
                    manifest["assignment_proof_cache"] = ASSIGNMENTS.statistics()
                    save(); print("prevalidated " + prefix.name, file=sys.stderr, flush=True)
            recheck()
            if sequence != 12 or sum(len(item["artifacts"]) for item in manifest["prevalidation"]) != 2148:
                raise ValueError("frozen proof child/artifact coverage differs")
            # Close gzip before binding its final trailer/hash. Measurement
            # appends a new member; gzip.open reads every member transparently.
            raw.close(); raw = None
            manifest.update(status="prepared", prepared_utc=datetime.now(timezone.utc).isoformat(), raw_records=sequence,
                raw_preparation_identity=identity(raw_path), proof_artifacts=2148, generated_input_artifacts=0)
            save(); return 0
        if manifest["executables"] != executable_binding or not same_sources(manifest["sources"], source_binding) or manifest["input_binding"] != inputs or sequence != 12 or len(manifest["prevalidation"]) != 12:
            raise ValueError("measurement program/source/input/preparation coverage changed")
        recheck(); manifest.update(status="measuring", measuring_utc=datetime.now(timezone.utc).isoformat()); save()
        binding = inputs["datasets"]["full20b"]

        def observe(config, phase, **order):
            packet, raw_id = invoke(command_for(programs["workload"], Path(binding["source"]["path"]), config, recipe, binding["roots"]), phase, config, dataset="full20b", **order)
            common, stable = check_observation(packet, config, recipe, binding)
            proof = next(item for item in manifest["prevalidation"] if item["dataset"] == "full20b" and item["configuration"] == config)
            if common != proof["common_signature"] or stable != proof["work_signature"]:
                raise ValueError("timed exact grouped journal/science/work differs from prepared proof")
            return {**config, "raw_sequence": raw_id, **observation(packet)}

        for config in CONFIGURATIONS:
            observe(config, "warmup", warmup=1)
        measured = []
        for repetition in range(1, recipe["rounds"] + 1):
            for order, config in enumerate(CONFIGURATIONS if repetition % 2 else list(reversed(CONFIGURATIONS)), 1):
                row = observe(config, "measured", round=repetition, order=order)
                measured.append({"round": repetition, "order": order, "input_sha256": binding["source"]["sha256"],
                    "executable_sha256": executable_binding["workload"]["sha256"], **row})
                print(f"repetition {repetition}: {config}: whole {row['total_seconds']:.6f}s", file=sys.stderr, flush=True)
        manifest.update(timing_finished_utc=datetime.now(timezone.utc).isoformat()); save(); recheck()
        leading = ["round", "order", "leaf_access", "storage", "workers", "total_seconds", "process_wall_seconds", "peak_rss_kib"]
        columns = leading + sorted(set().union(*(row.keys() for row in measured)) - set(leading))
        with output.open("x", newline="") as stream:
            writer = csv.DictWriter(stream, columns, delimiter="\t", lineterminator="\n"); writer.writeheader(); writer.writerows(measured)
        if sequence != 24:
            raise ValueError("frozen complete native child coverage differs")
        raw.close(); raw = None
        manifest.update(status="complete", finished_utc=datetime.now(timezone.utc).isoformat(), measured_rows=8,
            warmup_rows=4, raw_records=sequence, timed_artifacts=0, total_new_artifacts=2148,
            raw_final_identity=identity(raw_path), output_identity=identity(output))
        save(); return 0
    except Exception as failure:
        if raw:
            raw.close(); raw = None
        if owned:
            manifest.update(status="failed", error=str(failure), error_type=type(failure).__name__,
                traceback=traceback.format_exc(), failed_utc=datetime.now(timezone.utc).isoformat(), raw_records=sequence)
            if raw_path.exists():
                manifest["raw_failure_identity"] = identity(raw_path)
            save()
            with failure_path.open("x") as stream:
                stream.write(json.dumps(manifest, indent=2, sort_keys=True) + "\n")
        print(str(failure), file=sys.stderr); return 1
    finally:
        if raw:
            raw.close()


if __name__ == "__main__":
    raise SystemExit(main())
