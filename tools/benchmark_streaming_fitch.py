#!/usr/bin/env python3
"""Campaign29: bounded point versus streaming leaf projection, unchanged full DP.

Twelve sparse-byte proofs precede twelve no-export timing children. Reuse the
Campaign28 independent topology/RNG/Sankoff/publication proofs, not its historical
acquisition or snapshot score path. Every scored trial is still full-tree DP.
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

import benchmark_retained_spr as retained
from benchmark_loaders import build_identity, source_identity
from benchmark_sampling_session import digest_signature, require_ints
from benchmark_sampling_view import CONSUMER_FIELDS, SCIENCE_FIELDS
from benchmark_scored_spr import same_sources, validate_native_measurements
from benchmark_spr import files_equal, identity, run_command
from benchmark_working_fitch import parse_sparse_tree

SCHEMA = "ogi-phylo-streaming-fitch-measurement-v1"
TINY_CONFIGURATIONS = [dict(mode="direct", leaf_access=access, storage=pool, workers=workers)
                       for pool in ("chain", "cdra") for workers in (1, 4)
                       for access in ("point", "stream")]
CONFIGURATIONS = [config for config in TINY_CONFIGURATIONS if config["workers"] == 4]
CURSOR_FIELDS = ("leaf_cursor_initializations", "leaf_cursor_advances", "leaf_cursor_entries",
                 "leaf_cursor_record_bytes", "leaf_cursor_capacity", "leaf_cursor_workspace_bytes")
GENOME_FIELDS = ("branch_visits", "leaf_visits", "shared_subtrees_skipped", "shared_entries_skipped")


def fixed_recipe():
    return retained.fixed_recipe()


def command_for(executable, source, config, recipe, prefix=None):
    command = retained.command_for(executable, source, config, recipe, prefix)
    return [*command[:-1], "--leaf-access", config["leaf_access"], command[-1]]


def immediate_binding(path):
    """Read just the immediate completed C28 manifest and actual source bytes."""
    prior = json.loads(path.read_text())
    if prior.get("schema") != retained.SCHEMA or prior.get("status") != "complete":
        raise ValueError("complete immediate C28 manifest required")
    result = {"proof_manifest": identity(path), "datasets": {}}
    for label in ("tiny", "real10k"):
        old = prior["input_binding"]["datasets"][label]
        actual = identity(Path(old["source"]["path"]))
        if actual != old["source"]:
            raise ValueError("actual immediate source bytes changed")
        allowed = {f"sample_{logical}_{suffix}" for logical in range(12, 16)
                   for suffix in (*SCIENCE_FIELDS, *("consumer_" + field for field in CONSUMER_FIELDS))}
        result["datasets"][label] = {"source": actual,
            "common_signature": {key: value for key, value in old.get("common_signature", {}).items() if key in allowed},
            **{key: old[key] for key in ("nodes", "edges", "leaves")}}
    return result


def query_prefixes(logical, recipe):
    yield f"sample_{logical}_initial_query_"
    for trial in range(1, recipe["trials"] + 1):
        yield f"sample_{logical}_trial_{trial}_query_"


def check_projection(values, prefix, config, expected=None):
    leaves, sites = (int(values[prefix + field]) for field in ("leaves", "active_sites"))
    stream = config["leaf_access"] == "stream" and sites != 0
    require_ints(values, {prefix + "leaf_point_lookups": 0 if stream else leaves * sites})
    if stream:
        entries = int(values[prefix + "leaf_cursor_entries"])
        record_bytes = int(values[prefix + "leaf_cursor_record_bytes"])
        if entries < 0 or record_bytes <= 0:
            raise ValueError("streamed leaf cursor has invalid entry count or record size")
        require_ints(values, {prefix + "leaf_cursor_initializations": leaves,
            prefix + "leaf_cursor_advances": entries + leaves,
            prefix + "leaf_cursor_capacity": leaves,
            prefix + "leaf_cursor_workspace_bytes": leaves * record_bytes,
            prefix + "leaf_projection_genome_leaf_visits": entries})
        if int(values[prefix + "leaf_cursor_workspace_bytes"]) > int(values[prefix + "workspace_bytes"]):
            raise ValueError("leaf cursor state exceeds complete query workspace")
        # Ordinary one-way leaf cursors do not perform pairwise shared-subtree
        # difference skips. Actual branch/leaf visits remain observed work.
        require_ints(values, {prefix + "leaf_projection_genome_" + field: 0
                             for field in ("shared_subtrees_skipped", "shared_entries_skipped")})
        if values["retained_spr_genomes"] == "copied":
            require_ints(values, {prefix + "leaf_projection_genome_branch_visits": 0})
    else:
        require_ints(values, {prefix + field: 0 for field in CURSOR_FIELDS})
    for field in GENOME_FIELDS:
        actual = int(values[prefix + "leaf_projection_genome_" + field])
        if actual < 0 or actual > int(values[prefix + "genome_" + field]):
            raise ValueError("leaf projection genome work exceeds complete query work")
        if sites == 0 and actual:
            raise ValueError("zero-site query performed hidden leaf projection work")
    projection, internal, dp = (float(values[prefix + field + "_seconds"])
                                for field in ("leaf_projection", "internal_dp", "direct_dp"))
    if projection + internal > dp + 3e-9:
        raise ValueError("leaf projection/internal DP phases exceed complete direct DP time")
    if expected is not None:
        require_ints(values, {prefix + "leaves": expected["leaves"],
                             prefix + "active_sites": expected["active_sites"]})
        require_ints(values, {prefix + "leaf_cursor_entries": expected["sparse_entries"] if stream else 0})
        if stream:
            # Each nonempty shared Patricia genome is a full binary tree:
            # E entry leaves require E-1 internal branches. Copied genomes
            # instead walk a flat entry range without visiting branches.
            branches = expected["sparse_entries"] - expected["nonempty_leaf_genomes"]
            require_ints(values, {prefix + "leaf_projection_genome_leaf_visits": expected["sparse_entries"],
                prefix + "leaf_projection_genome_branch_visits": branches if values["retained_spr_genomes"] == "shared" else 0})


def check_observation(record, config, recipe, binding):
    # The old harness checks the unchanged logical L*S cells, full one-pass
    # DP, retained trials, mandatory chosen assignment, merge, and all budgets.
    # It receives ORIGINAL stdout/metrics: no counters are normalized away.
    common, stable = retained.check_observation(record, config, recipe, binding)
    if record["metrics"]["retained_spr_leaf_access"] != config["leaf_access"]:
        raise ValueError("requested leaf projection was not executed")
    for logical in retained.logical_ids(recipe):
        prefixes = list(query_prefixes(logical, recipe))
        entries = None
        for prefix in prefixes:
            check_projection(record["metrics"], prefix, config)
            current = int(record["metrics"][prefix + "leaf_cursor_entries"])
            if entries is not None and current != entries:
                raise ValueError("topology-only trajectory changed leaf sparse-entry inventory")
            entries = current
    return common, stable


def independent_leaf_projection(path):
    """Derive sparse-leaf inventory/site union from actual native endpoints.

    No dense node by reference matrix and no library-reported count is trusted.
    Frozen leaf states and UA make this valid for every topology-only trial.
    """
    tree = parse_sparse_tree(path)
    leaves = [node for node in tree["nodes"] if not tree["outgoing"][node]]
    sites = set(tree["genomes"][tree["root"]])
    for leaf in leaves:
        sites.update(tree["genomes"][leaf])
    return {"leaves": len(leaves), "active_sites": len(sites),
            "sparse_entries": sum(len(tree["genomes"][leaf]) for leaf in leaves),
            "nonempty_leaf_genomes": sum(bool(tree["genomes"][leaf]) for leaf in leaves),
            "status": "actual_sparse_leaf_states_and_fixed_ua_site_union"}


def audit_artifacts(prefix, config, recipe, values, binding, tiny=False):
    artifacts, checks = retained.audit_artifacts(prefix, config, recipe, values, binding, tiny)
    for logical, checked in zip(retained.logical_ids(recipe), checks, strict=True):
        expected = independent_leaf_projection(Path(f"{prefix}.{logical}.initial.pb"))
        for query in query_prefixes(logical, recipe):
            check_projection(values, query, config, expected)
        checked["leaf_projection"] = expected
    return artifacts, checks


def observation(record):
    result = retained.observation(record)
    # These counters do not all end in a legacy summary suffix.
    for key, value in record["metrics"].items():
        if any(key.endswith("_" + field) for field in (*CURSOR_FIELDS, "leaf_point_lookups")) or "_genome_" in key:
            result[key] = int(value)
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
                {name: source_identity(path) for name, path in directories.items()}, immediate_binding(prior))

    try:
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
        else:
            manifest = json.loads(manifest_path.read_text())
            if (manifest.get("schema") != SCHEMA or manifest.get("status") != "prepared" or manifest.get("recipe") != recipe
                    or manifest.get("configurations") != CONFIGURATIONS or manifest.get("tiny_configurations") != TINY_CONFIGURATIONS):
                raise ValueError("complete matching separate preparation required")
            if output.exists() or failure_path.exists() or identity(raw_path) != manifest["raw_preparation_identity"]:
                raise ValueError("completed/failed/modified epoch cannot restart")
            sequence = manifest["raw_records"]; owned = True; raw = raw_path.open("a")
        executable_binding, source_binding, inputs = identities()
        sys.path.insert(0, str(args.source.resolve() / "tests"))

        def recheck():
            current_programs, current_sources, current_inputs = identities()
            if executable_binding != current_programs or not same_sources(source_binding, current_sources) or inputs != current_inputs:
                raise ValueError("frozen program/source/actual immediate input changed")
            for proof in manifest["prevalidation"]:
                for artifact in proof["artifacts"]:
                    if identity(Path(artifact["path"])) != {key: artifact[key] for key in ("path", "bytes", "sha256")}:
                        raise ValueError("prepared actual proof artifact changed")

        if args.phase == "prepare":
            manifest.update(status="prevalidating", executables=executable_binding, sources=source_binding, input_binding=inputs,
                comparison_policy="same retained four trajectories/eight valid trials; direct point or streaming leaf projection with unchanged full DP and mandatory chosen assignment/serial merge",
                proof_policy="C28 independent every-draw ordered topology/inventory/tombstone replay; tiny every-score Sankoff/exhaustive; actual sparse leaf+UA site union and exact cursor entries/EOF/state bytes; exact initial/chosen/assigned/merged bytes across all configurations",
                timing_policy="no exports; whole input/preparation/sampling/trajectory/chosen assignment/merge/final snapshot validation consumer plus separate projection/internal DP and trajectory wall; reporting/exports/final owner destruction excluded",
                failure_policy="append every terminal child before checking; retain failures/outliers; no restart/redraw",
                order="point/stream within backing; tiny P1/P4 and real P4 proofs; P4 timing second measured round reversed",
                cache_policy="ordinary warm filesystem cache on shared development host; no speed/host/allocator-win gate",
                not_claimed="incremental DP, P1 performance/scaling, real10k independent global optimum, full20B dense scoring, rolling controller, source evolution or production qualification")
            save()
            for label, binding in inputs["datasets"].items():
                canonical_common = canonical_artifacts = None
                for config in TINY_CONFIGURATIONS if label == "tiny" else CONFIGURATIONS:
                    prefix = evidence / f"{label}-{config['storage']}-workers-{config['workers']}-{config['leaf_access']}"
                    packet, raw_id = invoke(command_for(programs["workload"], Path(binding["source"]["path"]), config, recipe, prefix), "prevalidation", config, dataset=label)
                    common, stable = check_observation(packet, config, recipe, binding)
                    if canonical_common is not None and common != canonical_common:
                        raise ValueError("exact trials/scores/decisions/published science differ across leaf paths/backings/workers")
                    canonical_common = common
                    artifacts, checks = audit_artifacts(prefix, config, recipe, packet["metrics"], binding, label == "tiny")
                    actual = {(item["kind"], item.get("logical_id")): Path(item["path"]) for item in artifacts}
                    if canonical_artifacts is not None and any(not files_equal(path, canonical_artifacts[key]) for key, path in actual.items()):
                        raise ValueError("actual initial/chosen/assigned/merged native or complete trial bytes differ")
                    canonical_artifacts = actual
                    manifest["prevalidation"].append({"dataset": label, "configuration": config, "raw_sequence": raw_id,
                        "common_signature": common, "work_signature": stable,
                        "common_signature_sha256": digest_signature(common), "work_signature_sha256": digest_signature(stable),
                        "artifacts": artifacts, "actual_output_checks": checks})
                    save(); print("prevalidated " + prefix.name, file=sys.stderr, flush=True)
            recheck()
            if sequence != 12 or sum(len(item["artifacts"]) for item in manifest["prevalidation"]) != 168:
                raise ValueError("frozen preparation child/artifact coverage differs")
            manifest.update(status="prepared", prepared_utc=datetime.now(timezone.utc).isoformat(), raw_records=sequence,
                raw_preparation_identity=identity(raw_path), proof_artifacts=168)
            save(); return 0
        if (manifest["executables"] != executable_binding or not same_sources(manifest["sources"], source_binding)
                or manifest["input_binding"] != inputs or sequence != 12 or len(manifest["prevalidation"]) != 12):
            raise ValueError("measurement program/source/input/preparation coverage changed")
        recheck(); manifest.update(status="measuring", measuring_utc=datetime.now(timezone.utc).isoformat()); save()
        binding = inputs["datasets"]["real10k"]

        def observe(config, phase, **order):
            packet, raw_id = invoke(command_for(programs["workload"], Path(binding["source"]["path"]), config, recipe), phase, config, **order)
            common, stable = check_observation(packet, config, recipe, binding)
            proof = next(item for item in manifest["prevalidation"] if item["dataset"] == "real10k" and item["configuration"] == config)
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
        leading = ["round", "order", "mode", "leaf_access", "storage", "workers", "total_seconds", "process_wall_seconds", "peak_rss_kib"]
        columns = leading + sorted(set().union(*(row.keys() for row in measured)) - set(leading))
        with output.open("x", newline="") as stream:
            writer = csv.DictWriter(stream, columns, delimiter="\t", lineterminator="\n"); writer.writeheader(); writer.writerows(measured)
        if sequence != 24:
            raise ValueError("frozen complete native child coverage differs")
        manifest.update(status="complete", finished_utc=datetime.now(timezone.utc).isoformat(), measured_rows=8,
            warmup_rows=4, raw_records=sequence, timed_artifacts=0, total_new_artifacts=168,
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
