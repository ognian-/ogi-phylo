#!/usr/bin/env python3
"""Campaign31: persistent repeated-anchor search versus fully scored prefixes.

The control executes fresh prefixes of one, two, three and four waves.  It does
not restart from assigned output, change trajectory identities or conceal replay
cost.  Sixteen proof children precede twelve export-free timing children.
"""
import argparse
import csv
from datetime import datetime, timezone
import importlib
import json
import math
import os
from pathlib import Path
import platform
import re
import sys
import traceback

from anchor_evidence import read_anchor_map
from anchored_retained_evidence import boundary_rows, check_compact_final_working, check_initial, chosen_assignment, source_clades
from anchored_retained_session_evidence import (TRIAL_FIELDS, WAVE_FIELDS, begin_trajectory, epochs, journal_text,
    replay_wave, sample_prefix, trial_rows, useful_epoch, useful_trials, useful_waves)
import benchmark_anchored_retained_spr as prior_campaign
import benchmark_retained_spr as retained
from benchmark_loaders import build_identity, source_identity
from benchmark_sampling_session import digest_signature, require_ints
from benchmark_sampling_view import CONSUMER_FIELDS
from benchmark_scored_spr import same_sources, validate_native_measurements
from benchmark_spr import files_equal, identity, run_command
from benchmark_streaming_fitch import check_projection
from benchmark_working_fitch import parse_sparse_tree
from scored_spr_evidence import keyed_seed

SCHEMA = "ogi-phylo-anchored-retained-session-measurement-v1"
P = "anchored_retained_session_"
TINY_CONFIGURATIONS = [dict(execution=execution, storage=pool, workers=workers, leaf_access="stream")
    for pool in ("chain", "cdra") for workers in (1, 4) for execution in ("persistent", "fresh-prefix")]
CONFIGURATIONS = [item for item in TINY_CONFIGURATIONS if item["workers"] == 4]
ROOTS = prior_campaign.ROOTS


def configure_oracles(source):
    """Resolve the independent sparse reader before creating an epoch.

    CTest starts in ``tests/`` and can otherwise hide a missing bootstrap that
    fails only during standalone acquisition.  Bind both code identity and the
    imported helper to this campaign's own checkout, not an inherited module.
    """
    source = Path(source).resolve()
    if source != Path(__file__).resolve().parents[1]:
        raise ValueError("oracle source must match the running campaign checkout")
    tests = source / "tests"
    expected = tests / "test_sampling_campaign.py"
    if not expected.is_file():
        raise ValueError("independent sparse-reader helper is missing")
    sys.path.insert(0, str(tests))
    module = importlib.import_module("test_sampling_campaign")
    if Path(module.__file__).resolve() != expected.resolve() or not callable(getattr(module, "fields", None)):
        raise ValueError("independent sparse reader came from another checkout")


def fixed_recipe():
    return {**prior_campaign.fixed_recipe(), "waves": 4}


def command_for(executable, source, config, recipe, roots, prefix=None):
    command = [str(executable), "--execution", config["execution"], "--initialization", "borrowed",
        "--leaf-access", config["leaf_access"], "--storage", config["storage"], "--genomes", recipe["genomes"],
        "--workers", str(config["workers"]), "--roots", ",".join(map(str, roots))]
    for name in ("source_bytes", "controller_bytes", "seed_bytes", "working_bytes", "score_bytes", "merge_bytes", "output_bytes",
                 "aggregate_bytes", "source_max_nodes", "source_max_leaves", "max_nodes", "max_leaves", "tile_sites",
                 "max_active_sites", "max_node_site_work", "generation", "waves", "trials", "spr_seed", "attempts"):
        command += ["--" + name.replace("_", "-"), str(recipe[name])]
    if prefix is not None:
        command += ["--save-prefix", str(prefix)]
    return [*command, str(source)]


def immediate_binding(path):
    """Only the actual immediate C30 TREE bytes, never its historical lineage."""
    prior = json.loads(Path(path).read_text())
    if prior.get("schema") != prior_campaign.SCHEMA or prior.get("status") != "complete":
        raise ValueError("complete immediate C30 manifest required")
    result = {"proof_manifest": identity(Path(path)), "datasets": {}}
    for label in ("tiny", "real10k", "full20b"):
        old = prior["input_binding"]["datasets"][label]
        actual = identity(Path(old["source"]["path"]))
        if actual != old["source"] or old["roots"] != ROOTS[label]:
            raise ValueError("actual immediate source TREE bytes or roots changed")
        result["datasets"][label] = {"source": actual, "roots": ROOTS[label],
            **{field: old[field] for field in ("nodes", "edges", "leaves")}}
    return result


def _job_science(values, prefix):
    fields = ("original_score", "original_ua_score", "initial_score", "initial_ua_score", "final_score", "final_ua_score",
        "completed_trials", "accepted", "ties", "worse", "query_count", "initial_rng_state", "final_rng_state",
        "initial_node_slots", "initial_edge_slots", "node_slots", "edge_slots", "retained_nodes", "retained_edges",
        "source_node", "source_parent", "source_edge", "generation", "preorder_begin", "preorder_end")
    return {field: values[prefix + field] for field in fields}


def _query_prefixes(prefix, recipe):
    return [prefix + "initial_query_", *[prefix + f"trial_{trial}_query_" for trial in range(1, recipe["trials"] + 1)]]


def _check_publication(values, prefix, recipe, leaves):
    publication = prefix + "publication_"
    pn, pe, ps = (int(values[publication + name]) for name in ("verification_nodes", "verification_edges", "active_sites"))
    score, ua = int(values[prefix + "final_score"]), int(values[prefix + "final_ua_score"])
    if pn != pe + 1 or pn > recipe["max_nodes"] or ps > recipe["max_active_sites"] or pn * ps > recipe["max_node_site_work"]:
        raise ValueError("chosen repeated-anchor publication exceeds local admission")
    require_ints(values, {publication + "score": score, publication + "ua_score": ua,
        publication + "mutations": score, publication + "alleles": score, publication + "dp_passes": 2,
        publication + "node_site_cells": 2 * pn * ps, publication + "edge_site_cells": 2 * pe * ps,
        publication + "verification_leaves": leaves, publication + "verification_active_sites": ps,
        publication + "verification_score": score, publication + "verification_ua_score": ua,
        publication + "verification_node_site_cells": pn * ps, publication + "verification_edge_site_cells": pe * ps,
        publication + "verification_tiles": (ps + recipe["tile_sites"] - 1) // recipe["tile_sites"]})
    compact = prefix + "compact_"
    require_ints(values, {compact + "nodes": pn, compact + "edges": pe, compact + "count_edges": pe,
        compact + "write_edges": pe, compact + "remap_bytes": 8 * int(values[prefix + "node_slots"])})
    if sum(float(values[compact + stage + "_seconds"]) for stage in ("plan", "count", "emit", "write", "finalize")) > float(values[compact + "total_seconds"]) + 6e-9:
        raise ValueError("compact per-wave phases exceed total snapshot time")
    return pn - 1, pe


def check_resources(values, config, recipe, actual_epochs, binding):
    quota = sum(recipe[name + "_bytes"] for name in ("source", "controller", "merge", "output"))
    quota += recipe["count"] * sum(recipe[name + "_bytes"] for name in ("seed", "working", "score"))
    if quota > recipe["aggregate_bytes"]:
        raise ValueError("complete unique-owner quotas exceed aggregate admission")
    require_ints(values, {P + "aggregate_reserved_bytes": quota, P + "aggregate_limit_bytes": recipe["aggregate_bytes"]})
    owners = {name + "_budget": recipe[name + "_bytes"] for name in ("source", "controller", "merge", "output")}
    owners.update({f"job_{logical}_{phase}_budget": recipe[phase + "_bytes"]
        for logical in retained.logical_ids(recipe) for phase in ("seed", "working", "score")})
    summaries = {"owned_live_bytes": "owned_live_bytes", "owned_peak_upper_bound_bytes": "owned_peak_bytes",
        "scratch_peak_upper_bound_bytes": "scratch_peak_bytes", "allocation_count": "allocation_count", "tracked_copy_bytes": "tracked_copy_bytes"}
    sums = ("allocation_count", "tracked_copy_bytes", "acquired_planned_bytes", "acquired_reserved_bytes",
        "acquired_metadata_bytes", "acquired_index_bytes", "acquired_working_index_bytes", "acquired_virtual_bytes")
    maxima = ("owned_live_bytes", "owned_peak_upper_bound_bytes", "scratch_peak_upper_bound_bytes", "retained_virtual_bytes",
        "retained_index_bytes", "virtual_peak_upper_bound_bytes", "aggregate_admission_bytes")
    disjoint = ("source_load", "session_initialize", "wave", "snapshot", "validation", "consumer", "epoch_retirement")
    for epoch, waves in actual_epochs:
        ep = f"epoch_{epoch}_"
        require_ints(values, {ep + "source_" + field: binding[field] for field in ("nodes", "edges", "leaves")})
        require_ints(values, {ep + "source_encoded_bytes": binding["source"]["bytes"]})
        for owner, limit in owners.items():
            current = ep + owner + "_"
            require_ints(values, {current + "limit_bytes": limit})
            live, peak, scratch = (int(values[current + field]) for field in ("owned_live_bytes", "owned_peak_bytes", "scratch_peak_bytes"))
            if not 0 <= live <= peak <= limit or not 0 <= scratch <= peak:
                raise ValueError("one unique epoch owner exceeds live/peak/scratch quota")
            if "_seed_budget" in owner:
                require_ints(values, {current + field: 0 for field in ("owned_live_bytes", "owned_peak_bytes", "scratch_peak_bytes", "allocation_count", "tracked_copy_bytes")})
        require_ints(values, {ep + summary: sum(int(values[ep + owner + "_" + field]) for owner in owners)
            for summary, field in summaries.items()})
        if not 0 < int(values[ep + "owned_live_bytes"]) <= int(values[ep + "owned_peak_upper_bound_bytes"]) <= quota:
            raise ValueError("whole epoch complete quota envelope differs")
        if not 0 < int(values[ep + "aggregate_admission_bytes"]) <= recipe["aggregate_bytes"]:
            raise ValueError("complete epoch admission is outside aggregate cap")
        if int(values[ep + "retained_virtual_bytes"]) > int(values[ep + "virtual_peak_upper_bound_bytes"]):
            raise ValueError("retained virtual ownership exceeds epoch high-water envelope")
        if (not 0 <= int(values[ep + "acquired_planned_bytes"]) <= int(values[ep + "acquired_reserved_bytes"])
                or not 0 <= int(values[ep + "retained_virtual_bytes"]) <= int(values[ep + "acquired_virtual_bytes"])
                or not 0 <= int(values[ep + "retained_index_bytes"]) <= int(values[ep + "acquired_index_bytes"])
                or not 0 <= int(values[ep + "acquired_working_index_bytes"]) <= int(values[ep + "acquired_index_bytes"])):
            raise ValueError("retained versus acquired allocator/index geometry differs")
        for logical in retained.logical_ids(recipe):
            for phase in ("seed", "working", "score"):
                previous = None
                for wave in waves:
                    prefix = sample_prefix(epoch, wave, logical) + phase + "_budget_"
                    require_ints(values, {prefix + "limit_bytes": recipe[phase + "_bytes"]})
                    live, peak, scratch = (int(values[prefix + field]) for field in ("owned_live_bytes", "owned_peak_bytes", "scratch_peak_bytes"))
                    if not 0 <= live <= peak <= recipe[phase + "_bytes"] or not 0 <= scratch <= peak:
                        raise ValueError("persistent slot wave observation exceeds private quota")
                    current = {field: int(values[prefix + field]) for field in ("allocation_count", "tracked_copy_bytes")}
                    changes = {field: int(values[prefix + delta]) for field, delta in
                        (("allocation_count", "allocation_delta"), ("tracked_copy_bytes", "tracked_copy_delta_bytes"))}
                    if previous is None:
                        previous = {field: current[field] - changes[field] for field in current}
                    if any(previous[field] < 0 or changes[field] < 0 or current[field] != previous[field] + changes[field] for field in current):
                        raise ValueError("per-wave resource deltas do not preserve persistent cumulative history")
                    previous = current
                    if phase == "seed":
                        require_ints(values, {prefix + field: 0 for field in ("owned_live_bytes", "owned_peak_bytes", "scratch_peak_bytes", "allocation_count", "tracked_copy_bytes", "allocation_delta", "tracked_copy_delta_bytes")})
                final = ep + f"job_{logical}_{phase}_budget_"
                require_ints(values, {final + field: value for field, value in previous.items()})
        # Reconstruct acquired history from every disposable graph, while
        # retaining only the last wave's projection/publication. Persistent
        # source/runtime/working/merger owners are counted exactly once.
        for field in ("planned_bytes", "reserved_bytes", "metadata_bytes", "index_bytes", "virtual_bytes"):
            base = sum(int(values[ep + name + "_" + field]) for name in ("source", "merge", "output"))
            if field == "index_bytes":
                base += int(values[ep + "atlas_index_bytes"])
            else:
                base += int(values[ep + "runtime_" + field])
            acquired = retained_geometry = base
            for logical in retained.logical_ids(recipe):
                final_job = sample_prefix(epoch, waves[-1], logical)
                working_field = "working_working_index_bytes" if field == "index_bytes" else "working_" + field
                persistent = int(values[final_job + "seed_" + field]) + int(values[final_job + working_field])
                acquired += persistent; retained_geometry += persistent
                for wave in waves:
                    current = sample_prefix(epoch, wave, logical)
                    disposable = sum(int(values[current + name + "_" + field]) for name in ("projection", "publication"))
                    acquired += disposable
                    if wave == waves[-1]:
                        retained_geometry += disposable
                    for name in ("seed", "projection", "publication"):
                        planned, reserved = (int(values[current + name + "_" + geometry]) for geometry in ("planned_bytes", "reserved_bytes"))
                        if not 0 <= planned <= reserved:
                            raise ValueError("private graph plan exceeds reservation")
                require_ints(values, {final_job + "seed_" + field: 0})
            require_ints(values, {ep + "acquired_" + field: acquired})
            if field in ("index_bytes", "virtual_bytes"):
                require_ints(values, {ep + "retained_" + field: retained_geometry})
        require_ints(values, {ep + "acquired_working_index_bytes": sum(int(values[
            sample_prefix(epoch, waves[-1], logical) + "working_working_index_bytes"]) for logical in retained.logical_ids(recipe))})
        accounted = sum(float(values[ep + stage + "_seconds"]) for stage in disjoint)
        if abs(accounted - float(values[ep + "phase_accounted_seconds"])) > 10e-9 or abs(
                accounted + float(values[ep + "phase_residual_seconds"]) - float(values[ep + "total_seconds"])) > 12e-9:
            raise ValueError("disjoint complete epoch phases/residual do not cover measured wall")
        subinit = sum(float(values[ep + stage + "_seconds"]) for stage in ("source_prepare", "merge_bind", "slot_prepare", "runtime_prepare"))
        if subinit > float(values[ep + "session_initialize_seconds"]) + 5e-9:
            raise ValueError("source/merger/slot/runtime phases exceed complete session initialization")
        subwave = sum(float(values[ep + stage + "_seconds"]) for stage in ("trajectory_batch", "publication_batch", "merge", "wave_retirement"))
        if subwave > float(values[ep + "wave_seconds"]) + (len(waves) + 5) * 1e-9:
            raise ValueError("joined trajectory/publication/merge/retirement work exceeds epoch waves")
    for field in sums:
        require_ints(values, {P + field: sum(int(values[f"epoch_{epoch}_" + field]) for epoch, _ in actual_epochs)})
    for field in maxima:
        require_ints(values, {P + field: max(int(values[f"epoch_{epoch}_" + field]) for epoch, _ in actual_epochs)})
    for stage in (*disjoint, "source_prepare", "merge_bind", "slot_prepare", "runtime_prepare", "trajectory_batch", "publication_batch", "merge", "wave_retirement", "phase_accounted", "phase_residual"):
        expected = sum(float(values[f"epoch_{epoch}_{stage}_seconds"]) for epoch, _ in actual_epochs)
        if abs(expected - float(values[P + stage + "_seconds"])) > (len(actual_epochs) + 1) * 1e-9:
            raise ValueError("whole fresh-prefix phase history is not the sum of actual epochs")
    if abs(sum(float(values[f"epoch_{epoch}_total_seconds"]) for epoch, _ in actual_epochs) - float(values[P + "total_seconds"])) > (len(actual_epochs) + 1) * 1e-9:
        raise ValueError("whole operation total omits or duplicates an executed prefix epoch")


def check_observation(record, config, recipe, binding):
    validate_native_measurements(record); retained.scalar_stream(record)
    values = record["metrics"]
    for key, value in values.items():
        if key.endswith("_seconds") and (not math.isfinite(float(value)) or float(value) < 0):
            raise ValueError("invalid retained-session phase duration")
    for name, expected in (("execution", config["execution"]), ("initialization", "borrowed"),
            ("leaf_access", config["leaf_access"]), ("storage", config["storage"]), ("genomes", recipe["genomes"]),
            ("mode", "direct"), ("publication_policy", "all-chosen-experiment")):
        if values[P + name] != expected:
            raise ValueError("requested repeated-anchor session policy differs")
    actual_epochs = epochs(config["execution"], recipe["waves"])
    executed_waves = sum(len(waves) for _, waves in actual_epochs)
    useful_count = recipe["count"] * recipe["waves"]
    exact = {"waves": recipe["waves"], "trajectories": recipe["count"], "sample_start": recipe["start"],
        "workers_requested": config["workers"], "workers_used": min(config["workers"], recipe["count"]), "epochs": len(actual_epochs),
        "trials_per_wave": recipe["trials"], "spr_seed": recipe["spr_seed"], "attempts": recipe["attempts"],
        "generation": recipe["generation"], "useful_valid_trials": useful_count * recipe["trials"],
        "useful_query_count": useful_count * (recipe["trials"] + 1), "executed_waves": executed_waves,
        "executed_valid_trials": executed_waves * recipe["count"] * recipe["trials"],
        "executed_query_count": executed_waves * recipe["count"] * (recipe["trials"] + 1),
        "replayed_valid_trials": (executed_waves - recipe["waves"]) * recipe["count"] * recipe["trials"],
        "replayed_query_count": (executed_waves - recipe["waves"]) * recipe["count"] * (recipe["trials"] + 1),
        "source_preparations": len(actual_epochs), "executor_preparations": len(actual_epochs), "finalizations": len(actual_epochs)}
    require_ints(values, {P + key: expected for key, expected in exact.items()})
    check_resources(values, config, recipe, actual_epochs, binding)
    allowed = {(epoch, wave, logical) for epoch, waves in actual_epochs for wave in waves for logical in retained.logical_ids(recipe)}
    for key in values:
        match = re.match(r"epoch_(\d+)_wave_(\d+)_sample_(\d+)_(?:trial_(\d+)_)?", key)
        if match and (tuple(map(int, match.group(1, 2, 3))) not in allowed or match[4] is not None and not 1 <= int(match[4]) <= recipe["trials"]):
            raise ValueError("unexpected epoch/wave/trajectory/trial scalar identity")
    common = {}; useful = {}; all_trials = {}; epoch_work = []
    projection_config = {**config, "initialization": "borrowed"}
    for epoch, waves in actual_epochs:
        ep = f"epoch_{epoch}_"
        require_ints(values, {ep + "waves": len(waves), ep + "planned_waves": recipe["waves"],
            ep + "planned_trials_per_slot": recipe["waves"] * recipe["trials"],
            ep + "workers_requested": config["workers"], ep + "workers_used": min(config["workers"], recipe["count"]),
            ep + "samples": recipe["count"], ep + "sample_start": recipe["start"],
            ep + "source_preparations": 1, ep + "executor_preparations": 1, ep + "finalizations": 1,
            ep + "decoder_workers": 1, ep + "warmup_moves": 0,
            **{ep + field: recipe[field] for field in ("source_max_nodes", "source_max_leaves", "max_nodes", "max_leaves",
                "tile_sites", "max_active_sites", "max_node_site_work")}})
        if (int(values[ep + "queue_bytes"]) <= 0 or int(values[ep + "worker_stack_bytes"]) < config["workers"] * (256 << 10)
                or any(int(values[ep + field]) <= 0 for field in ("frame_bytes", "scope_bytes", "runtime_control_bytes"))):
            raise ValueError("prepared executor omitted runtime queue/frame/scope/worker ownership")
        local_nodes = local_edges = outside_nodes = outside_edges = 0
        totals = {name: 0 for name in ("accepted", "ties", "worse", "proposal_attempts", "invalid_proposals")}
        work = {name: 0.0 for name in ("trajectory", "publication", "query", "proposal", "decision")}
        for wave in waves:
            wave_trajectory = []; wave_publication = []
            for index, logical in enumerate(retained.logical_ids(recipe)):
                prefix = sample_prefix(epoch, wave, logical)
                if values[prefix + "status"] != "succeeded":
                    raise ValueError("one repeated-anchor private job failed")
                require_ints(values, {prefix + "source_node": binding["roots"][index], prefix + "generation": recipe["generation"],
                    prefix + "completed_trials": recipe["trials"], prefix + "query_count": recipe["trials"] + 1,
                    prefix + "trial_pending": 0, prefix + "wave": wave,
                    prefix + "event_id": wave * recipe["count"] + index, prefix + "trajectory_id": logical,
                    prefix + "working_planned_additional_node_slots": recipe["waves"] * recipe["trials"],
                    prefix + "working_inventory_growths": 0, prefix + "working_inventory_copied_bytes": 0,
                    prefix + "publication_eligible": 1, prefix + "committed": 1, prefix + "exhausted": 0,
                    prefix + "trial_begin": (wave * recipe["count"] + index) * recipe["trials"], prefix + "trial_capacity": recipe["trials"]})
                if int(values[prefix + "initial_score"]) > int(values[prefix + "original_score"]):
                    raise ValueError("minimum exceeds original stored assignment")
                if wave:
                    previous = sample_prefix(epoch, wave - 1, logical)
                    require_ints(values, {prefix + "initial_rng_state": int(values[previous + "final_rng_state"]),
                        prefix + "initial_score": int(values[previous + "final_score"]),
                        prefix + "initial_ua_score": int(values[previous + "final_ua_score"]),
                        prefix + "initial_node_slots": int(values[previous + "node_slots"]),
                        prefix + "initial_edge_slots": int(values[previous + "edge_slots"]),
                        prefix + "prior_score": int(values[previous + "final_score"]),
                        prefix + "prior_ua_score": int(values[previous + "final_ua_score"])})
                else:
                    require_ints(values, {prefix + "initial_rng_state": keyed_seed(recipe["spr_seed"], logical),
                        prefix + "prior_score": 0, prefix + "prior_ua_score": 0})
                rows = trial_rows(values, recipe, epoch, wave, logical); all_trials[epoch, wave, logical] = rows
                leaves = int(values[prefix + "initial_query_leaves"])
                prior_campaign.check_query({**values, prior_campaign.P + "genomes": values[P + "genomes"]}, prefix + "initial_query_",
                    projection_config, recipe, leaves, int(values[prefix + "initial_query_nodes"]), int(values[prefix + "initial_query_edges"]),
                    int(values[prefix + "initial_score"]), int(values[prefix + "initial_ua_score"]))
                for row in rows:
                    if not 1 <= row["attempts"] <= recipe["attempts"] or row["invalid_proposals"] != row["attempts"] - 1 or row["accepted"] != int(row["candidate_score"] < row["incumbent_score"]):
                        raise ValueError("repeated-anchor valid-trial/rejection/strict decision differs")
                    prior_campaign.check_query({**values, prior_campaign.P + "genomes": values[P + "genomes"]}, prefix + f"trial_{row['trial']}_query_",
                        projection_config, recipe, leaves, row["candidate_nodes"], row["candidate_edges"], row["candidate_score"], row["candidate_ua_score"])
                require_ints(values, {prefix + "node_slots": int(values[prefix + "initial_node_slots"]) + recipe["trials"],
                    prefix + "edge_slots": int(values[prefix + "initial_edge_slots"]) + sum(row["new_count"] for row in rows),
                    prefix + "accepted": sum(row["accepted"] for row in rows),
                    prefix + "ties": sum(row["candidate_score"] == row["incumbent_score"] for row in rows),
                    prefix + "worse": sum(row["candidate_score"] > row["incumbent_score"] for row in rows)})
                cumulative_accepted = sum(int(values[sample_prefix(epoch, earlier, logical) + "accepted"]) for earlier in range(wave + 1))
                require_ints(values, {prefix + "working_trial_started": (wave + 1) * recipe["trials"],
                    prefix + "working_trial_committed": cumulative_accepted,
                    prefix + "working_trial_rolled_back": (wave + 1) * recipe["trials"] - cumulative_accepted})
                query_work = sum(float(values[query + "total_seconds"]) for query in _query_prefixes(prefix, recipe))
                if query_work > float(values[prefix + "trajectory_seconds"]) + (recipe["trials"] + 2) * 1e-9:
                    raise ValueError("complete repeated-anchor queries exceed retained trajectory time")
                trajectory_time, publication_time = (float(values[prefix + name + "_seconds"]) for name in ("trajectory", "publication"))
                if abs(trajectory_time + publication_time - float(values[prefix + "total_seconds"])) > 3e-9:
                    raise ValueError("private trajectory/publication phases do not cover job time")
                wave_trajectory.append(trajectory_time); wave_publication.append(publication_time)
                work["trajectory"] += trajectory_time; work["publication"] += publication_time; work["query"] += query_work
                for name in ("accepted", "ties", "worse"):
                    totals[name] += int(values[prefix + name])
                for row in rows:
                    totals["proposal_attempts"] += row["attempts"]; totals["invalid_proposals"] += row["invalid_proposals"]
                    trial = prefix + f"trial_{row['trial']}_"
                    work["proposal"] += float(values[trial + "proposal_seconds"]); work["decision"] += float(values[trial + "decision_seconds"])
                pn, pe = _check_publication(values, prefix, recipe, leaves)
                local_nodes += pn; local_edges += pe
                initial = sample_prefix(epoch, 0, logical)
                original_clade = int(values[initial + "initial_node_slots"]) - 1
                outside_nodes += binding["nodes"] - original_clade; outside_edges += binding["edges"] - original_clade
                science = {**_job_science(values, prefix), "trials": rows}
                if epoch == useful_epoch(config["execution"], wave):
                    useful[wave, logical] = science
            wp = f"epoch_{epoch}_wave_{wave}_"
            require_ints(values, {wp + "wave": wave, wp + "generation": recipe["generation"], wp + "first_trajectory": recipe["start"],
                wp + "trajectory_count": recipe["count"], wp + "completed": 1, wp + "committed": recipe["count"],
                wp + "merge_graphs_before": 1 + wave * recipe["count"], wp + "merge_graphs_after": 1 + (wave + 1) * recipe["count"],
                **{wp + owner + name: recipe["count"] if name in ("submitted", "succeeded") else 0
                   for owner in ("batch_", "publication_batch_") for name in ("submitted", "succeeded", "failed", "cancelled")}})
            for name, job_times in (("dispatch", wave_trajectory), ("publication", wave_publication)):
                wall = float(values[wp + name + "_seconds"])
                if max(job_times) > wall + 2e-9 or sum(job_times) > config["workers"] * wall + (recipe["count"] + 1) * 1e-9:
                    raise ValueError("joined private trajectory/publication jobs exceed worker wall envelope")
            if sum(float(values[wp + stage + "_seconds"]) for stage in ("retirement", "dispatch", "publication", "commit")) > float(values[wp + "total_seconds"]) + 5e-9:
                raise ValueError("joined per-wave phases exceed complete wave time")
        ep = f"epoch_{epoch}_"
        require_ints(values, {ep + name: amount for name, amount in totals.items()})
        require_ints(values, {ep + "batch_submitted": len(waves) * recipe["count"], ep + "batch_succeeded": len(waves) * recipe["count"],
            ep + "batch_failed": 0, ep + "batch_cancelled": 0, ep + "valid_trials": len(waves) * recipe["count"] * recipe["trials"],
            ep + "query_count": len(waves) * recipe["count"] * (recipe["trials"] + 1),
            ep + "publication_eligible": len(waves) * recipe["count"], ep + "committed": len(waves) * recipe["count"]})
        for stage, amount in work.items():
            if abs(amount - float(values[ep + stage + "_work_seconds"])) > (len(waves) * recipe["count"] * (recipe["trials"] + 1) + 1) * 1e-9:
                raise ValueError("all useful/replayed private work does not sum to epoch ledger")
        require_ints(values, {ep + "merge_graphs_added": 1 + len(waves) * recipe["count"],
            ep + "merge_anchored_calls": len(waves) * recipe["count"], ep + "merge_anchored_successes": len(waves) * recipe["count"],
            ep + "merge_anchored_failures": 0, ep + "merge_anchored_local_nodes": local_nodes,
            ep + "merge_anchored_local_edges": local_edges, ep + "merge_anchored_outside_nodes": outside_nodes,
            ep + "merge_anchored_outside_edges": outside_edges,
            ep + "merge_anchored_outside_node_scans": len(waves) * recipe["count"] * binding["nodes"],
            ep + "merge_anchored_outside_edge_scans": len(waves) * recipe["count"] * binding["edges"],
            ep + "merge_source_nodes": binding["nodes"] + local_nodes + outside_nodes,
            ep + "merge_source_edges": binding["edges"] + local_edges + outside_edges})
        epoch_work.append(ep)
    for name in ("accepted", "ties", "worse", "proposal_attempts", "invalid_proposals"):
        require_ints(values, {P + name: sum(int(values[ep + name]) for ep in epoch_work)})
    for stage in ("trajectory", "publication", "query", "proposal", "decision"):
        if abs(sum(float(values[ep + stage + "_work_seconds"]) for ep in epoch_work) - float(values[P + stage + "_work_seconds"])) > (len(actual_epochs) + 1) * 1e-9:
            raise ValueError("complete private work history omits or duplicates an executed prefix")
    require_ints(values, {P + "merge_graphs_added": 1 + recipe["waves"] * recipe["count"],
        P + "merge_graphs_added_sum": sum(1 + len(waves) * recipe["count"] for _, waves in actual_epochs)})
    for epoch, waves in actual_epochs:
        for wave in waves:
            for logical in retained.logical_ids(recipe):
                prefix = sample_prefix(epoch, wave, logical)
                actual = {**_job_science(values, prefix), "trials": all_trials[epoch, wave, logical]}
                if actual != useful[wave, logical]:
                    raise ValueError("fresh fully scored prefix replay differs from useful continued trajectory")
    common["trajectories"] = [{"wave": wave, "id": logical, **useful[wave, logical]}
        for wave in range(recipe["waves"]) for logical in retained.logical_ids(recipe)]
    final_ep = epoch_work[-1]
    for field in CONSUMER_FIELDS:
        common["consumer_" + field] = values[final_ep + "consumer_" + field]
    stable = {key: value for key, value in values.items()
        if not key.endswith(("_seconds", "_rss_kib", "_faults", "_context_switches")) and not key.startswith(P + "proof_")}
    return common, stable


def audit_artifacts(prefix, config, recipe, values, binding, clades, tiny=False):
    expected = {Path(str(prefix) + suffix) for suffix in (".trials.tsv", ".waves.tsv", ".merged.pb")}
    rows = useful_trials(values, recipe, config["execution"])
    if Path(str(prefix) + ".trials.tsv").read_text() != journal_text(rows, TRIAL_FIELDS):
        raise ValueError("complete actual useful-wave trials TSV differs from scalar journal")
    waves = useful_waves(values, recipe, config["execution"])
    if Path(str(prefix) + ".waves.tsv").read_text() != journal_text(waves, WAVE_FIELDS):
        raise ValueError("complete useful-wave summary TSV differs from scalar journal")
    artifacts = [{"kind": kind, **identity(Path(str(prefix) + suffix))}
        for kind, suffix in (("trials", ".trials.tsv"), ("waves", ".waves.tsv"), ("merged", ".merged.pb"))]
    checks = []
    for index, logical in enumerate(retained.logical_ids(recipe)):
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
        for wave in range(recipe["waves"]):
            epoch = useful_epoch(config["execution"], wave); current = sample_prefix(epoch, wave, logical)
            current_rows = [row for row in rows if row["wave"] == wave and row["id"] == logical]
            checked = replay_wave(trajectory, current_rows, values, current, logical, wave, recipe, tiny)
            chosen = {kind: Path(f"{prefix}.wave-{wave}.{logical}.{suffix}") for kind, suffix in
                (("working", "working.pb"), ("assigned", "fitch.pb"))}
            expected.update(chosen.values()); check_compact_final_working(trajectory["state"], chosen["working"], boundary)
            checked["assignment"] = chosen_assignment(chosen["working"], chosen["assigned"], boundary,
                checked["final_score"], checked["final_ua_score"], tiny)
            for query in _query_prefixes(current, recipe):
                check_projection({**values, "retained_spr_genomes": values[P + "genomes"]}, query, config, projection)
            checked.update(boundary_entries=len(boundary), leaf_projection=projection,
                source_embedding="actual_source_complete_clade_and_parent_seed_payload_edge_maps",
                continuation="original_frozen_genomes_ordered_inventory_and_stable_tombstones_not_assigned_reseed")
            checks.append(checked)
            artifacts.extend({"kind": kind, "logical_id": logical, "wave": wave, **identity(path)} for kind, path in chosen.items())
        # Sparse E/branch checks also cover all extra fully scored control work.
        for epoch, actual_waves in epochs(config["execution"], recipe["waves"]):
            for wave in actual_waves:
                current = sample_prefix(epoch, wave, logical)
                require_ints(values, {current + "original_score": original, current + "original_ua_score": original_ua})
                for query in _query_prefixes(current, recipe):
                    check_projection({**values, "retained_spr_genomes": values[P + "genomes"]}, query, config, projection)
    if set(prefix.parent.glob(prefix.name + ".*")) != expected or len(artifacts) != 47:
        raise ValueError("missing or unexpected retained-session proof artifact")
    return artifacts, checks


def observation(record):
    result = {key: float(value) if key.endswith("_seconds") else int(value) for key, value in record["metrics"].items()
        if key.endswith(("_seconds", "_bytes", "_count", "_score", "_sites", "_cells", "_lookups", "_entries", "_advances", "_initializations", "_capacity", "_visits"))}
    result.update({key: float(value) if key.endswith("_seconds") else int(value) for key, value in record["native_measurements"].items()
        if key in ("process_wall_seconds", "user_seconds", "system_seconds", "peak_rss_kib")})
    result["total_seconds"] = float(record["metrics"][P + "total_seconds"])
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
        raw.flush(); validate_native_measurements(packet); retained.scalar_stream(packet)
        return packet, sequence

    def identities():
        return ({name: identity(path) | {"build": build_identity(path)} for name, path in programs.items()},
            {name: source_identity(path) for name, path in directories.items()}, immediate_binding(prior))

    try:
        configure_oracles(args.source)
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

        def recheck():
            current_programs, current_sources, current_inputs = identities()
            if executable_binding != current_programs or not same_sources(source_binding, current_sources) or inputs != current_inputs:
                raise ValueError("frozen program/source/actual immediate TREE input changed")
            for proof in manifest["prevalidation"]:
                for artifact in proof["artifacts"]:
                    if identity(Path(artifact["path"])) != {key: artifact[key] for key in ("path", "bytes", "sha256")}:
                        raise ValueError("prepared actual proof artifact changed")

        if args.phase == "prepare":
            manifest.update(status="prevalidating", executables=executable_binding, sources=source_binding, input_binding=inputs,
                comparison_policy="same four frozen attached clades/four continued eight-trial waves; persistent source/atlas/merger/runtime/incumbents versus fully scored fresh prefixes1/2/3/4; all chosen independently anchored variants publish",
                proof_policy="actual source clade/parent seed/maps; every RNG draw/stable-ID ordered-inventory/tombstone/frozen-genome continuation; tiny every-score exhaustive/Sankoff; all chosen independent bounded Sankoff/states; complete cumulative merger exact bytes across executions/pools/workers",
                timing_policy="no exports; full actual source/atlas/merger/runtime/setup, every prefix baseline/trial score/chosen assignment/serial add, cumulative merged snapshot/validation/consumer and inter-epoch destruction; replay overhead charged; not an isolated kernel-speed comparison",
                replay_policy="persistent4waves/144queries/128trials/16publications versus fresh10waves/360queries/320trials/40publications; replay216queries/192trials/24publications explicit",
                export_policy="47 useful artifacts per proof; earlier wave exports after joined verified serial consumption before retirement; separate128MiB proof-only budget; export wall and proof resources excluded from measured owners; timing exports nothing",
                failure_policy="append every terminal child before checking; retain failures/outliers; no restart/redraw",
                order="persistent/fresh-prefix within backing; tinyP1/P4 real/fullP4 proofs; fullP4 timing second measured round reversed",
                cache_policy="ordinary warm filesystem cache on shared development host; no speed/host/allocator-win gate",
                not_claimed="independent Python full20B canonical union or global optimum; dense full20B DP; cumulative source evolution; production qualification; pure retention/kernel speedup; biological optimization quality")
            save()
            for label, binding in inputs["datasets"].items():
                clades = source_clades(Path(binding["source"]["path"]), binding["roots"], recipe["source_max_nodes"], recipe["max_nodes"])
                if any(any(clade[field] != binding[field] for field in ("nodes", "edges", "leaves")) for clade in clades.values()):
                    raise ValueError("independent actual source TREE dimensions differ from immediate binding")
                canonical_common = canonical_artifacts = None
                for config in TINY_CONFIGURATIONS if label == "tiny" else CONFIGURATIONS:
                    prefix = evidence / f"{label}-{config['storage']}-workers-{config['workers']}-{config['execution']}"
                    packet, raw_id = invoke(command_for(programs["workload"], Path(binding["source"]["path"]), config, recipe, binding["roots"], prefix), "prevalidation", config, dataset=label)
                    common, stable = check_observation(packet, config, recipe, binding)
                    if canonical_common is not None and common != canonical_common:
                        raise ValueError("exact useful continued trials/scores/decisions/science differ")
                    canonical_common = common
                    artifacts, checks = audit_artifacts(prefix, config, recipe, packet["metrics"], binding, clades, label == "tiny")
                    actual = {(item["kind"], item.get("logical_id"), item.get("wave")): Path(item["path"]) for item in artifacts}
                    if canonical_artifacts is not None and (actual.keys() != canonical_artifacts.keys() or any(not files_equal(path, canonical_artifacts[key]) for key, path in actual.items())):
                        raise ValueError("actual useful initial/chosen/assigned/maps/seeds/cumulative-union/journal bytes differ")
                    canonical_artifacts = actual
                    manifest["prevalidation"].append({"dataset": label, "configuration": config, "raw_sequence": raw_id,
                        "common_signature": common, "work_signature": stable,
                        "common_signature_sha256": digest_signature(common), "work_signature_sha256": digest_signature(stable),
                        "artifacts": artifacts, "actual_output_checks": checks})
                    save(); print("prevalidated " + prefix.name, file=sys.stderr, flush=True)
            recheck()
            if sequence != 16 or sum(len(item["artifacts"]) for item in manifest["prevalidation"]) != 752:
                raise ValueError("frozen preparation child/artifact coverage differs")
            manifest.update(status="prepared", prepared_utc=datetime.now(timezone.utc).isoformat(), raw_records=sequence,
                raw_preparation_identity=identity(raw_path), proof_artifacts=752, generated_input_artifacts=0)
            save(); return 0
        if (manifest["executables"] != executable_binding or not same_sources(manifest["sources"], source_binding)
                or manifest["input_binding"] != inputs or sequence != 16 or len(manifest["prevalidation"]) != 16):
            raise ValueError("measurement program/source/input/preparation coverage changed")
        recheck(); manifest.update(status="measuring", measuring_utc=datetime.now(timezone.utc).isoformat()); save()
        binding = inputs["datasets"]["full20b"]

        def observe(config, phase, **order):
            packet, raw_id = invoke(command_for(programs["workload"], Path(binding["source"]["path"]), config, recipe, binding["roots"]), phase, config, dataset="full20b", **order)
            common, stable = check_observation(packet, config, recipe, binding)
            proof = next(item for item in manifest["prevalidation"] if item["dataset"] == "full20b" and item["configuration"] == config)
            if common != proof["common_signature"] or stable != proof["work_signature"]:
                raise ValueError("timed exact continued journal/science/work differs from prepared proof")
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
        leading = ["round", "order", "execution", "leaf_access", "storage", "workers", "total_seconds", "process_wall_seconds", "peak_rss_kib"]
        columns = leading + sorted(set().union(*(row.keys() for row in measured)) - set(leading))
        with output.open("x", newline="") as stream:
            writer = csv.DictWriter(stream, columns, delimiter="\t", lineterminator="\n"); writer.writeheader(); writer.writerows(measured)
        if sequence != 28:
            raise ValueError("frozen complete native child coverage differs")
        manifest.update(status="complete", finished_utc=datetime.now(timezone.utc).isoformat(), measured_rows=8,
            warmup_rows=4, raw_records=sequence, timed_artifacts=0, total_new_artifacts=752,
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
