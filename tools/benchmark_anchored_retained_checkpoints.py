#!/usr/bin/env python3
"""Campaign33 finite checkpoint proofs and matched full20B observations.

Prepare all 24 tiny/real10k/full20B proof children before any measurements.
Both cadences execute exactly512 trials/576 queries; only publications differ.
The four tiny ordinary-merge/dump controls are independent of anchored merging.
Eight export-free warmups and sixteen measured children follow preparation.
Every attempted native child, including failures, is retained before validation.
"""
import argparse
import csv
from datetime import datetime, timezone
import gzip
import json
import os
from pathlib import Path
import platform
import sys
import traceback

import benchmark_anchored_retained_groups as groups
from anchored_retained_groups_evidence import AssignmentCache, publications, publication_requested, root_geometry, trajectory_ids
from anchor_evidence import full_variant, parse_tree
from benchmark_loaders import build_identity, source_identity
from benchmark_sampling_session import digest_signature
from benchmark_scored_spr import same_sources, validate_native_measurements
from benchmark_spr import files_equal, identity, run_command
from compare_loaders import Graph, compare

SCHEMA = "ogi-phylo-anchored-retained-checkpoints-measurement-v1"
P = groups.P
CONFIGURATIONS = [{**config, "publication_stride": stride} for stride in (1, 4) for config in groups.CONFIGURATIONS]


def fixed_recipe():
    return {**groups.fixed_recipe(), "publication_strides": [1, 4],
        "proof_children": 24, "tiny_control_children": 4, "warmup_children": 8, "measured_children": 16,
        "total_native_children": 52, "proof_artifacts": 3144, "tiny_full_variants": 80,
        "valid_trials_per_child": 512, "queries_per_child": 576,
        "publications_by_stride": {"1": 64, "4": 16}, "occurrences_by_stride": {"1": 65, "4": 17}}


def immediate_binding(path):
    """Only complete C32's actual source TREE bytes; never reacquire history."""
    prior = json.loads(Path(path).read_text())
    if prior.get("schema") != groups.SCHEMA or prior.get("status") != "complete":
        raise ValueError("complete immediate Campaign32 manifest required")
    result = {"proof_manifest": identity(Path(path)), "datasets": {}}
    for label, roots in groups.ROOTS.items():
        old = prior["input_binding"]["datasets"][label]
        actual = identity(Path(old["source"]["path"]))
        if actual != old["source"] or old["roots"] != roots:
            raise ValueError("actual immediate source TREE bytes or frozen roots changed")
        clades = groups.source_clades(Path(actual["path"]), roots,
            groups.fixed_recipe()["source_max_nodes"], groups.fixed_recipe()["max_nodes"])
        geometry = root_geometry(clades, roots, groups.fixed_recipe())
        if label != "tiny" and (geometry["unique_roots"] != 16 or not geometry["nested_root_index_pairs"]):
            raise ValueError("real source lacks sixteen distinct roots and explicit nesting")
        result["datasets"][label] = {"source": actual, "roots": roots, "root_geometry": geometry,
            **{key: old[key] for key in ("nodes", "edges", "leaves")}}
    return result


def final_artifacts(artifacts, recipe):
    """Actual final choices, not a digest-only or aggregate-score surrogate."""
    return {(item["kind"], item.get("logical_id")): Path(item["path"]) for item in artifacts
        if item["kind"] in ("working", "assigned") and item.get("wave") ==
            ((item["logical_id"] - recipe["start"]) // recipe["width"] + 1) * recipe["waves"] - 1}


def require_same_files(actual, expected, message):
    if actual.keys() != expected.keys() or any(not files_equal(path, expected[key]) for key, path in actual.items()):
        raise ValueError(message)


def tiny_variants(prefix, source_path, config, recipe, roots, directory):
    source = parse_tree(source_path); paths = []
    for index, logical in enumerate(trajectory_ids(recipe)):
        boundary = groups.boundary_rows(Path(f"{prefix}.{logical}.boundary.tsv"))
        for local in range(recipe["waves"]):
            if not publication_requested({**recipe, "publication_stride": config["publication_stride"]}, local):
                continue
            wave = index // recipe["width"] * recipe["waves"] + local
            assigned = parse_tree(Path(f"{prefix}.wave-{wave}.{logical}.fitch.pb"), boundary)
            path = directory / f"stride-{config['publication_stride']}-wave-{wave}-id-{logical}.pb"
            full_variant(source, roots[index], assigned, path)
            paths.append(path)
    return paths


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("workload", "input-proof-manifest", "output", "evidence-directory"):
        parser.add_argument("--" + name, type=Path, required=True)
    parser.add_argument("--ogi", type=Path)
    parser.add_argument("--runner", type=Path)
    parser.add_argument("--source", type=Path, default=Path(__file__).resolve().parents[1])
    parser.add_argument("--libogi-source", type=Path, default=Path("/home/ogi-agent/github/libogi"))
    parser.add_argument("--phase", choices=("prepare", "measure"), required=True)
    args = parser.parse_args(); recipe = fixed_recipe()
    output, evidence, prior = args.output.resolve(), args.evidence_directory.resolve(), args.input_proof_manifest.resolve()
    manifest_path, raw_path, failure_path = (Path(str(output) + suffix) for suffix in (".manifest.json", ".runs.jsonl.gz", ".failure.json"))
    programs = {"workload": args.workload.resolve(),
        "runner": args.runner.resolve() if args.runner else args.workload.resolve().parent / "ogi_phylo_measure",
        "ogi": args.ogi.resolve() if args.ogi else args.workload.resolve().parent / "ogi-phylo"}
    directories = {"ogi_phylo": args.source.resolve(), "libogi": args.libogi_source.resolve()}
    manifest = raw = None; sequence = 0; owned = False

    def save():
        manifest_path.write_text(json.dumps(manifest, indent=2, sort_keys=True) + "\n")

    def invoke(command, phase, config=None, workload=True, **extra):
        nonlocal sequence
        packet = run_command(command, programs["runner"], recipe["timeout_seconds"], recipe["address_space_bytes"])
        sequence += 1
        raw.write(json.dumps({"raw_sequence": sequence, "phase": phase, "configuration": config,
            "execution_limits": {key: recipe[key] for key in ("timeout_seconds", "address_space_bytes")},
            **extra, **packet}, sort_keys=True) + "\n"); raw.flush()
        validate_native_measurements(packet)
        if workload:
            groups.retained.scalar_stream(packet)
            if float(packet["metrics"][P + "total_seconds"]) > float(packet["native_measurements"]["process_wall_seconds"]) + 1e-6:
                raise ValueError("complete native wall exceeds measured child wall")
        return packet, sequence

    def identities():
        return ({name: identity(path) | {"build": build_identity(path)} for name, path in programs.items()},
            {name: source_identity(path) for name, path in directories.items()}, immediate_binding(prior))

    try:
        groups.configure_oracles(args.source)
        if args.phase == "prepare":
            if any(path.exists() for path in (output, manifest_path, raw_path, failure_path, evidence)):
                raise ValueError("exclusive epoch exists; retain it and choose new paths")
            output.parent.mkdir(parents=True, exist_ok=True); evidence.mkdir(parents=True)
            manifest = {"schema": SCHEMA, "status": "initializing", "started_utc": datetime.now(timezone.utc).isoformat(),
                "recipe": recipe, "configurations": CONFIGURATIONS, "platform": platform.platform(),
                "python": sys.version, "cpu_affinity": sorted(os.sched_getaffinity(0)),
                "prevalidation": [], "tiny_ordinary_controls": [],
                "comparison_policy": "same16 frozen trajectories, four continued8-trial waves, four live owners; exact search/RNG/final choices across cadences, workers and backings; cadence-specific merged results",
                "proof_policy": "all24 actual-byte proofs before timing; independent continued RNG/inventory/tombstone replay; tiny576 Sankoff queries each; every actual assigned publication independently checked; actual final choices compared across cadence; tiny each-policy full-source ordinary merge and exact graph comparison",
                "timing_policy": "no exports; source load, atlas/merger/runtime, search, requested assignments and serial publication, final snapshot/validation/consumer and destruction included; no64-trial budget experiment",
                "order": "tiny/real10k/full20b, stride1/4 x chain/CDRA x P1/P4 proofs; four tiny dump controls; eight full20b warmups; two measured rounds, second reversed",
                "failure_policy": "retain each original terminal packet before validation in lossless gzip JSONL; retain failures/outliers, no restart/redraw/timing-win gate",
                "not_claimed": "cross-cadence merged graph equivalence; full20B independent canonical-union/per-node-multiplicity proof; biological improvement; production qualification; allocator winner"}
            with manifest_path.open("x") as stream:
                stream.write(json.dumps(manifest, indent=2, sort_keys=True) + "\n")
            owned = True; raw = gzip.open(raw_path, "xt", encoding="utf-8")
        else:
            manifest = json.loads(manifest_path.read_text())
            if manifest.get("schema") != SCHEMA or manifest.get("status") != "prepared" or manifest.get("recipe") != recipe or manifest.get("configurations") != CONFIGURATIONS:
                raise ValueError("complete matching separate preparation required")
            if output.exists() or failure_path.exists() or identity(raw_path) != manifest["raw_preparation_identity"]:
                raise ValueError("completed/failed/modified epoch cannot restart")
            sequence = manifest["raw_records"]; owned = True; raw = gzip.open(raw_path, "at", encoding="utf-8")
        executable_binding, source_binding, inputs = identities()

        def recheck():
            current_programs, current_sources, current_inputs = identities()
            if current_programs != executable_binding or not same_sources(current_sources, source_binding) or current_inputs != inputs:
                raise ValueError("frozen program/source/actual TREE input changed")
            for proof in [*manifest["prevalidation"], *manifest["tiny_ordinary_controls"]]:
                for artifact in proof["artifacts"]:
                    if identity(Path(artifact["path"])) != {key: artifact[key] for key in ("path", "bytes", "sha256")}:
                        raise ValueError("prepared actual proof artifact changed")

        if args.phase == "prepare":
            groups.ASSIGNMENTS = AssignmentCache()
            manifest.update(status="prevalidating", executables=executable_binding, sources=source_binding, input_binding=inputs); save()
            tiny_canonical = {}
            for label, binding in inputs["datasets"].items():
                clades = groups.source_clades(Path(binding["source"]["path"]), binding["roots"], recipe["source_max_nodes"], recipe["max_nodes"])
                science = final = None; common_by_stride = {}; artifacts_by_stride = {}
                for config in CONFIGURATIONS:
                    stride = config["publication_stride"]
                    prefix = evidence / f"{label}-stride-{stride}-{config['storage']}-workers-{config['workers']}"
                    packet, raw_id = invoke(groups.command_for(programs["workload"], Path(binding["source"]["path"]), config, recipe, binding["roots"], prefix), "prevalidation", config, dataset=label)
                    common, stable = groups.check_observation(packet, config, recipe, binding)
                    if science is not None and common["trajectories"] != science:
                        raise ValueError("search/RNG/final trajectory choices differ across cadence/workers/backings")
                    science = common["trajectories"]
                    if stride in common_by_stride and common != common_by_stride[stride]:
                        raise ValueError("cadence-specific merged consumer differs across workers/backings")
                    common_by_stride[stride] = common
                    artifacts, checks = groups.audit_artifacts(prefix, config, recipe, packet["metrics"], binding, clades, label == "tiny")
                    actual = {(item["kind"], item.get("logical_id"), item.get("wave")): Path(item["path"]) for item in artifacts}
                    if stride in artifacts_by_stride:
                        require_same_files(actual, artifacts_by_stride[stride], "same-cadence actual proof bytes differ")
                    artifacts_by_stride[stride] = actual
                    current_final = final_artifacts(artifacts, recipe)
                    if final is not None:
                        require_same_files(current_final, final, "actual final working/assigned choices differ across cadence")
                    final = current_final
                    manifest["prevalidation"].append({"dataset": label, "configuration": config, "raw_sequence": raw_id,
                        "common_signature": common, "work_signature": stable,
                        "common_signature_sha256": digest_signature(common), "work_signature_sha256": digest_signature(stable),
                        "artifacts": artifacts, "actual_output_checks": checks})
                    if label == "tiny" and config["storage"] == "chain" and config["workers"] == 1:
                        tiny_canonical[stride] = (prefix, config)
                    manifest["assignment_proof_cache"] = groups.ASSIGNMENTS.statistics(); save()
                    print("prevalidated " + prefix.name, file=sys.stderr, flush=True)
            variants_directory = evidence / "tiny-full-variants"; variants_directory.mkdir()
            tiny = inputs["datasets"]["tiny"]
            for stride, (prefix, config) in tiny_canonical.items():
                variants = tiny_variants(prefix, Path(tiny["source"]["path"]), config, recipe, tiny["roots"], variants_directory)
                ordinary, ordinary_id = invoke([str(programs["ogi"]), "--format", "native", "--merge", "--dump",
                    tiny["source"]["path"], *map(str, variants)], "tiny_ordinary_merge", config, workload=False, dataset="tiny")
                actual, actual_id = invoke([str(programs["ogi"]), "--format", "native", "--dump", str(prefix) + ".merged.pb"],
                    "tiny_anchored_dump", config, workload=False, dataset="tiny")
                compare(Graph(actual["stdout"]), Graph(ordinary["stdout"]))
                manifest["tiny_ordinary_controls"].append({"publication_stride": stride,
                    "ordinary_raw_sequence": ordinary_id, "actual_raw_sequence": actual_id,
                    "occurrences": 1 + len(variants), "status": "exact_ordinary_full_variant_graph",
                    "artifacts": [identity(path) for path in variants]}); save()
            recheck()
            if sequence != 28 or sum(len(item["artifacts"]) for item in manifest["prevalidation"]) != recipe["proof_artifacts"] or sum(len(item["artifacts"]) for item in manifest["tiny_ordinary_controls"]) != recipe["tiny_full_variants"]:
                raise ValueError("frozen proof/control child/artifact coverage differs")
            raw.close(); raw = None
            manifest.update(status="prepared", prepared_utc=datetime.now(timezone.utc).isoformat(), raw_records=sequence,
                raw_preparation_identity=identity(raw_path), proof_artifacts=recipe["proof_artifacts"], generated_input_artifacts=recipe["tiny_full_variants"])
            save(); return 0
        if manifest["executables"] != executable_binding or not same_sources(manifest["sources"], source_binding) or manifest["input_binding"] != inputs or sequence != 28 or len(manifest["prevalidation"]) != 24 or len(manifest["tiny_ordinary_controls"]) != 2:
            raise ValueError("measurement preparation/program/source/input changed")
        recheck(); manifest.update(status="measuring", measuring_utc=datetime.now(timezone.utc).isoformat()); save()
        binding = inputs["datasets"]["full20b"]

        def observe(config, phase, **order):
            packet, raw_id = invoke(groups.command_for(programs["workload"], Path(binding["source"]["path"]), config, recipe, binding["roots"]), phase, config, dataset="full20b", **order)
            common, stable = groups.check_observation(packet, config, recipe, binding)
            proof = next(item for item in manifest["prevalidation"] if item["dataset"] == "full20b" and item["configuration"] == config)
            if common != proof["common_signature"] or stable != proof["work_signature"]:
                raise ValueError("timed exact science/work differs from prepared same-cadence proof")
            return {**config, "raw_sequence": raw_id, **groups.observation(packet)}

        for config in CONFIGURATIONS:
            observe(config, "warmup", warmup=1)
        measured = []
        for repetition in range(1, recipe["rounds"] + 1):
            for order, config in enumerate(CONFIGURATIONS if repetition % 2 else list(reversed(CONFIGURATIONS)), 1):
                row = observe(config, "measured", round=repetition, order=order)
                measured.append({"round": repetition, "order": order, "input_sha256": binding["source"]["sha256"],
                    "executable_sha256": executable_binding["workload"]["sha256"], **row})
                print(f"round {repetition}: {config}: whole {row['total_seconds']:.6f}s", file=sys.stderr, flush=True)
        recheck()
        leading = ["round", "order", "publication_stride", "storage", "workers", "total_seconds", "process_wall_seconds", "peak_rss_kib"]
        columns = leading + sorted(set().union(*(row.keys() for row in measured)) - set(leading))
        with output.open("x", newline="") as stream:
            writer = csv.DictWriter(stream, columns, delimiter="\t", lineterminator="\n"); writer.writeheader(); writer.writerows(measured)
        if sequence != recipe["total_native_children"]:
            raise ValueError("frozen complete child coverage differs")
        raw.close(); raw = None
        manifest.update(status="complete", finished_utc=datetime.now(timezone.utc).isoformat(), measured_rows=16,
            warmup_rows=8, raw_records=sequence, timed_artifacts=0, total_new_artifacts=3224,
            raw_final_identity=identity(raw_path), output_identity=identity(output)); save(); return 0
    except Exception as failure:
        if raw:
            raw.close(); raw = None
        if owned:
            manifest.update(status="failed", error=str(failure), error_type=type(failure).__name__,
                traceback=traceback.format_exc(), failed_utc=datetime.now(timezone.utc).isoformat(), raw_records=sequence)
            if raw_path.exists():
                manifest["raw_failure_identity"] = identity(raw_path)
            save()
            with failure_path.open("x") as stream:
                stream.write(json.dumps(manifest, indent=2, sort_keys=True) + "\n")
        print(str(failure), file=sys.stderr); return 1
    finally:
        if raw:
            raw.close()


if __name__ == "__main__":
    raise SystemExit(main())
