#!/usr/bin/env python3
"""Frozen four-tree Fitch observations with complete independent byte proofs.

Run BOTH input matrices with --phase prepare before either --phase measure.
Each preparation binds retained Campaign13 source trees, rechecks their actual
DAG embeddings, then independently verifies all Fitch native/map outputs.
Warmups and measurements disable exports but retain exact in-memory policy,
leaf, payload and semantic verification. There is no older Fitch baseline.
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

from benchmark_loaders import build_identity, file_sha256, measure, source_identity
from benchmark_sampling import input_binding as dag_input_binding
from benchmark_spr import files_equal, identity, run_command


WORK_FIELDS = (
    "source_mutations", "source_alleles", "nodes", "edges", "leaves", "active_sites",
    "tiles", "dp_passes", "node_site_cells", "edge_site_cells", "leaf_lookups",
    "source_score", "source_ua_score", "score", "ua_score", "mutations", "alleles",
    "workspace_bytes", "payload_copied_bytes", "genome_branch_visits", "genome_leaf_visits",
    "genome_shared_subtrees_skipped", "genome_shared_entries_skipped",
    "validation_nodes", "validation_edges", "validation_leaves", "validation_active_sites",
    "validation_score", "validation_ua_score", "validation_tiles", "validation_node_site_cells",
    "validation_edge_site_cells", "validation_workspace_bytes", "validation_genome_branch_visits",
    "validation_genome_leaf_visits", "validation_genome_shared_subtrees_skipped",
    "validation_genome_shared_entries_skipped",
)


def work_signature(values, count):
    return {f"fitch_{i}_{field}": values[f"fitch_{i}_{field}"]
            for i in range(count) for field in WORK_FIELDS}


def input_binding(paths, proof_path):
    """Bind actual four native/map pairs to complete C13 and prior DAG science."""
    proof = json.loads(proof_path.read_text())
    if proof.get("schema") != "ogi-phylo-sampling-measurement-v1" or proof.get("status") != "complete":
        raise ValueError("source sampling manifest is not a complete Campaign13 proof")
    recipe = proof["recipe"]
    if len(paths) != 4 or len(set(paths)) != 4 or recipe["count"] != 4 or recipe["start"] != 0:
        raise ValueError("Fitch recipe needs four distinct retained sample-ID0..3 paths")
    canonical = [row for row in proof["prevalidation"]
                 if row["configuration"] == {"storage": "chain", "genomes": "shared", "sample_workers": 1}]
    if len(canonical) != 1 or canonical[0]["status"] != "exact":
        raise ValueError("source sampling proof lacks its exact canonical chain/shared/P1 configuration")
    canonical = canonical[0]
    if len(canonical["artifacts"]) != 8 or len(canonical["independent_verification"]) != 4:
        raise ValueError("source sampling proof does not contain all four native/map embedding checks")
    upstream = proof["input_binding"]
    parent_dag = Path(upstream["identity"]["path"])
    parent_proof = Path(upstream["proof_manifest"]["path"])
    if identity(parent_dag) != upstream["identity"] or identity(parent_proof) != upstream["proof_manifest"]:
        raise ValueError("retained upstream DAG bytes or independent proof changed")
    if dag_input_binding(parent_dag, parent_proof) != upstream:
        raise ValueError("upstream DAG scientific binding differs from complete retained Campaign13 lineage")
    inputs = []
    for i, path in enumerate(paths):
        native_record, map_record = canonical["artifacts"][2 * i:2 * i + 2]
        if native_record["path"] != str(path) or identity(path) != native_record:
            raise ValueError("requested tree is not the actual canonical retained sample at its logical ID")
        source_map = Path(map_record["path"])
        if identity(source_map) != map_record:
            raise ValueError("retained source sampling provenance map bytes changed")
        data = source_map.read_bytes()
        if len(data) < 40 or data[:8] != b"OGISMAP1":
            raise ValueError("source sampling map has invalid magic/header")
        seed, logical_id, nodes, edges = struct.unpack_from("<QQQQ", data, 8)
        if (seed != recipe["seed"] or logical_id != i or nodes != edges + 1
                or len(data) != 40 + 8 * (nodes + edges)):
            raise ValueError("source sampling map seed/ID/dimensions/span differ")
        checked = canonical["independent_verification"][i]
        if (checked["returncode"] or checked["timed_out"] or checked["metrics"].get("verified") != "exact"
                or int(checked["metrics"]["nodes"]) != nodes or int(checked["metrics"]["edges"]) != edges
                or int(canonical["work_signature"][f"sample_{i}_selected_nodes"]) != nodes
                or int(canonical["work_signature"][f"sample_{i}_selected_edges"]) != edges):
            raise ValueError("retained independent sample embedding result/dimensions are incomplete")
        inputs.append({"logical_id": i, "identity": native_record, "provenance": map_record,
                       "nodes": nodes, "edges": edges, "retained_independent_verification": checked})
    return {"proof_manifest": identity(proof_path), "sampling_configuration": canonical["configuration"],
            "sampling_seed": recipe["seed"], "expected_leaves": recipe["expected_leaves"],
            "inputs": inputs, "upstream_binding": upstream}


def check_fitch(values, config, recipe, binding):
    if (values["operation"] != "fitch" or values["format"] != "native"
            or values["storage"] != config["storage"] or values["genomes"] != config["genomes"]):
        raise ValueError("child did not execute the requested native Fitch policy")
    exact = {"fitch_inputs": recipe["count"], "fitch_job_budget_bytes": recipe["job_bytes"],
             "fitch_aggregate_budget_bytes": recipe["aggregate_bytes"], "fitch_tile_sites": recipe["tile_sites"],
             "fitch_max_active_sites": recipe["max_active_sites"],
             "fitch_max_node_site_work": recipe["max_node_site_work"], "workers_requested": 1, "workers_used": 1,
             "fitch_workers_requested": config["fitch_workers"], "fitch_workers_used": config["fitch_workers"],
             "fitch_submitted": recipe["count"], "fitch_succeeded": recipe["count"],
             "fitch_failed": 0, "fitch_cancelled": 0, "fitch_output_totals_are_summed": 1}
    for field, expected in exact.items():
        if int(values[field]) != expected:
            raise ValueError(f"Fitch {field} differs: {values[field]} != {expected}")
    private_live = private_peaks = nodes = edges = leaves = source_score = score = ua_score = 0
    for i in range(recipe["count"]):
        prefix = f"fitch_{i}_"
        n, e, sites = (int(values[prefix + field]) for field in ("nodes", "edges", "active_sites"))
        leaf_count = int(values[prefix + "leaves"])
        tiles = (sites + recipe["tile_sites"] - 1) // recipe["tile_sites"]
        if (n != e + 1 or n != binding["inputs"][i]["nodes"] or e != binding["inputs"][i]["edges"]
                or leaf_count != recipe["expected_leaves"]):
            raise ValueError("Fitch source/output tree topology or complete leaf inventory differs")
        if sites > recipe["max_active_sites"] or n * sites > recipe["max_node_site_work"]:
            raise ValueError("Fitch active-site or one-pass node-site work bound exceeded")
        expected_work = {"dp_passes": 2, "tiles": 2 * tiles, "node_site_cells": 2 * n * sites,
                         "edge_site_cells": 2 * e * sites, "leaf_lookups": 2 * leaf_count * sites,
                         "validation_nodes": n, "validation_edges": e, "validation_leaves": leaf_count,
                         "validation_active_sites": sites, "validation_tiles": tiles,
                         "validation_node_site_cells": n * sites, "validation_edge_site_cells": e * sites}
        for field, expected in expected_work.items():
            if int(values[prefix + field]) != expected:
                raise ValueError(f"Fitch complete two-pass/verification work differs for ID{i} {field}")
        old, new, ua = (int(values[prefix + field]) for field in ("source_score", "score", "ua_score"))
        if (not 0 <= ua <= new <= old or int(values[prefix + "source_ua_score"]) > old
                or int(values[prefix + "mutations"]) != new or int(values[prefix + "alleles"]) != new
                or int(values[prefix + "validation_score"]) != new
                or int(values[prefix + "validation_ua_score"]) != ua):
            raise ValueError("Fitch optimum/canonical mutations and exact verification scores differ")
        live, peak = int(values[prefix + "owned_live_bytes"]), int(values[prefix + "owned_peak_bytes"])
        if not 0 < live <= peak <= recipe["job_bytes"]:
            raise ValueError("Fitch output violates its admitted private owned-memory cap")
        if int(values[prefix + "scratch_owned_peak_bytes"]) > peak:
            raise ValueError("Fitch private scratch peak exceeds its owned peak")
        private_live += live
        private_peaks += peak
        nodes += n
        edges += e
        leaves += leaf_count
        source_score += old
        score += new
        ua_score += ua
    totals = {"nodes": nodes, "edges": edges, "leaves": leaves, "baseline_nodes": nodes,
              "baseline_edges": edges, "baseline_leaves": leaves, "fitch_source_score": source_score,
              "fitch_score": score, "fitch_ua_score": ua_score}
    for field, expected in totals.items():
        if int(values[field]) != expected:
            raise ValueError(f"Fitch aggregate {field} differs from complete per-ID observations")
    live, peak = int(values["owned_live_bytes"]), int(values["owned_peak_upper_bound_bytes"])
    if not private_live <= live <= peak or private_peaks > peak:
        raise ValueError("actual retained live sum or conservative peak envelope omits private budgets")
    reservation = live - private_live + recipe["count"] * recipe["job_bytes"] + int(values["fitch_control_bytes"])
    if int(values["aggregate_reserved_bytes"]) != reservation or reservation > recipe["aggregate_bytes"]:
        raise ValueError("aggregate admission is not controller live + private limits + charged runtime roots")
    if int(values["scratch_peak_upper_bound_bytes"]) > peak:
        raise ValueError("aggregate conservative scratch envelope exceeds owned peak envelope")
    queue = int(values["fitch_queue_bytes"])
    if queue <= 0 or int(values["fitch_queue_capacity"]) != queue:
        raise ValueError("executor queue byte capacity differs from its backing span")
    graph_virtual = 2 * recipe["count"] * (4 << 30) if config["storage"] == "cdra" else 0
    if int(values["virtual_arena_bytes"]) != graph_virtual + queue:
        raise ValueError("eight graph arena spans plus planned executor queue span differ")
    if (int(values["fitch_stack_bytes"]) < config["fitch_workers"] * (256 << 10)
            or min(int(values[field]) for field in ("fitch_frame_bytes", "fitch_scope_bytes", "fitch_control_bytes")) <= 0):
        raise ValueError("Fitch runtime backing omits bounded frames/scope/stacks")
    for key, value in values.items():
        if key.endswith("_seconds") and (not math.isfinite(float(value)) or float(value) < 0):
            raise ValueError(f"invalid duration {key}")
    if (float(values["fitch_executor_prepare_seconds"]) + float(values["fitch_batch_seconds"])
            > float(values["fitch_dispatch_seconds"]) + 2e-8):
        raise ValueError("executor preparation plus batch exceeds dispatch wall time")
    if (float(values["input_seconds"]) + float(values["load_seconds"]) + float(values["fitch_source_prepare_seconds"])
            > float(values["fitch_source_stage_seconds"]) + 2e-8):
        raise ValueError("serial input/load/exact preparation exceeds its containing source-stage wall time")
    if abs(sum(float(values[field]) for field in ("fitch_source_stage_seconds", "fitch_dispatch_seconds", "export_seconds"))
           - float(values["total_seconds"])) > 2e-8:
        raise ValueError("serial source/dispatch/export wall envelopes do not partition whole time")
    return work_signature(values, recipe["count"])


def check_independent(checked, values, logical_id):
    if checked["returncode"] or checked["timed_out"] or checked["metrics"].get("verified") != "exact_fitch_sankoff":
        raise RuntimeError(f"independent actual-byte Fitch Sankoff verification failed: {checked['stderr']}")
    prefix = f"fitch_{logical_id}_"
    for field in ("nodes", "edges", "leaves", "active_sites", "score", "ua_score", "source_score", "source_ua_score"):
        if int(checked["metrics"][field]) != int(values[prefix + field]):
            raise ValueError(f"actual-byte verifier {field} differs from in-memory Fitch result ID{logical_id}")
    if int(checked["metrics"]["mutation_entries"]) != int(values[prefix + "mutations"]):
        raise ValueError("actual native canonical mutation total differs from in-memory result")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--ogi", required=True, type=Path)
    parser.add_argument("--verifier", required=True, type=Path)
    parser.add_argument("--sampling-verifier", required=True, type=Path)
    parser.add_argument("--runner", type=Path)
    parser.add_argument("--input-proof-manifest", required=True, type=Path)
    parser.add_argument("--expected-leaves", required=True, type=int)
    parser.add_argument("--source", type=Path, default=Path(__file__).resolve().parents[1])
    parser.add_argument("--libogi-source", type=Path, default=Path("/home/ogi-agent/github/libogi"))
    parser.add_argument("--storage", default="chain,cdra")
    parser.add_argument("--genomes", default="copied,shared")
    parser.add_argument("--fitch-workers", default="1,4")
    parser.add_argument("--tile-sites", type=int, default=16)
    parser.add_argument("--max-active-sites", type=int, default=1000000)
    parser.add_argument("--max-node-site-work", type=int, default=1000000000)
    parser.add_argument("--memory-bytes", type=int, default=4 << 30)
    parser.add_argument("--job-bytes", type=int, default=512 << 20)
    parser.add_argument("--address-space-bytes", type=int, default=64 << 30)
    parser.add_argument("--rounds", type=int, default=3)
    parser.add_argument("--warmups", type=int, default=1)
    parser.add_argument("--proof-timeout", type=int, default=21600)
    parser.add_argument("--phase", choices=("prepare", "measure"), required=True)
    parser.add_argument("--output", required=True, type=Path)
    parser.add_argument("--evidence-directory", required=True, type=Path)
    parser.add_argument("inputs", nargs=4, type=Path)
    args = parser.parse_args()
    manifest = raw = None
    manifest_path = Path(str(args.output.resolve()) + ".manifest.json")
    raw_path = Path(str(args.output.resolve()) + ".runs.jsonl")
    failure_path = Path(str(args.output.resolve()) + ".failure.json")
    owned = False
    try:
        storages, genomes = args.storage.split(","), args.genomes.split(",")
        workers = [int(value) for value in args.fitch_workers.split(",")]
        if (any(value not in ("chain", "cdra") for value in storages)
                or any(value not in ("copied", "shared") for value in genomes)
                or any(value < 1 or value > 64 for value in workers)
                or any(len(v) != len(set(v)) for v in (storages, genomes, workers))):
            raise ValueError("invalid or duplicate storage/genome/worker policy")
        if (args.expected_leaves < 1 or args.rounds < 1 or args.warmups < 0
                or min(args.memory_bytes, args.job_bytes, args.address_space_bytes, args.proof_timeout, args.tile_sites) < 1
                or min(args.max_active_sites, args.max_node_site_work) < 0
                or max(args.memory_bytes, args.job_bytes, args.tile_sites, args.max_active_sites, args.max_node_site_work) >= 1 << 64):
            raise ValueError("invalid recipe or checked resource/work limit")
        executable, verifier, sampling_verifier = args.ogi.resolve(), args.verifier.resolve(), args.sampling_verifier.resolve()
        inputs = [path.resolve() for path in args.inputs]
        runner = args.runner.resolve() if args.runner else executable.parent / "ogi_phylo_measure"
        output, evidence = args.output.resolve(), args.evidence_directory.resolve()
        configurations = [{"storage": storage, "genomes": genome, "fitch_workers": count}
                          for storage in storages for genome in genomes for count in workers]
        recipe = {"count": 4, "decoder_workers": 1, "tile_sites": args.tile_sites,
                  "max_active_sites": args.max_active_sites, "max_node_site_work": args.max_node_site_work,
                  "job_bytes": args.job_bytes, "aggregate_bytes": args.memory_bytes,
                  "address_space_bytes": args.address_space_bytes, "expected_leaves": args.expected_leaves,
                  "rounds": args.rounds, "warmups": args.warmups}

        def command_for(config, prefix=None):
            command = [str(executable), "--format", "native", "--storage", config["storage"], "--genomes", config["genomes"],
                       "--workers", "1", "--memory-bytes", str(args.memory_bytes), "--fitch",
                       "--fitch-workers", str(config["fitch_workers"]), "--fitch-job-bytes", str(args.job_bytes),
                       "--fitch-tile-sites", str(args.tile_sites), "--fitch-max-active-sites", str(args.max_active_sites),
                       "--fitch-max-node-site-work", str(args.max_node_site_work)]
            if prefix is not None:
                command += ["--fitch-save-prefix", str(prefix)]
            return command + [str(path) for path in inputs]

        def save_manifest():
            manifest_path.write_text(json.dumps(manifest, indent=2, sort_keys=True) + "\n")

        def retain(record):
            raw.write(json.dumps(record, sort_keys=True) + "\n")
            raw.flush()

        sources = {"ogi_phylo": source_identity(args.source), "libogi": source_identity(args.libogi_source)}
        paths = (executable, verifier, sampling_verifier, runner)
        programs = {str(path): identity(path) | {"build": build_identity(path)} for path in paths}
        binding = input_binding(inputs, args.input_proof_manifest.resolve())
        if binding["expected_leaves"] != args.expected_leaves:
            raise ValueError("requested leaf count differs from retained complete source sampling proof")
        if args.phase == "measure":
            if output.exists() or failure_path.exists():
                raise ValueError("measurement or retained failure output already exists")
            manifest = json.loads(manifest_path.read_text())
            if manifest["status"] != "prepared" or manifest["recipe"] != recipe or manifest["configurations"] != configurations:
                raise ValueError("measurement does not match fresh completed preparation")
            owned = True
            if manifest["input_binding"] != binding or manifest["executables"] != programs:
                raise ValueError("frozen input proof/executable/build identity changed")
            for name, current in sources.items():
                if any(current[field] != manifest["sources"][name][field] for field in ("commit", "source_sha256")):
                    raise ValueError("source changed after complete independent prevalidation")
            for proof in manifest["prevalidation"]:
                for artifact in proof["artifacts"]:
                    if identity(Path(artifact["path"])) != artifact:
                        raise ValueError("actual prepared Fitch native/map output bytes changed")
            raw = raw_path.open("a")
        else:
            if any(path.exists() for path in (manifest_path, raw_path, output, failure_path, evidence)):
                raise ValueError("measurement or proof destination already exists")
            evidence.mkdir(parents=True)
            manifest = {"schema": "ogi-phylo-fitch-measurement-v1", "status": "prevalidating",
                        "started_utc": datetime.now(timezone.utc).isoformat(), "platform": platform.platform(), "python": sys.version,
                        "cpu_affinity": sorted(os.sched_getaffinity(0)), "sources": sources, "executables": programs,
                        "input_binding": binding, "recipe": recipe, "configurations": configurations,
                        "commands": [command_for(config) for config in configurations], "source_prevalidation": [], "prevalidation": [],
                        "order": "policy pairs adjacent; listed worker order in odd rounds and reverse worker order in even rounds",
                        "baseline_policy": "no older Fitch baseline exists; current implementation only",
                        "validation_policy": "actual retained inputs/maps bound to complete Campaign13 and upstream DAG science; fresh complete source "
                            "embedding recheck, then independent actual-native/map four-state Sankoff, topology/payload projection, all node genomes, leaves "
                            "and canonical mutations; every timed ID executes exact in-memory reassignment verification and full semantics",
                        "lifetime_policy": "four retained immutable sample-ID input files/independently loaded graphs; selections may repeat; all four independently owned outputs retained through join/reduction at both worker counts",
                        "peak_policy": "owned live is actual sum; SUM of independent budget peaks is conservative envelope, not observed simultaneous high-water",
                        "virtual_bytes_policy": "eight CDRA graph arena spans at 4 GiB each, plus planner's borrowed work-queue span; chain has only queue span",
                        "copy_policy": "budget tracked-copy sum is counted once; descriptive source/output payload-copy fields are not added again",
                        "work_policy": "max_node_site_work bounds one-pass N*sites; reassignment reports two DP passes, verifier one additional policy pass",
                        "rss_policy": "existing native fork/exec wait4 measurement excludes Python driver RSS history",
                        "address_cap_policy": "temporary parent soft RLIMIT_AS inherited by helper/child and restored after each existing measure call",
                        "cache_policy": "warm process-independent file cache; no cache flushing",
                        "timed_io_policy": "native/map exports and independent proof I/O are pre-timing only",
                        "parallel_time_policy": "per-job reassignment/verification duration SUM describes work, not disjoint batch wall-time components"}
            with manifest_path.open("x") as destination:
                destination.write(json.dumps(manifest, indent=2, sort_keys=True) + "\n")
            owned = True
            raw = raw_path.open("x")
            parent_dag = binding["upstream_binding"]["identity"]["path"]
            for item in binding["inputs"]:
                command = [str(sampling_verifier), "--source", parent_dag, "--candidate", item["identity"]["path"],
                           "--map", item["provenance"]["path"], "--seed", str(binding["sampling_seed"]),
                           "--id", str(item["logical_id"]), "--memory-bytes", str(args.memory_bytes)]
                checked = run_command(command, runner, args.proof_timeout, args.address_space_bytes)
                retain({"phase": "prevalidation_source_embedding", "logical_id": item["logical_id"], **checked})
                manifest["source_prevalidation"].append(checked)
                save_manifest()
                if (checked["returncode"] or checked["timed_out"] or checked["metrics"].get("verified") != "exact"
                        or int(checked["metrics"]["nodes"]) != item["nodes"] or int(checked["metrics"]["edges"]) != item["edges"]):
                    raise RuntimeError(f"actual retained source DAG embedding rejected: {checked['stderr']}")
            canonical = {}
            for config in configurations:
                name = f"{config['storage']}-{config['genomes']}-workers-{config['fitch_workers']}"
                prefix = evidence / name
                record = run_command(command_for(config, prefix), runner, args.proof_timeout, args.address_space_bytes)
                retain({"phase": "prevalidation_fitch", "configuration": config, **record})
                if record["returncode"] or record["timed_out"]:
                    raise RuntimeError(f"prevalidation Fitch child failed: {record['stderr']}")
                signature = check_fitch(record["metrics"], config, recipe, binding)
                proof = {"configuration": config, "status": "checking", "work_signature": signature,
                         "artifacts": [], "independent_verification": []}
                manifest["prevalidation"].append(proof)
                for logical_id in range(recipe["count"]):
                    native = Path(f"{prefix}.fitch-{logical_id}.pb")
                    source_map = Path(f"{prefix}.fitch-{logical_id}.map")
                    proof["artifacts"] += [identity(native), identity(source_map)]
                    command = [str(verifier), "--source", str(inputs[logical_id]), "--candidate", str(native),
                               "--map", str(source_map), "--id", str(logical_id), "--memory-bytes", str(args.memory_bytes)]
                    checked = run_command(command, runner, args.proof_timeout, args.address_space_bytes)
                    retain({"phase": "prevalidation_independent_fitch", "configuration": config, "logical_id": logical_id, **checked})
                    proof["independent_verification"].append(checked)
                    save_manifest()
                    check_independent(checked, record["metrics"], logical_id)
                policy = config["storage"], config["genomes"]
                if policy in canonical:
                    previous = canonical[policy]
                    if previous["work_signature"] != signature or any(not files_equal(Path(a["path"]), Path(b["path"]))
                            for a, b in zip(previous["artifacts"], proof["artifacts"])):
                        raise ValueError("worker counts changed actual native/map bytes or complete deterministic Fitch work")
                    proof["byte_identical_first_worker_configuration"] = True
                else:
                    canonical[policy] = proof
                proof["status"] = "exact"
                save_manifest()
                print(f"prevalidated {name}: four complete actual-native/map Fitch Sankoff proofs", file=sys.stderr)
            manifest.update(status="prepared", prepared_utc=datetime.now(timezone.utc).isoformat(),
                            proof_pairs=len(configurations) * recipe["count"])
            save_manifest()
            return 0

        def measured(config, phase, **sequence):
            command = command_for(config)
            previous = resource.getrlimit(resource.RLIMIT_AS)
            try:
                resource.setrlimit(resource.RLIMIT_AS, (args.address_space_bytes, previous[1]))
                elapsed, usage, values = measure(command, runner)
            except (OSError, RuntimeError, ValueError) as failure:
                retain({"phase": phase, "configuration": config, **sequence, "command": command,
                        "returncode": None, "error": str(failure), "error_type": type(failure).__name__})
                raise
            finally:
                resource.setrlimit(resource.RLIMIT_AS, previous)
            native_measurements = {"process_wall_seconds": f"{elapsed:.9f}", "peak_rss_kib": str(usage.ru_maxrss),
                                   "user_seconds": f"{usage.ru_utime:.6f}", "system_seconds": f"{usage.ru_stime:.6f}"}
            retain({"phase": phase, "configuration": config, **sequence, "command": command, "returncode": 0,
                    "metrics": values, "native_measurements": native_measurements})
            signature = check_fitch(values, config, recipe, binding)
            proof = next(item for item in manifest["prevalidation"] if item["configuration"] == config)
            if signature != proof["work_signature"]:
                raise ValueError("complete timed Fitch science/work differs from independently verified outputs")
            return {**values, **native_measurements}

        manifest["status"] = "measuring"
        save_manifest()
        for config in configurations:
            for warmup in range(1, args.warmups + 1):
                measured(config, "warmup", warmup=warmup)
        rows = []
        for round_number in range(1, args.rounds + 1):
            ordered = [{"storage": storage, "genomes": genome, "fitch_workers": count}
                       for storage in storages for genome in genomes
                       for count in (workers if round_number % 2 else reversed(workers))]
            for order, config in enumerate(ordered, 1):
                values = measured(config, "measured", round=round_number, order=order)
                row = {"round": round_number, "order": order, **config, "count": recipe["count"],
                       "input_proof_sha256": binding["proof_manifest"]["sha256"],
                       "executable_sha256": programs[str(executable)]["sha256"], **values}
                row.update({f"input_{i}_sha256": item["identity"]["sha256"] for i, item in enumerate(binding["inputs"])})
                rows.append(row)
                print(f"round {round_number}: {config}: batch {values['fitch_batch_seconds']}s whole {values['total_seconds']}s", file=sys.stderr)
        for path in paths:
            if file_sha256(path) != programs[str(path)]["sha256"]:
                raise ValueError("frozen executable changed during acquisition")
        if input_binding(inputs, args.input_proof_manifest.resolve()) != binding:
            raise ValueError("frozen input trees/maps or complete upstream scientific lineage changed during acquisition")
        for name, before in sources.items():
            current = source_identity(args.source if name == "ogi_phylo" else args.libogi_source)
            if any(current[field] != before[field] for field in ("commit", "source_sha256")):
                raise ValueError("source changed during acquisition")
        leading = ["round", "order", "operation", "storage", "genomes", "fitch_workers", "count",
                   "input_proof_sha256", "executable_sha256", "process_wall_seconds", "total_seconds", "load_seconds",
                   "fitch_source_stage_seconds", "fitch_source_prepare_seconds", "fitch_executor_prepare_seconds", "fitch_batch_seconds",
                   "peak_rss_kib", "owned_live_bytes", "owned_peak_upper_bound_bytes", "virtual_arena_bytes"]
        columns = leading + sorted(set().union(*(row.keys() for row in rows)) - set(leading))
        with output.open("x", newline="") as destination:
            writer = csv.DictWriter(destination, columns, delimiter="\t", lineterminator="\n")
            writer.writeheader()
            writer.writerows(rows)
        manifest.update(status="complete", finished_utc=datetime.now(timezone.utc).isoformat(),
                        measured_rows=len(rows), warmup_rows=len(configurations) * args.warmups)
        save_manifest()
        return 0
    except (OSError, RuntimeError, ValueError, KeyError, StopIteration, struct.error) as failure:
        if owned:
            manifest.update(status="failed", error=str(failure), error_type=type(failure).__name__,
                            failed_utc=datetime.now(timezone.utc).isoformat())
            manifest_path.write_text(json.dumps(manifest, indent=2, sort_keys=True) + "\n")
            with failure_path.open("x") as destination:
                destination.write(json.dumps(manifest, indent=2, sort_keys=True) + "\n")
        print(f"Fitch benchmark failed: {failure}", file=sys.stderr)
        return 1
    finally:
        if raw:
            raw.close()


if __name__ == "__main__":
    sys.exit(main())
