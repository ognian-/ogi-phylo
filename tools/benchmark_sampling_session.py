#!/usr/bin/env python3
"""Campaign21: identical sample IDs in one session and four fresh batches.

Prepare all actual-byte proofs before timing. Fresh controls are four sequential
processes, not sixteen simultaneously retained outputs. No exports are timed;
every timed sample still receives complete in-memory embedding/semantic checks.
"""
import argparse
import csv
from datetime import datetime, timezone
import hashlib
import json
import math
import os
from pathlib import Path
import platform
import sys
import traceback

from benchmark_anchor import full_input_binding, scalar_stream
from benchmark_loaders import build_identity, source_identity
from benchmark_sampling import WORK_FIELDS, check_sampling, work_signature
from benchmark_scored_spr import same_sources, validate_native_measurements
from benchmark_spr import files_equal, identity, run_command

SCHEMA = "ogi-phylo-sampling-session-measurement-v1"
FULL = {"bytes": 60717090, "sha256": "95520c36856095d781003ba239ef3eb510d154bb08d313a5e5ca0ee2199131f3",
        "nodes": 772696, "edges": 774656, "leaves": 588825}
CONTROL = {"bytes": 1109961, "sha256": "9f318522acc9e87540af1d334ac0f76a876815cc41c0c8250af39e9b1fb390d9",
           "nodes": 13408, "edges": 15523, "leaves": 9984}
CONFIGURATIONS = [{"mode": "session", "storage": pool, "workers": workers}
                  for pool in ("chain", "cdra") for workers in (1, 4)] + [
                  {"mode": "fresh_batches", "storage": pool, "workers": 4} for pool in ("chain", "cdra")]
BOUNDED_CONFIGURATIONS = [{"mode": "session", "storage": "chain", "workers": 4},
                          {"mode": "fresh_batches", "storage": "cdra", "workers": 4}]
BUDGET_FIELDS = ("owned_live_bytes", "owned_peak_bytes", "scratch_owned_peak_bytes", "allocation_count", "tracked_copy_bytes")


def digest_signature(signature):
    return hashlib.sha256(json.dumps(signature, sort_keys=True, separators=(",", ":")).encode()).hexdigest()


def input_binding(native, control, proof_path):
    """Bind actual C20 enriched artifacts, not the original C4 inventory."""
    proof = json.loads(proof_path.read_text())
    if proof.get("schema") != "ogi-phylo-anchored-schedule-measurement-v1" or proof.get("status") != "complete":
        raise ValueError("enriched source requires the complete C20 schedule proof")
    upstream = proof["input_binding"]
    if full_input_binding(Path(upstream["identity"]["path"]), Path(upstream["proof_manifest"]["path"])) != upstream:
        raise ValueError("original untrimmed C20 source lineage changed")
    canonical = [row for row in proof["prevalidation"] if row["configuration"] == {
        "root_mode": "scheduled", "policy": "collect_scored_variant", "storage": "chain", "workers": 1}]
    bounded = [row for row in proof["bounded_prevalidation"] if row["dataset"] == "real10k"]
    if len(canonical) != 1 or len(bounded) != 1:
        raise ValueError("canonical enriched full/control source proof is absent or ambiguous")
    bindings = {}
    for label, path, row, expected, status in (
            ("full", native, canonical[0], FULL, "exact_local_and_actual_candidate_bytes"),
            ("control", control, bounded[0], CONTROL, "exact_source_once_candidate_variants")):
        actual = identity(path)
        matching = [a for a in row["artifacts"] if a["path"] == str(path)]
        if (row["status"] != status or matching != [actual]
                or any(actual[k] != expected[k] for k in ("bytes", "sha256"))
                or any(int(row["work_signature"][k]) != expected[k] for k in ("nodes", "edges", "leaves"))
                or [p["id"] for p in row["local_proofs"]] != list(range(16))
                or any(p.get("metrics", {}).get("verified") != "exact_anchored_sankoff" for p in row["local_proofs"])):
            raise ValueError("actual enriched source bytes/science differ from complete C20 proof")
        bindings[label] = {"identity": actual, "raw_sequence": row["raw_sequence"],
            "canonical_configuration": row["configuration"], "nodes": expected["nodes"], "edges": expected["edges"],
            "leaves": expected["leaves"], "native_anchored_proofs": 16}
    if (bounded[0]["ordinary_comparison"]["nodes"] != CONTROL["nodes"]
            or bounded[0]["larch2_comparison"]["edges"] != CONTROL["edges"]
            or proof["source_prevalidation"]["metrics"].get("verified") != "exact"):
        raise ValueError("retained bounded full-variant/reference or original source evidence is incomplete")
    return {"proof_manifest": identity(proof_path), "source_binding": upstream, **bindings,
            "policy": "actual C20 enriched DAGs; full20B is NOT original-inventory-equivalent or independently whole-DAG larch-equal"}


def command_for(executable, source, config, recipe, prefix=None, wave=None):
    command = [str(executable), "--format", "native", "--storage", config["storage"], "--genomes", recipe.get("genomes", "shared"),
        "--workers", "1", "--memory-bytes", str(recipe["aggregate_bytes"]), "--sample-trees", str(recipe["width"]),
        "--sample-seed", str(recipe["seed"]), "--sample-start", str(recipe["start"] + (wave or 0) * recipe["width"]),
        "--sample-workers", str(config["workers"]), "--sample-job-bytes", str(recipe["job_bytes"])]
    if config["mode"] == "session":
        command += ["--sample-waves", str(recipe["waves"])]
    if prefix is not None:
        command += ["--sample-save-prefix", str(prefix)]
    return [*command, str(source)]


def durations(values):
    for key, value in values.items():
        if key.endswith("_seconds") and (not math.isfinite(float(value)) or float(value) < 0):
            raise ValueError("negative/nonfinite duration: " + key)


def require_ints(values, expected):
    for key, value in expected.items():
        if int(values[key]) != value:
            raise ValueError(f"{key} differs: {values[key]} != {value}")


def check_session(values, config, recipe, binding, exported=False):
    count, width, waves, start = recipe["count"], recipe["width"], recipe["waves"], recipe["start"]
    if values["operation"] != "sampling_session":
        raise ValueError("child did not execute a sampling session")
    require_ints(values, {"sampling_seed": recipe["seed"], "sampling_start": start, "sampling_count": count,
        "sampling_job_budget_bytes": recipe["job_bytes"], "sampling_aggregate_budget_bytes": recipe["aggregate_bytes"],
        "workers_requested": 1, "workers_used": 1, "sample_workers_requested": config["workers"], "sample_workers_used": config["workers"],
        "sampling_submitted": count, "sampling_succeeded": count, "sampling_failed": 0, "sampling_cancelled": 0,
        "session_width": width, "session_waves": waves, "session_jobs": count, "session_job_start": start,
        "session_attempted_waves": waves, "session_completed_waves": waves, "session_evaluated_jobs": count,
        "session_source_preparations": 1, "session_executor_preparations": 1, "session_failed": 0, "session_cancelled": 0,
        "sampling_output_totals_are_summed": 1, "sampling_output_totals_include_retired": 1,
        "session_budget_history_is_cumulative": 1, "session_job_journal_precedes_exports": 1,
        "sampling_exported_jobs": count if exported else 0})
    queue = int(values["sampling_queue_bytes"])
    if queue <= 0 or int(values["sampling_queue_capacity"]) != queue:
        raise ValueError("session queue capacity/backing differs")
    require_ints(values, {"baseline_" + key: binding[key] for key in ("nodes", "edges", "leaves")})
    nodes = edges = leaves = 0
    previous = [{"allocation_count": 0, "tracked_copy_bytes": 0, "owned_peak_bytes": 0} for _ in range(width)]
    for logical in range(start, start + count):
        p = f"sample_{logical}_"
        slot, wave = (logical - start) % width, (logical - start) // width
        require_ints(values, {p + "wave": wave, p + "slot": slot, p + "error_code": 0, p + "error_offset": 0})
        if values[p + "status"] != "succeeded":
            raise ValueError("session sample journal is not successful")
        n, e, leaf = (int(values[p + k]) for k in ("selected_nodes", "selected_edges", "validation_leaves"))
        if (n != e + 1 or n != int(values[p + "validation_nodes"]) or e != int(values[p + "validation_edges"])
                or leaf != binding["leaves"]):
            raise ValueError("sample topology/full leaf embedding differs")
        nodes += n; edges += e; leaves += leaf
        live, peak = int(values[p + "owned_live_bytes"]), int(values[p + "owned_peak_bytes"])
        if not 0 < live <= peak <= recipe["job_bytes"] or peak < previous[slot]["owned_peak_bytes"]:
            raise ValueError("private slot live/peak history or quota differs")
        for field, delta, export in (("allocation_count", "allocation_delta", "export_allocation_delta"),
                                     ("tracked_copy_bytes", "tracked_copy_delta_bytes", "export_tracked_copy_delta_bytes")):
            kernel = previous[slot][field] + int(values[p + delta])
            post = kernel + int(values[p + export])
            require_ints(values, {p + "kernel_" + field: kernel, p + field: post})
            if not exported and int(values[p + export]):
                raise ValueError("no-export session reported export budget work")
            previous[slot][field] = post
        previous[slot]["owned_peak_bytes"] = peak
    require_ints(values, {"nodes": nodes, "edges": edges, "leaves": leaves})
    final_ids = range(start + count - width, start + count)
    require_ints(values, {"sampling_retained_" + key: sum(int(values[f"sample_{i}_{field}"]) for i in final_ids)
        for key, field in (("nodes", "selected_nodes"), ("edges", "selected_edges"), ("leaves", "validation_leaves"))})
    expected_virtual = queue + ((width + 1) * (4 << 30) if config["storage"] == "cdra" else 0)
    acquired_virtual = queue + ((count + 1) * (4 << 30) if config["storage"] == "cdra" else 0)
    require_ints(values, {"virtual_arena_bytes": expected_virtual, "session_retained_virtual_bytes": expected_virtual,
        "acquired_virtual_arena_bytes": acquired_virtual, "session_acquired_virtual_bytes": acquired_virtual,
        "session_runtime_virtual_bytes": queue})
    require_ints(values, {"index_bytes": int(values["source_graph_index_bytes"]) + sum(int(values[f"sample_{i}_index_bytes"]) for i in final_ids),
        "acquired_index_bytes": int(values["source_graph_index_bytes"]) + sum(int(values[f"sample_{i}_index_bytes"]) for i in range(start, start + count))})
    budget_prefixes = ["session_controller_", "session_preparation_"] + [f"session_slot_{slot}_" for slot in range(width)]
    for generic, field in (("owned_live_bytes", "owned_live_bytes"), ("owned_peak_upper_bound_bytes", "owned_peak_bytes"),
            ("scratch_peak_upper_bound_bytes", "scratch_owned_peak_bytes"), ("allocation_count", "allocation_count"), ("tracked_copy_bytes", "tracked_copy_bytes")):
        require_ints(values, {generic: sum(int(values[prefix + field]) for prefix in budget_prefixes)})
    for slot in range(width):
        require_ints(values, {f"session_slot_{slot}_limit_bytes": recipe["job_bytes"],
            **{f"session_slot_{slot}_" + field: previous[slot][field] for field in ("allocation_count", "tracked_copy_bytes", "owned_peak_bytes")}})
    admission = int(values["aggregate_reserved_bytes"])
    if (not width * recipe["job_bytes"] < admission <= recipe["aggregate_bytes"]
            or not 0 < int(values["owned_live_bytes"]) <= int(values["owned_peak_upper_bound_bytes"])):
        raise ValueError("session unique-owner admission/live/peak differs")
    for wave in range(waves):
        p = f"session_wave_{wave}_"
        require_ints(values, {p + "first_job": start + wave * width, p + "job_count": width, p + "completed": 1,
            p + "error_code": 0, p + "error_offset": 0, p + "submitted": width, p + "succeeded": width,
            p + "failed": 0, p + "cancelled": 0, p + "workers_used": config["workers"], p + "retained_virtual_bytes": expected_virtual})
        if int(values[p + "aggregate_reserved_bytes"]) > recipe["aggregate_bytes"]:
            raise ValueError("wave admission exceeds aggregate quota")
        if wave == 0 and float(values[p + "retirement_seconds"]) != 0:
            raise ValueError("first wave retired nonexistent outputs")
    durations(values)
    partition = sum(float(values[key]) for key in ("source_stage_seconds", "session_waves_seconds", "export_seconds", "controller_seconds"))
    if abs(partition - float(values["total_seconds"])) > 4e-9:
        raise ValueError("disjoint session phases do not partition total")
    return work_signature(values, start, count)


def check_observation(records, config, recipe, binding, exported=False):
    expected = 1 if config["mode"] == "session" else recipe["waves"]
    if len(records) != expected:
        raise ValueError("configuration omitted/duplicated native processes")
    signature = {}
    for wave, record in enumerate(records):
        validate_native_measurements(record)
        scalar_stream(record)
        values = record["metrics"]
        if config["mode"] == "session":
            signature = check_session(values, config, recipe, binding, exported)
        else:
            batch_recipe = {**recipe, "count": recipe["width"], "start": recipe["start"] + wave * recipe["width"],
                            "expected_leaves": binding["leaves"]}
            signature.update(check_sampling(values, {"storage": config["storage"], "sample_workers": config["workers"]}, batch_recipe))
            require_ints(values, {"baseline_" + key: binding[key] for key in ("nodes", "edges", "leaves")})
        if values["storage"] != config["storage"] or values["genomes"] != recipe.get("genomes", "shared"):
            raise ValueError("requested backing/genome policy was not executed")
    if len(signature) != recipe["count"] * len(WORK_FIELDS):
        raise ValueError("complete per-ID scientific signature is missing")
    return signature


def observation(records, config, recipe):
    """Sequential process sums versus max concurrent-owner envelopes."""
    values = [record["metrics"] for record in records]
    native = [record["native_measurements"] for record in records]
    sums = ("total_seconds", "input_seconds", "load_seconds", "sampling_source_prepare_seconds", "sampling_executor_prepare_seconds",
            "sampling_batch_seconds", "sampling_dispatch_seconds", "export_seconds", "allocation_count", "tracked_copy_bytes",
            "source_payload_copied_bytes", "planned_bytes", "reserved_bytes", "metadata_bytes", "nodes", "edges", "leaves")
    maxima = ("owned_live_bytes", "owned_peak_upper_bound_bytes", "scratch_peak_upper_bound_bytes", "aggregate_reserved_bytes",
              "virtual_arena_bytes", "index_bytes")
    result = {"native_children": len(records), "source_preparations": len(records), "executor_preparations": len(records)}
    for key in sums:
        result[key] = sum(float(row[key]) for row in values) if key.endswith("_seconds") else sum(int(row[key]) for row in values)
    for key in maxima:
        result[key] = max(int(row[key]) for row in values)
    for key in ("process_wall_seconds", "user_seconds", "system_seconds"):
        result[key] = sum(float(row[key]) for row in native)
    result["peak_rss_kib"] = max(int(row["peak_rss_kib"]) for row in native)
    result["source_stage_seconds"] = (float(values[0]["source_stage_seconds"]) if config["mode"] == "session" else
        sum(float(row[key]) for row in values for key in ("input_seconds", "load_seconds", "sampling_source_prepare_seconds")))
    result["acquired_virtual_arena_bytes"] = (int(values[0]["acquired_virtual_arena_bytes"]) if config["mode"] == "session" else
        sum(int(row["virtual_arena_bytes"]) for row in values))
    result["acquired_index_bytes"] = (int(values[0]["acquired_index_bytes"]) if config["mode"] == "session" else
        sum(int(row["index_bytes"]) for row in values))
    result["session_retirement_seconds"] = float(values[0]["session_retirement_seconds"]) if config["mode"] == "session" else 0.0
    result["produced_jobs"] = recipe["count"]
    return result


def prove_tiny(source, candidate, mapping, seed, logical_id):
    """Independent bounded full-state projection AND SplitMix choice replay."""
    from test_sampling_campaign import exact_projection, parse_native, read_map
    original, sampled, provenance = parse_native(source), parse_native(candidate), read_map(mapping)
    if exact_projection(original, sampled, provenance) != (seed, logical_id):
        raise ValueError("tiny actual native projection identity differs")
    mask, golden = (1 << 64) - 1, 0x9E3779B97F4A7C15
    def mix(value):
        value = ((value ^ (value >> 30)) * 0xBF58476D1CE4E5B9) & mask
        value = ((value ^ (value >> 27)) * 0x94D049BB133111EB) & mask
        return value ^ (value >> 31)
    state = seed ^ mix((logical_id + golden) & mask)
    runtime_nodes = sorted(original["nodes"])
    selected_nodes, selected_edges = [runtime_nodes.index(original["root"])], []
    for runtime in selected_nodes:
        groups = {}
        for edge in original["outgoing"][runtime_nodes[runtime]]:
            groups.setdefault(original["edges"][edge][3], []).append(edge)
        for clade in sorted(groups):
            choices = groups[clade]
            # Native runtime edge IDs are the serialized edge positions.
            choices.sort()
            offset = 0
            if len(choices) > 1:
                while True:
                    state = (state + golden) & mask
                    draw = mix(state)
                    if draw >= ((-len(choices)) & mask) % len(choices):
                        offset = draw % len(choices)
                        break
            edge = choices[offset]
            selected_edges.append(edge)
            selected_nodes.append(runtime_nodes.index(original["edges"][edge][4]))
    if tuple(selected_nodes) != provenance[2] or tuple(selected_edges) != provenance[3]:
        raise ValueError("tiny actual source map differs from independent local-choice replay")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("ogi", "verifier", "input-proof-manifest", "control-input", "output", "evidence-directory"):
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
    native, control, proof_path = args.input.resolve(), args.control_input.resolve(), args.input_proof_manifest.resolve()

    def save():
        manifest_path.write_text(json.dumps(manifest, indent=2, sort_keys=True) + "\n")

    def invoke(command, phase, config=None, **extra):
        nonlocal sequence
        record = run_command(command, paths["runner"], recipe["timeout_seconds"], recipe["address_space_bytes"])
        sequence += 1
        raw.write(json.dumps({"raw_sequence": sequence, "phase": phase, "configuration": config,
            "execution_limits": {key: recipe[key] for key in ("timeout_seconds", "address_space_bytes")}, **extra, **record}, sort_keys=True) + "\n")
        raw.flush()
        validate_native_measurements(record)
        scalar_stream(record)
        return record, sequence

    def execute(config, source, phase, prefix=None, **extra):
        records, raw_ids = [], []
        for wave in range(1 if config["mode"] == "session" else recipe["waves"]):
            record, raw_id = invoke(command_for(paths["ogi"], source, config, recipe, prefix, wave), phase, config, batch=wave, **extra)
            records.append(record); raw_ids.append(raw_id)
        return records, raw_ids

    def current_programs():
        return {name: identity(path) | {"build": build_identity(path)} for name, path in paths.items()}

    def current_sources():
        return {name: source_identity(path) for name, path in directories.items()}

    try:
        if args.phase == "prepare":
            if any(path.exists() for path in (output, manifest_path, raw_path, failure_path, evidence)):
                raise ValueError("destination exists; preserve this epoch and choose exclusive new paths")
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
                raise ValueError("completed/failed epoch exists; never restart it")
            manifest = json.loads(manifest_path.read_text())
            if (manifest.get("schema") != SCHEMA or manifest.get("status") != "prepared"
                    or manifest["recipe"] != recipe or manifest["configurations"] != CONFIGURATIONS):
                raise ValueError("measurement requires exact completed preparation")
            previous = [json.loads(line) for line in raw_path.read_text().splitlines()]
            if (identity(raw_path) != manifest["raw_preparation_identity"] or len(previous) != manifest["raw_records"]
                    or any(record["raw_sequence"] != i or record["returncode"] or record["timed_out"]
                           or record["phase"] in ("warmup", "measured") for i, record in enumerate(previous, 1))):
                raise ValueError("preparation changed, failed or already started timing")
            sequence, owned, raw = len(previous), True, raw_path.open("a")
        programs, sources = current_programs(), current_sources()
        binding = input_binding(native, control, proof_path)

        def recheck():
            if (current_programs() != programs or not same_sources(current_sources(), sources)
                    or input_binding(native, control, proof_path) != binding):
                raise ValueError("frozen program/build/source/scientific lineage changed")
            for proof in [*manifest["bounded_prevalidation"], *manifest["prevalidation"]]:
                for artifact in proof["artifacts"]:
                    if identity(Path(artifact["path"])) != artifact:
                        raise ValueError("prepared actual native/map proof bytes changed")

        def prepare_dataset(label, source, source_binding, configurations):
            canonical, canonical_signature = None, None
            target = manifest["prevalidation" if label == "full20b" else "bounded_prevalidation"]
            for config in configurations:
                name = f"{label}-{config['mode']}-{config['storage']}-workers-{config['workers']}"
                prefix = evidence / name
                proof = {"dataset": label, "configuration": config, "prefix": str(prefix), "status": "running", "artifacts": []}
                target.append(proof); save()
                records, raw_ids = execute(config, source, "prevalidation_sampling", prefix, dataset=label)
                signature = check_observation(records, config, recipe, source_binding, exported=True)
                proof["raw_sequences"] = raw_ids
                proof["work_signature_sha256"] = digest_signature(signature)
                for logical in range(recipe["start"], recipe["start"] + recipe["count"]):
                    candidate, mapping = Path(f"{prefix}.sample-{logical}.pb"), Path(f"{prefix}.sample-{logical}.map")
                    proof["artifacts"].extend((identity(candidate), identity(mapping)))
                    if canonical is None:
                        checked, raw_id = invoke([str(paths["verifier"]), "--source", str(source), "--candidate", str(candidate), "--map", str(mapping),
                            "--seed", str(recipe["seed"]), "--id", str(logical), "--memory-bytes", str(recipe["aggregate_bytes"])],
                            "prevalidation_independent_embedding", config, dataset=label, logical_id=logical)
                        if (checked["metrics"].get("verified") != "exact"
                                or int(checked["metrics"]["nodes"]) != int(signature[f"sample_{logical}_selected_nodes"])
                                or int(checked["metrics"]["edges"]) != int(signature[f"sample_{logical}_selected_edges"])):
                            raise ValueError("complete independent actual-byte embedding/RNG verifier differs")
                        proof.setdefault("independent_verification", []).append({"logical_id": logical, "raw_sequence": raw_id, "metrics": checked["metrics"]})
                        if label == "tiny":
                            prove_tiny(source, candidate, mapping, recipe["seed"], logical)
                if {str(path) for path in prefix.parent.glob(prefix.name + ".*")} != {artifact["path"] for artifact in proof["artifacts"]}:
                    raise ValueError("unexpected or omitted sample/map proof artifacts")
                if canonical is None:
                    canonical, canonical_signature = proof, signature
                    proof["work_signature"] = signature
                    proof["independent_scope"] = "complete native actual-source embedding/all genomes/payload/clades/RNG; tiny additionally independent Python full states/choices"
                elif (signature != canonical_signature or any(not files_equal(Path(a["path"]), Path(b["path"]))
                        for a, b in zip(canonical["artifacts"], proof["artifacts"]))):
                    raise ValueError("grouping/backing/workers changed actual sample/map bytes or scientific work")
                else:
                    proof["byte_identical_canonical_raw_sequences"] = canonical["raw_sequences"]
                proof["status"] = "exact_actual_bytes_and_work"; save()
                print("prevalidated " + name, file=sys.stderr, flush=True)

        if args.phase == "prepare":
            manifest.update(status="prevalidating", sources=sources, executables=programs, input_binding=binding,
                comparison_policy="SAME source/seed/16 IDs; session four waves versus four sequential fresh four-sample processes; P1/P4 only sessions",
                resource_policy="sum sequential process walls/CPU/copies/allocations/acquired backing; max RSS/live/peak/VA/index are sequential envelopes, never simultaneous sums",
                peak_policy="SUM of unique budget peaks is a conservative upper bound, not observed simultaneous high-water; slot histories remain cumulative",
                cap_policy="12GiB aggregate LIMIT admits four2GiB quotas plus source/control; neither number is an allocation or observed RAM requirement",
                proof_policy="all actual exported sample/map bytes bound to16canonical independent complete native verifiers per dataset before timing; no signature-only science oracle",
                validation_policy="complete per-ID in-memory source embedding/payload/all-genome and semantic validation stays inside every timed workload",
                not_claimed="uniform complete-tree distribution; independent giant full20B whole-DAG larch equality; original-source inventory equality; biological quality; allocator/host qualification",
                timed_io_policy="no sample/map exports in warmups/measured children; proof exports/verifiers before all timing",
                failure_policy="exclusive epoch; retain each terminal child before validation; never redraw/restart/overwrite failures",
                order="within backing sessionP1/sessionP4/freshP4 odd, reversed even; one warmup/configuration",
                cache_policy="ordinary warm filesystem cache on shared development host; no speed or host gate")
            save()
            sys.path.insert(0, str(args.source.resolve() / "tests"))
            from test_sampling_campaign import native_fixture
            tiny = evidence / "tiny-source.pb"
            with tiny.open("xb") as stream:
                stream.write(native_fixture()[0])
            prepare_dataset("tiny", tiny, {"nodes": 9, "edges": 13, "leaves": 3}, BOUNDED_CONFIGURATIONS)
            manifest["bounded_prevalidation"][0]["artifacts"].append(identity(tiny))
            prepare_dataset("real10k", control, binding["control"], BOUNDED_CONFIGURATIONS)
            prepare_dataset("full20b", native, binding["full"], CONFIGURATIONS)
            recheck()
            manifest.update(status="prepared", prepared_utc=datetime.now(timezone.utc).isoformat(), raw_records=sequence,
                raw_preparation_identity=identity(raw_path), full_canonical_native_samples=16, bounded_canonical_native_samples=32)
            save(); return 0
        if (manifest["executables"] != programs or not same_sources(manifest["sources"], sources)
                or manifest["input_binding"] != binding or len(manifest["bounded_prevalidation"]) != 4
                or [proof["configuration"] for proof in manifest["prevalidation"]] != CONFIGURATIONS
                or any(proof["status"] != "exact_actual_bytes_and_work" for proof in [*manifest["bounded_prevalidation"], *manifest["prevalidation"]])):
            raise ValueError("measurement differs from the completed frozen preparation")
        recheck()
        manifest.update(status="measuring", measuring_utc=datetime.now(timezone.utc).isoformat()); save()
        canonical_signature = manifest["prevalidation"][0]["work_signature"]

        def observe(config, phase, **order):
            records, raw_ids = execute(config, native, phase, **order)
            if check_observation(records, config, recipe, binding["full"]) != canonical_signature:
                raise ValueError("timed complete scientific work differs from independently proven samples")
            return {**config, "raw_sequences": ",".join(map(str, raw_ids)), **observation(records, config, recipe)}

        for config in CONFIGURATIONS:
            observe(config, "warmup", warmup=1)
        rows = []
        for repetition in range(1, 4):
            ordered = []
            for pool in ("chain", "cdra"):
                within = [config for config in CONFIGURATIONS if config["storage"] == pool]
                ordered.extend(within if repetition % 2 else reversed(within))
            for order, config in enumerate(ordered, 1):
                values = observe(config, "measured", round=repetition, order=order)
                rows.append({"round": repetition, "order": order, "input_sha256": binding["full"]["identity"]["sha256"],
                    "executable_sha256": programs["ogi"]["sha256"], **values})
                print(f"repetition {repetition}: {config}: whole {values['total_seconds']:.6f}s", file=sys.stderr, flush=True)
        recheck()
        leading = ["round", "order", "mode", "storage", "workers", "total_seconds", "process_wall_seconds", "sampling_batch_seconds", "peak_rss_kib"]
        columns = leading + sorted(set().union(*(row.keys() for row in rows)) - set(leading))
        with output.open("x", newline="") as stream:
            writer = csv.DictWriter(stream, columns, delimiter="\t", lineterminator="\n")
            writer.writeheader(); writer.writerows(rows)
        manifest.update(status="complete", finished_utc=datetime.now(timezone.utc).isoformat(), measured_rows=18,
            warmup_rows=6, measured_native_children=36, warmup_native_children=12, raw_records=sequence,
            raw_final_identity=identity(raw_path), output_identity=identity(output))
        save(); return 0
    except Exception as failure:
        if owned:
            manifest.update(status="failed", error=str(failure), error_type=type(failure).__name__, traceback=traceback.format_exc(),
                failed_utc=datetime.now(timezone.utc).isoformat(), raw_records=sequence)
            save()
            with failure_path.open("x") as stream:
                stream.write(json.dumps(manifest, indent=2, sort_keys=True) + "\n")
        print(f"sampling session benchmark failed: {failure}", file=sys.stderr, flush=True)
        return 1
    finally:
        if raw:
            raw.close()


if __name__ == "__main__":
    sys.exit(main())
