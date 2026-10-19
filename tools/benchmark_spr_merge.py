#!/usr/bin/env python3
"""Campaign26: typed working-tree ingestion versus independent snapshot/add.

The four fixed C25 variants are already independently replayed science. This
campaign binds those actual bytes/transcripts, merges them with the unchanged
ordinary graph path, and compares every new final canonical native file before
timing. It does not recursively reacquire prior campaigns or create giant text
or dense genome representations for the real datasets.
"""
import argparse
from collections import Counter
import csv
from datetime import datetime, timezone
import json
import math
import os
from pathlib import Path
import platform
import struct
import sys
import traceback

from benchmark_anchor import scalar_stream
from benchmark_loaders import build_identity, source_identity
from benchmark_sampling_session import digest_signature, durations, require_ints
from benchmark_sampling_spr import (check_observation as check_retained_spr,
    logical_ids, replay_log, STABLE_WORK, transcript)
from benchmark_sampling_view import CONSUMER_FIELDS, SCIENCE_FIELDS
from benchmark_scored_spr import same_sources, validate_native_measurements
from benchmark_spr import files_equal, identity, run_command
from scored_spr_evidence import keyed_seed

SCHEMA = "ogi-phylo-spr-merge-measurement-v1"
CONFIGURATIONS = [{"mode": mode, "storage": pool, "workers": workers}
                  for pool in ("chain", "cdra") for workers in (1, 4)
                  for mode in ("snapshot", "direct")]
MOVE_HEADER = "id\tstep\tsrc\tdst\told_parent\told_destination_parent\tnew_parent\tbridge_child\tsuppressed\n"


def retained_spr_binding(proof_path):
    """Bind only the immediate C25 science, not an expanding lineage walk."""
    proof = json.loads(proof_path.read_text())
    if (proof.get("schema") != "ogi-phylo-sampling-spr-measurement-v1"
            or proof.get("status") != "complete" or proof.get("raw_records") != 69):
        raise ValueError("complete retained campaign25 proof required")
    raw_path = Path(proof["raw_final_identity"]["path"])
    if identity(raw_path) != proof["raw_final_identity"]:
        raise ValueError("retained C25 raw journal changed")
    rows = [json.loads(line) for line in raw_path.read_text().splitlines()]
    if len(rows) != 69 or any(row["raw_sequence"] != n or row["returncode"] or row["timed_out"]
                              for n, row in enumerate(rows, 1)):
        raise ValueError("retained C25 journal has missing/failed children")
    recipe = proof["recipe"]
    if any(recipe.get(key) != value for key, value in {"waves": 1, "width": 4, "count": 4,
            "start": 12, "seed": 1979, "spr_moves": 4, "spr_seed": 2718, "spr_attempts": 1000}.items()):
        raise ValueError("retained C25 science uses another recipe")
    result = {"proof_manifest": identity(proof_path), "raw_evidence": identity(raw_path), "datasets": {}}
    collection = proof["bounded_prevalidation"] + proof["prevalidation"]
    for label in ("tiny", "real10k", "full20b"):
        candidates = [item for item in collection if item["dataset"] == label
                      and item["configuration"] == {"mode": "owned", "storage": "chain", "workers": 1}]
        if len(candidates) != 1:
            raise ValueError("retained canonical C25 variant set absent/ambiguous")
        canonical = candidates[0]
        if (canonical["status"] != "exact_native_bytes_transcript_and_independent_replay"
                or [item["logical_id"] for item in canonical["independent_replay"]] != list(logical_ids(recipe))):
            raise ValueError("retained four independent SPR replays incomplete")
        dataset = proof["datasets"][label]
        if identity(Path(dataset["source"]["path"])) != dataset["source"]:
            raise ValueError("actual retained sampled source changed")
        packet = rows[canonical["raw_sequence"] - 1]
        common, work = check_retained_spr(packet, canonical["configuration"], recipe, dataset, exported=True)
        if common != canonical["common_signature"] or work != canonical["work_signature"]:
            raise ValueError("retained C25 complete stdout science differs")
        artifacts = []
        for artifact in canonical["artifacts"]:
            actual = identity(Path(artifact["path"]))
            if actual != {key: artifact[key] for key in actual}:
                raise ValueError("actual retained C25 variant/log changed")
            artifacts.append(artifact)
        variants = []
        for logical in logical_ids(recipe):
            native = next(item for item in artifacts if item["logical_id"] == logical and item["kind"] == "snapshot")
            moves = next(item for item in artifacts if item["logical_id"] == logical and item["kind"] == "moves")
            accepted = transcript(packet["metrics"], logical, recipe["spr_moves"])
            if Path(moves["path"]).read_text() != replay_log(accepted):
                raise ValueError("retained actual move log differs from complete C25 stdout")
            replay = canonical["independent_replay"][logical - recipe["start"]]
            replay_packet = rows[replay["raw_sequence"] - 1]
            if (replay_packet["metrics"] != replay["metrics"]
                    or replay["metrics"].get("verified") != "exact_spr_replay"):
                raise ValueError("retained native replay binding differs")
            variants.append({"logical_id": logical, "native": native, "moves": moves,
                             "transcript": accepted, "independent_raw_sequence": replay["raw_sequence"]})
        result["datasets"][label] = {"source": dataset["source"],
            **{key: dataset[key] for key in ("nodes", "edges", "leaves")},
            "common_signature": common, "variants": variants, "canonical_raw_sequence": canonical["raw_sequence"]}
    return result


def tiny_projection(paths):
    """Literal four-site complete-DAG projection; hard bounded, independent.

    Canonical keys use exact states and partitions of named leaf sets. This is
    deliberately NOT a native hash/signature check, and never sees real10k or
    full20B. Weight minima preserve the first equal float (including zero sign).
    """
    from test_sampling_campaign import parse_native
    nodes, edges, node_counts, edge_counts = {}, {}, Counter(), Counter()
    reference = None
    for path in paths:
        graph = parse_native(path)
        if len(graph["nodes"]) > 32 or len(graph["reference"]) != 4:
            raise ValueError("independent tiny oracle node/site cap exceeded")
        if reference is not None and reference != graph["reference"]:
            raise ValueError("tiny merge references differ")
        reference = graph["reference"]
        leaves, keys, partitions = {}, {}, {}
        pending = set(graph["nodes"])
        while pending:
            ready = [node for node in pending if all(graph["edges"][edge][4] in leaves
                                                      for edge in graph["outgoing"][node])]
            if not ready:
                raise ValueError("cycle in tiny projected source")
            for node in ready:
                outgoing = [graph["edges"][edge] for edge in graph["outgoing"][node]]
                if not outgoing:
                    name = graph["nodes"][node]
                    if not name:
                        raise ValueError("tiny oracle requires explicit leaf identities")
                    leaves[node] = frozenset((name,))
                    partitions[node] = (tuple(leaves[node]),)
                    key = ("leaf", name)
                else:
                    clades = {}
                    for edge in outgoing:
                        child_leaves = leaves[edge[4]]
                        if edge[3] in clades and clades[edge[3]] != child_leaves:
                            raise ValueError("tiny clade alternatives disagree")
                        clades[edge[3]] = child_leaves
                    combined = set()
                    for members in clades.values():
                        if combined.intersection(members):
                            raise ValueError("tiny clades overlap sample identities")
                        combined.update(members)
                    leaves[node] = frozenset(combined)
                    partitions[node] = tuple(sorted(tuple(sorted(members)) for members in clades.values()))
                    key = ("ua",) if node == graph["root"] else ("inner", graph["states"][node], partitions[node])
                if key in nodes and nodes[key]["state"] != graph["states"][node]:
                    raise ValueError("same tiny sample has conflicting genomes")
                keys[node] = key
                nodes[key] = {"state": graph["states"][node], "partition": partitions[node], "leaves": leaves[node]}
                node_counts[key] += 1
                pending.remove(node)
        for edge in graph["edges"]:
            key = keys[edge[2]], keys[edge[4]]
            if key[0] == key[1]:
                raise ValueError("tiny canonical projection collapses a unary edge")
            old = edges.get(key)
            if old is None or struct.unpack("<f", edge[6])[0] < struct.unpack("<f", old)[0]:
                edges[key] = edge[6]
            edge_counts[key] += 1
    # Ordinary MergeDAG snapshots suppress redundant UA attachments to a node
    # with a real incoming edge, while the owner still retains their counts.
    has_parent = {child for parent, child in edges if parent != ("ua",)}
    active = {key: weight for key, weight in edges.items() if key[0] != ("ua",) or key[1] not in has_parent}
    return {"nodes": nodes, "edges": active, "owner_edges": edges, "node_counts": node_counts,
            "edge_counts": edge_counts, "reference": reference, "key_by_node": keys}


def prove_tiny_merge(inputs, candidate):
    expected, actual = tiny_projection(inputs), tiny_projection([candidate])
    if (expected["nodes"] != actual["nodes"] or expected["edges"] != actual["edges"]
            or expected["reference"] != actual["reference"]):
        raise ValueError("complete tiny canonical nodes/partitions/genomes/weighted edges differ")
    from test_sampling_campaign import parse_native
    graph = parse_native(candidate)
    if sorted(graph["nodes"]) != list(range(len(graph["nodes"]))) or graph["root"] != 0 or graph["reference_id"]:
        raise ValueError("tiny merged native output has noncanonical IDs or reference ID")
    for edge in graph["edges"]:
        before, after = graph["states"][edge[2]], graph["states"][edge[4]]
        changes = [(p + 1, x, (y,), b"") for p, (x, y) in enumerate(zip(before, after)) if x != y]
        if edge["mutations"] != changes:
            raise ValueError("tiny merged mutation projection differs at an actual edge")
        parent, child = (actual["key_by_node"][edge[field]] for field in (2, 4))
        members = tuple(sorted(actual["nodes"][child]["leaves"]))
        if edge[3] != actual["nodes"][parent]["partition"].index(members):
            raise ValueError("tiny merged canonical clade number differs from lexical leaf-set partition")
    return {"status": "exact_independent_python_nodes_partitions_states_edges_weights_mutations",
            "nodes": len(expected["nodes"]), "edges": len(expected["edges"]),
            "owner_edges": len(expected["owner_edges"]),
            "source_node_occurrences": sum(expected["node_counts"].values()),
            "source_edge_occurrences": sum(expected["edge_counts"].values())}


def ordinary_command(executable, binding, recipe, destination):
    return [str(executable), "--format", "native", "--storage", "chain", "--genomes", "shared", "--workers", "1",
            "--memory-bytes", str(recipe["aggregate_bytes"]), "--merge", "--validate", "--merge-save", str(destination),
            *[variant["native"]["path"] for variant in binding["variants"]]]


def command_for(executable, source, config, recipe, prefix=None):
    result = [str(executable), "--mode", config["mode"], "--storage", config["storage"],
              "--genomes", recipe["genomes"], "--workers", str(config["workers"])]
    # Explicit budgets make LIMITS distinct from observed live/peak storage.
    for name in ("source_bytes", "job_bytes", "merge_bytes", "output_bytes", "controller_bytes", "aggregate_bytes"):
        result += ["--" + name.replace("_", "-"), str(recipe[name])]
    for name, flag in (("count", "samples"), ("start", "sample-start"), ("seed", "sample-seed"),
                       ("moves", "moves"), ("spr_seed", "spr-seed"), ("attempts", "attempts")):
        result += ["--" + flag, str(recipe[name])]
    if prefix is not None:
        result += ["--save-prefix", str(prefix)]
    return [*result, str(source)]


def expected_move_log(values, recipe):
    result = MOVE_HEADER
    for logical in logical_ids(recipe):
        for row in replay_log(transcript(values, logical, recipe["moves"])).splitlines()[1:]:
            result += str(logical) + "\t" + row + "\n"
    return result


def check_observation(record, config, recipe, binding, exported=False):
    validate_native_measurements(record); scalar_stream(record)
    values = record["metrics"]
    durations(values)
    prefix = "spr_merge_"
    if any(values[prefix + key] != wanted for key, wanted in
           (("mode", config["mode"]), ("storage", config["storage"]), ("genomes", recipe["genomes"]))):
        raise ValueError("requested typed ingestion/backing/genome path was not executed")
    count, workers = recipe["count"], config["workers"]
    exact = {"workers_requested": workers, "workers_used": workers, "samples": count,
             "sample_start": recipe["start"], "sample_seed": recipe["seed"], "moves_per_sample": recipe["moves"],
             "spr_seed": recipe["spr_seed"], "attempts": recipe["attempts"], "decoder_workers": 1,
             "source_nodes": binding["nodes"], "source_edges": binding["edges"], "source_leaves": binding["leaves"],
             "source_preparations": 1, "executor_preparations": 1, "variant_submitted": count,
             "variant_succeeded": count, "variant_failed": 0, "variant_cancelled": 0, "graphs_added": count,
             "source_limit_bytes": recipe["source_bytes"], "job_limit_bytes": recipe["job_bytes"],
             "merge_limit_bytes": recipe["merge_bytes"], "output_limit_bytes": recipe["output_bytes"],
             "controller_limit_bytes": recipe["controller_bytes"], "aggregate_limit_bytes": recipe["aggregate_bytes"]}
    exact["aggregate_reserved_bytes"] = (recipe["source_bytes"] + recipe["controller_bytes"]
        + count * recipe["job_bytes"] + recipe["merge_bytes"] + recipe["output_bytes"])
    require_ints(values, {prefix + key: value for key, value in exact.items()})
    if exact["aggregate_reserved_bytes"] > recipe["aggregate_bytes"]:
        raise ValueError("unique complete-workload quotas exceed aggregate admission")
    require_ints(values, {"merge_add_calls": count, "merge_add_successes": count, "merge_add_failures": 0,
                         "merge_working_calls": count if config["mode"] == "direct" else 0,
                         "merge_working_successes": count if config["mode"] == "direct" else 0,
                         "merge_working_failures": 0, "snapshot_calls": 1, "snapshot_failures": 0})
    common = {}
    initial = binding["common_signature"]
    per_job_work = []
    phase_sums = {phase: 0.0 for phase in ("initialize", "moves", "validation", "snapshot", "verification", "total")}
    for logical in logical_ids(recipe):
        p = f"sample_{logical}_"
        if values[p + "status"] != "succeeded" or values[p + "spr_status"] != "succeeded":
            raise ValueError("joined sampled variant sibling did not succeed")
        for suffix in (*SCIENCE_FIELDS, *("consumer_" + field for field in CONSUMER_FIELDS)):
            key = p + suffix
            if values[key] != initial[key]:
                raise ValueError("same-ID initial selected sample/consumer differs from retained C25 proof")
            common[key] = values[key]
        require_ints(values, {p + "spr_initial_rng_state": keyed_seed(recipe["spr_seed"], logical),
            p + "spr_completed_moves": recipe["moves"], p + "spr_working_released": 0,
            p + "spr_working_snapshot_calls": 1 if config["mode"] == "snapshot" else 0,
            p + "spr_working_snapshot_failures": 0})
        for field in (*STABLE_WORK, "final_rng_state", "completed_moves", "initial_rng_state"):
            key = p + "spr_" + (field if field.endswith("rng_state") or field == "completed_moves" else "working_" + field)
            if values[key] != initial[key]:
                raise ValueError("same-ID full SPR RNG/topology/work differs from independently replayed C25 variant")
            common[key] = values[key]
        actual = transcript(values, logical, recipe["moves"])
        wanted = next(item["transcript"] for item in binding["variants"] if item["logical_id"] == logical)
        if actual != wanted:
            raise ValueError("actual accepted SPR transcript differs from retained independently replayed variant")
        common[p + "moves"] = actual
        if config["mode"] == "direct" and int(values[p + "spr_working_snapshot_plan_bytes"]):
            raise ValueError("direct working ingestion unexpectedly prepared a snapshot")
        job_times = {phase: float(values[p + "spr_" + phase + "_seconds"]) for phase in phase_sums}
        if sum(value for phase, value in job_times.items() if phase != "total") > job_times["total"] + 6e-9:
            raise ValueError("private job phases exceed that synchronous job wall")
        for phase, value in job_times.items():
            phase_sums[phase] += value
        per_job_work.append(job_times["total"])
    for field in CONSUMER_FIELDS:
        key = prefix + "consumer_" + field
        if not 0 <= int(values[key]) < 1 << 64:
            raise ValueError("invalid complete final consumer observation")
        common[key] = values[key]
    require_ints(values, {prefix + "consumer_leaves": binding["leaves"],
                         prefix + "consumer_samples": binding["leaves"]})
    for key in ("graphs_added", "merge_nodes", "merge_edges"):
        common[prefix + key] = values[prefix + key]
    current, peak = (int(values[prefix + key]) for key in ("owned_live_bytes", "owned_peak_upper_bound_bytes"))
    if not 0 < current <= peak <= exact["aggregate_reserved_bytes"]:
        raise ValueError("unique-owner complete current/peak envelope inconsistent with admission")
    owners = {"source_budget": recipe["source_bytes"], "controller_budget": recipe["controller_bytes"],
              "merge_budget": recipe["merge_bytes"], "output_budget": recipe["output_bytes"],
              **{f"job_{logical}_budget": recipe["job_bytes"] for logical in logical_ids(recipe)}}
    for owner, limit in owners.items():
        require_ints(values, {prefix + owner + "_limit_bytes": limit})
        live, maximum = (int(values[prefix + owner + "_" + field]) for field in ("owned_live_bytes", "owned_peak_bytes"))
        if not 0 < live <= maximum <= limit:
            raise ValueError("one unique private owner exceeded its current/peak/quota contract")
    for generic, field in (("owned_live_bytes", "owned_live_bytes"), ("owned_peak_upper_bound_bytes", "owned_peak_bytes"),
                           ("scratch_peak_upper_bound_bytes", "scratch_peak_bytes"), ("allocation_count", "allocation_count"),
                           ("tracked_copy_bytes", "tracked_copy_bytes")):
        require_ints(values, {prefix + generic: sum(int(values[prefix + owner + "_" + field]) for owner in owners)})
    arena = 4 << 30 if config["storage"] == "cdra" else 0
    require_ints(values, {prefix + "source_virtual_bytes": arena,
                         prefix + "working_virtual_bytes": count * arena, prefix + "view_virtual_bytes": count * arena,
                         prefix + "projection_virtual_bytes": count * arena if config["mode"] == "snapshot" else 0,
                         prefix + "merged_virtual_bytes": arena, prefix + "output_virtual_bytes": arena})
    if config["mode"] == "direct":
        require_ints(values, {prefix + "projection_" + field: 0 for field in
            ("planned_bytes", "reserved_bytes", "metadata_bytes", "virtual_bytes", "index_bytes")})
        if any(float(values[prefix + field]) for field in ("job_snapshot_sum_seconds", "job_verification_sum_seconds")):
            raise ValueError("direct mode reported intermediate snapshot/verification work")
    require_ints(values, {prefix + "runtime_virtual_bytes": int(values[prefix + "queue_bytes"])})
    for owner in ("source", "view", "working", "projection", "merged", "output"):
        planned, reserved = (int(values[prefix + owner + "_" + field]) for field in ("planned_bytes", "reserved_bytes"))
        if not 0 <= planned <= reserved:
            raise ValueError("logical planned storage exceeds allocator reservation")
    joined, work = (float(values[prefix + key + "_seconds"]) for key in ("variant_joined", "job_work_sum"))
    if (joined > float(values[prefix + "variant_wall_seconds"]) + 2e-9
            or work > workers * joined + (count + 1) * 1e-9 or max(per_job_work) > joined + 2e-9):
        raise ValueError("summed private synchronous work differs from joined parallel wall")
    for phase, actual_sum in phase_sums.items():
        reported = float(values[prefix + "job_" + ("work" if phase == "total" else phase) + "_sum_seconds"])
        if abs(actual_sum - reported) > (count + 1) * 1e-9:
            raise ValueError("summed private phase metric differs from complete sibling journal")
    nested = sum(float(values[prefix + "job_" + phase + "_sum_seconds"])
                 for phase in ("initialize", "moves", "validation", "snapshot", "verification"))
    if nested > work + 6e-9:
        raise ValueError("summed private phases exceed summed private work")
    partition = sum(float(values[prefix + phase + "_seconds"]) for phase in
        ("load", "source_prepare", "runtime_prepare", "sample_wall", "variant_wall", "merge_wall", "snapshot", "validation", "consumer"))
    if abs(partition - float(values[prefix + "total_seconds"])) > 1e-8:
        raise ValueError("disjoint source/sample/variant/merge/final phases do not partition whole wall")
    # Every deterministic work/storage field remains exact within a frozen
    # configuration. CPU, RSS and wall times are independent observations.
    stable = {key: value for key, value in values.items() if not key.endswith(("_seconds", "_rss_kib"))}
    return common, stable


def observation(record, config, recipe):
    values = record["metrics"]
    result = {key: (float(value) if key.endswith("_seconds") else int(value))
              for key, value in values.items() if key.endswith("_seconds") or key.endswith(("_bytes", "_count"))}
    result.update({key: float(value) if key.endswith("_seconds") else int(value)
                   for key, value in record["native_measurements"].items()
                   if key in ("process_wall_seconds", "user_seconds", "system_seconds", "peak_rss_kib")})
    result["total_seconds"] = float(values["spr_merge_total_seconds"])
    return result


def audit_artifacts(prefix, recipe, values, canonical):
    merged, moves = (Path(str(prefix) + suffix) for suffix in (".merged.pb", ".moves.tsv"))
    if (not files_equal(merged, canonical)
            or moves.read_text() != expected_move_log(values, recipe)):
        raise ValueError("actual final canonical bytes or complete move log differ")
    if set(prefix.parent.glob(prefix.name + ".*")) != {merged, moves}:
        raise ValueError("missing or unexpected direct-ingestion proof artifact")
    return [{"kind": kind, **identity(path)} for kind, path in (("merged", merged), ("moves", moves))]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("workload", "ogi", "spr-proof-manifest", "output", "evidence-directory"):
        parser.add_argument("--" + name, required=True, type=Path)
    parser.add_argument("--runner", type=Path)
    parser.add_argument("--source", type=Path, default=Path(__file__).resolve().parents[1])
    parser.add_argument("--libogi-source", type=Path, default=Path("/home/ogi-agent/github/libogi"))
    parser.add_argument("--phase", choices=("prepare", "measure"), required=True)
    args = parser.parse_args()
    recipe = {"waves": 1, "width": 4, "count": 4, "start": 12, "seed": 1979, "genomes": "shared",
              "moves": 4, "spr_seed": 2718, "attempts": 1000, "source_bytes": 2 << 30, "job_bytes": 2 << 30,
              "merge_bytes": 4 << 30, "output_bytes": 4 << 30, "controller_bytes": 128 << 20,
              "aggregate_bytes": 24 << 30, "address_space_bytes": 128 << 30,
              "timeout_seconds": 21600, "warmups": 1, "rounds": 3}
    output, evidence, prior = args.output.resolve(), args.evidence_directory.resolve(), args.spr_proof_manifest.resolve()
    manifest_path, raw_path, failure_path = (Path(str(output) + suffix)
                                           for suffix in (".manifest.json", ".runs.jsonl", ".failure.json"))
    paths = {"workload": args.workload.resolve(), "ogi": args.ogi.resolve(),
             "runner": args.runner.resolve() if args.runner else args.ogi.resolve().parent / "ogi_phylo_measure"}
    directories = {"ogi_phylo": args.source.resolve(), "libogi": args.libogi_source.resolve()}
    manifest = raw = None
    sequence, owned = 0, False

    def save():
        manifest_path.write_text(json.dumps(manifest, indent=2, sort_keys=True) + "\n")

    def invoke(command, phase, config=None, **extra):
        nonlocal sequence
        packet = run_command(command, paths["runner"], recipe["timeout_seconds"], recipe["address_space_bytes"])
        sequence += 1
        raw.write(json.dumps({"raw_sequence": sequence, "phase": phase, "configuration": config,
            "execution_limits": {key: recipe[key] for key in ("timeout_seconds", "address_space_bytes")},
            **extra, **packet}, sort_keys=True) + "\n")
        raw.flush()
        validate_native_measurements(packet); scalar_stream(packet)
        return packet, sequence

    def programs():
        return {name: identity(path) | {"build": build_identity(path)} for name, path in paths.items()}

    def sources():
        return {name: source_identity(path) for name, path in directories.items()}

    try:
        if args.phase == "prepare":
            if any(path.exists() for path in (output, manifest_path, raw_path, failure_path, evidence)):
                raise ValueError("exclusive epoch already exists; retain it and choose new paths")
            output.parent.mkdir(parents=True, exist_ok=True); evidence.mkdir(parents=True)
            manifest = {"schema": SCHEMA, "status": "initializing", "started_utc": datetime.now(timezone.utc).isoformat(),
                "platform": platform.platform(), "python": sys.version, "cpu_affinity": sorted(os.sched_getaffinity(0)),
                "recipe": recipe, "configurations": CONFIGURATIONS, "ordinary_controls": [], "prevalidation": []}
            with manifest_path.open("x") as stream:
                stream.write(json.dumps(manifest, indent=2, sort_keys=True) + "\n")
            owned, raw = True, raw_path.open("x")
        else:
            manifest = json.loads(manifest_path.read_text())
            if (manifest.get("schema") != SCHEMA or manifest.get("status") != "prepared"
                    or manifest.get("recipe") != recipe or manifest.get("configurations") != CONFIGURATIONS):
                raise ValueError("complete matching preparation required")
            if output.exists() or failure_path.exists() or identity(raw_path) != manifest["raw_preparation_identity"]:
                raise ValueError("completed/failed/modified epoch cannot be restarted")
            sequence, owned, raw = manifest["raw_records"], True, raw_path.open("a")
        program_binding, source_binding, inherited = programs(), sources(), retained_spr_binding(prior)

        def recheck():
            if (program_binding != programs() or not same_sources(source_binding, sources())
                    or inherited != retained_spr_binding(prior)):
                raise ValueError("frozen program/source/actual C25 science changed")
            for proof in [*manifest["ordinary_controls"], *manifest["prevalidation"]]:
                for artifact in proof["artifacts"]:
                    if identity(Path(artifact["path"])) != {key: artifact[key] for key in ("path", "bytes", "sha256")}:
                        raise ValueError("prepared actual final bytes/transcript changed")

        if args.phase == "prepare":
            manifest.update(status="prevalidating", sources=source_binding, executables=program_binding, input_binding=inherited,
                comparison_policy="same four C25 source-view samples and keyed SPR edits; serial merge of variants ONLY, no source occurrence",
                proof_policy="ordinary graph-add controls use retained independently replayed C25 actual variants; all final canonical native bytes exact; tiny independent Python node/partition/state/edge/mutation projection",
                timing_policy="NO files in timing children; load/validate/prepare, sample/consume, mutate/validate, serial ingestion, final snapshot/validate/consume included",
                resource_policy="unique source/controller/private working/merge/output owners counted once; independent budget peaks are envelopes, not simultaneous RSS",
                failure_policy="append every terminal child before checks; preserve all failures/partials; never retry/redraw/overwrite",
                order="snapshot/direct within each backing/P1/P4; reverse complete order on second measured repetition",
                cache_policy="ordinary warm filesystem cache, shared development host; no host/percentage/allocator-win gate",
                not_claimed="scored search, biology, shared mutable merge, allocator replacement, snapshot elimination when independent output is actually needed")
            save()
            sys.path.insert(0, str(args.source.resolve() / "tests"))
            for label, binding in inherited["datasets"].items():
                canonical = evidence / f"{label}-ordinary.merged.pb"
                packet, raw_id = invoke(ordinary_command(paths["ogi"], binding, recipe, canonical),
                                        "prevalidation_ordinary_graph_merge", dataset=label)
                values = packet["metrics"]
                if values.get("operation") != "merge" or values.get("semantic_validation") != "pass":
                    raise ValueError("ordinary complete graph-add merge failed validation")
                require_ints(values, {"inputs": recipe["count"], "merge_add_calls": recipe["count"],
                                     "merge_add_successes": recipe["count"], "merge_add_failures": 0})
                proof = {"dataset": label, "raw_sequence": raw_id, "metrics": values,
                         "artifacts": [{"kind": "merged", **identity(canonical)}]}
                if label == "tiny":
                    proof["independent_python"] = prove_tiny_merge(
                        [Path(item["native"]["path"]) for item in binding["variants"]], canonical)
                manifest["ordinary_controls"].append(proof); save()
                common_canonical = None
                for config in CONFIGURATIONS:
                    prefix = evidence / f"{label}-{config['storage']}-workers-{config['workers']}-{config['mode']}"
                    packet, raw_id = invoke(command_for(paths["workload"], Path(binding["source"]["path"]), config, recipe, prefix),
                                            "prevalidation_spr_merge", config, dataset=label)
                    common, work = check_observation(packet, config, recipe, binding, exported=True)
                    if common_canonical is not None and common != common_canonical:
                        raise ValueError("same complete sampling/SPR/final scientific observation differs across modes/backings/workers")
                    common_canonical = common
                    artifacts = audit_artifacts(prefix, recipe, packet["metrics"], canonical)
                    if label == "tiny":
                        prove_tiny_merge([Path(item["native"]["path"]) for item in binding["variants"]], Path(str(prefix) + ".merged.pb"))
                    manifest["prevalidation"].append({"dataset": label, "configuration": config, "raw_sequence": raw_id,
                        "status": "exact_ordinary_native_bytes_and_complete_C25_transcript", "common_signature": common,
                        "work_signature": work, "common_signature_sha256": digest_signature(common),
                        "work_signature_sha256": digest_signature(work), "artifacts": artifacts})
                    save(); print("prevalidated " + prefix.name, file=sys.stderr, flush=True)
            recheck()
            if sequence != 27 or len(manifest["prevalidation"]) != 24:
                raise ValueError("frozen preparation native coverage differs")
            manifest.update(status="prepared", prepared_utc=datetime.now(timezone.utc).isoformat(), raw_records=sequence,
                            raw_preparation_identity=identity(raw_path), proof_artifacts=51,
                            merged_native_artifacts=27, move_log_artifacts=24)
            save(); return 0
        if (manifest["executables"] != program_binding or not same_sources(manifest["sources"], source_binding)
                or manifest["input_binding"] != inherited or sequence != 27):
            raise ValueError("measurement program/source/input differs from prepared epoch")
        if len(manifest["prevalidation"]) != 24 or len(manifest["ordinary_controls"]) != 3:
            raise ValueError("complete preparation proof coverage required")
        recheck(); manifest.update(status="measuring", measuring_utc=datetime.now(timezone.utc).isoformat()); save()
        binding = inherited["datasets"]["full20b"]

        def observe(config, phase, **order):
            packet, raw_id = invoke(command_for(paths["workload"], Path(binding["source"]["path"]), config, recipe), phase, config, **order)
            common, work = check_observation(packet, config, recipe, binding)
            proof = next(item for item in manifest["prevalidation"] if item["dataset"] == "full20b" and item["configuration"] == config)
            if common != proof["common_signature"] or work != proof["work_signature"]:
                raise ValueError("timed complete science/work differs from proven exact preparation")
            return {**config, "raw_sequence": raw_id, **observation(packet, config, recipe)}

        for config in CONFIGURATIONS:
            observe(config, "warmup", warmup=1)
        measured = []
        for repetition in range(1, recipe["rounds"] + 1):
            ordered = CONFIGURATIONS if repetition % 2 else list(reversed(CONFIGURATIONS))
            for order, config in enumerate(ordered, 1):
                row = observe(config, "measured", round=repetition, order=order)
                measured.append({"round": repetition, "order": order, "input_sha256": binding["source"]["sha256"],
                                 "executable_sha256": program_binding["workload"]["sha256"], **row})
                print(f"repetition {repetition}: {config}: whole {row['total_seconds']:.6f}s", file=sys.stderr, flush=True)
        manifest.update(timing_finished_utc=datetime.now(timezone.utc).isoformat()); save()
        recheck()
        leading = ["round", "order", "mode", "storage", "workers", "total_seconds", "process_wall_seconds", "peak_rss_kib"]
        columns = leading + sorted(set().union(*(row.keys() for row in measured)) - set(leading))
        with output.open("x", newline="") as stream:
            writer = csv.DictWriter(stream, columns, delimiter="\t", lineterminator="\n")
            writer.writeheader(); writer.writerows(measured)
        if sequence != 59:
            raise ValueError("frozen complete native child coverage differs")
        manifest.update(status="complete", finished_utc=datetime.now(timezone.utc).isoformat(), measured_rows=24,
                        warmup_rows=8, measured_native_children=24, warmup_native_children=8, raw_records=sequence,
                        timed_artifacts=0, total_new_artifacts=51, raw_final_identity=identity(raw_path), output_identity=identity(output))
        save(); return 0
    except Exception as failure:
        if owned:
            manifest.update(status="failed", error=str(failure), error_type=type(failure).__name__,
                            traceback=traceback.format_exc(), failed_utc=datetime.now(timezone.utc).isoformat(), raw_records=sequence)
            save()
            with failure_path.open("x") as stream:
                stream.write(json.dumps(manifest, indent=2, sort_keys=True) + "\n")
        print(f"SPR merge benchmark failed: {failure}", file=sys.stderr, flush=True)
        return 1
    finally:
        if raw:
            raw.close()


if __name__ == "__main__":
    sys.exit(main())
