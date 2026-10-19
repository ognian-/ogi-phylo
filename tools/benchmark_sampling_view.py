#!/usr/bin/env python3
"""Campaign22: immutable sampled-tree views and an explicit owned bridge.

All three modes run the same complete read-only consumer. Direct views do not
do owned emission or per-output genome semantic validation; their times are NOT
an identical-work speedup. Materialized native/map bytes and direct view maps
are bound to campaign21's independently verified SAME sixteen samples.
"""
import argparse
import csv
from datetime import datetime, timezone
import json
import os
from pathlib import Path
import platform
import sys
import traceback

from benchmark_anchor import scalar_stream
from benchmark_loaders import build_identity, source_identity
from benchmark_sampling_session import (CONTROL, FULL, check_observation as check_owned_observation,
    digest_signature, durations, input_binding as enriched_input_binding, prove_tiny, require_ints)
from benchmark_scored_spr import same_sources, validate_native_measurements
from benchmark_spr import files_equal, identity, run_command

SCHEMA = "ogi-phylo-sampling-view-measurement-v1"
MODES = ("owned", "source_view", "view_materialized")
CONFIGURATIONS = [{"mode": mode, "storage": pool, "workers": 4}
                  for pool in ("chain", "cdra") for mode in MODES]
SCIENCE_FIELDS = ("selected_nodes", "selected_edges", "selected_mutations", "selected_alleles",
    "clades", "choice_groups", "rng_draws", "source_edges_examined", "selection_signature",
    "validation_nodes", "validation_edges", "validation_clades", "validation_leaves")
CONSUMER_FIELDS = ("nodes", "edges", "leaves", "samples", "annotations", "mutations", "alleles",
                   "text_bytes", "genome_entries", "signature")
BUDGET_FIELDS = ("owned_live_bytes", "owned_peak_bytes", "scratch_owned_peak_bytes", "allocation_count", "tracked_copy_bytes")


def scientific_signature(values, recipe):
    return {f"sample_{i}_{field}": values[f"sample_{i}_{field}"]
            for i in range(recipe["start"], recipe["start"] + recipe["count"]) for field in SCIENCE_FIELDS}


def consumer_signature(values, recipe):
    return {f"sample_{i}_consumer_{field}": values[f"sample_{i}_consumer_{field}"]
            for i in range(recipe["start"], recipe["start"] + recipe["count"]) for field in CONSUMER_FIELDS}


def command_for(executable, source, config, recipe, prefix=None):
    command = [str(executable), "--format", "native", "--storage", config["storage"],
        "--genomes", recipe.get("genomes", "shared"), "--workers", "1",
        "--memory-bytes", str(recipe["aggregate_bytes"]), "--sample-trees", str(recipe["width"]),
        "--sample-waves", str(recipe["waves"]), "--sample-seed", str(recipe["seed"]),
        "--sample-start", str(recipe["start"]), "--sample-workers", str(config["workers"]),
        "--sample-job-bytes", str(recipe["job_bytes"]), "--sample-consume"]
    if config["mode"] != "owned":
        command += ["--sample-view"]
        if prefix is not None:
            command += ["--sample-view-map-prefix", str(prefix) + ".view"]
    if config["mode"] == "view_materialized":
        command += ["--sample-materialize"]
    if prefix is not None and config["mode"] != "source_view":
        command += ["--sample-save-prefix", str(prefix)]
    return [*command, str(source)]


def artifacts_for(prefix, config, recipe):
    """Typed proof outputs; direct maps never request hidden native emission."""
    result = []
    for logical in range(recipe["start"], recipe["start"] + recipe["count"]):
        if config["mode"] != "source_view":
            result += [(logical, "native", Path(f"{prefix}.sample-{logical}.pb")),
                       (logical, "owned_map", Path(f"{prefix}.sample-{logical}.map"))]
        if config["mode"] != "owned":
            result.append((logical, "view_map", Path(f"{prefix}.view.sample-{logical}.map")))
    return result


def check_observation(record, config, recipe, binding, exported=False, paired_view_exports=False):
    """Check actual geometry and cumulative stable-slot ledgers, not cap=RAM."""
    validate_native_measurements(record)
    scalar_stream(record)
    values = record["metrics"]
    count, width, waves, start = (recipe[k] for k in ("count", "width", "waves", "start"))
    if (values["operation"] != "sampling_session" or values["sampling_output_mode"] != config["mode"]
            or values["storage"] != config["storage"] or values["genomes"] != recipe.get("genomes", "shared")):
        raise ValueError("requested sampling mode/storage/genomes were not executed")
    require_ints(values, {"sampling_seed": recipe["seed"], "sampling_start": start, "sampling_count": count,
        "sampling_job_budget_bytes": recipe["job_bytes"], "sampling_aggregate_budget_bytes": recipe["aggregate_bytes"],
        "workers_requested": 1, "workers_used": 1, "sample_workers_requested": config["workers"],
        "sample_workers_used": config["workers"], "sampling_submitted": count, "sampling_succeeded": count,
        "sampling_failed": 0, "sampling_cancelled": 0, "session_width": width, "session_waves": waves,
        "session_jobs": count, "session_job_start": start, "session_attempted_waves": waves,
        "session_completed_waves": waves, "session_evaluated_jobs": count, "session_source_preparations": 1,
        "session_executor_preparations": 1, "session_failed": 0, "session_cancelled": 0,
        "sampling_output_totals_are_summed": 1, "sampling_output_totals_include_retired": 1,
        "session_budget_history_is_cumulative": 1, "session_job_journal_precedes_exports": 1,
        "sampling_consumer_enabled": 1,
        "sampling_exported_jobs": count if exported and (config["mode"] != "source_view" or paired_view_exports) else 0,
        "sampling_view_maps_exported": count if exported and config["mode"] != "owned" and not paired_view_exports else 0,
        **{"baseline_" + k: binding[k] for k in ("nodes", "edges", "leaves")}})
    queue = int(values["sampling_queue_bytes"])
    if queue <= 0 or int(values["sampling_queue_capacity"]) != queue:
        raise ValueError("executor queue byte capacity/backing differs")
    arena = 4 << 30 if config["storage"] == "cdra" else 0
    require_ints(values, {"source_graph_virtual_bytes": arena})
    previous = [{"allocation_count": 0, "tracked_copy_bytes": 0, "owned_peak_bytes": 0} for _ in range(width)]
    nodes = edges = leaves = 0
    for logical in range(start, start + count):
        p = f"sample_{logical}_"
        slot, wave = (logical - start) % width, (logical - start) // width
        require_ints(values, {p + "wave": wave, p + "slot": slot, p + "error_code": 0, p + "error_offset": 0})
        if values[p + "status"] != "succeeded":
            raise ValueError("non-successful permanent sample journal")
        n, e, leaf = (int(values[p + k]) for k in ("selected_nodes", "selected_edges", "validation_leaves"))
        if n != e + 1 or n != int(values[p + "validation_nodes"]) or e != int(values[p + "validation_edges"]) or leaf != binding["leaves"]:
            raise ValueError("complete sample topology/leaf coverage differs")
        nodes += n; edges += e; leaves += leaf
        live, peak = int(values[p + "owned_live_bytes"]), int(values[p + "owned_peak_bytes"])
        if not 0 < live <= peak <= recipe["job_bytes"] or peak < previous[slot]["owned_peak_bytes"]:
            raise ValueError("stable private owner live/peak/quota differs")
        for field, delta, export in (("allocation_count", "allocation_delta", "export_allocation_delta"),
                                     ("tracked_copy_bytes", "tracked_copy_delta_bytes", "export_tracked_copy_delta_bytes")):
            kernel = previous[slot][field] + int(values[p + delta])
            post = kernel + int(values[p + export])
            require_ints(values, {p + "kernel_" + field: kernel, p + field: post})
            if not exported and int(values[p + export]):
                raise ValueError("no-export run reports export budget work")
            previous[slot][field] = post
        previous[slot]["owned_peak_bytes"] = peak
        require_ints(values, {p + "consumer_nodes": n, p + "consumer_edges": e, p + "consumer_leaves": leaf,
            p + "consumer_mutations": int(values[p + "selected_mutations"]),
            p + "consumer_alleles": int(values[p + "selected_alleles"])})
        if "genome_entries" in binding:
            require_ints(values, {p + "consumer_genome_entries": int(binding["genome_entries"][str(logical)])})
        for field in CONSUMER_FIELDS:
            if not 0 <= int(values[p + "consumer_" + field]) < 1 << 64:
                raise ValueError("invalid complete-consumer counter/signature")
        require_ints(values, {p + "virtual_arena_bytes": arena * (2 if config["mode"] == "view_materialized" else 1)})
        if "payload_copied_bytes" in binding:
            field = "materialization_payload_copied_bytes" if config["mode"] == "view_materialized" else "payload_copied_bytes"
            if config["mode"] != "source_view":
                require_ints(values, {p + field: int(binding["payload_copied_bytes"][str(logical)])})
        if config["mode"] != "owned":
            require_ints(values, {p + "payload_copied_bytes": 0,
                p + "projection_validation_nodes": n, p + "projection_validation_edges": e,
                p + "projection_validation_leaves": leaf})
            # The view owns FOUR source-node-bounded uint64 tables. Logical
            # topology bytes are distinct from allocator reservation/metadata.
            require_ints(values, {p + "workspace_bytes": 32 * binding["nodes"], p + "view_index_bytes": 0,
                p + "projection_validation_genome_branch_visits": 0, p + "projection_validation_genome_leaf_visits": 0,
                p + "projection_validation_genome_shared_subtrees_skipped": 0,
                p + "projection_validation_genome_shared_entries_skipped": 0})
            if not 32 * binding["nodes"] <= int(values[p + "view_planned_bytes"]) <= int(values[p + "view_reserved_bytes"]):
                raise ValueError("view logical topology/planned/reserved geometry differs")
            if int(values[p + "view_owned_live_bytes"]) <= 0:
                raise ValueError("source-backed view has no charged topology owner")
            require_ints(values, {p + "view_virtual_bytes": arena,
                p + "materialized_graph_virtual_bytes": arena if config["mode"] == "view_materialized" else 0})
            for field in ("planned_bytes", "reserved_bytes", "metadata_bytes"):
                require_ints(values, {p + field: int(values[p + "view_" + field]) + int(values[p + "materialized_graph_" + field])})
            if config["mode"] == "view_materialized":
                require_ints(values, {p + "materialization_selected_nodes": n,
                    p + "materialization_selected_edges": e,
                    p + "materialized_graph_nodes": n, p + "materialized_graph_edges": e,
                    p + "materialization_selected_mutations": int(values[p + "selected_mutations"]),
                    p + "materialization_selected_alleles": int(values[p + "selected_alleles"])})
            elif any(int(values[p + "materialization_" + field]) for field in ("selected_nodes", "selected_edges", "payload_copied_bytes")):
                raise ValueError("view-only invocation secretly materialized a graph")
    require_ints(values, {"nodes": nodes, "edges": edges, "leaves": leaves})
    final_ids = list(range(start + count - width, start + count))
    all_ids = list(range(start, start + count))
    require_ints(values, {"sampling_retained_" + key: sum(int(values[f"sample_{i}_{field}"]) for i in final_ids)
        for key, field in (("nodes", "selected_nodes"), ("edges", "selected_edges"), ("leaves", "validation_leaves"))})
    retained_virtual = queue + int(values["source_graph_virtual_bytes"]) + sum(int(values[f"sample_{i}_virtual_arena_bytes"]) for i in final_ids)
    acquired_virtual = queue + int(values["source_graph_virtual_bytes"]) + sum(int(values[f"sample_{i}_virtual_arena_bytes"]) for i in all_ids)
    require_ints(values, {"virtual_arena_bytes": retained_virtual, "session_retained_virtual_bytes": retained_virtual,
        "acquired_virtual_arena_bytes": acquired_virtual, "session_acquired_virtual_bytes": acquired_virtual,
        "session_runtime_virtual_bytes": queue,
        "index_bytes": int(values["source_graph_index_bytes"]) + sum(int(values[f"sample_{i}_index_bytes"]) for i in final_ids),
        "acquired_index_bytes": int(values["source_graph_index_bytes"]) + sum(int(values[f"sample_{i}_index_bytes"]) for i in all_ids)})
    prefixes = ["session_controller_", "session_preparation_"] + [f"session_slot_{slot}_" for slot in range(width)]
    for generic, field in (("owned_live_bytes", "owned_live_bytes"), ("owned_peak_upper_bound_bytes", "owned_peak_bytes"),
            ("scratch_peak_upper_bound_bytes", "scratch_owned_peak_bytes"), ("allocation_count", "allocation_count"), ("tracked_copy_bytes", "tracked_copy_bytes")):
        # C21 reports source/controller as ONE controller budget when source
        # and session share it. Its printed controller already includes source.
        require_ints(values, {generic: sum(int(values[prefix + field]) for prefix in prefixes)})
    for slot in range(width):
        require_ints(values, {f"session_slot_{slot}_limit_bytes": recipe["job_bytes"],
            **{f"session_slot_{slot}_" + field: previous[slot][field] for field in ("allocation_count", "tracked_copy_bytes", "owned_peak_bytes")}})
    if (not width * recipe["job_bytes"] < int(values["aggregate_reserved_bytes"]) <= recipe["aggregate_bytes"]
            or not 0 < int(values["owned_live_bytes"]) <= int(values["owned_peak_upper_bound_bytes"])):
        raise ValueError("unique-owner admission/live/peak differs")
    for wave in range(waves):
        p = f"session_wave_{wave}_"
        wave_ids = range(start + wave * width, start + (wave + 1) * width)
        geometry = queue + int(values["source_graph_virtual_bytes"]) + sum(int(values[f"sample_{i}_virtual_arena_bytes"]) for i in wave_ids)
        require_ints(values, {p + "first_job": start + wave * width, p + "job_count": width, p + "completed": 1,
            p + "error_code": 0, p + "error_offset": 0, p + "submitted": width, p + "succeeded": width,
            p + "failed": 0, p + "cancelled": 0, p + "workers_used": config["workers"], p + "retained_virtual_bytes": geometry})
        if int(values[p + "aggregate_reserved_bytes"]) > recipe["aggregate_bytes"]:
            raise ValueError("wave admission exceeds aggregate limit")
        if not wave and float(values[p + "retirement_seconds"]):
            raise ValueError("first wave retired nonexistent results")
    durations(values)
    partition = sum(float(values[k]) for k in ("source_stage_seconds", "session_waves_seconds", "export_seconds", "controller_seconds"))
    if abs(partition - float(values["total_seconds"])) > 4e-9:
        raise ValueError("disjoint session phases do not partition whole time")
    return scientific_signature(values, recipe), consumer_signature(values, recipe)


def observation(record, config, recipe):
    values, native = record["metrics"], record["native_measurements"]
    result = {key: float(value) if key.endswith("_seconds") else int(value)
        for key, value in values.items() if key in ("total_seconds", "input_seconds", "load_seconds", "source_stage_seconds",
            "sampling_source_prepare_seconds", "sampling_executor_prepare_seconds", "sampling_batch_seconds", "sampling_dispatch_seconds",
            "session_retirement_seconds", "export_seconds", "owned_live_bytes", "owned_peak_upper_bound_bytes",
            "scratch_peak_upper_bound_bytes", "aggregate_reserved_bytes", "allocation_count", "tracked_copy_bytes",
            "source_payload_copied_bytes", "planned_bytes", "reserved_bytes", "metadata_bytes", "index_bytes", "acquired_index_bytes",
            "virtual_arena_bytes", "acquired_virtual_arena_bytes", "virtual_arena_peak_upper_bound_bytes", "nodes", "edges", "leaves")}
    for key in ("process_wall_seconds", "user_seconds", "system_seconds"):
        result[key] = float(native[key])
    result["peak_rss_kib"] = int(native["peak_rss_kib"])
    ids = range(recipe["start"], recipe["start"] + recipe["count"])
    for field in ("total_seconds", "validation_total_seconds", "consumer_seconds", "projection_validation_total_seconds", "materialization_total_seconds"):
        result["sum_job_" + field] = sum(float(values.get(f"sample_{i}_{field}", "0")) for i in ids)
    for field in ("payload_copied_bytes", "materialization_payload_copied_bytes", "consumer_genome_entries", "consumer_text_bytes",
                  "view_planned_bytes", "view_reserved_bytes", "view_metadata_bytes", "view_owned_live_bytes"):
        result["sum_job_" + field] = sum(int(values.get(f"sample_{i}_{field}", "0")) for i in ids)
    for field in ("view_planned_bytes", "view_reserved_bytes", "view_metadata_bytes", "view_owned_live_bytes"):
        result["retained_" + field] = sum(int(values.get(f"sample_{i}_{field}", "0")) for i in range(recipe["start"] + recipe["count"] - recipe["width"], recipe["start"] + recipe["count"]))
    result["sum_job_view_logical_topology_bytes"] = (sum(int(values[f"sample_{i}_workspace_bytes"]) for i in ids)
        if config["mode"] != "owned" else 0)
    result["retained_view_logical_topology_bytes"] = (sum(int(values[f"sample_{i}_workspace_bytes"])
        for i in range(recipe["start"] + recipe["count"] - recipe["width"], recipe["start"] + recipe["count"]))
        if config["mode"] != "owned" else 0)
    result.update(native_children=1, source_preparations=1, executor_preparations=1, produced_jobs=recipe["count"])
    return result


def owned_proof_binding(native, control, proof_path):
    """Retain C21's complete independent science, not a new signature oracle."""
    proof = json.loads(proof_path.read_text())
    if proof.get("schema") != "ogi-phylo-sampling-session-measurement-v1" or proof.get("status") != "complete":
        raise ValueError("complete campaign21 owned-sampling proof required")
    upstream = proof["input_binding"]
    if enriched_input_binding(native, control, Path(upstream["proof_manifest"]["path"])) != upstream:
        raise ValueError("actual enriched source/C20 lineage changed")
    raw_path = Path(proof["raw_final_identity"]["path"])
    if identity(raw_path) != proof["raw_final_identity"]:
        raise ValueError("retained complete C21 raw evidence changed")
    rows = [json.loads(line) for line in raw_path.read_text().splitlines()]
    if len(rows) != proof["raw_records"] or any(r["raw_sequence"] != i or r["returncode"] or r["timed_out"] for i, r in enumerate(rows, 1)):
        raise ValueError("retained C21 raw sequence is incomplete or failed")
    recipe = proof["recipe"]
    if any(recipe.get(k) != v for k, v in {"waves": 4, "width": 4, "count": 16, "start": 0, "seed": 1979, "genomes": "shared"}.items()):
        raise ValueError("retained owned proof uses another sample recipe")
    result = {"proof_manifest": identity(proof_path), "raw_evidence": identity(raw_path), "input_binding": upstream, "datasets": {}}
    for label, collection, expected, path in (("tiny", "bounded_prevalidation", {"nodes": 9, "edges": 13, "leaves": 3}, None),
            ("real10k", "bounded_prevalidation", CONTROL, control), ("full20b", "prevalidation", FULL, native)):
        matches = [r for r in proof[collection] if r["dataset"] == label and "independent_verification" in r]
        if len(matches) != 1:
            raise ValueError("canonical complete owned proof absent/ambiguous: " + label)
        canonical = matches[0]
        proofs = canonical["independent_verification"]
        if canonical["status"] != "exact_actual_bytes_and_work" or [p["logical_id"] for p in proofs] != list(range(16)):
            raise ValueError("canonical sixteen independent proofs incomplete: " + label)
        sampler_records = [rows[i - 1] for i in canonical["raw_sequences"]]
        if len(sampler_records) != 1:
            raise ValueError("canonical owned outputs are not a persistent session")
        source = Path(sampler_records[0]["command"][-1])
        if path is not None and source != path:
            raise ValueError("retained canonical source path differs")
        source_id = identity(source)
        if path is not None and any(source_id[k] != expected[k] for k in ("bytes", "sha256")):
            raise ValueError("retained enriched source bytes differ")
        signature = check_owned_observation(sampler_records, canonical["configuration"], recipe, expected, exported=True)
        if signature != canonical["work_signature"] or digest_signature(signature) != canonical["work_signature_sha256"]:
            raise ValueError("canonical owned signature/raw journal differs")
        artifacts = {a["path"]: a for a in canonical["artifacts"]}
        samples, genome_entries, payload_copied_bytes = [], {}, {}
        for logical, prior in enumerate(proofs):
            candidate = Path(f"{canonical['prefix']}.sample-{logical}.pb")
            mapping = Path(f"{canonical['prefix']}.sample-{logical}.map")
            for artifact in (candidate, mapping):
                if artifacts.get(str(artifact)) != identity(artifact):
                    raise ValueError("retained canonical native/map identity changed")
            record = rows[prior["raw_sequence"] - 1]
            validate_native_measurements(record); scalar_stream(record)
            wanted = [proof["executables"]["verifier"]["path"], "--source", str(source), "--candidate", str(candidate), "--map", str(mapping),
                "--seed", "1979", "--id", str(logical), "--memory-bytes", str(recipe["aggregate_bytes"])]
            if (record["phase"] != "prevalidation_independent_embedding" or record.get("dataset") != label or record.get("logical_id") != logical
                    or record["command"] != wanted or record["metrics"] != prior["metrics"] or record["metrics"].get("verified") != "exact"):
                raise ValueError("retained complete actual-byte verifier binding differs")
            require_ints(record["metrics"], {"nodes": int(signature[f"sample_{logical}_selected_nodes"]), "edges": int(signature[f"sample_{logical}_selected_edges"])})
            genome_entries[str(logical)] = int(record["metrics"]["genome_entries"])
            payload_copied_bytes[str(logical)] = int(signature[f"sample_{logical}_payload_copied_bytes"])
            samples.append({"logical_id": logical, "native": artifacts[str(candidate)], "map": artifacts[str(mapping)],
                "independent_raw_sequence": prior["raw_sequence"], "independent_metrics": prior["metrics"]})
        if label == "tiny":
            if artifacts.get(str(source)) != source_id:
                raise ValueError("tiny canonical source identity changed")
        result["datasets"][label] = {"source": source_id, **{k: expected[k] for k in ("nodes", "edges", "leaves")},
            "canonical_configuration": canonical["configuration"], "canonical_raw_sequences": canonical["raw_sequences"],
            "scientific_signature": scientific_signature(signature, recipe), "genome_entries": genome_entries,
            "payload_copied_bytes": payload_copied_bytes, "samples": samples}
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("ogi", "verifier", "owned-proof-manifest", "control-input", "output", "evidence-directory"):
        parser.add_argument("--" + name, required=True, type=Path)
    parser.add_argument("--runner", type=Path)
    parser.add_argument("--source", type=Path, default=Path(__file__).resolve().parents[1])
    parser.add_argument("--libogi-source", type=Path, default=Path("/home/ogi-agent/github/libogi"))
    parser.add_argument("--phase", choices=("prepare", "measure"), required=True)
    parser.add_argument("input", type=Path)
    args = parser.parse_args()
    manifest = raw = None
    owned, sequence = False, 0
    output, evidence = args.output.resolve(), args.evidence_directory.resolve()
    manifest_path, raw_path, failure_path = (Path(str(output) + suffix) for suffix in (".manifest.json", ".runs.jsonl", ".failure.json"))
    recipe = {"waves": 4, "width": 4, "count": 16, "start": 0, "seed": 1979, "genomes": "shared", "decoder_workers": 1,
        "job_bytes": 2 << 30, "aggregate_bytes": 12 << 30, "address_space_bytes": 128 << 30,
        "timeout_seconds": 21600, "warmups": 1, "rounds": 3}
    paths = {"ogi": args.ogi.resolve(), "verifier": args.verifier.resolve(),
        "runner": args.runner.resolve() if args.runner else args.ogi.resolve().parent / "ogi_phylo_measure"}
    directories = {"ogi_phylo": args.source.resolve(), "libogi": args.libogi_source.resolve()}
    native, control, proof_path = args.input.resolve(), args.control_input.resolve(), args.owned_proof_manifest.resolve()

    def save():
        manifest_path.write_text(json.dumps(manifest, indent=2, sort_keys=True) + "\n")

    def invoke(command, phase, config=None, **extra):
        nonlocal sequence
        record = run_command(command, paths["runner"], recipe["timeout_seconds"], recipe["address_space_bytes"])
        sequence += 1
        raw.write(json.dumps({"raw_sequence": sequence, "phase": phase, "configuration": config,
            "execution_limits": {key: recipe[key] for key in ("timeout_seconds", "address_space_bytes")}, **extra, **record}, sort_keys=True) + "\n")
        raw.flush()
        validate_native_measurements(record); scalar_stream(record)
        return record, sequence

    def current_programs():
        return {name: identity(path) | {"build": build_identity(path)} for name, path in paths.items()}

    def current_sources():
        return {name: source_identity(path) for name, path in directories.items()}

    try:
        if args.phase == "prepare":
            if any(path.exists() for path in (output, manifest_path, raw_path, failure_path, evidence)):
                raise ValueError("destination exists; preserve epoch and choose exclusive new paths")
            output.parent.mkdir(parents=True, exist_ok=True); evidence.mkdir(parents=True)
            manifest = {"schema": SCHEMA, "status": "initializing", "started_utc": datetime.now(timezone.utc).isoformat(),
                "platform": platform.platform(), "python": sys.version, "cpu_affinity": sorted(os.sched_getaffinity(0)),
                "recipe": recipe, "configurations": CONFIGURATIONS, "bounded_prevalidation": [], "prevalidation": []}
            with manifest_path.open("x") as stream:
                stream.write(json.dumps(manifest, indent=2, sort_keys=True) + "\n")
            owned, raw = True, raw_path.open("x")
        else:
            if output.exists() or failure_path.exists():
                raise ValueError("completed/failed epoch exists; never restart it")
            manifest = json.loads(manifest_path.read_text())
            if manifest.get("schema") != SCHEMA or manifest.get("status") != "prepared" or manifest["recipe"] != recipe or manifest["configurations"] != CONFIGURATIONS:
                raise ValueError("measurement requires exact completed preparation")
            previous = [json.loads(line) for line in raw_path.read_text().splitlines()]
            if (identity(raw_path) != manifest["raw_preparation_identity"] or len(previous) != manifest["raw_records"]
                    or any(r["raw_sequence"] != i or r["returncode"] or r["timed_out"] or r["phase"] in ("warmup", "measured") for i, r in enumerate(previous, 1))):
                raise ValueError("preparation changed, failed or already started timing")
            sequence, owned, raw = len(previous), True, raw_path.open("a")
        programs, sources = current_programs(), current_sources()
        binding = owned_proof_binding(native, control, proof_path)

        def recheck():
            if current_programs() != programs or not same_sources(current_sources(), sources) or owned_proof_binding(native, control, proof_path) != binding:
                raise ValueError("frozen program/build/source/complete proof lineage changed")
            for proof in [*manifest["bounded_prevalidation"], *manifest["prevalidation"]]:
                for artifact in proof["artifacts"]:
                    if identity(Path(artifact["path"])) != {k: artifact[k] for k in ("path", "bytes", "sha256")}:
                        raise ValueError("prepared proof artifact bytes changed")

        def prepare_dataset(label):
            dataset = binding["datasets"][label]
            source = Path(dataset["source"]["path"])
            target = manifest["prevalidation" if label == "full20b" else "bounded_prevalidation"]
            canonical_consumer = None
            fresh_checked = False
            for config in CONFIGURATIONS:
                name = f"{label}-{config['mode']}-{config['storage']}-workers-{config['workers']}"
                prefix = evidence / name
                proof = {"dataset": label, "configuration": config, "prefix": str(prefix), "status": "running", "artifacts": []}
                target.append(proof); save()
                record, raw_id = invoke(command_for(paths["ogi"], source, config, recipe, prefix), "prevalidation_sampling", config, dataset=label)
                science, consumer = check_observation(record, config, recipe, dataset, exported=True)
                if science != dataset["scientific_signature"]:
                    raise ValueError("new output scientific choices differ from independently proved C21 outputs")
                if canonical_consumer is None:
                    canonical_consumer = consumer
                elif consumer != canonical_consumer:
                    raise ValueError("complete read-only consumer differs across ownership/backing")
                proof.update(raw_sequence=raw_id, scientific_signature_sha256=digest_signature(science), consumer_signature_sha256=digest_signature(consumer))
                for logical, kind, artifact in artifacts_for(prefix, config, recipe):
                    canonical = dataset["samples"][logical - recipe["start"]]
                    expected = Path(canonical["native" if kind == "native" else "map"]["path"])
                    if not files_equal(artifact, expected):
                        raise ValueError("new native/owned-map/direct-view-map bytes differ from complete canonical proof")
                    proof["artifacts"].append({"logical_id": logical, "kind": kind, **identity(artifact)})
                    if label == "tiny" and kind in ("owned_map", "view_map"):
                        candidate = Path(f"{prefix}.sample-{logical}.pb") if config["mode"] != "source_view" else Path(canonical["native"]["path"])
                        prove_tiny(source, candidate, artifact, recipe["seed"], logical)
                actual = {str(p) for p in prefix.parent.glob(prefix.name + ".*")}
                if actual != {a["path"] for a in proof["artifacts"]}:
                    raise ValueError("unexpected or omitted proof exports")
                if config["mode"] == "view_materialized" and not fresh_checked:
                    logical = recipe["start"] + recipe["count"] - 1
                    candidate, mapping = Path(f"{prefix}.sample-{logical}.pb"), Path(f"{prefix}.sample-{logical}.map")
                    checked, checked_id = invoke([str(paths["verifier"]), "--source", str(source), "--candidate", str(candidate), "--map", str(mapping),
                        "--seed", str(recipe["seed"]), "--id", str(logical), "--memory-bytes", str(recipe["aggregate_bytes"])],
                        "prevalidation_independent_embedding", config, dataset=label, logical_id=logical)
                    if checked["metrics"] != dataset["samples"][-1]["independent_metrics"] or checked["metrics"].get("verified") != "exact":
                        raise ValueError("fresh complete actual-source verifier differs from retained proof")
                    proof["fresh_independent_verification"] = {"logical_id": logical, "raw_sequence": checked_id, "metrics": checked["metrics"]}
                    fresh_checked = True
                proof.update(status="exact_actual_bytes_projection_and_consumer", artifact_count=len(proof["artifacts"]))
                if len(target) % len(CONFIGURATIONS) == 1:
                    proof.update(scientific_signature=science, consumer_signature=consumer)
                save(); print("prevalidated " + name, file=sys.stderr, flush=True)
            if not fresh_checked:
                raise ValueError("fresh native oracle missing")

        if args.phase == "prepare":
            manifest.update(status="prevalidating", sources=sources, executables=programs, input_binding=binding,
                comparison_policy="SAME source/16 seed+ID choices and complete consumer; view-only omits owned emission/full per-output semantics; bridge explicitly includes materialization and complete owned validation",
                proof_policy="all new owned/bridge native+map and direct-view map bytes equal C21 complete canonical native verifier outputs; one fresh ID15 oracle/dataset; tiny full Python state/RNG projection",
                validation_policy="source exact once; direct view projection replay/all leaf coverage; all outputs complete consumer; owned/default and explicit bridge full per-output embedding/payload/all-genome semantics",
                resource_policy="unique source/controller/preparation/private owners once; cumulative stable slot counters; acquired includes retired geometry, retained finalfour only; peak sums conservative envelopes not simultaneous RAM/RSS",
                cap_policy="12GiB aggregate LIMIT, four combined2GiB private quotas; limits/admission are not allocations or observed RAM requirements",
                phase_policy="whole disjoint source/waves/export/controller; sum_job phase seconds are SUMS across potentially parallel jobs, never a wall partition",
                timed_io_policy="no native/map exports in warmup/measured children; consumer and exact runtime checks remain enabled",
                failure_policy="exclusive epoch; retain every terminal child before validation; never redraw/restart/overwrite failures",
                order="within each backing owned/view/materialized odd repetitions, reverse even; one warmup/configuration",
                cache_policy="ordinary warm filesystem cache on shared development host; no speed/host gate",
                not_claimed="view-only identical-work speedup; source-independent view ownership; uniform complete-tree distribution; enriched DAG original-inventory equality; giant whole-DAG larch equality; biological quality; allocator/host qualification")
            save()
            sys.path.insert(0, str(args.source.resolve() / "tests"))
            for label in ("tiny", "real10k", "full20b"):
                prepare_dataset(label)
            recheck()
            manifest.update(status="prepared", prepared_utc=datetime.now(timezone.utc).isoformat(), raw_records=sequence,
                raw_preparation_identity=identity(raw_path), retained_canonical_independent_samples=48, fresh_independent_samples=3,
                proof_artifacts=sum(len(p["artifacts"]) for p in manifest["bounded_prevalidation"] + manifest["prevalidation"]))
            save(); return 0
        proofs = manifest["bounded_prevalidation"] + manifest["prevalidation"]
        if (manifest["executables"] != programs or not same_sources(manifest["sources"], sources) or manifest["input_binding"] != binding
                or len(manifest["bounded_prevalidation"]) != 12 or [p["configuration"] for p in manifest["prevalidation"]] != CONFIGURATIONS
                or any(p["status"] != "exact_actual_bytes_projection_and_consumer" for p in proofs)):
            raise ValueError("measurement differs from exact prepared proof")
        recheck(); manifest.update(status="measuring", measuring_utc=datetime.now(timezone.utc).isoformat()); save()
        expected = manifest["prevalidation"][0]

        def observe(config, phase, **order):
            record, raw_id = invoke(command_for(paths["ogi"], native, config, recipe), phase, config, **order)
            science, consumer = check_observation(record, config, recipe, binding["datasets"]["full20b"])
            if science != expected["scientific_signature"] or consumer != expected["consumer_signature"]:
                raise ValueError("timed choices/complete consumer differ from exact actual-byte preparation")
            return {**config, "raw_sequence": raw_id, **observation(record, config, recipe)}

        for config in CONFIGURATIONS:
            observe(config, "warmup", warmup=1)
        measured = []
        for repetition in range(1, recipe["rounds"] + 1):
            ordered = []
            for pool in ("chain", "cdra"):
                within = [c for c in CONFIGURATIONS if c["storage"] == pool]
                ordered.extend(within if repetition % 2 else reversed(within))
            for order, config in enumerate(ordered, 1):
                values = observe(config, "measured", round=repetition, order=order)
                measured.append({"round": repetition, "order": order, "input_sha256": binding["datasets"]["full20b"]["source"]["sha256"],
                    "executable_sha256": programs["ogi"]["sha256"], **values})
                print(f"repetition {repetition}: {config}: whole {values['total_seconds']:.6f}s", file=sys.stderr, flush=True)
        recheck()
        leading = ["round", "order", "mode", "storage", "workers", "total_seconds", "process_wall_seconds", "sampling_batch_seconds", "peak_rss_kib"]
        columns = leading + sorted(set().union(*(r.keys() for r in measured)) - set(leading))
        with output.open("x", newline="") as stream:
            writer = csv.DictWriter(stream, columns, delimiter="\t", lineterminator="\n")
            writer.writeheader(); writer.writerows(measured)
        manifest.update(status="complete", finished_utc=datetime.now(timezone.utc).isoformat(), measured_rows=len(measured), warmup_rows=6,
            measured_native_children=len(measured), warmup_native_children=6, raw_records=sequence,
            raw_final_identity=identity(raw_path), output_identity=identity(output))
        save(); return 0
    except Exception as failure:
        if owned:
            manifest.update(status="failed", error=str(failure), error_type=type(failure).__name__, traceback=traceback.format_exc(),
                failed_utc=datetime.now(timezone.utc).isoformat(), raw_records=sequence)
            save()
            with failure_path.open("x") as stream:
                stream.write(json.dumps(manifest, indent=2, sort_keys=True) + "\n")
        print(f"sampling view benchmark failed: {failure}", file=sys.stderr, flush=True)
        return 1
    finally:
        if raw:
            raw.close()


if __name__ == "__main__":
    sys.exit(main())
