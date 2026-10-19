#!/usr/bin/env python3
"""Campaign18 frozen-source sessions versus equivalent fresh local jobs.

Prepare tiny/real complete-variant science and full-source local proofs before
timing. Fresh controls intentionally ingest/snapshot the source four times;
their final DAGs are not merged as a source-occurrence oracle.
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

from anchor_evidence import full_variant, parse_tree, prove_bounded_exports, read_anchor_map, read_jobs
from benchmark_anchor import (ANCHORS, BUDGET_FIELDS, CONTROL_PROOF_SHA, CONTROL_SHA, FULL,
                              PRIVATE, check_fitch, check_proposals, full_input_binding, scalar_stream)
from benchmark_loaders import build_identity, source_identity
from benchmark_scored_spr import input_binding as control_input_binding, same_sources, validate_native_measurements
from benchmark_spr import files_equal, identity, run_command
from compare_loaders import Graph, compare
from scored_spr_evidence import tree_topology

SCHEMA = "ogi-phylo-anchored-session-measurement-v1"
CONTROL_ANCHORS = [8, 10, 13, 17]
CONFIGURATIONS = [{"kind": "session", "storage": pool, "workers": workers}
                  for pool in ("chain", "cdra") for workers in (1, 4)] + [
                  {"kind": "fresh_control", "storage": pool, "workers": 4} for pool in ("chain", "cdra")]
WAVE_FIELDS = ("wave", "generation", "first_job", "job_count", "completed", "committed",
               "merge_graphs_before", "merge_graphs_after", "error_code", "error_offset")
RESOURCE_SUFFIXES = ("limit_bytes", "owned_live_bytes", "owned_peak_bytes", "scratch_owned_peak_bytes",
                     "allocation_count", "tracked_copy_bytes", "allocation_delta", "tracked_copy_delta_bytes")


def ledger_from_metrics(values, start, count):
    result = []
    for ident in range(start, start + count):
        p, c = f"anchor_job_{ident}_", f"anchor_scored_spr_{ident}_"
        result.append({"id": ident, "anchor": int(values[p + "anchor"]), "generation": int(values[p + "generation"]),
            "status": values[p + "status"], "candidate_status": values[c + "status"],
            **{k: int(values[p + k]) for k in ("original_score", "normalized_score", "selected_score", "selected_candidate", "improved", "committed")},
            "candidate_score": int(values[c + "score"]),
            **{k: int(values[c + k]) for k in ("initial_state", "final_state", "attempted", "rejected", "accepted", "src", "dst")}})
    return result


def local_signature(values):
    # Slot budgets are cumulative in sessions, fresh in controls. The actual
    # local science, complete proposal stream and graph/work geometry agree.
    def job_key(key):
        for prefix in ("anchor_job_", "anchor_scored_spr_"):
            if key.startswith(prefix):
                ident, separator, _ = key[len(prefix):].partition("_")
                return bool(separator and ident.isdecimal())
        return False
    return {k: v for k, v in values.items() if job_key(k)
            and not k.endswith(("_seconds", *RESOURCE_SUFFIXES))}


def work_signature(values):
    counters = ("source_nodes", "source_edges", "source_leaves", "nodes", "edges", "leaves",
                "anchor_jobs", "anchor_generation", "anchor_seed", "anchor_attempts", "anchor_improved",
                "anchor_committed", "anchor_exhausted", "anchor_succeeded", "anchor_failed", "anchor_cancelled")
    return {**local_signature(values), **{k: v for k, v in values.items()
        if k in counters or (k.startswith(("merge_", "snapshot_")) and not k.endswith("_seconds"))}}


def read_waves(prefix):
    with Path(f"{prefix}.waves.tsv").open() as stream:
        reader = csv.DictReader(stream, delimiter="\t")
        if tuple(reader.fieldnames or ()) != WAVE_FIELDS:
            raise ValueError("unknown session waves journal grammar")
        rows = list(reader)
    if any(None in row or any(value is None for value in row.values()) for row in rows):
        raise ValueError("ragged session waves journal")
    return [{k: int(v) for k, v in row.items()} for row in rows]


def check_metrics(values, config, recipe, binding, anchors, start=0, exported=False):
    session = config["kind"] == "session"
    count = 16 if session else 4
    expected = {"source_nodes": binding["nodes"], "source_edges": binding["edges"], "source_leaves": binding["leaves"],
        "leaves": binding["leaves"], "anchor_jobs": count, "anchor_workers_requested": config["workers"],
        "anchor_workers_used": config["workers"], "anchor_generation": recipe["generation"], "anchor_seed": recipe["seed"],
        "anchor_attempts": recipe["max_attempts"], "anchor_job_bytes": recipe["job_bytes"], "anchor_merge_bytes": recipe["merge_bytes"],
        "anchor_tile_sites": recipe["tile_sites"], "anchor_max_active_sites": recipe["max_active_sites"],
        "anchor_max_node_site_work": recipe["max_node_site_work"], "anchor_succeeded": count, "anchor_failed": 0,
        "anchor_cancelled": 0, "aggregate_reserved_bytes": recipe["aggregate_bytes"], "snapshot_calls": 1, "snapshot_failures": 0}
    if session:
        expected.update(session_waves=4, session_width=4, session_jobs=16, session_job_start=0,
                        session_attempted_waves=4, session_completed_waves=4, session_evaluated_jobs=16)
    if (values["operation"] != ("anchored_spr_session" if session else "anchored_spr")
            or values["storage"] != config["storage"] or values["genomes"] != "shared"
            or any(int(values[k]) != v for k, v in expected.items())):
        raise ValueError("session/control did not execute the frozen source, policy and bounded recipe")
    if any(not math.isfinite(float(v)) or float(v) < 0 for k, v in values.items() if k.endswith("_seconds")):
        raise ValueError("invalid application phase duration")
    rows = ledger_from_metrics(values, start, count)
    if [row["anchor"] for row in rows] != anchors * (4 if session else 1):
        raise ValueError("actual complete clades differ from the frozen roots")
    local_nodes = local_edges = outside_nodes = outside_edges = logical_nodes = logical_edges = 0
    for row in rows:
        p, c = f"anchor_job_{row['id']}_", f"anchor_scored_spr_{row['id']}_"
        if row["status"] != "succeeded" or row["candidate_status"] not in ("scored", "exhausted") or row["generation"] != recipe["generation"]:
            raise ValueError("a bounded local job did not finish successfully")
        old, normal, candidate = row["original_score"], row["normalized_score"], row["candidate_score"]
        selected_candidate = row["candidate_status"] == "scored" and candidate < normal
        selected = candidate if selected_candidate else normal
        if (normal > old or row["selected_score"] != selected or row["selected_candidate"] != selected_candidate
                or row["improved"] != (selected < old) or row["committed"] != row["improved"]):
            raise ValueError("strict original-score selection/publication differs")
        n, e, leaves = (int(values[p + "extraction_" + k]) for k in ("nodes", "edges", "leaves"))
        if n != e + 1 or int(values[p + "preorder_end"]) - int(values[p + "preorder_begin"]) != n - 1:
            raise ValueError("complete local closure dimensions differ")
        check_fitch(values, p + "normalization_", n, e, leaves, int(values[p + "normalization_active_sites"]), recipe)
        if (int(values[p + "normalization_source_score"]) != old or int(values[p + "normalization_score"]) != normal):
            raise ValueError("normalization does not bind the original fragment")
        if row["candidate_status"] == "scored":
            cn, ce = int(values[p + "output_nodes"]), int(values[p + "output_edges"])
            check_fitch(values, c, cn, ce, leaves, int(values[c + "active_sites"]), recipe)
            if int(values[c + "source_score"]) < candidate or int(values[c + "error_code"]) or int(values[c + "error_offset"]):
                raise ValueError("candidate optimum/error differs")
        elif row["attempted"] != recipe["max_attempts"] or row["accepted"] or candidate:
            raise ValueError("explicit candidate exhaustion differs")
        if row["committed"]:
            cn = int(values[p + ("output_nodes" if selected_candidate else "normalized_nodes")])
            ce = int(values[p + ("output_edges" if selected_candidate else "normalized_edges")])
            local_nodes += cn - 1
            local_edges += ce
            outside_nodes += binding["nodes"] - (n - 1)
            outside_edges += binding["edges"] - (n - 1)
            logical_nodes += binding["nodes"] - (n - 1) + cn - 1
            logical_edges += binding["edges"] - (n - 1) + ce
    committed = sum(row["committed"] for row in rows)
    expected = {"anchor_improved": committed, "anchor_committed": committed,
        "anchor_exhausted": sum(row["candidate_status"] == "exhausted" for row in rows),
        "merge_graphs_added": committed + 1, "merge_anchored_calls": committed, "merge_anchored_successes": committed,
        "merge_anchored_failures": 0, "merge_anchored_local_nodes": local_nodes, "merge_anchored_local_edges": local_edges,
        "merge_anchored_outside_node_scans": committed * binding["nodes"], "merge_anchored_outside_edge_scans": committed * binding["edges"],
        "merge_anchored_outside_nodes": outside_nodes, "merge_anchored_outside_edges": outside_edges,
        "merge_anchored_logical_nodes": logical_nodes, "merge_anchored_logical_edges": logical_edges,
        "merge_source_nodes": binding["nodes"] + logical_nodes, "merge_source_edges": binding["edges"] + logical_edges,
        "merge_anchored_projection_edges": local_nodes}
    if any(int(values[k]) != v for k, v in expected.items()):
        raise ValueError("independent local/exterior occurrence accounting differs")
    if session:
        check_session_resources(values, recipe, rows, exported)
    else:
        # Existing controls keep one independent set of four fresh budgets.
        prefixes = ["anchor_controller_", "anchor_merge_", "anchor_final_", "anchor_export_"] + [
            f"anchor_job_{i}_{phase}_" for i in range(start, start + 4) for phase in PRIVATE]
        check_budget_sums(values, prefixes, recipe["aggregate_bytes"])
        phases = ("source_stage_seconds", "anchor_dispatch_seconds", "anchor_commit_seconds",
                  "anchor_final_snapshot_seconds", "anchor_final_validation_seconds", "export_seconds")
        if abs(sum(float(values[k]) for k in phases) - float(values["total_seconds"])) > 1e-7:
            raise ValueError("fresh control phases do not cover total wall time")
    return work_signature(values)


def check_budget_sums(values, prefixes, aggregate, outer=""):
    for prefix in prefixes:
        limit, live, peak, scratch = (int(values[prefix + k]) for k in BUDGET_FIELDS[:4])
        if not 0 <= live <= peak <= limit or not 0 <= scratch <= peak:
            raise ValueError("a distinct persistent budget exceeds its quota: " + prefix)
    sums = {"owned_live_bytes": "owned_live_bytes", "owned_peak_upper_bound_bytes": "owned_peak_bytes",
            "scratch_peak_upper_bound_bytes": "scratch_owned_peak_bytes", "allocation_count": "allocation_count",
            "tracked_copy_bytes": "tracked_copy_bytes"}
    if any(int(values[outer + out]) != sum(int(values[p + field]) for p in prefixes) for out, field in sums.items()):
        raise ValueError("resource totals must visit each persistent budget exactly once")
    if int(values[outer + "owned_live_bytes"]) > aggregate:
        raise ValueError("retained live ownership exceeds aggregate admission")


def check_session_resources(values, recipe, rows, exported):
    slots = [f"session_slot_{slot}_{phase}_" for slot in range(4) for phase in PRIVATE]
    check_budget_sums(values, ["session_controller_", "session_merge_", *slots], recipe["aggregate_bytes"], "session_")
    check_budget_sums(values, ["session_controller_", "session_merge_", "session_final_", "session_export_", *slots], recipe["aggregate_bytes"])
    for slot in range(4):
        for phase in PRIVATE:
            prefix = f"session_slot_{slot}_{phase}_"
            if int(values[prefix + "limit_bytes"]) != recipe["job_bytes"]:
                raise ValueError("one of four persistent graph quotas per slot differs")
            for counter, delta in (("allocation_count", "allocation_delta"), ("tracked_copy_bytes", "tracked_copy_delta_bytes")):
                observed = [int(values[f"anchor_job_{wave * 4 + slot}_{phase}_" + counter]) for wave in range(4)]
                changes = [int(values[f"anchor_job_{wave * 4 + slot}_{phase}_" + delta]) for wave in range(4)]
                if observed != [sum(changes[:i + 1]) for i in range(4)] or int(values[prefix + counter]) != observed[-1]:
                    raise ValueError("persistent slot lifetime counters/deltas were duplicated or lost")
    if (int(values["session_final_limit_bytes"]) != recipe["aggregate_bytes"] - int(values["session_owned_live_bytes"])
            or int(values["session_controller_limit_bytes"]) != recipe["aggregate_bytes"]
            or int(values["session_merge_limit_bytes"]) != recipe["merge_bytes"]):
        raise ValueError("fresh final budget or retained source/merge reservation differs")
    if not exported and any(int(values["session_export_" + k]) for k in BUDGET_FIELDS):
        raise ValueError("timed no-export path charged proof exports")
    graphs = ["source_graph_"] + [f"anchor_job_{i}_{phase}_" for i in range(12, 16) for phase in PRIVATE]
    merge_virtual = 4 << 30 if values["storage"] == "cdra" else 0
    retained = merge_virtual + sum(int(values[p + "virtual_bytes"]) for p in graphs)
    queues = sum(int(values[f"session_wave_{w}_queue_bytes"]) for w in range(4))
    working = sum(int(values[f"anchor_scored_spr_{i}_working_virtual_bytes"]) for i in range(16))
    acquired = merge_virtual + int(values["source_graph_virtual_bytes"]) + queues + working + sum(
        int(values[f"anchor_job_{i}_{phase}_virtual_bytes"]) for i in range(16) for phase in PRIVATE)
    working_indexes = sum(int(values[f"anchor_scored_spr_{i}_working_index_bytes"]) for i in range(16))
    retired_indexes = sum(int(values[f"anchor_job_{i}_{phase}_index_bytes"]) for i in range(12) for phase in PRIVATE)
    acquired_indexes = int(values["session_retained_index_bytes"]) + retired_indexes + working_indexes
    final_virtual = int(values["final_graph_virtual_bytes"])
    if (int(values["session_retained_virtual_bytes"]) != retained
            or int(values["virtual_arena_bytes"]) != retained + final_virtual
            or int(values["session_acquired_virtual_bytes"]) != acquired
            or int(values["acquired_virtual_arena_bytes"]) != acquired + final_virtual
            or int(values["session_runtime_virtual_bytes"]) != queues
            or int(values["acquired_working_index_bytes"]) != working_indexes
            or int(values["session_acquired_index_bytes"]) != acquired_indexes
            or int(values["acquired_index_bytes"]) != acquired_indexes + int(values["final_graph_index_bytes"])
            or int(values["index_bytes"]) != int(values["session_retained_index_bytes"]) + int(values["final_graph_index_bytes"])):
        raise ValueError("retained versus retired/working/runtime virtual/index history differs")
    graphs_added = 1
    for wave in range(4):
        p = f"session_wave_{wave}_"
        winners = sum(row["committed"] for row in rows[wave * 4:wave * 4 + 4])
        exact = {"generation": recipe["generation"], "first_job": wave * 4, "job_count": 4,
                 "completed": 1, "committed": winners, "merge_graphs_before": graphs_added,
                 "merge_graphs_after": graphs_added + winners, "error_code": 0, "error_offset": 0,
                 "workers_requested": int(values["anchor_workers_requested"]),
                 "workers_used": int(values["anchor_workers_used"]), "submitted": 4, "succeeded": 4, "failed": 0, "cancelled": 0}
        if any(int(values[p + k]) != v for k, v in exact.items()):
            raise ValueError("pointer-free joined wave/merge journal differs")
        admission = int(values[p + "aggregate_reserved_bytes"])
        if not 16 * recipe["job_bytes"] + recipe["merge_bytes"] <= admission <= recipe["aggregate_bytes"]:
            raise ValueError("whole-wave private/retained-merge quotas were not admitted")
        if (int(values[p + "owned_live_bytes"]) > recipe["aggregate_bytes"]
                or float(values[p + "prepare_seconds"]) + float(values[p + "batch_seconds"]) > float(values[p + "dispatch_seconds"]) + 1e-7):
            raise ValueError("joined wave resources/phases exceed admitted outer scope")
        graphs_added += winners
    phases = ("source_stage_seconds", "session_waves_seconds", "anchor_final_snapshot_seconds",
              "anchor_final_validation_seconds", "anchor_leaf_check_seconds", "export_seconds", "controller_seconds")
    if abs(sum(float(values[k]) for k in phases) - float(values["total_seconds"])) > 1e-7:
        raise ValueError("disjoint session phases do not cover complete operation")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("ogi", "verifier", "source-verifier", "larch2", "input-proof-manifest", "control-input", "control-proof-manifest", "output", "evidence-directory"):
        parser.add_argument("--" + name, required=True, type=Path)
    parser.add_argument("--runner", type=Path)
    parser.add_argument("--source", type=Path, default=Path(__file__).resolve().parents[1])
    parser.add_argument("--libogi-source", type=Path, default=Path("/home/ogi-agent/github/libogi"))
    parser.add_argument("--larch2-source", type=Path, default=Path("/home/ogi-agent/matsen/larch2-vcf-bug"))
    parser.add_argument("--phase", required=True, choices=("prepare", "measure"))
    parser.add_argument("input", type=Path)
    args = parser.parse_args()
    manifest = raw = None
    owned, sequence = False, 0
    output = args.output.resolve()
    manifest_path, raw_path, failure_path = (Path(str(output) + suffix) for suffix in (".manifest.json", ".runs.jsonl", ".failure.json"))
    recipe = {"waves": 4, "width": 4, "count": 16, "anchors": ANCHORS, "control_anchors": CONTROL_ANCHORS,
        "seed": 1979, "generation": 1, "decoder_workers": 1, "max_attempts": 64, "tile_sites": 16,
        "max_active_sites": 1000000, "max_node_site_work": 1000000000, "min_leaves": 256, "max_leaves": 1024,
        "job_bytes": 128 << 20, "private_budgets_per_slot": 4, "merge_bytes": 2 << 30,
        "aggregate_bytes": 8 << 30, "address_space_bytes": 128 << 30, "timeout_seconds": 21600, "rounds": 3, "warmups": 1}

    def save():
        manifest_path.write_text(json.dumps(manifest, indent=2, sort_keys=True) + "\n")

    try:
        native, control_input = args.input.resolve(), args.control_input.resolve()
        evidence, executable = args.evidence_directory.resolve(), args.ogi.resolve()
        paths = {"ogi": executable, "verifier": args.verifier.resolve(), "source_verifier": args.source_verifier.resolve(),
                 "larch2": args.larch2.resolve(), "runner": args.runner.resolve() if args.runner else executable.parent / "ogi_phylo_measure"}
        directories = {"ogi_phylo": args.source.resolve(), "libogi": args.libogi_source.resolve(), "larch2": args.larch2_source.resolve()}

        def cli(config, input_path=native, prefix=None, anchors=ANCHORS, start=0):
            result = [str(executable), "--format", "native", "--storage", config["storage"], "--genomes", "shared", "--workers", "1",
                "--memory-bytes", str(recipe["aggregate_bytes"]), "--anchored-spr-session" if config["kind"] == "session" else "--anchored-spr",
                "--anchor-workers", str(config["workers"]), "--anchor-jobs", "4", "--anchor-job-start", str(start),
                "--anchor-generation", "1", "--anchor-seed", "1979", "--anchor-attempts", "64",
                "--anchor-job-bytes", str(recipe["job_bytes"]), "--anchor-merge-bytes", str(recipe["merge_bytes"]),
                "--anchor-tile-sites", "16", "--anchor-max-active-sites", "1000000", "--anchor-max-node-site-work", "1000000000",
                "--anchor-min-leaves", "256", "--anchor-max-leaves", "1024"]
            if config["kind"] == "session":
                result += ["--anchor-waves", "4"]
            for node in anchors:
                result += ["--anchor-node", str(node)]
            if prefix is not None:
                result += ["--anchor-save-prefix", str(prefix)]
            return [*result, str(input_path)]

        def invoke(command, phase, config=None, scalars=True, **extra):
            nonlocal sequence
            checked = run_command(command, paths["runner"], recipe["timeout_seconds"], recipe["address_space_bytes"])
            sequence += 1
            raw.write(json.dumps({"raw_sequence": sequence, "phase": phase, "configuration": config,
                "execution_limits": {"timeout_seconds": recipe["timeout_seconds"], "address_space_bytes": recipe["address_space_bytes"]},
                **extra, **checked}, sort_keys=True) + "\n")
            raw.flush()
            validate_native_measurements(checked)
            if scalars:
                scalar_stream(checked)
            return checked, sequence

        def programs_now():
            return {name: identity(path) | {"build": build_identity(path)} for name, path in paths.items()}

        def sources_now():
            return {name: source_identity(path) for name, path in directories.items()}

        if args.phase == "prepare":
            if any(path.exists() for path in (output, manifest_path, raw_path, failure_path, evidence)):
                raise ValueError("destination exists; preserve the epoch and select exclusive new paths")
            output.parent.mkdir(parents=True, exist_ok=True)
            evidence.mkdir(parents=True)
            manifest = {"schema": SCHEMA, "status": "initializing", "started_utc": datetime.now(timezone.utc).isoformat(),
                "platform": platform.platform(), "python": sys.version, "cpu_affinity": sorted(os.sched_getaffinity(0)),
                "recipe": recipe, "configurations": CONFIGURATIONS, "bounded_prevalidation": [], "prevalidation": []}
            with manifest_path.open("x") as stream:
                stream.write(json.dumps(manifest, indent=2, sort_keys=True) + "\n")
            owned, raw = True, raw_path.open("x")
        else:
            if output.exists() or failure_path.exists():
                raise ValueError("completed/failed destination exists; never restart an epoch")
            manifest = json.loads(manifest_path.read_text())
            if (manifest.get("schema") != SCHEMA or manifest.get("status") != "prepared"
                    or manifest["recipe"] != recipe or manifest["configurations"] != CONFIGURATIONS):
                raise ValueError("measurement requires exact completed preparation")
            previous = [json.loads(line) for line in raw_path.read_text().splitlines()]
            if (len(previous) != manifest["raw_records"] or any(r["raw_sequence"] != i for i, r in enumerate(previous, 1))
                    or any(r["returncode"] or r["timed_out"] or r["phase"] in ("warmup", "measured") for r in previous)
                    or identity(raw_path) != manifest["raw_preparation_identity"]):
                raise ValueError("raw preparation changed, failed or already began timing")
            sequence, owned, raw = len(previous), True, raw_path.open("a")
        programs, sources = programs_now(), sources_now()
        binding = full_input_binding(native, args.input_proof_manifest.resolve())
        control_binding = control_input_binding(control_input, args.control_proof_manifest.resolve())
        if control_binding["input_identity"]["sha256"] != CONTROL_SHA or control_binding["proof_manifest"]["sha256"] != CONTROL_PROOF_SHA:
            raise ValueError("bounded real source is not retained canonical C14 logical-ID0")

        def recheck():
            if programs_now() != programs or not same_sources(sources_now(), sources):
                raise ValueError("frozen source/compiler/build/program identity changed")
            if (full_input_binding(native, args.input_proof_manifest.resolve()) != binding
                    or control_input_binding(control_input, args.control_proof_manifest.resolve()) != control_binding):
                raise ValueError("retained input/upstream lineage changed")
            for proof in [*manifest["bounded_prevalidation"], *manifest["prevalidation"]]:
                for artifact in proof.get("artifacts", []):
                    if identity(Path(artifact["path"])) != artifact:
                        raise ValueError("prepared proof bytes changed")

        def proof_set(input_path, prefix, values, source_binding, config, native_proofs=False):
            count, start = (16, 0) if config["kind"] == "session" else (4, int(values.get("anchor_job_start", 0)))
            rows = read_jobs(f"{prefix}.jobs.tsv")
            if rows != ledger_from_metrics(values, start, count):
                raise ValueError("exported jobs ledger differs from complete actual observations")
            artifacts = [identity(Path(f"{prefix}.jobs.tsv")), identity(Path(f"{prefix}.merged.pb"))]
            if config["kind"] == "session":
                waves = read_waves(prefix)
                for index, wave in enumerate(waves):
                    expected = {"wave": index, **{k: int(values[f"session_wave_{index}_{k}"]) for k in WAVE_FIELDS if k != "wave"}}
                    if wave != expected:
                        raise ValueError("timing-free wave ledger differs from actual journal")
                if len(waves) != 4:
                    raise ValueError("session did not export exactly four completed waves")
                artifacts.append(identity(Path(f"{prefix}.waves.tsv")))
            observations = []
            for row in rows:
                cp = f"{prefix}.job-{row['id']}"
                mapping = read_anchor_map(cp + ".anchor.map")
                p, c = f"anchor_job_{row['id']}_", f"anchor_scored_spr_{row['id']}_"
                expected = {"id": row["id"], "generation": 1, "source_nodes": source_binding["nodes"],
                    "source_edges": source_binding["edges"], "anchor": row["anchor"], "parent": int(values[p + "parent"]),
                    "edge": int(values[p + "edge"]), "begin": int(values[p + "preorder_begin"]), "end": int(values[p + "preorder_end"]),
                    "nodes": int(values[p + "extraction_nodes"]), "edges": int(values[p + "extraction_edges"])}
                if any(mapping[k] != v for k, v in expected.items()):
                    raise ValueError("actual source binding/attachment/closure map differs")
                topology = tree_topology(Path(cp + ".normalized.pb"))
                check_proposals(values, row, topology, recipe)
                suffixes = [".fragment.pb", ".anchor.map", ".normalized.pb"]
                command = [str(paths["verifier"]), "--source", str(input_path), "--anchor", str(row["anchor"]),
                    "--fragment", cp + ".fragment.pb", "--map", cp + ".anchor.map", "--normalized", cp + ".normalized.pb",
                    "--id", str(row["id"]), "--generation", "1", "--memory-bytes", str(recipe["aggregate_bytes"])]
                if row["candidate_status"] == "scored":
                    suffixes += [".snapshot.pb", ".spr.tsv", ".fitch.pb"]
                    command += ["--snapshot", cp + ".snapshot.pb", "--spr-log", cp + ".spr.tsv", "--candidate", cp + ".fitch.pb"]
                elif any(Path(cp + suffix).exists() for suffix in (".snapshot.pb", ".spr.tsv", ".fitch.pb")):
                    raise ValueError("exhausted candidate exported scored artifacts")
                observation = {"id": row["id"], "map": mapping, "topology": topology}
                if native_proofs:
                    checked, raw_id = invoke(command, "prevalidation_native_anchor", config, logical_id=row["id"])
                    oracle = checked["metrics"]
                    exact = {k: row[k] for k in ("id", "generation", "anchor", "original_score", "normalized_score", "candidate_score", "selected_score", "improved")}
                    exact.update(nodes=mapping["nodes"], edges=mapping["edges"], parent=mapping["parent"], leaves=topology["leaves"],
                        normalization_active_sites=int(values[p + "normalization_active_sites"]), candidate_active_sites=int(values[c + "active_sites"]))
                    if oracle.get("verified") != "exact_anchored_sankoff" or any(int(oracle[k]) != v for k, v in exact.items()):
                        raise ValueError("independent native source embedding/Sankoff/replay differs")
                    observation.update(raw_sequence=raw_id, metrics=oracle)
                observations.append(observation)
                artifacts.extend(identity(Path(cp + suffix)) for suffix in suffixes)
            if {str(path) for path in prefix.parent.glob(prefix.name + ".*")} != {item["path"] for item in artifacts}:
                raise ValueError("unexpected or omitted proof artifacts")
            return {"jobs": rows, "local_proofs": observations, "artifacts": artifacts}

        def same_jobs(left_prefix, right_prefix, ids):
            for ident in ids:
                def files(prefix):
                    base = f"{prefix}.job-{ident}"
                    return {p.name[len(Path(base).name):]: p for p in Path(prefix).parent.glob(Path(base).name + ".*")}
                left, right = files(left_prefix), files(right_prefix)
                if left.keys() != right.keys() or any(not files_equal(left[k], right[k]) for k in left):
                    raise ValueError("actual corresponding local/map/proposal bytes differ")

        def bounded(label, source, source_binding, anchors, expected_winners=None):
            config = {"kind": "session", "storage": "chain", "workers": 4}
            prefix = evidence / label
            checked, raw_id = invoke(cli(config, source, prefix, anchors), "prevalidation_bounded_session", config, dataset=label)
            signature = check_metrics(checked["metrics"], config, recipe, source_binding, anchors, exported=True)
            plain, plain_id = invoke(cli(config, source, anchors=anchors), "prevalidation_bounded_noexport", config, dataset=label)
            if check_metrics(plain["metrics"], config, recipe, source_binding, anchors) != signature:
                raise ValueError("export/no-export deterministic session work differs")
            proof = {"dataset": label, "configuration": config, "prefix": str(prefix), "raw_sequence": raw_id,
                     "noexport_raw_sequence": plain_id, "work_signature": signature,
                     **proof_set(source, prefix, checked["metrics"], source_binding, config, native_proofs=True)}
            variants_dir = evidence / f"{label}-published-variants"
            variants_dir.mkdir()
            local, variants = prove_bounded_exports(source, prefix, variant_directory=variants_dir, exhaustive=label == "tiny")
            if expected_winners is not None and len(variants) != expected_winners:
                raise ValueError("tiny session did not publish all expected multiple-wave winners")
            proof.update(python_local=local, published_variants=len(variants), noexport_signature_equal=True)
            proof["artifacts"].extend(identity(path) for path in variants)
            # Every selected result is rehydrated even when it is not published.
            selected_dir = evidence / f"{label}-every-selected"
            selected_dir.mkdir()
            parsed = parse_tree(source)
            for row in proof["jobs"]:
                cp = f"{prefix}.job-{row['id']}"
                mapping = read_anchor_map(cp + ".anchor.map")
                parent = parsed["runtime_nodes"][mapping["parent"]]
                replacement = parse_tree(cp + (".fitch.pb" if row["selected_candidate"] else ".normalized.pb"), parsed["genomes"][parent])
                destination = selected_dir / f"selected-{row['id']}.pb"
                full_variant(parsed, row["anchor"], replacement, destination)
                proof["artifacts"].append(identity(destination))
            controls = []
            for wave in range(4):
                control_config = {"kind": "fresh_control", "storage": "chain", "workers": 4}
                control_prefix = evidence / f"{label}-fresh-{wave}"
                actual, child_id = invoke(cli(control_config, source, control_prefix, anchors, wave * 4),
                    "prevalidation_bounded_fresh", control_config, dataset=label, wave=wave)
                check_metrics(actual["metrics"], control_config, recipe, source_binding, anchors, wave * 4, exported=True)
                child = proof_set(source, control_prefix, actual["metrics"], source_binding, control_config)
                if child["jobs"] != proof["jobs"][wave * 4:wave * 4 + 4]:
                    raise ValueError("session/fresh actual bounded job ledgers differ")
                same_jobs(prefix, control_prefix, range(wave * 4, wave * 4 + 4))
                expected_local = {k: v for k, v in local_signature(checked["metrics"]).items()
                                  if any(k.startswith((f"anchor_job_{i}_", f"anchor_scored_spr_{i}_")) for i in range(wave * 4, wave * 4 + 4))}
                if local_signature(actual["metrics"]) != expected_local:
                    raise ValueError("session/fresh actual bounded local work differs")
                proof["artifacts"].extend(child["artifacts"])
                controls.append({"wave": wave, "raw_sequence": child_id, "jobs": child["jobs"]})
            inputs = [str(source), *map(str, variants)]
            actual, actual_id = invoke([str(executable), "--format", "native", "--genomes", "shared", "--dump", "--validate", f"{prefix}.merged.pb"], "prevalidation_bounded_local_dag", scalars=False, dataset=label)
            ordinary, ordinary_id = invoke([str(executable), "--format", "native", "--genomes", "shared", "--merge", "--dump", *inputs], "prevalidation_bounded_full_variants", scalars=False, dataset=label)
            reference, reference_id = invoke([str(paths["larch2"]), "--format", "native", "--merge", "--dump", *inputs], "prevalidation_bounded_larch2", scalars=False, dataset=label)
            proof.update(ordinary_comparison=compare(Graph(actual["stdout"]), Graph(ordinary["stdout"])),
                larch2_comparison=compare(Graph(actual["stdout"]), Graph(reference["stdout"])),
                comparison_raw_sequences=[actual_id, ordinary_id, reference_id], fresh_controls=controls,
                merge_input_count=1 + len(variants), status="exact_source_once_full_variants")
            manifest["bounded_prevalidation"].append(proof)
            save()

        if args.phase == "prepare":
            manifest.update(status="prevalidating", executables=programs, sources=sources, input_binding=binding, control_binding=control_binding,
                commands={str(config): [cli(config, start=start) for start in ([0] if config["kind"] == "session" else [0, 4, 8, 12])] for config in CONFIGURATIONS},
                proof_scope={"bounded": "independent local Sankoff/RNG and EVERY selected full fixed-exterior variant; actual ordinary/larch merge source ONCE plus strict winners",
                    "full20B": "retained sparse source inventory;16independent canonical local source embedding/Sankoff/replay proofs; actual job bytes/work bind other worker/backing/control configurations; runtime final semantic validation",
                    "not_claimed": "full20B independent whole-DAG larch equality, dense global Fitch, cumulative source evolution or search convergence"},
                comparison_policy="same16global-ID local jobs; session retains one source merger, controls reset4times; final source multiplicities intentionally differ",
                aggregation_policy="sequential control CPU/wall/allocation/copies/acquired-history SUM; RSS/live/peak/index/retainedVA MAX; no sum of cumulative session slot observations",
                failure_policy="exclusive epoch; raw terminal record retained before checking; no redraw, restart or overwritten failed output",
                timed_io_policy="no proof exports; all runtime scientific checks retained; all preparations precede timing",
                order="per backing sessionP1,P4,controlP4 odd; controlP4,sessionP4,P1 even; one warmup/configuration",
                cache_policy="ordinary warm file cache on shared development host; no winner/speedup/host qualification gate")
            save()
            sys.path.insert(0, str(args.source.resolve() / "tests"))
            from test_anchored_campaign import write_fixture
            tiny = evidence / "tiny-source.pb"
            write_fixture(tiny)
            bounded("tiny", tiny, {"nodes": 10, "edges": 9, "leaves": 5}, [2, 3, 2, 4], expected_winners=16)
            manifest["bounded_prevalidation"][-1]["artifacts"].append(identity(tiny))
            bounded("real10k", control_input, control_binding, CONTROL_ANCHORS)
            inventory, inventory_id = invoke([str(paths["source_verifier"]), "--storage", "chain", "--genomes", "shared",
                "--memory-bytes", str(recipe["aggregate_bytes"]), str(native), binding["inventory"]["path"]], "prevalidation_full_source_inventory")
            if inventory["metrics"].get("verified") != "exact" or any(int(inventory["metrics"][k]) != FULL[k] for k in ("nodes", "edges")):
                raise ValueError("fresh full-source sparse inventory equality failed")
            manifest["source_prevalidation"] = {"raw_sequence": inventory_id, "metrics": inventory["metrics"]}
            canonical = None
            for config in CONFIGURATIONS:
                name = f"{config['kind']}-{config['storage']}-workers-{config['workers']}"
                proof = {"configuration": config, "status": "running", "children": [], "artifacts": []}
                manifest["prevalidation"].append(proof)
                save()
                if config["kind"] == "session":
                    prefix = evidence / name
                    checked, raw_id = invoke(cli(config, prefix=prefix), "prevalidation_full_session", config)
                    signature = check_metrics(checked["metrics"], config, recipe, binding, ANCHORS, exported=True)
                    details = proof_set(native, prefix, checked["metrics"], binding, config, native_proofs=canonical is None)
                    proof.update(prefix=str(prefix), work_signature=signature, local_signature=local_signature(checked["metrics"]), **details)
                    proof["children"].append({"raw_sequence": raw_id, "work_signature": signature})
                    if canonical is None:
                        canonical = proof
                    else:
                        same_jobs(Path(canonical["prefix"]), prefix, range(16))
                        if proof["jobs"] != canonical["jobs"]:
                            raise ValueError("actual session ledgers differ across worker/backing configurations")
                        if config["storage"] == "chain" and proof["local_signature"] != canonical["local_signature"]:
                            raise ValueError("P1/P4 deterministic local work differs")
                else:
                    session_proof = next(p for p in manifest["prevalidation"] if p["configuration"] == {"kind": "session", "storage": config["storage"], "workers": 4})
                    for wave in range(4):
                        prefix = evidence / f"{name}-wave-{wave}"
                        checked, raw_id = invoke(cli(config, prefix=prefix, start=wave * 4), "prevalidation_full_fresh", config, wave=wave)
                        signature = check_metrics(checked["metrics"], config, recipe, binding, ANCHORS, wave * 4, exported=True)
                        child = proof_set(native, prefix, checked["metrics"], binding, config)
                        same_jobs(Path(session_proof["prefix"]), prefix, range(wave * 4, wave * 4 + 4))
                        expected_local = {k: v for k, v in session_proof["local_signature"].items()
                            if any(k.startswith((f"anchor_job_{i}_", f"anchor_scored_spr_{i}_")) for i in range(wave * 4, wave * 4 + 4))}
                        if child["jobs"] != session_proof["jobs"][wave * 4:wave * 4 + 4] or local_signature(checked["metrics"]) != expected_local:
                            raise ValueError("fresh/session actual local job work or ledgers differ")
                        proof["children"].append({"wave": wave, "raw_sequence": raw_id, "prefix": str(prefix), "work_signature": signature, "jobs": child["jobs"]})
                        proof["artifacts"].extend(child["artifacts"])
                proof["status"] = "exact_local_and_actual_job_bytes"
                save()
                print("prevalidated " + name, file=sys.stderr, flush=True)
            recheck()
            manifest.update(status="prepared", prepared_utc=datetime.now(timezone.utc).isoformat(), raw_records=sequence,
                raw_preparation_identity=identity(raw_path), full_canonical_native_jobs=16,
                full_independent_dag_equivalence=False, bounded_control_source_once=True)
            save()
            return 0

        if (manifest["executables"] != programs or not same_sources(manifest["sources"], sources)
                or manifest["input_binding"] != binding or manifest["control_binding"] != control_binding
                or len(manifest["bounded_prevalidation"]) != 2
                or any(p["status"] != "exact_source_once_full_variants" for p in manifest["bounded_prevalidation"])
                or [p["configuration"] for p in manifest["prevalidation"]] != CONFIGURATIONS
                or any(p["status"] != "exact_local_and_actual_job_bytes" for p in manifest["prevalidation"])):
            raise ValueError("measurement differs from completed frozen science preparation")
        recheck()
        manifest.update(status="measuring", measuring_utc=datetime.now(timezone.utc).isoformat())
        save()

        def observe(config, phase, **order):
            proof = next(p for p in manifest["prevalidation"] if p["configuration"] == config)
            observations, raw_ids = [], []
            for index, start in enumerate([0] if config["kind"] == "session" else [0, 4, 8, 12]):
                checked, raw_id = invoke(cli(config, start=start), phase, config, child=index, **order)
                signature = check_metrics(checked["metrics"], config, recipe, binding, ANCHORS, start)
                if signature != proof["children"][index]["work_signature"]:
                    raise ValueError("timed deterministic work differs from independently prepared jobs")
                observations.append(checked)
                raw_ids.append(raw_id)
            values = aggregate(observations, config)
            values.update(raw_sequences=",".join(map(str, raw_ids)), **config)
            return values

        for config in CONFIGURATIONS:
            observe(config, "warmup", warmup=1)
        rows = []
        for repetition in range(1, 4):
            ordered = []
            for pool in ("chain", "cdra"):
                within = [{"kind": "session", "storage": pool, "workers": w} for w in (1, 4)] + [{"kind": "fresh_control", "storage": pool, "workers": 4}]
                ordered.extend(within if repetition % 2 else reversed(within))
            for order, config in enumerate(ordered, 1):
                values = observe(config, "measured", round=repetition, order=order)
                rows.append({"round": repetition, "order": order, "input_sha256": binding["identity"]["sha256"],
                    "executable_sha256": programs["ogi"]["sha256"], **values})
                print(f"repetition {repetition}: {config}: whole {values['total_seconds']}s", file=sys.stderr, flush=True)
        recheck()
        leading = ["round", "order", "kind", "storage", "workers", "process_count", "total_seconds", "process_wall_seconds", "peak_rss_kib"]
        columns = leading + sorted(set().union(*(row.keys() for row in rows)) - set(leading))
        with output.open("x", newline="") as stream:
            writer = csv.DictWriter(stream, columns, delimiter="\t", lineterminator="\n")
            writer.writeheader()
            writer.writerows(rows)
        manifest.update(status="complete", finished_utc=datetime.now(timezone.utc).isoformat(), measured_rows=18,
            session_rows=12, aggregate_control_rows=6, warmup_rows=6, measured_native_children=36,
            warmup_native_children=12, raw_records=sequence, raw_final_identity=identity(raw_path), output_identity=identity(output))
        save()
        return 0
    except Exception as failure:
        if owned:
            manifest.update(status="failed", error=str(failure), error_type=type(failure).__name__, traceback=traceback.format_exc(),
                failed_utc=datetime.now(timezone.utc).isoformat(), raw_records=sequence)
            save()
            with failure_path.open("x") as stream:
                stream.write(json.dumps(manifest, indent=2, sort_keys=True) + "\n")
        print(f"anchored session benchmark failed: {failure}", file=sys.stderr, flush=True)
        return 1
    finally:
        if raw:
            raw.close()


def aggregate(records, config):
    """Sequential children: cumulative costs sum; simultaneous maxima do not."""
    summed = ("total_seconds", "source_stage_seconds", "anchor_dispatch_seconds", "anchor_commit_seconds",
              "anchor_final_snapshot_seconds", "anchor_final_validation_seconds", "export_seconds",
              "allocation_count", "tracked_copy_bytes", "planned_bytes", "reserved_bytes", "metadata_bytes",
              "acquired_index_bytes", "acquired_working_index_bytes", "acquired_virtual_arena_bytes")
    maximized = ("owned_live_bytes", "owned_peak_upper_bound_bytes", "scratch_peak_upper_bound_bytes", "index_bytes",
                 "virtual_arena_bytes", "virtual_arena_peak_upper_bound_bytes", "aggregate_reserved_bytes")
    result = {k: sum(float(r["metrics"][k]) for r in records) if k.endswith("_seconds") else sum(int(r["metrics"][k]) for r in records) for k in summed}
    result.update({k: max(int(r["metrics"][k]) for r in records) for k in maximized})
    result.update({k: sum(float(r["native_measurements"][k]) for r in records) for k in ("process_wall_seconds", "user_seconds", "system_seconds")})
    result["peak_rss_kib"] = max(int(r["native_measurements"]["peak_rss_kib"]) for r in records)
    result.update(process_count=len(records), source_ingestions=len(records), final_snapshots=len(records),
        published_variants=sum(int(r["metrics"]["anchor_committed"]) for r in records),
        source_occurrences=sum(int(r["metrics"]["merge_graphs_added"]) for r in records),
        local_jobs=sum(int(r["metrics"]["anchor_jobs"]) for r in records))
    local = batch = retirement = waves = 0.0
    for record in records:
        values = record["metrics"]
        ids = [int(k[len("anchor_job_"):-len("_status")]) for k in values if k.startswith("anchor_job_") and k.endswith("_status")]
        local += sum(float(values[f"anchor_job_{i}_total_seconds"]) for i in ids)
        if config["kind"] == "session":
            batch += sum(float(values[f"session_wave_{w}_batch_seconds"]) for w in range(4))
            retirement += float(values["session_retirement_seconds"])
            waves += float(values["session_waves_seconds"])
        else:
            batch += float(values["anchor_batch_seconds"])
    result.update(local_job_work_seconds=local, joined_batch_seconds=batch, retirement_seconds=retirement, session_waves_seconds=waves)
    return {k: f"{v:.9f}" if isinstance(v, float) else v for k, v in result.items()}


if __name__ == "__main__":
    sys.exit(main())
