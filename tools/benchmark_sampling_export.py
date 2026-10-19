#!/usr/bin/env python3
"""Campaign23: byte-identical owned, view and bridge native/map exports.

Every proof, warmup and timed session exports the SAME sixteen native/map pairs
to exclusive fresh paths. All timed actual-byte comparisons/hashing happen only
AFTER all timing children, never between observations. This is warm buffered
filesystem I/O, not fsync/durable-storage throughput. Views still do different
ownership/validation work from owned outputs; complete consumers are common.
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
from benchmark_sampling_session import digest_signature, durations, prove_tiny, require_ints
from benchmark_sampling_view import (CONFIGURATIONS, MODES, check_observation as check_view_observation,
    observation as view_observation, owned_proof_binding)
from benchmark_scored_spr import same_sources, validate_native_measurements
from benchmark_spr import files_equal, identity, run_command

SCHEMA = "ogi-phylo-sampling-export-measurement-v1"
NATIVE_FIELDS = ("nodes", "edges", "mutations", "alleles", "encoded_bytes", "bytes_written",
                 "write_calls", "buffer_bytes", "scratch_charge_bytes", "allocations", "tracked_copy_bytes")
MAP_FIELDS = ("encoded_bytes", "bytes_written", "write_calls", "buffer_bytes", "scratch_charge_bytes", "allocations", "tracked_copy_bytes")


def command_for(executable, source, config, recipe, prefix=None):
    command = [str(executable), "--format", "native", "--storage", config["storage"],
        "--genomes", recipe.get("genomes", "shared"), "--workers", "1",
        "--memory-bytes", str(recipe["aggregate_bytes"]), "--sample-trees", str(recipe["width"]),
        "--sample-waves", str(recipe["waves"]), "--sample-seed", str(recipe["seed"]),
        "--sample-start", str(recipe["start"]), "--sample-workers", str(config["workers"]),
        "--sample-job-bytes", str(recipe["job_bytes"]), "--sample-consume"]
    if config["mode"] != "owned":
        command += ["--sample-view"]
    if config["mode"] == "view_materialized":
        command += ["--sample-materialize"]
    if prefix is not None:
        command += ["--sample-view-save-prefix" if config["mode"] == "source_view" else "--sample-save-prefix", str(prefix)]
    return [*command, str(source)]


def artifacts_for(prefix, config, recipe):
    """Exactly one native/map pair in all modes; no implicit owned graph."""
    return [(logical, kind, Path(f"{prefix}.sample-{logical}.{suffix}"))
        for logical in range(recipe["start"], recipe["start"] + recipe["count"])
        for kind, suffix in (("native", "pb"), ("map", "map"))]


def check_observation(record, config, recipe, binding, exported=True, *, parallel_exports=False):
    """First check real export metrics, then reuse the unchanged C22 ledgers."""
    values = record["metrics"]
    count, start = recipe["count"], recipe["start"]
    if exported:
        require_ints(values, {"sampling_native_exported_jobs": count, "sampling_exported_jobs": count,
            "sampling_view_maps_exported": 0})
        native_bytes = map_bytes = 0
        native_seconds = map_seconds = whole_seconds = 0.0
        for logical in range(start, start + count):
            p = f"sample_{logical}_"
            require_ints(values, {p + field: 1 for field in
                ("export_complete", "native_export_complete", "map_export_complete")})
            for kind, fields in (("native", NATIVE_FIELDS), ("map", MAP_FIELDS)):
                q = p + kind + "_export_"
                integers = {field: int(values[q + field]) for field in fields}
                if any(value < 0 for value in integers.values()):
                    raise ValueError("negative native/map export work")
                require_ints(values, {q + "buffer_bytes": 65536, q + "scratch_charge_bytes": 65552,
                    q + "allocations": 1, q + "tracked_copy_bytes": 0})
                if not integers["bytes_written"] or integers["write_calls"] < (integers["bytes_written"] + 65535) // 65536:
                    raise ValueError("export byte/write-call counters differ")
            require_ints(values, {p + "native_export_" + field: int(values[p + "selected_" + field])
                for field in ("nodes", "edges", "mutations", "alleles")})
            written = int(values[p + "native_export_bytes_written"])
            require_ints(values, {p + "native_export_encoded_bytes": written,
                p + "map_export_encoded_bytes": int(values[p + "map_export_bytes_written"]),
                p + "map_export_bytes_written": 40 + 8 * (int(values[p + "selected_nodes"]) + int(values[p + "selected_edges"]))})
            if "samples" in binding:
                canonical = binding["samples"][logical - start]
                require_ints(values, {p + "native_export_bytes_written": canonical["native"]["bytes"],
                    p + "map_export_bytes_written": canonical["map"]["bytes"]})
            native_bytes += written; map_bytes += int(values[p + "map_export_bytes_written"])
            n, m, total = (float(values[p + key]) for key in ("native_export_seconds", "map_export_seconds", "export_seconds"))
            if n + m > total + 3e-9:
                raise ValueError("native/map phases exceed complete export phase")
            native_seconds += n; map_seconds += m; whole_seconds += total
        require_ints(values, {"sampling_native_export_bytes": native_bytes, "sampling_map_export_bytes": map_bytes})
        if (abs(native_seconds - float(values["native_export_seconds"])) > (count + 1) * 1e-9
                or abs(map_seconds - float(values["map_export_seconds"])) > (count + 1) * 1e-9
                or (not parallel_exports and whole_seconds > float(values["export_seconds"]) + (count + 1) * 1e-9)):
            raise ValueError("cumulative export phases differ from successful per-ID journal")
    elif any(key in values for key in ("sampling_native_exported_jobs", "sampling_native_export_bytes", "sampling_map_export_bytes")):
        raise ValueError("no-native-export observation unexpectedly reports paired export metrics")
    durations(values)
    return check_view_observation(record, config, recipe, binding, exported=exported, paired_view_exports=exported)


def observation(record, config, recipe):
    values = record["metrics"]
    result = view_observation(record, config, recipe)
    for key in ("sampling_native_exported_jobs", "sampling_native_export_bytes", "sampling_map_export_bytes"):
        result[key] = int(values[key])
    for key in ("native_export_seconds", "map_export_seconds"):
        result[key] = float(values[key])
    ids = range(recipe["start"], recipe["start"] + recipe["count"])
    for kind, fields in (("native", NATIVE_FIELDS), ("map", MAP_FIELDS)):
        for field in fields:
            result[f"sum_job_{kind}_export_{field}"] = sum(int(values[f"sample_{i}_{kind}_export_{field}"]) for i in ids)
    result["sum_job_export_seconds"] = sum(float(values[f"sample_{i}_export_seconds"]) for i in ids)
    return result


def input_binding(native, control, owned_path, view_path):
    """Reuse complete independent C21 bytes and COMPLETE C22 projection evidence.

    New files are compared directly to C21 canonical actual bytes. C22's complete
    manifest/raw identities and every native observation are checked; its many
    redundant old export files need not be rehashed to establish new exports.
    """
    owned = owned_proof_binding(native, control, owned_path)
    proof = json.loads(view_path.read_text())
    if (proof.get("schema") != "ogi-phylo-sampling-view-measurement-v1" or proof.get("status") != "complete"
            or proof.get("raw_records") != 45 or proof.get("measured_rows") != 18 or proof.get("warmup_rows") != 6
            or proof.get("proof_artifacts") != 576 or proof.get("configurations") != CONFIGURATIONS
            or proof["input_binding"] != owned):
        raise ValueError("complete matching campaign22 view evidence required")
    raw_path = Path(proof["raw_final_identity"]["path"])
    if identity(raw_path) != proof["raw_final_identity"]:
        raise ValueError("retained complete C22 raw identity changed")
    rows = [json.loads(line) for line in raw_path.read_text().splitlines()]
    if len(rows) != 45 or any(r["raw_sequence"] != i or r["returncode"] or r["timed_out"] for i, r in enumerate(rows, 1)):
        raise ValueError("retained C22 raw sequence incomplete or failed")
    recipe = proof["recipe"]
    expected_recipe = {"waves": 4, "width": 4, "count": 16, "start": 0, "seed": 1979, "genomes": "shared",
        "decoder_workers": 1, "job_bytes": 2 << 30, "aggregate_bytes": 12 << 30, "address_space_bytes": 128 << 30}
    if any(recipe.get(key) != value for key, value in expected_recipe.items()):
        raise ValueError("retained C22 ownership experiment uses a different recipe")
    result = {"owned_proof": owned, "view_proof_manifest": identity(view_path), "view_raw_evidence": identity(raw_path),
        "view_output": identity(Path(proof["output_identity"]["path"])), "datasets": {}}
    if result["view_output"] != proof["output_identity"]:
        raise ValueError("retained C22 result rows changed")
    seen = set()
    for label, collection in (("tiny", "bounded_prevalidation"), ("real10k", "bounded_prevalidation"), ("full20b", "prevalidation")):
        dataset = owned["datasets"][label]
        matches = [p for p in proof[collection] if p["dataset"] == label]
        if [p["configuration"] for p in matches] != CONFIGURATIONS:
            raise ValueError("complete C22 ownership/backing matrix absent")
        canonical_consumer = None
        oracle_count = 0
        for prepared in matches:
            if prepared["status"] != "exact_actual_bytes_projection_and_consumer":
                raise ValueError("C22 exact projection proof unfinished")
            row = rows[prepared["raw_sequence"] - 1]
            if row["phase"] != "prevalidation_sampling" or row.get("dataset") != label or row["configuration"] != prepared["configuration"]:
                raise ValueError("C22 proof references another native observation")
            science, consumer = check_view_observation(row, prepared["configuration"], recipe, dataset, exported=True)
            if (science != dataset["scientific_signature"] or digest_signature(science) != prepared["scientific_signature_sha256"]
                    or digest_signature(consumer) != prepared["consumer_signature_sha256"]):
                raise ValueError("C22 choices/projection/consumer raw proof differs")
            if canonical_consumer is None:
                canonical_consumer = consumer
                if prepared.get("scientific_signature") != science or prepared.get("consumer_signature") != consumer:
                    raise ValueError("C22 canonical complete consumer absent")
            elif consumer != canonical_consumer:
                raise ValueError("C22 consumers differ across ownership/backing")
            seen.add(row["raw_sequence"])
            if "fresh_independent_verification" in prepared:
                prior = prepared["fresh_independent_verification"]
                checked = rows[prior["raw_sequence"] - 1]
                validate_native_measurements(checked); scalar_stream(checked)
                if (prior["logical_id"] != 15 or checked["phase"] != "prevalidation_independent_embedding"
                        or checked.get("dataset") != label or checked.get("logical_id") != 15
                        or checked["metrics"] != prior["metrics"] or checked["metrics"] != dataset["samples"][-1]["independent_metrics"]):
                    raise ValueError("C22 fresh independent verifier binding differs")
                seen.add(checked["raw_sequence"]); oracle_count += 1
        if oracle_count != 1:
            raise ValueError("one complete C22 fresh independent verifier/dataset required")
        result["datasets"][label] = {**dataset, "consumer_signature": canonical_consumer}
    phase_counts = {"warmup": 0, "measured": 0}
    for row in rows:
        if row["raw_sequence"] in seen:
            continue
        if row["phase"] not in phase_counts or row["configuration"] not in CONFIGURATIONS:
            raise ValueError("unknown C22 raw observation")
        science, consumer = check_view_observation(row, row["configuration"], recipe, result["datasets"]["full20b"])
        if science != result["datasets"]["full20b"]["scientific_signature"] or consumer != result["datasets"]["full20b"]["consumer_signature"]:
            raise ValueError("C22 timed sample/consumer differs from actual-byte proof")
        phase_counts[row["phase"]] += 1
    if phase_counts != {"warmup": 6, "measured": 18}:
        raise ValueError("C22 complete timing matrix absent")
    return result


def audit_artifacts(prefix, config, recipe, dataset, tiny=False):
    """Actual whole-file equality, not a digest used as a scientific oracle."""
    artifacts = []
    source = Path(dataset["source"]["path"])
    for logical, kind, path in artifacts_for(prefix, config, recipe):
        canonical = dataset["samples"][logical - recipe["start"]]
        if not files_equal(path, Path(canonical[kind]["path"])):
            raise ValueError("native/map actual bytes differ from complete independent C21 proof")
        artifacts.append({"logical_id": logical, "kind": kind, **identity(path)})
        if tiny and kind == "map":
            prove_tiny(source, Path(f"{prefix}.sample-{logical}.pb"), path, recipe["seed"], logical)
    actual = {str(p) for p in prefix.parent.glob(prefix.name + ".*")}
    if actual != {a["path"] for a in artifacts}:
        raise ValueError("unexpected or omitted export files")
    return artifacts


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("ogi", "verifier", "owned-proof-manifest", "view-proof-manifest", "control-input", "output", "evidence-directory"):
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
    owned_path, view_path = args.owned_proof_manifest.resolve(), args.view_proof_manifest.resolve()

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
                    or any(r["raw_sequence"] != i or r["returncode"] or r["timed_out"] or r["phase"] in ("warmup", "measured") for i, r in enumerate(previous, 1))):
                raise ValueError("preparation changed, failed or already started timing")
            sequence, owned, raw = len(previous), True, raw_path.open("a")
        programs, sources = current_programs(), current_sources()
        binding = input_binding(native, control, owned_path, view_path)

        def recheck():
            if current_programs() != programs or not same_sources(current_sources(), sources) or input_binding(native, control, owned_path, view_path) != binding:
                raise ValueError("frozen program/build/source/complete proof lineage changed")
            for proof in [*manifest["bounded_prevalidation"], *manifest["prevalidation"]]:
                for artifact in proof["artifacts"]:
                    if identity(Path(artifact["path"])) != {k: artifact[k] for k in ("path", "bytes", "sha256")}:
                        raise ValueError("prepared proof artifact bytes changed")

        def prepare_dataset(label):
            dataset = binding["datasets"][label]
            source = Path(dataset["source"]["path"])
            target = manifest["prevalidation" if label == "full20b" else "bounded_prevalidation"]
            fresh_checked = False
            for config in CONFIGURATIONS:
                name = f"{label}-{config['mode']}-{config['storage']}-workers-{config['workers']}"
                prefix = evidence / name
                proof = {"dataset": label, "configuration": config, "prefix": str(prefix), "status": "running", "artifacts": []}
                target.append(proof); save()
                record, raw_id = invoke(command_for(paths["ogi"], source, config, recipe, prefix), "prevalidation_sampling", config, dataset=label)
                science, consumer = check_observation(record, config, recipe, dataset)
                if science != dataset["scientific_signature"] or consumer != dataset["consumer_signature"]:
                    raise ValueError("new choices/complete consumer differ from independently proved C21/C22 samples")
                proof.update(raw_sequence=raw_id, scientific_signature_sha256=digest_signature(science), consumer_signature_sha256=digest_signature(consumer))
                proof["artifacts"] = audit_artifacts(prefix, config, recipe, dataset, tiny=label == "tiny")
                if config["mode"] == "source_view" and not fresh_checked:
                    logical = recipe["start"] + recipe["count"] - 1
                    checked, checked_id = invoke([str(paths["verifier"]), "--source", str(source),
                        "--candidate", str(Path(f"{prefix}.sample-{logical}.pb")), "--map", str(Path(f"{prefix}.sample-{logical}.map")),
                        "--seed", str(recipe["seed"]), "--id", str(logical), "--memory-bytes", str(recipe["aggregate_bytes"])],
                        "prevalidation_independent_embedding", config, dataset=label, logical_id=logical)
                    if checked["metrics"] != dataset["samples"][-1]["independent_metrics"] or checked["metrics"].get("verified") != "exact":
                        raise ValueError("fresh direct-view actual-source verifier differs from complete retained proof")
                    proof["fresh_independent_verification"] = {"logical_id": logical, "raw_sequence": checked_id, "metrics": checked["metrics"]}
                    fresh_checked = True
                proof.update(status="exact_native_map_bytes_projection_and_consumer", artifact_count=len(proof["artifacts"]))
                if len(target) % len(CONFIGURATIONS) == 1:
                    proof.update(scientific_signature=science, consumer_signature=consumer)
                save(); print("prevalidated " + name, file=sys.stderr, flush=True)
            if not fresh_checked:
                raise ValueError("fresh direct-view native oracle missing")

        if args.phase == "prepare":
            manifest.update(status="prevalidating", sources=sources, executables=programs, input_binding=binding,
                comparison_policy="SAME source/16 seed+ID choices, complete consumer and exact native/map output bytes; view-only omits owned emission/full per-output genome semantics; bridge explicitly includes these",
                proof_policy="all new native/map bytes equal C21 complete actual-byte native-verifier outputs; complete C22 raw/projection/consumer binding; one fresh DIRECT view ID15 oracle/dataset; tiny independent full Python state/RNG replay",
                validation_policy="source exact once; direct view projection replay/all leaf coverage; all outputs complete consumer; owned/bridge full per-output embedding/payload/all-genome semantics; writer does not replace validation",
                resource_policy="source/controller/preparation/private owners once; combined per-job view+optional graph quota; stable-slot cumulative journals include export scratch and retirements; retained finalfour versus all acquired geometry",
                cap_policy="12GiB aggregate LIMIT; four combined2GiB private quotas;128GiB process VA LIMIT; caps/admission are not observed RAM",
                phase_policy="whole disjoint source/waves/export/controller; native/map phases nested inside export; sum_job times are SUMS not parallel wall partitions",
                timed_io_policy="all warmup/measured children actually write sixteen native/map pairs to unique O_EXCL paths; buffered write/close, no fsync; no comparisons/hashing of timed artifacts until ALL24 timing children terminate",
                buffering_policy="64KiB buffers; encoded bytes versus successful-kernel bytes; tracked_copy_bytes excludes ordinary stores into I/O buffers and is not a no-copy claim",
                failure_policy="exclusive epoch; retain every terminal child before validation; preserve every partial file/error; never redraw/restart/overwrite failed attempts",
                order="within each backing owned/view/materialized odd repetitions, reverse even; one warmup/configuration",
                cache_policy="ordinary warm filesystem cache on shared development host; retained-output writeback may affect timings; not storage throughput, fsync durability or host qualification",
                not_claimed="view-only identical-work speedup; source-independent view lifetime; archival native representation of all labels/annotations; allocator/host qualification; giant whole-DAG larch equality; biological quality")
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
                or any(p["status"] != "exact_native_map_bytes_projection_and_consumer" for p in proofs)):
            raise ValueError("measurement differs from exact prepared proof")
        recheck(); manifest.update(status="measuring", measuring_utc=datetime.now(timezone.utc).isoformat()); save()
        dataset = binding["datasets"]["full20b"]

        def observe(config, phase, **order):
            tag = "warmup" if phase == "warmup" else f"round-{order['round']}-order-{order['order']}"
            prefix = evidence / f"timed-{tag}-{config['mode']}-{config['storage']}-workers-{config['workers']}"
            record, raw_id = invoke(command_for(paths["ogi"], native, config, recipe, prefix), phase, config, prefix=str(prefix), **order)
            manifest["timed_exports"].append({"phase": phase, "configuration": config, "prefix": str(prefix), "raw_sequence": raw_id,
                "status": "unaudited", "artifacts": []})
            save()
            science, consumer = check_observation(record, config, recipe, dataset)
            if science != dataset["scientific_signature"] or consumer != dataset["consumer_signature"]:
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
                measured.append({"round": repetition, "order": order, "input_sha256": dataset["source"]["sha256"],
                    "executable_sha256": programs["ogi"]["sha256"], **values})
                print(f"repetition {repetition}: {config}: whole {values['total_seconds']:.6f}s export {values['export_seconds']:.6f}s", file=sys.stderr, flush=True)
        # This deliberately starts only AFTER all24 timed native children. Failed
        # audits preserve the entire epoch and can never produce replacement rows.
        manifest.update(status="auditing_timed_exports", timing_finished_utc=datetime.now(timezone.utc).isoformat()); save()
        for pending in manifest["timed_exports"]:
            pending["artifacts"] = audit_artifacts(Path(pending["prefix"]), pending["configuration"], recipe, dataset)
            pending.update(status="exact_native_map_bytes", artifact_count=len(pending["artifacts"]))
            save()
        recheck()
        leading = ["round", "order", "mode", "storage", "workers", "total_seconds", "process_wall_seconds", "export_seconds", "native_export_seconds", "map_export_seconds", "peak_rss_kib"]
        columns = leading + sorted(set().union(*(r.keys() for r in measured)) - set(leading))
        with output.open("x", newline="") as stream:
            writer = csv.DictWriter(stream, columns, delimiter="\t", lineterminator="\n")
            writer.writeheader(); writer.writerows(measured)
        manifest.update(status="complete", finished_utc=datetime.now(timezone.utc).isoformat(), measured_rows=len(measured), warmup_rows=6,
            measured_native_children=len(measured), warmup_native_children=6, raw_records=sequence,
            timed_artifacts=sum(len(p["artifacts"]) for p in manifest["timed_exports"]),
            total_new_artifacts=manifest["proof_artifacts"] + sum(len(p["artifacts"]) for p in manifest["timed_exports"]),
            raw_final_identity=identity(raw_path), output_identity=identity(output))
        save(); return 0
    except Exception as failure:
        if owned:
            manifest.update(status="failed", error=str(failure), error_type=type(failure).__name__, traceback=traceback.format_exc(),
                failed_utc=datetime.now(timezone.utc).isoformat(), raw_records=sequence)
            save()
            with failure_path.open("x") as stream:
                stream.write(json.dumps(manifest, indent=2, sort_keys=True) + "\n")
        print(f"sampling export benchmark failed: {failure}", file=sys.stderr, flush=True)
        return 1
    finally:
        if raw:
            raw.close()


if __name__ == "__main__":
    sys.exit(main())
