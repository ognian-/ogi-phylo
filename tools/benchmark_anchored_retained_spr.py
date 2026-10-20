#!/usr/bin/env python3
"""Campaign30: finite borrowed versus owned anchored retained-SPR campaign.

Sixteen exact-byte proof children precede twelve no-export timing children.
Every proposal runs complete fixed-boundary DP and every chosen fragment is
reassigned, verified and serially published, including unchanged outcomes.
"""
import argparse
import csv
from datetime import datetime, timezone
import json
import math
import os
from pathlib import Path
import platform
import sys
import traceback

from anchor_evidence import read_anchor_map
from anchored_retained_evidence import boundary_rows, check_compact_final_working, check_initial, chosen_assignment, source_clades
import benchmark_retained_spr as retained
from benchmark_streaming_fitch import check_projection, query_prefixes
from benchmark_loaders import build_identity, source_identity
from benchmark_sampling_session import digest_signature, require_ints
from benchmark_sampling_view import CONSUMER_FIELDS
from benchmark_scored_spr import same_sources, validate_native_measurements
from benchmark_spr import files_equal, identity, run_command
from benchmark_working_fitch import parse_sparse_tree

SCHEMA = "ogi-phylo-anchored-retained-spr-measurement-v1"
TINY_CONFIGURATIONS = [dict(initialization=mode, storage=pool, workers=workers, leaf_access="stream")
    for pool in ("chain", "cdra") for workers in (1, 4) for mode in ("owned", "borrowed")]
CONFIGURATIONS = [item for item in TINY_CONFIGURATIONS if item["workers"] == 4]
ROOTS = {"tiny": [1, 2, 1, 2], "real10k": [8, 10, 13, 17], "full20b": [2770, 4163, 6936, 8212]}
P = "anchored_retained_"


def fixed_recipe():
    return {"count": 4, "start": 12, "generation": 1, "genomes": "shared", "trials": 8,
        "spr_seed": 2718, "attempts": 1000, "source_bytes": 2 << 30, "controller_bytes": 256 << 20,
        "seed_bytes": 128 << 20, "working_bytes": 128 << 20, "score_bytes": 128 << 20,
        "merge_bytes": 2 << 30, "output_bytes": 2 << 30, "aggregate_bytes": 10 << 30,
        "source_max_nodes": 1000000, "source_max_leaves": 600000, "max_nodes": 4096, "max_leaves": 2048,
        "tile_sites": 16, "max_active_sites": 1000000, "max_node_site_work": 1000000000,
        "address_space_bytes": 256 << 30, "timeout_seconds": 3600, "warmups": 1, "rounds": 2}


def command_for(executable, source, config, recipe, roots, prefix=None):
    command = [str(executable), "--initialization", config["initialization"], "--leaf-access", config["leaf_access"],
        "--storage", config["storage"], "--genomes", recipe["genomes"], "--workers", str(config["workers"]),
        "--roots", ",".join(map(str, roots))]
    for name in ("source_bytes", "controller_bytes", "seed_bytes", "working_bytes", "score_bytes", "merge_bytes", "output_bytes",
                 "aggregate_bytes", "source_max_nodes", "source_max_leaves", "max_nodes", "max_leaves", "tile_sites",
                 "max_active_sites", "max_node_site_work", "generation", "trials", "spr_seed", "attempts"):
        command += ["--" + name.replace("_", "-"), str(recipe[name])]
    if prefix is not None:
        command += ["--save-prefix", str(prefix)]
    return [*command, str(source)]


def immediate_binding(path, tiny):
    prior = json.loads(Path(path).read_text())
    if prior.get("schema") != "ogi-phylo-anchored-schedule-measurement-v1" or prior.get("status") != "complete":
        raise ValueError("complete immediate C20 TREE input manifest required")
    result = {"proof_manifest": identity(Path(path)), "datasets": {}}
    for label, old, key in (("real10k", prior["control_binding"], "input_identity"),
                            ("full20b", prior["input_binding"], "identity")):
        actual = identity(Path(old[key]["path"]))
        if actual != old[key]:
            raise ValueError("actual immediate source TREE bytes changed")
        result["datasets"][label] = {"source": actual, "roots": ROOTS[label],
            **{field: old[field] for field in ("nodes", "edges", "leaves")}}
    result["datasets"] = {"tiny": {"source": identity(Path(tiny)), "roots": ROOTS["tiny"], "nodes": 10, "edges": 9, "leaves": 5},
        **result["datasets"]}
    return result


def check_query(values, prefix, config, recipe, leaves, nodes, edges, score, ua):
    sites = int(values[prefix + "active_sites"])
    if nodes != edges + 1 or nodes > recipe["max_nodes"] or leaves > recipe["max_leaves"] or sites > recipe["max_active_sites"] or nodes * sites > recipe["max_node_site_work"]:
        raise ValueError("bounded local query exceeds node/leaf/site/work admission")
    require_ints(values, {prefix + "nodes": nodes, prefix + "edges": edges, prefix + "leaves": leaves,
        prefix + "score": score, prefix + "ua_score": ua, prefix + "dp_passes": 1,
        prefix + "tiles": (sites + recipe["tile_sites"] - 1) // recipe["tile_sites"],
        prefix + "node_site_cells": nodes * sites, prefix + "edge_site_cells": edges * sites,
        prefix + "leaf_lookups": leaves * sites})
    if not 0 <= ua <= score:
        raise ValueError("invalid fixed-boundary query score")
    for phase in ("snapshot", "verification", "initialize"):
        if float(values[prefix + phase + "_seconds"]):
            raise ValueError("direct score performed hidden materialization or reassignment")
    for owner in ("projection", "output"):
        require_ints(values, {prefix + owner + "_" + field: 0 for field in ("planned_bytes", "reserved_bytes", "index_bytes", "virtual_bytes")})
    require_ints(values, {prefix + "verification_" + field: 0 for field in
        ("nodes", "edges", "leaves", "active_sites", "score", "ua_score", "tiles", "node_site_cells", "edge_site_cells", "workspace_bytes")})
    # Keep original observations; only the genome policy name is adapted for
    # the reusable leaf-projection validator, not a counter or work value.
    check_projection({**values, "retained_spr_genomes": values[P + "genomes"]}, prefix, config)


def check_resources(values, config, recipe, quota):
    owners = {name + "_budget": recipe[name + "_bytes"] for name in ("source", "controller", "merge", "output")}
    owners.update({f"job_{logical}_{phase}_budget": recipe[phase + "_bytes"]
        for logical in retained.logical_ids(recipe) for phase in ("seed", "working", "score")})
    for owner, limit in owners.items():
        prefix = P + owner + "_"
        require_ints(values, {prefix + "limit_bytes": limit})
        live, peak, scratch = (int(values[prefix + field]) for field in ("owned_live_bytes", "owned_peak_bytes", "scratch_peak_bytes"))
        if not 0 <= live <= peak <= limit or not 0 <= scratch <= peak:
            raise ValueError("distinct owner exceeds live/peak/scratch quota")
        if config["initialization"] == "borrowed" and "_seed_budget" in owner:
            require_ints(values, {prefix + field: 0 for field in ("owned_live_bytes", "owned_peak_bytes", "scratch_peak_bytes", "allocation_count", "tracked_copy_bytes")})
    for summary, field in (("owned_live_bytes", "owned_live_bytes"), ("owned_peak_upper_bound_bytes", "owned_peak_bytes"),
            ("scratch_peak_upper_bound_bytes", "scratch_peak_bytes"), ("allocation_count", "allocation_count"), ("tracked_copy_bytes", "tracked_copy_bytes")):
        require_ints(values, {P + summary: sum(int(values[P + owner + "_" + field]) for owner in owners)})
    if not 0 < int(values[P + "owned_live_bytes"]) <= int(values[P + "owned_peak_upper_bound_bytes"]) <= quota:
        raise ValueError("whole-workload complete quota envelope differs")
    for owner in ("source", "seed", "working", "projection", "publication", "merge", "output"):
        planned, reserved = (int(values[P + owner + "_" + field]) for field in ("planned_bytes", "reserved_bytes"))
        if not 0 <= planned <= reserved:
            raise ValueError("allocator geometry exceeds reservation")
        arenas = recipe["count"] if owner in ("seed", "working", "projection", "publication") else 1
        if owner == "seed" and config["initialization"] == "borrowed":
            arenas = 0
        require_ints(values, {P + owner + "_virtual_bytes": arenas * (4 << 30) if config["storage"] == "cdra" else 0})
    if int(values[P + "queue_bytes"]) <= 0 or int(values[P + "worker_stack_bytes"]) < config["workers"] * (256 << 10) or any(
            int(values[P + name]) <= 0 for name in ("frame_bytes", "scope_bytes", "runtime_control_bytes")):
        raise ValueError("prepared libogi runtime omitted queue/frame/scope/stack ownership")


def check_observation(record, config, recipe, binding):
    validate_native_measurements(record); retained.scalar_stream(record)
    values = record["metrics"]
    for key, value in values.items():
        if key.endswith("_seconds") and (not math.isfinite(float(value)) or float(value) < 0):
            raise ValueError("invalid measured phase duration")
    for name, expected in (("initialization", config["initialization"]), ("leaf_access", config["leaf_access"]),
                           ("storage", config["storage"]), ("genomes", recipe["genomes"]),
                           ("mode", "direct"), ("publication_policy", "all-chosen-experiment")):
        if values[P + name] != expected:
            raise ValueError("requested anchored retained policy differs")
    quota = recipe["source_bytes"] + recipe["controller_bytes"] + recipe["merge_bytes"] + recipe["output_bytes"] + recipe["count"] * sum(recipe[name] for name in ("seed_bytes", "working_bytes", "score_bytes"))
    if quota > recipe["aggregate_bytes"]:
        raise ValueError("complete unique-owner quotas exceed admission")
    exact = {"workers_requested": config["workers"], "workers_used": config["workers"], "samples": recipe["count"],
        "trials_per_sample": recipe["trials"], "spr_seed": recipe["spr_seed"], "attempts": recipe["attempts"],
        "valid_trials": recipe["count"] * recipe["trials"], "query_count": recipe["count"] * (recipe["trials"] + 1),
        "aggregate_reserved_bytes": quota, "aggregate_limit_bytes": recipe["aggregate_bytes"],
        "source_preparations": 1, "executor_preparations": 1, "decoder_workers": 1, "warmup_moves": 0,
        "generation": recipe["generation"], "sample_start": recipe["start"],
        "batch_submitted": recipe["count"], "batch_succeeded": recipe["count"], "batch_failed": 0, "batch_cancelled": 0,
        **{"source_" + field: binding[field] for field in ("nodes", "edges", "leaves")},
        **{name: recipe[name] for name in ("source_max_nodes", "source_max_leaves", "max_nodes", "max_leaves", "tile_sites", "max_active_sites", "max_node_site_work")}}
    if "source" in binding:
        exact["source_encoded_bytes"] = binding["source"]["bytes"]
    require_ints(values, {P + key: value for key, value in exact.items()})
    check_resources(values, config, recipe, quota)
    rows = retained.trial_rows(values, recipe); common = {}; totals = {field: 0 for field in ("accepted", "ties", "worse", "score", "ua_score", "proposal_attempts", "invalid_proposals", "original_score", "original_ua_score")}
    work_sums = {name: 0.0 for name in ("initialization", "extraction", "baseline_observation", "trajectory", "publication", "query", "proposal", "decision")}
    local_times = []; local_nodes = local_edges = outside_nodes = outside_edges = 0
    for index, logical in enumerate(retained.logical_ids(recipe)):
        prefix = f"sample_{logical}_"
        if values[prefix + "status"] != "succeeded":
            raise ValueError("one private anchored job failed or did not join")
        require_ints(values, {prefix + "source_node": binding["roots"][index], prefix + "generation": recipe["generation"],
            prefix + "completed_trials": recipe["trials"], prefix + "query_count": recipe["trials"] + 1,
            prefix + "trial_pending": 0, prefix + "working_trial_started": recipe["trials"],
            prefix + "working_trial_committed": int(values[prefix + "accepted"]),
            prefix + "working_trial_rolled_back": int(values[prefix + "ties"]) + int(values[prefix + "worse"])})
        leaves = int(values[prefix + "initial_query_leaves"])
        check_query(values, prefix + "initial_query_", config, recipe, leaves,
            int(values[prefix + "initial_node_slots"]), int(values[prefix + "initial_edge_slots"]),
            int(values[prefix + "initial_score"]), int(values[prefix + "initial_ua_score"]))
        query_work = float(values[prefix + "initial_query_total_seconds"])
        for row in (row for row in rows if row["id"] == logical):
            if not 1 <= row["attempts"] <= recipe["attempts"] or row["invalid_proposals"] != row["attempts"] - 1 or row["accepted"] != int(row["candidate_score"] < row["incumbent_score"]):
                raise ValueError("trial count/rejection/strict-improvement policy differs")
            check_query(values, prefix + f"trial_{row['trial']}_query_", config, recipe, leaves,
                row["candidate_nodes"], row["candidate_edges"], row["candidate_score"], row["candidate_ua_score"])
            totals["proposal_attempts"] += row["attempts"]; totals["invalid_proposals"] += row["invalid_proposals"]
            trial = prefix + f"trial_{row['trial']}_"
            query_work += float(values[trial + "query_total_seconds"])
            work_sums["proposal"] += float(values[trial + "proposal_seconds"])
            work_sums["decision"] += float(values[trial + "decision_seconds"])
        work_sums["query"] += query_work
        if query_work > float(values[prefix + "trajectory_seconds"]) + (recipe["trials"] + 2) * 1e-9:
            raise ValueError("complete score queries exceed retained trajectory time")
        local_time = float(values[prefix + "total_seconds"]); local_times.append(local_time)
        local_stages = ("initialization", "extraction", "baseline_observation", "trajectory", "publication")
        if sum(float(values[prefix + stage + "_seconds"]) for stage in local_stages) > local_time + 6e-9:
            raise ValueError("private anchored phases exceed local synchronous job time")
        for stage in local_stages:
            work_sums[stage] += float(values[prefix + stage + "_seconds"])
        for field in ("original_score", "original_ua_score"):
            totals[field] += int(values[prefix + field])
        for field in ("accepted", "ties", "worse"):
            totals[field] += int(values[prefix + field])
        if sum(int(values[prefix + field]) for field in ("accepted", "ties", "worse")) != recipe["trials"]:
            raise ValueError("one valid evaluated trial has no decision")
        for field in ("score", "ua_score"):
            totals[field] += int(values[prefix + "final_" + field])
            require_ints(values, {prefix + "publication_" + field: int(values[prefix + "final_" + field])})
        publication = prefix + "publication_"
        pn, pe, ps = (int(values[publication + name]) for name in ("verification_nodes", "verification_edges", "active_sites"))
        if pn != pe + 1 or pn > recipe["max_nodes"] or ps > recipe["max_active_sites"] or pn * ps > recipe["max_node_site_work"]:
            raise ValueError("chosen publication exceeds bounded local work")
        local_nodes += pn - 1; local_edges += pe
        original_clade = int(values[prefix + "initial_node_slots"]) - 1
        outside_nodes += binding["nodes"] - original_clade; outside_edges += binding["edges"] - original_clade
        require_ints(values, {publication + "verification_leaves": leaves, publication + "verification_active_sites": ps,
            publication + "dp_passes": 2,
            publication + "mutations": int(values[prefix + "final_score"]), publication + "alleles": int(values[prefix + "final_score"]),
            publication + "node_site_cells": 2 * pn * ps, publication + "edge_site_cells": 2 * pe * ps,
            publication + "verification_node_site_cells": pn * ps, publication + "verification_edge_site_cells": pe * ps,
            publication + "verification_tiles": (ps + recipe["tile_sites"] - 1) // recipe["tile_sites"],
            publication + "verification_score": int(values[prefix + "final_score"]),
            publication + "verification_ua_score": int(values[prefix + "final_ua_score"])})
        if sum(float(values[publication + stage + "_seconds"]) for stage in ("snapshot", "verification", "initialize", "score")) > float(values[publication + "total_seconds"]) + 6e-9:
            raise ValueError("compact assignment phases exceed chosen synchronous publication")
        compact = prefix + "compact_"
        require_ints(values, {compact + "nodes": pn, compact + "edges": pe, compact + "count_edges": pe,
            compact + "write_edges": pe, compact + "remap_bytes": 8 * int(values[prefix + "node_slots"])})
        if sum(float(values[compact + phase + "_seconds"]) for phase in ("plan", "count", "emit", "write", "finalize")) > float(values[compact + "total_seconds"]) + 6e-9:
            raise ValueError("compact plan/count/emit/write/finalize exceed complete snapshot time")
        if int(values[prefix + "initial_score"]) > int(values[prefix + "original_score"]):
            raise ValueError("fixed-boundary baseline optimum exceeds stored assignment")
        for field in ("original_score", "original_ua_score", "initial_score", "initial_ua_score", "final_score", "final_ua_score", "completed_trials",
                      "accepted", "ties", "worse", "initial_rng_state", "final_rng_state", "initial_node_slots", "initial_edge_slots",
                      "source_node", "source_parent", "source_edge", "generation", "preorder_begin", "preorder_end"):
            common[prefix + field] = values[prefix + field]
        common[prefix + "trials"] = [row for row in rows if row["id"] == logical]
    require_ints(values, {P + key: value for key, value in totals.items()})
    for stage, expected in work_sums.items():
        if abs(expected - float(values[P + stage + "_work_seconds"])) > (recipe["count"] * (recipe["trials"] + 2) + 1) * 1e-9:
            raise ValueError("complete private work does not sum to global stage ledger")
    wall = float(values[P + "local_batch_seconds"])
    if max(local_times) > wall + 2e-9 or sum(local_times) > config["workers"] * wall + (recipe["count"] + 1) * 1e-9:
        raise ValueError("private jobs exceed joined worker wall envelope")
    phases = ("source_load", "source_prepare", "merge_bind", "runtime_prepare", "local_batch", "merge", "snapshot", "validation", "consumer")
    if abs(sum(float(values[P + phase + "_seconds"]) for phase in phases) - float(values[P + "total_seconds"])) > 12e-9:
        raise ValueError("disjoint whole-operation phases do not cover measured wall")
    # Exact complete chosen publication is additionally checked from native
    # bytes. These counters prove all four calls occur even for tied incumbents.
    require_ints(values, {P + "merge_anchored_calls": recipe["count"], P + "merge_anchored_successes": recipe["count"], P + "merge_anchored_failures": 0,
        P + "merge_graphs_added": recipe["count"] + 1,
        P + "merge_anchored_local_nodes": local_nodes, P + "merge_anchored_local_edges": local_edges,
        P + "merge_anchored_outside_nodes": outside_nodes, P + "merge_anchored_outside_edges": outside_edges,
        P + "merge_source_nodes": binding["nodes"] + local_nodes + outside_nodes,
        P + "merge_source_edges": binding["edges"] + local_edges + outside_edges,
        P + "merge_anchored_outside_node_scans": recipe["count"] * binding["nodes"],
        P + "merge_anchored_outside_edge_scans": recipe["count"] * binding["edges"]})
    for field in CONSUMER_FIELDS:
        common[P + "consumer_" + field] = values[P + "consumer_" + field]
    stable = {key: value for key, value in values.items() if not key.endswith(("_seconds", "_rss_kib", "_faults", "_context_switches"))}
    return common, stable


def audit_artifacts(prefix, config, recipe, values, binding, clades, tiny=False):
    expected = {Path(str(prefix) + ".trials.tsv"), Path(str(prefix) + ".merged.pb")}
    rows = retained.trial_rows(values, recipe)
    if Path(str(prefix) + ".trials.tsv").read_text() != retained.journal_text(rows):
        raise ValueError("complete actual trial TSV differs from scalar journal")
    artifacts = [{"kind": kind, **identity(Path(str(prefix) + suffix))} for kind, suffix in (("trials", ".trials.tsv"), ("merged", ".merged.pb"))]
    checks = []
    for index, logical in enumerate(retained.logical_ids(recipe)):
        paths = {kind: Path(f"{prefix}.{logical}.{suffix}") for kind, suffix in
            (("initial", "initial.pb"), ("working", "working.pb"), ("assigned", "fitch.pb"), ("anchor_map", "anchor.map"), ("boundary", "boundary.tsv"))}
        expected.update(paths.values()); source = clades[binding["roots"][index]]
        boundary = boundary_rows(paths["boundary"]); mapping = read_anchor_map(paths["anchor_map"])
        projection = check_initial(source, paths["initial"], mapping, boundary, logical, recipe["generation"])
        state, checked = retained.replay(paths["initial"], [row for row in rows if row["id"] == logical], values, logical, recipe, tiny=tiny, root_state=boundary)
        check_compact_final_working(state, paths["working"], boundary)
        checked["assignment"] = chosen_assignment(paths["working"], paths["assigned"], boundary, checked["final_score"], checked["final_ua_score"], tiny=tiny)
        initial = parse_sparse_tree(paths["initial"], boundary)
        original = ua = 0
        for edge in initial["edges"]:
            before, after = initial["genomes"][edge[2]], initial["genomes"][edge[4]]
            count = sum(before.get(p, initial["refs"][p - 1]) != after.get(p, initial["refs"][p - 1]) for p in before.keys() | after.keys())
            original += count; ua += count if edge[2] == initial["root"] else 0
        require_ints(values, {f"sample_{logical}_original_score": original, f"sample_{logical}_original_ua_score": ua})
        for query in query_prefixes(logical, recipe):
            check_projection({**values, "retained_spr_genomes": values[P + "genomes"]}, query, config, projection)
        checked["leaf_projection"] = projection; checked["boundary_entries"] = len(boundary)
        checked["source_embedding"] = "actual_source_complete_clade_and_parent_seed_payload_edge_maps"
        checks.append(checked)
        artifacts.extend({"kind": kind, "logical_id": logical, **identity(path)} for kind, path in paths.items())
    if set(prefix.parent.glob(prefix.name + ".*")) != expected:
        raise ValueError("missing or unexpected anchored retained proof artifact")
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
    tiny = evidence / "tiny-source.pb"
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
            {name: source_identity(path) for name, path in directories.items()}, immediate_binding(prior, tiny))

    try:
        sys.path.insert(0, str(args.source.resolve() / "tests"))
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
            from test_anchored_campaign import write_fixture
            write_fixture(tiny)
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
                comparison_policy="same four complete source clades/eight strict retained trials; owned extraction or borrowed initialization; direct streaming full DP; compact chosen assignment then ALL four serial anchored adds",
                proof_policy="actual source compact topology and bounded sparse closure/ancestry; exact attachment/maps/fixed parent seeds; every-draw RNG/topology/inventory/tombstone replay; tiny every-score exhaustive/Sankoff; all dataset chosen bounded independent Sankoff/all states; identical actual artifacts across paths/pools/workers",
                timing_policy="no exports; full source/atlas/merger/runtime, joined local initialization/stored-score/retained-score/chosen assignment, four serial anchored publications, complete merged snapshot/validation/consumer; exports/report/final destruction excluded",
                failure_policy="append every terminal child before checking; retain failures/outliers; no restart/redraw",
                order="owned/borrowed within backing; tiny P1/P4, real/full P4 proofs; full P4 timing second measured round reversed",
                cache_policy="ordinary warm filesystem cache on shared development host; no speed/host/allocator-win gate",
                not_claimed="independent Python full20B canonical union or global optimum; full20B dense DP; cumulative source evolution; P1 scaling; rolling controller; biological optimization quality or production qualification")
            save()
            for label, binding in inputs["datasets"].items():
                clades = source_clades(Path(binding["source"]["path"]), binding["roots"], recipe["source_max_nodes"], recipe["max_nodes"])
                if any(any(clade[field] != binding[field] for field in ("nodes", "edges", "leaves")) for clade in clades.values()):
                    raise ValueError("independent actual source TREE dimensions differ from immediate binding")
                canonical_common = canonical_artifacts = None
                for config in TINY_CONFIGURATIONS if label == "tiny" else CONFIGURATIONS:
                    prefix = evidence / f"{label}-{config['storage']}-workers-{config['workers']}-{config['initialization']}"
                    packet, raw_id = invoke(command_for(programs["workload"], Path(binding["source"]["path"]), config, recipe, binding["roots"], prefix), "prevalidation", config, dataset=label)
                    common, stable = check_observation(packet, config, recipe, binding)
                    if canonical_common is not None and common != canonical_common:
                        raise ValueError("exact trials/scores/decisions/anchored science differ across ownership/backings/workers")
                    canonical_common = common
                    artifacts, checks = audit_artifacts(prefix, config, recipe, packet["metrics"], binding, clades, label == "tiny")
                    actual = {(item["kind"], item.get("logical_id")): Path(item["path"]) for item in artifacts}
                    if canonical_artifacts is not None and any(not files_equal(path, canonical_artifacts[key]) for key, path in actual.items()):
                        raise ValueError("actual clade/chosen/assigned/maps/seeds/merged/journal bytes differ")
                    canonical_artifacts = actual
                    manifest["prevalidation"].append({"dataset": label, "configuration": config, "raw_sequence": raw_id,
                        "common_signature": common, "work_signature": stable,
                        "common_signature_sha256": digest_signature(common), "work_signature_sha256": digest_signature(stable),
                        "artifacts": artifacts, "actual_output_checks": checks})
                    save(); print("prevalidated " + prefix.name, file=sys.stderr, flush=True)
            recheck()
            if sequence != 16 or sum(len(item["artifacts"]) for item in manifest["prevalidation"]) != 352:
                raise ValueError("frozen preparation child/artifact coverage differs")
            manifest.update(status="prepared", prepared_utc=datetime.now(timezone.utc).isoformat(), raw_records=sequence,
                raw_preparation_identity=identity(raw_path), proof_artifacts=352, generated_input_artifacts=1)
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
        leading = ["round", "order", "initialization", "leaf_access", "storage", "workers", "total_seconds", "process_wall_seconds", "peak_rss_kib"]
        columns = leading + sorted(set().union(*(row.keys() for row in measured)) - set(leading))
        with output.open("x", newline="") as stream:
            writer = csv.DictWriter(stream, columns, delimiter="\t", lineterminator="\n"); writer.writeheader(); writer.writerows(measured)
        if sequence != 28:
            raise ValueError("frozen complete native child coverage differs")
        manifest.update(status="complete", finished_utc=datetime.now(timezone.utc).isoformat(), measured_rows=8,
            warmup_rows=4, raw_records=sequence, timed_artifacts=0, total_new_artifacts=353,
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
