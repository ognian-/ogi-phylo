#!/usr/bin/env python3
"""Campaign24: identical direct-view native/map exports, serial versus parallel.

Sampling remains P4. E1 is the unchanged serial caller; E4 reuses its prepared
pool after sampling has joined. Every child writes the same sixteen exclusive
pairs. Timed files are compared/hashed only after ALL timing children finish.
Native/map/per-job times are summed work, not partitions of joined export wall.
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
from benchmark_sampling_export import (CONFIGURATIONS as SERIAL_CONFIGURATIONS,
    artifacts_for, audit_artifacts, check_observation as check_serial_observation,
    command_for as serial_command_for, input_binding as serial_input_binding,
    observation as serial_observation)
from benchmark_sampling_session import digest_signature, require_ints
from benchmark_scored_spr import same_sources, validate_native_measurements
from benchmark_spr import identity, run_command

SCHEMA = "ogi-phylo-sampling-parallel-export-measurement-v1"
CONFIGURATIONS = [{"mode": "source_view", "storage": pool, "workers": 4, "export_workers": workers}
                  for pool in ("chain", "cdra") for workers in (1, 4)]


def command_for(executable, source, config, recipe, prefix=None):
    command = serial_command_for(executable, source, config, recipe, prefix)
    return [*command[:-1], "--sample-export-workers", str(config["export_workers"]), command[-1]]


def check_observation(record, config, recipe, binding, exported=True):
    parallel = config["export_workers"] > 1
    science, consumer = check_serial_observation(record, config, recipe, binding,
        exported=exported, parallel_exports=parallel)
    values = record["metrics"]
    if not parallel:
        if "sampling_export_parallel" in values:
            raise ValueError("serial control unexpectedly used the parallel export phase")
        return science, consumer
    count, width, waves, start = (recipe[key] for key in ("count", "width", "waves", "start"))
    if not exported or config["export_workers"] != config["workers"]:
        raise ValueError("parallel export requires native pairs and the prepared worker width")
    require_ints(values, {"sampling_export_parallel": 1, "sampling_export_times_are_summed": 1,
        "sampling_export_workers_requested": config["export_workers"],
        "sampling_export_workers_used": config["export_workers"], "sampling_export_submitted": count,
        "sampling_export_succeeded_jobs": count, "sampling_export_failed_jobs": 0,
        "sampling_export_cancelled_jobs": 0})
    work, wall = 0.0, 0.0
    for wave in range(waves):
        p = f"session_wave_{wave}_export_"
        require_ints(values, {p + "started": 1, p + "workers_requested": config["export_workers"],
            p + "workers_used": config["export_workers"], p + "submitted": width,
            p + "succeeded": width, p + "failed": 0, p + "cancelled": 0})
        if not 0 < int(values[p + "aggregate_reserved_bytes"]) <= recipe["aggregate_bytes"]:
            raise ValueError("parallel export admission exceeds the existing aggregate quota")
        times = []
        for logical in range(start + wave * width, start + (wave + 1) * width):
            q = f"sample_{logical}_"
            if values[q + "export_status"] != "succeeded":
                raise ValueError("parallel export sibling did not succeed after join")
            require_ints(values, {q + "export_error_code": 0, q + "export_error_offset": 0,
                q + "export_allocation_delta": 1 + int(values[q + "native_export_allocations"]) + int(values[q + "map_export_allocations"]),
                q + "export_tracked_copy_delta_bytes": int(values[q + "native_export_tracked_copy_bytes"]) + int(values[q + "map_export_tracked_copy_bytes"])})
            times.append(float(values[q + "export_seconds"]))
        wave_work, wave_wall = float(values[p + "work_seconds"]), float(values[p + "seconds"])
        if (abs(sum(times) - wave_work) > (width + 1) * 1e-9
                or max(times) > wave_wall + 2e-9
                or wave_work > config["export_workers"] * wave_wall + (width + 1) * 1e-9):
            raise ValueError("parallel export summed work differs from joined wave wall")
        work += wave_work; wall += wave_wall
    if (abs(work - float(values["sampling_export_work_seconds"])) > (waves + 1) * 1e-9
            or abs(wall - float(values["export_seconds"])) > (waves + 1) * 1e-9):
        raise ValueError("parallel export wave/global work or wall differs")
    return science, consumer


def observation(record, config, recipe):
    result = serial_observation(record, config, recipe)
    for key, value in record["metrics"].items():
        if key.startswith("sampling_export_") and key not in ("sampling_exported_jobs",):
            result[key] = float(value) if key.endswith("_seconds") else int(value)
    return result


def input_binding(native, control, owned_path, view_path, export_path):
    """Revalidate complete C23 raw evidence without rehashing redundant exports.

    C21 actual canonical files and C22 complete source/consumer lineage are bound
    by the existing helper. C23's immutable manifest/raw/TSV and all artifact
    records are checked, but its 1,344 redundant old files need not be reread:
    every NEW file will be compared to actual canonical bytes independently.
    """
    inherited = serial_input_binding(native, control, owned_path, view_path)
    proof = json.loads(export_path.read_text())
    if (proof.get("schema") != "ogi-phylo-sampling-export-measurement-v1" or proof.get("status") != "complete"
            or proof.get("configurations") != SERIAL_CONFIGURATIONS or proof.get("raw_records") != 45
            or proof.get("measured_rows") != 18 or proof.get("warmup_rows") != 6
            or proof.get("proof_artifacts") != 576 or proof.get("timed_artifacts") != 768
            or proof.get("total_new_artifacts") != 1344 or proof["input_binding"] != inherited):
        raise ValueError("complete matching campaign23 serial-export evidence required")
    raw_path, output_path = Path(proof["raw_final_identity"]["path"]), Path(proof["output_identity"]["path"])
    if identity(raw_path) != proof["raw_final_identity"] or identity(output_path) != proof["output_identity"]:
        raise ValueError("retained complete C23 raw/result identity changed")
    rows = [json.loads(line) for line in raw_path.read_text().splitlines()]
    if len(rows) != 45 or any(row["raw_sequence"] != i or row["returncode"] or row["timed_out"] for i, row in enumerate(rows, 1)):
        raise ValueError("retained C23 raw sequence failed or incomplete")
    recipe = proof["recipe"]
    expected = {"waves": 4, "width": 4, "count": 16, "start": 0, "seed": 1979, "genomes": "shared",
        "decoder_workers": 1, "job_bytes": 2 << 30, "aggregate_bytes": 12 << 30, "address_space_bytes": 128 << 30,
        "warmups": 1, "rounds": 3, "timeout_seconds": 21600}
    if recipe != expected:
        raise ValueError("retained C23 same-byte experiment uses another recipe")
    seen, paths = set(), set()

    def artifacts(prepared, dataset):
        expected_records = [(logical, kind) for logical in range(16) for kind in ("native", "map")]
        actual = prepared["artifacts"]
        if (prepared.get("artifact_count") != 32
                or [(item["logical_id"], item["kind"]) for item in actual] != expected_records):
            raise ValueError("C23 artifact journal omits or duplicates a sample/pair")
        for item in actual:
            canonical = dataset["samples"][item["logical_id"]][item["kind"]]
            suffix = "pb" if item["kind"] == "native" else "map"
            if (item["path"] != f"{prepared['prefix']}.sample-{item['logical_id']}.{suffix}"
                    or item["path"] in paths or any(item[key] != canonical[key] for key in ("bytes", "sha256"))):
                raise ValueError("C23 artifact identity differs from independent canonical bytes")
            paths.add(item["path"])

    for label, collection in (("tiny", "bounded_prevalidation"), ("real10k", "bounded_prevalidation"), ("full20b", "prevalidation")):
        dataset = inherited["datasets"][label]
        matches = [entry for entry in proof[collection] if entry["dataset"] == label]
        if [entry["configuration"] for entry in matches] != SERIAL_CONFIGURATIONS:
            raise ValueError("complete C23 ownership/backing proof matrix absent")
        fresh = 0
        for prepared in matches:
            row = rows[prepared["raw_sequence"] - 1]
            if (prepared["status"] != "exact_native_map_bytes_projection_and_consumer" or row["phase"] != "prevalidation_sampling"
                    or row.get("dataset") != label or row["configuration"] != prepared["configuration"]):
                raise ValueError("C23 preparation journal references another native observation")
            science, consumer = check_serial_observation(row, row["configuration"], recipe, dataset)
            if (science != dataset["scientific_signature"] or consumer != dataset["consumer_signature"]
                    or digest_signature(science) != prepared["scientific_signature_sha256"]
                    or digest_signature(consumer) != prepared["consumer_signature_sha256"]):
                raise ValueError("C23 complete scientific/projection/consumer proof differs")
            seen.add(row["raw_sequence"]); artifacts(prepared, dataset)
            if "fresh_independent_verification" in prepared:
                previous = prepared["fresh_independent_verification"]
                checked = rows[previous["raw_sequence"] - 1]
                validate_native_measurements(checked); scalar_stream(checked)
                if (prepared["configuration"]["mode"] != "source_view" or previous["logical_id"] != 15
                        or checked["phase"] != "prevalidation_independent_embedding" or checked.get("dataset") != label
                        or checked.get("logical_id") != 15 or checked["metrics"] != previous["metrics"]
                        or checked["metrics"] != dataset["samples"][-1]["independent_metrics"]):
                    raise ValueError("C23 fresh direct-view native oracle binding differs")
                seen.add(checked["raw_sequence"]); fresh += 1
        if fresh != 1:
            raise ValueError("one complete C23 fresh direct-view verifier per dataset required")
    timings = proof["timed_exports"]
    if len(timings) != 24:
        raise ValueError("complete C23 warmup/measurement export matrix absent")
    phases = {"warmup": 0, "measured": 0}
    expected_rows = []
    dataset = inherited["datasets"]["full20b"]
    for prepared in timings:
        row = rows[prepared["raw_sequence"] - 1]
        config = prepared["configuration"]
        if (prepared["status"] != "exact_native_map_bytes" or prepared["phase"] not in phases
                or row["raw_sequence"] in seen or row["phase"] != prepared["phase"] or row["configuration"] != config
                or config not in SERIAL_CONFIGURATIONS or row["prefix"] != prepared["prefix"]):
            raise ValueError("C23 timing export journal differs from terminal native child")
        science, consumer = check_serial_observation(row, config, recipe, dataset)
        if science != dataset["scientific_signature"] or consumer != dataset["consumer_signature"]:
            raise ValueError("C23 timed work differs from independently proved canonical outputs")
        seen.add(row["raw_sequence"]); artifacts(prepared, dataset); phases[row["phase"]] += 1
        if row["phase"] == "measured":
            expected_rows.append({"round": row["round"], "order": row["order"], "input_sha256": dataset["source"]["sha256"],
                "executable_sha256": proof["executables"]["ogi"]["sha256"], **config, "raw_sequence": row["raw_sequence"],
                **serial_observation(row, config, recipe)})
    with output_path.open(newline="") as stream:
        actual_rows = list(csv.DictReader(stream, delimiter="\t"))
    if (phases != {"warmup": 6, "measured": 18} or seen != set(range(1, 46)) or len(paths) != 1344
            or actual_rows != [{key: str(value) for key, value in row.items()} for row in expected_rows]):
        raise ValueError("complete C23 raw/TSV/artifact coverage differs")
    return {**inherited, "serial_export_manifest": identity(export_path), "serial_export_raw_evidence": identity(raw_path),
        "serial_export_output": identity(output_path)}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("ogi", "verifier", "owned-proof-manifest", "view-proof-manifest", "export-proof-manifest", "control-input", "output", "evidence-directory"):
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
    native, control = args.input.resolve(), args.control_input.resolve()
    prior = tuple(path.resolve() for path in (args.owned_proof_manifest, args.view_proof_manifest, args.export_proof_manifest))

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
                "recipe": recipe, "configurations": CONFIGURATIONS, "bounded_prevalidation": [], "prevalidation": [], "timed_exports": []}
            with manifest_path.open("x") as stream:
                stream.write(json.dumps(manifest, indent=2, sort_keys=True) + "\n")
            owned, raw = True, raw_path.open("x")
        else:
            if output.exists() or failure_path.exists():
                raise ValueError("completed/failed epoch exists; never restart it")
            manifest = json.loads(manifest_path.read_text())
            if (manifest.get("schema") != SCHEMA or manifest.get("status") != "prepared" or manifest["recipe"] != recipe
                    or manifest["configurations"] != CONFIGURATIONS or manifest["timed_exports"]):
                raise ValueError("measurement requires exact completed preparation")
            previous = [json.loads(line) for line in raw_path.read_text().splitlines()]
            if (identity(raw_path) != manifest["raw_preparation_identity"] or len(previous) != manifest["raw_records"]
                    or any(row["raw_sequence"] != i or row["returncode"] or row["timed_out"] or row["phase"] in ("warmup", "measured") for i, row in enumerate(previous, 1))):
                raise ValueError("preparation changed, failed or timing already started")
            sequence, owned, raw = len(previous), True, raw_path.open("a")
        programs, sources = current_programs(), current_sources()
        binding = input_binding(native, control, *prior)

        def recheck():
            if current_programs() != programs or not same_sources(current_sources(), sources) or input_binding(native, control, *prior) != binding:
                raise ValueError("frozen program/build/source/complete proof lineage changed")
            for proof in [*manifest["bounded_prevalidation"], *manifest["prevalidation"]]:
                for artifact in proof["artifacts"]:
                    if identity(Path(artifact["path"])) != {key: artifact[key] for key in ("path", "bytes", "sha256")}:
                        raise ValueError("prepared proof artifact bytes changed")

        def prepare_dataset(label):
            dataset = binding["datasets"][label]
            source = Path(dataset["source"]["path"])
            target = manifest["prevalidation" if label == "full20b" else "bounded_prevalidation"]
            fresh = False
            for config in CONFIGURATIONS:
                name = f"{label}-{config['mode']}-{config['storage']}-workers-{config['workers']}-export-{config['export_workers']}"
                prefix = evidence / name
                proof = {"dataset": label, "configuration": config, "prefix": str(prefix), "status": "running", "artifacts": []}
                target.append(proof); save()
                record, raw_id = invoke(command_for(paths["ogi"], source, config, recipe, prefix), "prevalidation_sampling", config, dataset=label)
                science, consumer = check_observation(record, config, recipe, dataset)
                if science != dataset["scientific_signature"] or consumer != dataset["consumer_signature"]:
                    raise ValueError("new choices/complete consumer differ from complete C21/C22/C23 proof")
                proof.update(raw_sequence=raw_id, scientific_signature_sha256=digest_signature(science), consumer_signature_sha256=digest_signature(consumer))
                proof["artifacts"] = audit_artifacts(prefix, config, recipe, dataset, tiny=label == "tiny")
                if config["export_workers"] > 1 and not fresh:
                    logical = recipe["start"] + recipe["count"] - 1
                    checked, checked_id = invoke([str(paths["verifier"]), "--source", str(source),
                        "--candidate", str(Path(f"{prefix}.sample-{logical}.pb")), "--map", str(Path(f"{prefix}.sample-{logical}.map")),
                        "--seed", str(recipe["seed"]), "--id", str(logical), "--memory-bytes", str(recipe["aggregate_bytes"])],
                        "prevalidation_independent_embedding", config, dataset=label, logical_id=logical)
                    if checked["metrics"] != dataset["samples"][-1]["independent_metrics"] or checked["metrics"].get("verified") != "exact":
                        raise ValueError("fresh parallel direct-view actual-source verifier differs from complete proof")
                    proof["fresh_independent_verification"] = {"logical_id": logical, "raw_sequence": checked_id, "metrics": checked["metrics"]}
                    fresh = True
                proof.update(status="exact_native_map_bytes_projection_and_consumer", artifact_count=len(proof["artifacts"]))
                if len(target) % len(CONFIGURATIONS) == 1:
                    proof.update(scientific_signature=science, consumer_signature=consumer)
                save(); print("prevalidated " + name, file=sys.stderr, flush=True)
            if not fresh:
                raise ValueError("fresh E4 direct-view native oracle missing")

        if args.phase == "prepare":
            manifest.update(status="prevalidating", sources=sources, executables=programs, input_binding=binding,
                comparison_policy="SAME source/16 seed+ID choices, P4 sampling, complete consumer and identical direct-view native/map bytes; E1 legacy serial versus E4 same prepared pool",
                proof_policy="new whole files equal actual independently verified C21 canonical bytes; complete C22/C23 raw/consumer/export lineage; one fresh E4 DIRECT ID15 native verifier/dataset; tiny full Python replay",
                validation_policy="same exact source once, projection replay/all leaf coverage and complete consumer; serialization is not semantic verification; no hidden materialization",
                resource_policy="same prepared executor/queue/frame roots counted once; E4 width records charged to controller before admission; export scratch charged to existing private job quotas; cumulative stable-slot journals include export deltas",
                cap_policy="12GiB aggregate LIMIT, four combined2GiB private quotas,128GiB VA LIMIT; these are not observed RAM",
                phase_policy="source/waves/export/controller disjoint whole-wall partition; export_seconds is summed joined WAVE WALL; native/map/per-job/export_work_seconds are SUM work and may exceed joined wall",
                timed_io_policy="all16 warmup/measured children write16 native/map pairs to exclusive paths; all512 timed files compared/hashed only AFTER ALL16 children terminate; buffered writes/close, no fsync",
                failure_policy="exclusive epoch; retain every terminal child before validation; preserve errors/existing and partial files; no redraw/restart/overwrite failed attempts",
                order="within each backing E1/E4 odd repetitions, reverse even; one warmup/configuration",
                cache_policy="ordinary warm filesystem cache/shared development host; retained-output writeback can affect timings; not durable storage throughput or host qualification",
                not_claimed="allocator replacement; no-copy memory traffic; borrowed-source-independent lifetime; lossless archival format; giant whole-DAG larch equality; biological quality")
            save(); sys.path.insert(0, str(args.source.resolve() / "tests"))
            for label in ("tiny", "real10k", "full20b"):
                prepare_dataset(label)
            recheck()
            manifest.update(status="prepared", prepared_utc=datetime.now(timezone.utc).isoformat(), raw_records=sequence,
                raw_preparation_identity=identity(raw_path), retained_canonical_independent_samples=48, fresh_independent_samples=3,
                proof_artifacts=sum(len(proof["artifacts"]) for proof in manifest["bounded_prevalidation"] + manifest["prevalidation"]))
            save(); return 0
        proofs = manifest["bounded_prevalidation"] + manifest["prevalidation"]
        if (manifest["executables"] != programs or not same_sources(manifest["sources"], sources) or manifest["input_binding"] != binding
                or len(manifest["bounded_prevalidation"]) != 8 or [proof["configuration"] for proof in manifest["prevalidation"]] != CONFIGURATIONS
                or any(proof["status"] != "exact_native_map_bytes_projection_and_consumer" for proof in proofs)):
            raise ValueError("measurement differs from completed preparation")
        recheck(); manifest.update(status="measuring", measuring_utc=datetime.now(timezone.utc).isoformat()); save()
        dataset = binding["datasets"]["full20b"]

        def observe(config, phase, **order):
            tag = "warmup" if phase == "warmup" else f"round-{order['round']}-order-{order['order']}"
            prefix = evidence / f"timed-{tag}-{config['storage']}-workers-{config['workers']}-export-{config['export_workers']}"
            record, raw_id = invoke(command_for(paths["ogi"], native, config, recipe, prefix), phase, config, prefix=str(prefix), **order)
            manifest["timed_exports"].append({"phase": phase, "configuration": config, "prefix": str(prefix), "raw_sequence": raw_id,
                "status": "unaudited", "artifacts": []}); save()
            science, consumer = check_observation(record, config, recipe, dataset)
            if science != dataset["scientific_signature"] or consumer != dataset["consumer_signature"]:
                raise ValueError("timed sample/consumer differs from complete actual-byte proof")
            return {**config, "raw_sequence": raw_id, **observation(record, config, recipe)}

        for config in CONFIGURATIONS:
            observe(config, "warmup", warmup=1)
        measured = []
        for repetition in range(1, recipe["rounds"] + 1):
            ordered = []
            for pool in ("chain", "cdra"):
                within = [config for config in CONFIGURATIONS if config["storage"] == pool]
                ordered.extend(within if repetition % 2 else reversed(within))
            for order, config in enumerate(ordered, 1):
                values = observe(config, "measured", round=repetition, order=order)
                measured.append({"round": repetition, "order": order, "input_sha256": dataset["source"]["sha256"],
                    "executable_sha256": programs["ogi"]["sha256"], **values})
                print(f"repetition {repetition}: {config}: whole {values['total_seconds']:.6f}s export {values['export_seconds']:.6f}s", file=sys.stderr, flush=True)
        manifest.update(status="auditing_timed_exports", timing_finished_utc=datetime.now(timezone.utc).isoformat()); save()
        for pending in manifest["timed_exports"]:
            pending["artifacts"] = audit_artifacts(Path(pending["prefix"]), pending["configuration"], recipe, dataset)
            pending.update(status="exact_native_map_bytes", artifact_count=len(pending["artifacts"])); save()
        recheck()
        leading = ["round", "order", "mode", "storage", "workers", "export_workers", "total_seconds", "process_wall_seconds", "export_seconds", "native_export_seconds", "map_export_seconds", "peak_rss_kib"]
        columns = leading + sorted(set().union(*(row.keys() for row in measured)) - set(leading))
        with output.open("x", newline="") as stream:
            writer = csv.DictWriter(stream, columns, delimiter="\t", lineterminator="\n")
            writer.writeheader(); writer.writerows(measured)
        manifest.update(status="complete", finished_utc=datetime.now(timezone.utc).isoformat(), measured_rows=len(measured), warmup_rows=4,
            measured_native_children=len(measured), warmup_native_children=4, raw_records=sequence,
            timed_artifacts=sum(len(pending["artifacts"]) for pending in manifest["timed_exports"]),
            total_new_artifacts=manifest["proof_artifacts"] + sum(len(pending["artifacts"]) for pending in manifest["timed_exports"]),
            raw_final_identity=identity(raw_path), output_identity=identity(output))
        save(); return 0
    except Exception as failure:
        if owned:
            manifest.update(status="failed", error=str(failure), error_type=type(failure).__name__, traceback=traceback.format_exc(),
                failed_utc=datetime.now(timezone.utc).isoformat(), raw_records=sequence)
            save()
            with failure_path.open("x") as stream:
                stream.write(json.dumps(manifest, indent=2, sort_keys=True) + "\n")
        print(f"parallel sampling export benchmark failed: {failure}", file=sys.stderr, flush=True)
        return 1
    finally:
        if raw:
            raw.close()


if __name__ == "__main__":
    sys.exit(main())
