#!/usr/bin/env python3
"""Campaign34: freeze sampled-runtime roots, then six resident/direct controls.

Only immediate source bytes are inputs: no historical manifest acquisition.
One observation per configuration is development evidence, not a speedup study.
Every original child packet is retained before checking it; failures cannot be
redrawn in the same epoch. Bulk observations stay outside the Git repository.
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
import sys
import traceback

from benchmark_loaders import build_identity, source_identity
from benchmark_spr import files_equal, identity, run_command

SCHEMA = "ogi-phylo-larch3-resident-science-measurement-v1"
ARCHIVE = Path("/home/ogi-agent/github/ogi-phylo-results")
CONFIGURATIONS = [dict(dataset="real10k", storage=storage, workers=workers)
    for storage in ("chain", "cdra") for workers in (1, 4)] + [
    dict(dataset="full20b", storage=storage, workers=4) for storage in ("chain", "cdra")]
EXACT = ("exact_sample_records_payload", "exact_search_records_trials_rng",
    "exact_publication_graphs", "exact_final_records_payload_bytes",
    "exact_source_immutability", "source_loaded_once", "zero_owned_after_cleanup")
ARTIFACTS = ("source-before.state", "sample.pb", "direct-sample.pb", "final.pb", "direct-final.pb", "trials.tsv", "jobs.tsv") + tuple(
    f"wave-{wave}-slot-{slot}-{kind}.pb" for wave in range(2) for slot in range(4) for kind in ("working", "assigned"))
SCIENCE = ("source_nodes", "source_edges", "source_leaves", "sampled_nodes", "sampled_edges", "sampled_leaves",
    "roots", "unique_roots", "unique_covered_leaves", "sample_seed", "sample_id", "spr_seed",
    "load_count", "completed_waves", "completed_trials", "queries", "publications", "merger_occurrences",
    "exhausted", "accepted", "ties", "worse", "final_nodes", "final_edges")


def same_sources(left, right):
    return left.keys() == right.keys() and all(all(left[name][key] == right[name][key]
        for key in ("commit", "source_sha256")) for name in left)


def validate_native_measurements(packet):
    if packet["returncode"] or packet["timed_out"]:
        raise RuntimeError(f"child failed ({packet['returncode']}): {packet['command']}: {packet['stderr']}")
    for key in ("process_wall_seconds", "peak_rss_kib", "user_seconds", "system_seconds"):
        value = float(packet["native_measurements"].get(key, "nan"))
        if not math.isfinite(value) or value < 0:
            raise ValueError(f"missing/invalid native wait4 observation: {key}")


def fixed_recipe():
    return {"waves": 2, "trials_per_wave": 4, "roots": 4, "groups": 1, "publication_stride": 1,
        "valid_trials": 32, "queries": 40, "publications": 8, "merger_occurrences": 9,
        "sample_seed": 1979, "sample_id": 12, "spr_seed": 2718, "attempts": 1000,
        "max_search_nodes": 4096, "max_search_leaves": 2048,
        "root_selection": "first-four-distinct-runtime-clades-32..2048-leaves-at-most4096-nodes",
        "preparation_children": 2, "paired_children": 6, "warmup_children": 0,
        # CDRA reserves a large VA domain per graph owner. Paired controls hold
        # two sessions plus source/sample/results; this cap is NOT RSS/admission.
        "timeout_seconds": 1200, "address_space_bytes": 256 << 30}


def command_for(executable, source, config, recipe, roots=None, prefix=None):
    command = [str(executable), "--input", str(source), "--storage", config["storage"], "--workers", str(config["workers"]),
        "--sample-seed", str(recipe["sample_seed"]), "--sample-id", str(recipe["sample_id"]), "--spr-seed", str(recipe["spr_seed"])]
    if roots is None:
        command.append("--prepare-roots")
    else:
        command += ["--roots", ",".join(map(str, roots)), "--export-prefix", str(prefix)]
    return command


def required_integer(values, key, expected=None):
    if key not in values or not values[key].isdigit():
        raise ValueError(f"missing/non-integer native observation {key}")
    result = int(values[key])
    if expected is not None and result != expected:
        raise ValueError(f"native {key}={result}, expected {expected}")
    return result


def required_seconds(values, key):
    result = float(values.get(key + "_seconds", "nan"))
    if not math.isfinite(result) or result < 0:
        raise ValueError(f"missing/invalid phase wall: {key}")
    return result


def preparation(values, recipe):
    if values.get("schema") != "ogi-phylo-larch3-science-v1" or values.get("mode") != "prepare" or values.get("preparation") != "pass":
        raise ValueError("root preparation did not establish its native contract")
    if values.get("root_selection") != recipe["root_selection"]:
        raise ValueError("root selection rule changed")
    roots = [int(value) for value in values["roots"].split(",")]
    if len(roots) != 4 or len(set(roots)) != 4 or any(root <= 0 for root in roots):
        raise ValueError("large-input preparation needs four explicit distinct non-UA runtime roots")
    required_integer(values, "load_count", 1)
    required_integer(values, "unique_roots", 4)
    for key in ("sample_seed", "sample_id", "spr_seed"):
        required_integer(values, key, recipe[key])
    geometry = []
    for i, root in enumerate(roots):
        fields = {name: required_integer(values, f"root_{i}_{name}") for name in ("nodes", "leaves", "preorder_begin", "preorder_end")}
        if not 32 <= fields["leaves"] <= 2048 or not fields["leaves"] + 1 <= fields["nodes"] <= 4096 or fields["preorder_end"] <= fields["preorder_begin"]:
            raise ValueError("prepared local root violates frozen bounds")
        geometry.append({"root": root, **fields})
    return {"roots": roots, "geometry": geometry,
        **{key: required_integer(values, key) for key in ("source_nodes", "source_edges", "source_leaves", "sampled_nodes", "sampled_edges", "sampled_leaves", "unique_covered_leaves")}}


def check_observation(packet, configuration, binding, recipe):
    validate_native_measurements(packet)
    values = packet["metrics"]
    if values.get("schema") != "ogi-phylo-larch3-science-v1" or values.get("mode") != "paired-direct":
        raise ValueError("wrong/missing resident-science observation schema")
    if values.get("storage") != configuration["storage"]:
        raise ValueError("wrong storage backing")
    required_integer(values, "workers", configuration["workers"])
    for key in EXACT:
        if values.get(key) != "pass":
            raise ValueError(f"native exact proof absent: {key}")
    for key, expected in {"load_count": 1, "completed_waves": 2, "completed_trials": 32, "queries": 40,
            "publications": 8, "merger_occurrences": 9, "exhausted": 0, "unique_roots": 4}.items():
        required_integer(values, key, expected)
    if required_integer(values, "accepted") + required_integer(values, "ties") + required_integer(values, "worse") != 32:
        raise ValueError("decisions do not account for all valid trials")
    for key in ("sample_seed", "sample_id", "spr_seed"):
        required_integer(values, key, recipe[key])
    if values.get("roots") != ",".join(map(str, binding["roots"])):
        raise ValueError("actual sampled-runtime roots differ from preparation")
    for key in ("source_nodes", "source_edges", "source_leaves", "sampled_nodes", "sampled_edges", "sampled_leaves", "unique_covered_leaves"):
        required_integer(values, key, binding[key])
    for i, geometry in enumerate(binding["geometry"]):
        for name in ("nodes", "leaves", "preorder_begin", "preorder_end"):
            required_integer(values, f"root_{i}_{name}", geometry[name])
    for key in ("workspace_owned_live_bytes", "workspace_reserved_bytes", "main_budget_peak_bytes", "session_owned_peak_upper_bound_bytes",
            "direct_sample_owned_bytes", "direct_controller_owned_bytes", "direct_output_owned_bytes", "proof_owned_peak_bytes"):
        required_integer(values, key)
    if int(values["workspace_owned_live_bytes"]) > int(values["workspace_reserved_bytes"]):
        raise ValueError("actual workspace ownership exceeds reserved envelope")
    phase_keys = ("resident_load", "resident_sample", "resident_begin", "resident_wave_0", "resident_wave_1", "resident_inspect", "resident_finish")
    phases = sum(required_seconds(values, key) for key in phase_keys)
    pipeline = required_seconds(values, "resident_pipeline")
    whole = required_seconds(values, "paired_total")
    for key in ("direct_sample", "direct_begin", "direct_waves", "direct_finish", "verification_export", "cleanup"):
        required_seconds(values, key)
    if abs(phases - pipeline) > 1e-7 or pipeline > whole + 1e-7 or whole > float(packet["native_measurements"]["process_wall_seconds"]) + 1e-6:
        raise ValueError("resident/product and paired-child phase accounting is inconsistent")
    return {key: values[key] for key in SCIENCE}


def audit_transcripts(rows, jobs):
    """Check recorded transitions, not independent RNG/SPR/Fitch mathematics.

    A first wave has no previous retained score: prior_score/prior_ua are zero
    initialization sentinels. Its initial DP query establishes the incumbent,
    potentially below the original stored ancestral assignment's score.
    """
    if len(rows) != 32 or {(int(row["wave"]), int(row["id"]), int(row["trial"])) for row in rows} != {
            (wave, logical, trial) for wave in range(2) for logical in range(12, 16) for trial in range(4)}:
        raise ValueError("exact trial transcript has missing/duplicate logical rows")
    for row in rows:
        if any(not value.isdigit() for value in row.values()) or int(row["attempts"]) < 1 or int(row["accepted"]) not in (0, 1):
            raise ValueError("invalid normalized trial record")
        if bool(int(row["accepted"])) != (int(row["candidate"]) < int(row["incumbent"])):
            raise ValueError("trial acceptance is not a strict score improvement")
    trials = {(int(row["wave"]), int(row["id"]), int(row["trial"])): row for row in rows}
    if len(jobs) != 8 or {(int(row["wave"]), int(row["id"])) for row in jobs} != {(wave, logical) for wave in range(2) for logical in range(12, 16)}:
        raise ValueError("exact job journal is incomplete")
    by_job = {(int(row["wave"]), int(row["id"])): row for row in jobs}
    for row in jobs:
        wave, logical = int(row["wave"]), int(row["id"])
        for key, expected in (("trials", 4), ("queries", 5), ("exhausted", 0), ("publication_requested", 1), ("publication_phase", 2), ("committed", 1)):
            if int(row[key]) != expected:
                raise ValueError(f"job {key} differs from completed fixed recipe")
        if any(not value.isdigit() for value in row.values()):
            raise ValueError("invalid normalized job record")
        state, score, ua = row["initial_rng"], row["initial_score"], row["initial_ua"]
        if not wave and int(score) > int(row["original_score"]):
            raise ValueError("initial DP minimum exceeds the stored original score")
        if wave:
            previous = by_job[wave - 1, logical]
            if (state != previous["final_rng"] or score != previous["final_score"] or ua != previous["final_ua"]
                    or score != row["prior_score"] or ua != row["prior_ua"]):
                raise ValueError("retained RNG/score/UA continuation changed across waves")
        for trial in range(4):
            observation = trials[wave, logical, trial]
            if observation["state_before"] != state or observation["incumbent"] != score or observation["incumbent_ua"] != ua:
                raise ValueError("continued trial RNG/score/UA chain is broken")
            state = observation["state_after"]
            if int(observation["accepted"]):
                score = observation["candidate"]
                ua = observation["candidate_ua"]
        if state != row["final_rng"] or score != row["final_score"] or ua != row["final_ua"]:
            raise ValueError("trial chain does not reach job final RNG/score/UA")


def audit_artifacts(prefix):
    artifacts = {suffix: identity(Path(str(prefix) + "." + suffix)) for suffix in ARTIFACTS}
    for left, right in (("sample.pb", "direct-sample.pb"), ("final.pb", "direct-final.pb")):
        if not files_equal(Path(artifacts[left]["path"]), Path(artifacts[right]["path"])):
            raise ValueError("actual resident/direct native output bytes differ")
    with Path(artifacts["trials.tsv"]["path"]).open(newline="") as stream:
        rows = list(csv.DictReader(stream, delimiter="\t"))
    with Path(artifacts["jobs.tsv"]["path"]).open(newline="") as stream:
        jobs = list(csv.DictReader(stream, delimiter="\t"))
    audit_transcripts(rows, jobs)
    return artifacts


def archived(path):
    path = path.resolve()
    if not path.is_relative_to(ARCHIVE.resolve()):
        raise ValueError(f"bulk output must be inside non-Git archive {ARCHIVE}")
    return path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("workload", "runner", "real10k", "full20b", "output", "evidence-directory"):
        parser.add_argument("--" + name, required=True, type=Path)
    parser.add_argument("--phase", required=True, choices=("prepare", "measure"))
    parser.add_argument("--source", type=Path, default=Path(__file__).resolve().parents[1])
    parser.add_argument("--libogi-source", type=Path, default=Path("/home/ogi-agent/github/libogi"))
    parser.add_argument("--ckit-source", type=Path, default=Path("/home/ogi-agent/github/ckit"))
    args = parser.parse_args()
    manifest = raw = None
    owned = False
    recipe = fixed_recipe()
    try:
        output, evidence = archived(args.output), archived(args.evidence_directory)
        manifest_path, raw_path, failure_path = (Path(str(output) + suffix) for suffix in (".manifest.json", ".runs.jsonl.gz", ".failure.json"))
        programs = {"workload": args.workload.resolve(), "runner": args.runner.resolve()}
        sources = {"ogi_phylo": args.source.resolve(), "libogi": args.libogi_source.resolve(), "ckit": args.ckit_source.resolve()}
        inputs = {"real10k": args.real10k.resolve(), "full20b": args.full20b.resolve()}

        def identities():
            return ({key: identity(path) | {"build": build_identity(path)} for key, path in programs.items()},
                {key: source_identity(path) for key, path in sources.items()},
                {key: identity(path) for key, path in inputs.items()})

        executable_binding, source_binding, input_binding = identities()
        if args.phase == "prepare":
            if any(path.exists() for path in (output, evidence, manifest_path, raw_path, failure_path)):
                raise ValueError("epoch already exists; retain original attempts and choose fresh paths")
            output.parent.mkdir(parents=True, exist_ok=True)
            evidence.mkdir(parents=True)
            manifest = {"schema": SCHEMA, "status": "preparing", "started_utc": datetime.now(timezone.utc).isoformat(),
                "recipe": recipe, "configurations": CONFIGURATIONS, "executables": executable_binding,
                "sources": source_binding, "inputs": input_binding, "datasets": {}, "observations": [], "raw_records": 0,
                "platform": platform.platform(), "cpu_affinity": sorted(os.sched_getaffinity(0)),
                "comparison_policy": "exact resident adapter versus separately owned direct sample/session/output at each boundary; actual normalized trial, sample, every publication and final bytes across configurations",
                "measurement_policy": "six paired development observations, no warmups/repeats; native RSS/wall includes direct controls and exact proof/export; resident_pipeline is command-phase attribution inside an interleaved paired child (frontend/dispatch/replay checks, null output), excludes rendering/destruction and is not isolated product end-to-end latency or RSS",
                "proof_scope": "tiny independent sampler/Sankoff controls in native acceptance tests; large data adapter equivalence is not independent biological-kernel verification",
                "not_claimed": "full20B source TREE supplies DAG choice diversity; product RSS from paired child; statistical speedup, biological improvement, allocator winner or production qualification"}
            with manifest_path.open("x") as stream:
                stream.write(json.dumps(manifest, indent=2, sort_keys=True) + "\n")
            owned = True
            raw = gzip.open(raw_path, "xt", encoding="utf-8")
        else:
            manifest = json.loads(manifest_path.read_text())
            if manifest.get("schema") != SCHEMA or manifest.get("status") != "prepared" or manifest.get("recipe") != recipe or manifest.get("configurations") != CONFIGURATIONS:
                raise ValueError("complete matching separate preparation required")
            if output.exists() or failure_path.exists() or identity(raw_path) != manifest["raw_preparation_identity"]:
                raise ValueError("completed/failed/modified epoch cannot restart")
            if manifest["executables"] != executable_binding or not same_sources(manifest["sources"], source_binding) or manifest["inputs"] != input_binding:
                raise ValueError("frozen source/build/actual input identity changed")
            owned = True
            raw = gzip.open(raw_path, "at", encoding="utf-8")

        def save_manifest():
            manifest_path.write_text(json.dumps(manifest, indent=2, sort_keys=True) + "\n")

        def recheck():
            current_programs, current_sources, current_inputs = identities()
            if current_programs != executable_binding or not same_sources(current_sources, source_binding) or current_inputs != input_binding:
                raise ValueError("frozen source/build/input identity changed during acquisition")

        def invoke(command, phase, config):
            packet = run_command(command, programs["runner"], recipe["timeout_seconds"], recipe["address_space_bytes"])
            manifest["raw_records"] += 1
            raw.write(json.dumps({"raw_sequence": manifest["raw_records"], "phase": phase, "configuration": config, **packet}, sort_keys=True) + "\n")
            raw.flush()
            save_manifest()
            validate_native_measurements(packet)
            return packet

        if args.phase == "prepare":
            for dataset, source in inputs.items():
                config = {"dataset": dataset, "storage": "chain", "workers": 4}
                packet = invoke(command_for(programs["workload"], source, config, recipe), "root-preparation", config)
                manifest["datasets"][dataset] = preparation(packet["metrics"], recipe)
                save_manifest()
                print(f"prepared {dataset} roots={manifest['datasets'][dataset]['roots']}", flush=True)
            recheck()
            raw.close(); raw = None
            manifest.update(status="prepared", prepared_utc=datetime.now(timezone.utc).isoformat(), raw_preparation_identity=identity(raw_path))
            save_manifest()
            print(f"prepared recipe: {manifest_path}")
            return 0

        manifest["status"] = "measuring"; save_manifest()
        references = {}
        for config in CONFIGURATIONS:
            dataset = config["dataset"]; binding = manifest["datasets"][dataset]
            prefix = evidence / f"{dataset}-{config['storage']}-workers-{config['workers']}"
            packet = invoke(command_for(programs["workload"], inputs[dataset], config, recipe, binding["roots"], prefix), "paired-measurement", config)
            science = check_observation(packet, config, binding, recipe)
            artifacts = audit_artifacts(prefix)
            if dataset in references:
                reference_science, reference_artifacts = references[dataset]
                if science != reference_science:
                    raise ValueError("normalized scientific observations differ across backing/workers")
                for suffix in ARTIFACTS:
                    if not files_equal(Path(artifacts[suffix]["path"]), Path(reference_artifacts[suffix]["path"])):
                        raise ValueError(f"actual normalized science/output bytes differ across backing/workers: {suffix}")
            else:
                references[dataset] = (science, artifacts)
            manifest["observations"].append({"configuration": config, "raw_sequence": manifest["raw_records"], "science": science, "artifacts": artifacts})
            save_manifest()
            print(f"verified {dataset}-{config['storage']}-workers-{config['workers']} resident={packet['metrics']['resident_pipeline_seconds']}s paired={packet['native_measurements']['process_wall_seconds']}s", flush=True)
            recheck()
        raw.close(); raw = None
        manifest.update(status="complete", completed_utc=datetime.now(timezone.utc).isoformat(), raw_identity=identity(raw_path))
        # TSV is compact: one row per child, no replicated per-trial telemetry.
        with gzip.open(raw_path, "rt", encoding="utf-8") as stream:
            rows = [json.loads(line) for line in stream if line.strip()]
        measured = [row for row in rows if row["phase"] == "paired-measurement"]
        keys = ["dataset", "storage", "workers", "resident_pipeline_seconds", "resident_load_seconds", "resident_sample_seconds", "resident_begin_seconds", "resident_wave_0_seconds", "resident_wave_1_seconds", "resident_finish_seconds", "verification_export_seconds", "paired_total_seconds", "process_wall_seconds", "peak_rss_kib", "workspace_owned_live_bytes", "workspace_reserved_bytes", "session_owned_peak_upper_bound_bytes", "session_tracked_copy_bytes", "unique_covered_leaves", "sampled_leaves"]
        with output.open("x", newline="") as stream:
            writer = csv.DictWriter(stream, fieldnames=keys, delimiter="\t"); writer.writeheader()
            for row in measured:
                combined = row["configuration"] | row["metrics"] | row["native_measurements"]
                writer.writerow({key: combined[key] for key in keys})
        manifest["output_identity"] = identity(output); save_manifest()
        print(f"complete: {output}")
        return 0
    except Exception as failure:
        if raw is not None:
            raw.close()
        if owned and manifest is not None:
            manifest.update(status="failed", failure=str(failure), failed_utc=datetime.now(timezone.utc).isoformat())
            manifest_path.write_text(json.dumps(manifest, indent=2, sort_keys=True) + "\n")
            failure_path.write_text(json.dumps({"error": str(failure), "traceback": traceback.format_exc()}, indent=2) + "\n")
        print(f"Campaign34 failed: {failure}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
