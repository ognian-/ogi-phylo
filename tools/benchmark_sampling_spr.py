#!/usr/bin/env python3
"""Campaign25: owned or borrowed samples to independent SPR snapshots.

Prepare exact final native bytes and complete independent native SPR replay
before timing. Timing omits file export, but retains initialization, all moves,
working validation, snapshot, exact verification and a complete consumer.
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
from benchmark_sampling_view import (CONSUMER_FIELDS, SCIENCE_FIELDS, consumer_signature,
    command_for as sample_command, owned_proof_binding, scientific_signature)
from benchmark_scored_spr import same_sources, validate_native_measurements
from benchmark_spr import files_equal, identity, run_command
from scored_spr_evidence import keyed_seed

SCHEMA = "ogi-phylo-sampling-spr-measurement-v1"
CONFIGURATIONS = [{"mode": mode, "storage": pool, "workers": workers}
                  for pool in ("chain", "cdra") for workers in (1, 4)
                  for mode in ("owned", "source_view")]
MOVE_FIELDS = ("src", "dst", "old_parent", "old_destination_parent", "new_parent", "bridge_child", "suppressed")
REPLAY_HEADER = "step\tsrc\tdst\told_parent\told_destination_parent\tnew_parent\tbridge_child\tsuppressed\n"
STABLE_WORK = ("attempted", "accepted", "rejected", "budget_failures", "exhausted", "local_checks", "ancestor_steps",
    "initial_nodes", "initial_edges", "live_nodes", "live_edges", "node_slots", "edge_slots",
    "planned_additional_node_slots", "inventory_growths", "inventory_copied_bytes")


def command_for(executable, source, config, recipe, prefix=None):
    command = sample_command(executable, source, config, recipe)
    extras = ["--sample-spr", "--sample-spr-moves", str(recipe["spr_moves"]),
        "--sample-spr-seed", str(recipe["spr_seed"]), "--sample-spr-attempts", str(recipe["spr_attempts"])]
    if prefix is not None:
        extras += ["--sample-spr-save-prefix", str(prefix)]
    return [*command[:-1], *extras, command[-1]]


def logical_ids(recipe):
    return range(recipe["start"], recipe["start"] + recipe["count"])


def tiny_fixture(reordered=False):
    """A fresh non-unary, uniquely named variant; never alter retained C21 bytes."""
    from io import BytesIO
    import struct
    from generate_workloads import integer, message, varint
    from test_sampling_campaign import PARENTS, CHILDREN, CLADES, STATES
    order = (5, 2, 7, 1, 8, 0, 6, 4, 3) if reordered else tuple(range(9))
    ids = [900007 + n * 104729 for n in order]
    result = BytesIO()
    # Remove unary node4->5 and point its incoming alternative directly to5.
    for edge in (reversed(range(13)) if reordered else range(13)):
        parent, child = PARENTS[edge], CHILDREN[edge]
        if parent == 4:
            continue
        child = 5 if child == 4 else child
        encoded = integer(1, 8000011 + edge * 130363) + integer(2, ids[parent])
        encoded += integer(3, CLADES[edge]) + integer(4, ids[child])
        changes = [(4, [])] + [(p + 1, [STATES[child][p]]) for p in reversed(range(3))
            if STATES[parent][p] != STATES[child][p]]
        changes += [(4, [STATES[child][3], (STATES[child][3] + 1) % 4])]
        for position, alleles in changes:
            mutation = integer(1, position) + integer(2, STATES[parent][position - 1])
            mutation += message(3, b"".join(varint(a) for a in alleles)) + message(5, b"c\x00h")
            encoded += message(5, mutation)
        encoded += varint(6 << 3 | 5) + struct.pack("<f", -0.0 if edge == 0 else float(edge + 1))
        result.write(message(1, encoded))
    for n in range(9):
        if n == 4:
            continue
        encoded = integer(1, ids[n])
        if n >= 6:
            encoded += message(2, (b"leafA" if n == 6 else b"leafB") if n < 8 else b"binary\x00" + bytes(range(256)) * 67)
        result.write(message(2, encoded))
    result.write(message(3, b"ref\x00x") + message(4, b"ACGT"))
    return result.getvalue()


def transcript(values, logical, moves):
    """Return the entire actual accepted transcript, including appended edge IDs."""
    result = []
    for step in range(1, moves + 1):
        p = f"sample_{logical}_spr_move_{step}_"
        row = {field: int(values[p + field]) for field in (*MOVE_FIELDS, "removed_count", "new_count")}
        if row["suppressed"] not in (0, 1) or row["removed_count"] not in (2, 4) or row["new_count"] not in (3, 4):
            raise ValueError("invalid complete accepted SPR move dimensions")
        for kind, count in (("removed", row["removed_count"]), ("new", row["new_count"])):
            row[kind + "_edges"] = [int(values[p + kind + "_edge_" + str(i)]) for i in range(count)]
        result.append(row)
    actual = {key for key in values if key.startswith(f"sample_{logical}_spr_move_")}
    expected = set()
    for step, row in enumerate(result, 1):
        p = f"sample_{logical}_spr_move_{step}_"
        expected.update(p + field for field in (*MOVE_FIELDS, "removed_count", "new_count"))
        expected.update(p + kind + "_edge_" + str(i) for kind in ("removed", "new") for i in range(row[kind + "_count"]))
    if actual != expected:
        raise ValueError("SPR transcript contains missing or unexpected move records")
    return result


def replay_log(moves):
    return REPLAY_HEADER + "".join(str(step) + "\t" + "\t".join(str(move[field]) for field in MOVE_FIELDS) + "\n"
        for step, move in enumerate(moves, 1))


def check_observation(record, config, recipe, binding, exported=False):
    validate_native_measurements(record); scalar_stream(record)
    values = record["metrics"]
    durations(values)
    if (values["operation"] != "sampling_session" or values["storage"] != config["storage"]
            or values["genomes"] != recipe["genomes"] or values["sampling_output_mode"] != config["mode"]):
        raise ValueError("requested sampled SPR ownership/backing was not executed")
    count, width, waves = (recipe[key] for key in ("count", "width", "waves"))
    require_ints(values, {"sampling_seed": recipe["seed"], "sampling_start": recipe["start"], "sampling_count": count,
        "sampling_job_budget_bytes": recipe["job_bytes"], "sampling_aggregate_budget_bytes": recipe["aggregate_bytes"],
        "workers_requested": 1, "workers_used": 1, "sample_workers_requested": config["workers"],
        "sample_workers_used": config["workers"], "sampling_submitted": count, "sampling_succeeded": count,
        "sampling_failed": 0, "sampling_cancelled": 0, "session_width": width, "session_waves": waves,
        "session_jobs": count, "session_source_preparations": 1, "session_executor_preparations": 1,
        "session_completed_waves": waves, "session_failed": 0, "session_cancelled": 0,
        "sampling_spr_enabled": 1, "sampling_spr_moves": recipe["spr_moves"], "sampling_spr_seed": recipe["spr_seed"],
        "sampling_spr_attempts": recipe["spr_attempts"], "sampling_spr_workers_requested": config["workers"],
        "sampling_spr_workers_used": config["workers"], "sampling_spr_submitted": count,
        "sampling_spr_succeeded": count, "sampling_spr_failed": 0, "sampling_spr_cancelled": 0,
        "sampling_spr_times_are_summed": 1,
        "session_job_journal_precedes_spr": 1, "sampling_geometry_excludes_spr": 1,
        "sampling_spr_retained_working_virtual_bytes": 0, "sampling_spr_retained_snapshot_virtual_bytes": 0,
        "sampling_spr_exported_jobs": count if exported else 0,
        **{"baseline_" + key: binding[key] for key in ("nodes", "edges", "leaves")}})
    initial = scientific_signature(values, recipe)
    if "scientific_signature" in binding and initial != {key: binding["scientific_signature"][key] for key in initial}:
        raise ValueError("initial sample choices/topology differ from independent canonical samples")
    initial_consumer = consumer_signature(values, recipe)
    common, work, times = {**initial, **initial_consumer}, {}, []
    for logical in logical_ids(recipe):
        p = f"sample_{logical}_"
        require_ints(values, {p + "wave": 0, p + "slot": logical - recipe["start"], p + "error_code": 0,
            p + "error_offset": 0, p + "spr_error_code": 0, p + "spr_error_offset": 0,
            p + "spr_initial_rng_state": keyed_seed(recipe["spr_seed"], logical),
            p + "spr_completed_moves": recipe["spr_moves"], p + "spr_working_accepted": recipe["spr_moves"],
            p + "spr_working_budget_failures": 0, p + "spr_working_exhausted": 0,
            p + "spr_working_planned_additional_node_slots": recipe["spr_moves"],
            p + "spr_working_inventory_growths": 0, p + "spr_working_inventory_copied_bytes": 0,
            p + "spr_working_snapshot_calls": 1, p + "spr_working_snapshot_failures": 0,
            p + "spr_working_released": 1,
            p + "spr_consumer_leaves": binding["leaves"]})
        if values[p + "status"] != "succeeded" or values[p + "spr_status"] != "succeeded":
            raise ValueError("sample or SPR sibling did not succeed after join")
        n, e = int(values[p + "selected_nodes"]), int(values[p + "selected_edges"])
        require_ints(values, {p + "spr_working_initial_nodes": n, p + "spr_working_initial_edges": e,
            p + "validation_nodes": n, p + "validation_edges": e, p + "validation_leaves": binding["leaves"]})
        if n != e + 1:
            raise ValueError("initial sampled tree geometry differs")
        if config["mode"] == "source_view":
            require_ints(values, {p + "payload_copied_bytes": 0,
                p + "materialization_selected_nodes": 0, p + "materialization_selected_edges": 0,
                p + "materialization_payload_copied_bytes": 0})
        final_nodes, final_edges = int(values[p + "spr_consumer_nodes"]), int(values[p + "spr_consumer_edges"])
        require_ints(values, {p + "spr_snapshot_nodes": final_nodes, p + "spr_snapshot_edges": final_edges,
            p + "spr_working_live_nodes": final_nodes, p + "spr_working_live_edges": final_edges,
            p + "spr_snapshot_mutations": int(values[p + "spr_consumer_mutations"]),
            p + "spr_snapshot_alleles": int(values[p + "spr_consumer_alleles"])})
        if final_nodes != final_edges + 1:
            raise ValueError("final owned snapshot is not a tree")
        accepted = transcript(values, logical, recipe["spr_moves"])
        common[p + "moves"] = accepted
        for field in ("initial_rng_state", "final_rng_state", "completed_moves"):
            common[p + "spr_" + field] = values[p + "spr_" + field]
        for field in STABLE_WORK:
            common[p + "spr_working_" + field] = values[p + "spr_working_" + field]
        for field in CONSUMER_FIELDS:
            common[p + "spr_consumer_" + field] = values[p + "spr_consumer_" + field]
        # Per-configuration work is exact across timing repetitions; backing-
        # dependent genome transfer counts need not equal another ownership.
        for key, value in values.items():
            if key.startswith(p + "spr_working_") and not key.endswith("_seconds"):
                work[key] = value
        nested = sum(float(values[p + "spr_" + field + "_seconds"]) for field in
            ("initialize", "moves", "validation", "snapshot", "verification", "consumer"))
        total = float(values[p + "spr_total_seconds"])
        if nested > total + 7e-9:
            raise ValueError("nested SPR phases exceed synchronous per-job wall")
        times.append(total)
    p = "session_wave_0_spr_"
    require_ints(values, {p + "started": 1, p + "workers_requested": config["workers"],
        p + "workers_used": config["workers"], p + "submitted": count,
        p + "succeeded": count, p + "failed": 0, p + "cancelled": 0})
    wall, summed = float(values[p + "seconds"]), float(values[p + "work_seconds"])
    if (abs(sum(times) - summed) > (count + 1) * 1e-9 or max(times) > wall + 2e-9
            or summed > config["workers"] * wall + (count + 1) * 1e-9
            or abs(summed - float(values["sampling_spr_work_seconds"])) > 2e-9
            or abs(wall - float(values["sampling_spr_seconds"])) > 2e-9):
        raise ValueError("summed synchronous SPR work differs from joined phase wall")
    admission = int(values[p + "aggregate_reserved_bytes"])
    if not count * recipe["job_bytes"] < admission <= recipe["aggregate_bytes"]:
        raise ValueError("SPR unique-owner admission differs from private quotas")
    if not exported and float(values["spr_export_seconds"]) != 0:
        raise ValueError("timed SPR observation unexpectedly exported native files")
    if not 0 < int(values["owned_live_bytes"]) <= int(values["owned_peak_upper_bound_bytes"]):
        raise ValueError("unique-owner current/peak envelope is inconsistent")
    prefixes = ["session_controller_", "session_preparation_"] + [f"session_slot_{slot}_" for slot in range(width)]
    for generic, field in (("owned_live_bytes", "owned_live_bytes"), ("owned_peak_upper_bound_bytes", "owned_peak_bytes"),
            ("scratch_peak_upper_bound_bytes", "scratch_owned_peak_bytes"), ("allocation_count", "allocation_count"),
            ("tracked_copy_bytes", "tracked_copy_bytes")):
        require_ints(values, {generic: sum(int(values[prefix + field]) for prefix in prefixes)})
    for slot in range(width):
        require_ints(values, {f"session_slot_{slot}_limit_bytes": recipe["job_bytes"]})
        current, peak = (int(values[f"session_slot_{slot}_{field}"]) for field in ("owned_live_bytes", "owned_peak_bytes"))
        if not 0 < current <= peak <= recipe["job_bytes"]:
            raise ValueError("combined sample/working/snapshot private quota exceeded")
    queue = int(values["sampling_queue_bytes"])
    arena = (4 << 30) if config["storage"] == "cdra" else 0
    require_ints(values, {"sampling_queue_capacity": queue, "session_runtime_virtual_bytes": queue,
        "source_graph_virtual_bytes": arena, "virtual_arena_bytes": queue + (width + 1) * arena,
        "sampling_spr_acquired_working_virtual_bytes": count * arena,
        "sampling_spr_acquired_snapshot_virtual_bytes": count * arena})
    if queue <= 0:
        raise ValueError("prepared runtime queue geometry missing")
    partition = sum(float(values[key]) for key in ("source_stage_seconds", "session_waves_seconds", "sampling_spr_seconds",
        "spr_export_seconds", "export_seconds", "controller_seconds"))
    if abs(partition - float(values["total_seconds"])) > 7e-9:
        raise ValueError("disjoint source/sampling/SPR/export/controller phases do not partition total wall")
    return common, work


def observation(record, config, recipe):
    values = record["metrics"]
    result = {key: (float(value) if key.endswith("_seconds") else int(value)) for key, value in values.items()
        if key.endswith("_seconds") or key in ("owned_live_bytes", "owned_peak_upper_bound_bytes", "scratch_peak_upper_bound_bytes",
            "aggregate_reserved_bytes", "allocation_count", "tracked_copy_bytes", "virtual_arena_bytes", "index_bytes",
            "acquired_virtual_arena_bytes", "sampling_queue_bytes", "session_runtime_virtual_bytes")}
    result.update({key: float(value) if key.endswith("_seconds") else int(value) for key, value in record["native_measurements"].items()
        if key in ("process_wall_seconds", "user_seconds", "system_seconds", "peak_rss_kib")})
    for field in ("initialize", "moves", "validation", "snapshot", "verification", "consumer", "total"):
        result["sum_job_spr_" + field + "_seconds"] = sum(float(values[f"sample_{logical}_spr_{field}_seconds"]) for logical in logical_ids(recipe))
    for field in ("allocation_delta", "tracked_copy_delta_bytes"):
        result["sum_job_spr_" + field] = sum(int(values[f"sample_{logical}_spr_{field}"]) for logical in logical_ids(recipe))
    for field in ("nodes", "edges", "mutations", "alleles", "text_bytes", "genome_entries"):
        result["sum_snapshot_" + field] = sum(int(values[f"sample_{logical}_spr_consumer_{field}"]) for logical in logical_ids(recipe))
    result.update(native_children=1, produced_jobs=recipe["count"], source_preparations=1, executor_preparations=1)
    return result


def artifacts_for(prefix, recipe):
    return [(logical, kind, Path(f"{prefix}.sample-{logical}.spr.{suffix}")) for logical in logical_ids(recipe)
        for kind, suffix in (("snapshot", "pb"), ("moves", "moves.tsv"))]


def audit_artifacts(prefix, recipe, values, canonical=None, write_logs=False):
    artifacts = []
    for logical, kind, path in artifacts_for(prefix, recipe):
        if kind == "moves":
            content = replay_log(transcript(values, logical, recipe["spr_moves"]))
            if write_logs:
                with path.open("x") as stream:
                    stream.write(content)
            if path.read_text() != content:
                raise ValueError("retained move log differs from complete native stdout transcript")
        if canonical is not None:
            prior = next(item for item in canonical if item["logical_id"] == logical and item["kind"] == kind)
            if not files_equal(path, Path(prior["path"])):
                raise ValueError("same-ID SPR move log/final native bytes differ across ownership/backing/workers")
        artifacts.append({"logical_id": logical, "kind": kind, **identity(path)})
    if {str(path) for path in prefix.parent.glob(prefix.name + ".*")} != {item["path"] for item in artifacts}:
        raise ValueError("missing or unexpected SPR proof artifacts")
    return artifacts


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("ogi", "spr-verifier", "owned-proof-manifest", "control-input", "output", "evidence-directory"):
        parser.add_argument("--" + name, required=True, type=Path)
    parser.add_argument("--runner", type=Path)
    parser.add_argument("--source", type=Path, default=Path(__file__).resolve().parents[1])
    parser.add_argument("--libogi-source", type=Path, default=Path("/home/ogi-agent/github/libogi"))
    parser.add_argument("--phase", choices=("prepare", "measure"), required=True)
    parser.add_argument("input", type=Path)
    args = parser.parse_args()
    recipe = {"waves": 1, "width": 4, "count": 4, "start": 12, "seed": 1979, "genomes": "shared", "decoder_workers": 1,
        "spr_moves": 4, "spr_seed": 2718, "spr_attempts": 1000, "job_bytes": 2 << 30, "aggregate_bytes": 12 << 30,
        "address_space_bytes": 128 << 30, "timeout_seconds": 21600, "warmups": 1, "rounds": 3}
    output, evidence = args.output.resolve(), args.evidence_directory.resolve()
    manifest_path, raw_path, failure_path = (Path(str(output) + suffix) for suffix in (".manifest.json", ".runs.jsonl", ".failure.json"))
    paths = {"ogi": args.ogi.resolve(), "spr_verifier": args.spr_verifier.resolve(),
        "runner": args.runner.resolve() if args.runner else args.ogi.resolve().parent / "ogi_phylo_measure"}
    directories = {"ogi_phylo": args.source.resolve(), "libogi": args.libogi_source.resolve()}
    native, control, prior = args.input.resolve(), args.control_input.resolve(), args.owned_proof_manifest.resolve()
    manifest = raw = None
    sequence, owned = 0, False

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
                raise ValueError("destination exists; preserve epoch and choose exclusive fresh paths")
            output.parent.mkdir(parents=True, exist_ok=True); evidence.mkdir(parents=True)
            manifest = {"schema": SCHEMA, "status": "initializing", "started_utc": datetime.now(timezone.utc).isoformat(),
                "platform": platform.platform(), "python": sys.version, "cpu_affinity": sorted(os.sched_getaffinity(0)),
                "recipe": recipe, "configurations": CONFIGURATIONS, "bounded_prevalidation": [], "prevalidation": []}
            with manifest_path.open("x") as stream:
                stream.write(json.dumps(manifest, indent=2, sort_keys=True) + "\n")
            owned, raw = True, raw_path.open("x")
        else:
            manifest = json.loads(manifest_path.read_text())
            if manifest.get("schema") != SCHEMA or manifest.get("status") != "prepared" or manifest.get("recipe") != recipe:
                raise ValueError("complete matching preparation required")
            if output.exists() or failure_path.exists() or identity(raw_path) != manifest["raw_preparation_identity"]:
                raise ValueError("existing result/failure or changed preparation raw journal")
            sequence = manifest["raw_records"]
            owned, raw = True, raw_path.open("a")
        programs, sources = current_programs(), current_sources()
        inherited = owned_proof_binding(native, control, prior)

        def recheck():
            if (programs != current_programs() or not same_sources(sources, current_sources())
                    or inherited != owned_proof_binding(native, control, prior)):
                raise ValueError("source/program/actual scientific input lineage changed during campaign")

        if args.phase == "prepare":
            manifest.update(status="prevalidating", sources=sources, executables=programs, input_binding=inherited,
                comparison_policy="SAME four IDs12..15 and source, owned/directview, chain/CDRA, P1/P4 sampling and SPR on one prepared runtime",
                proof_policy="all final native bytes and complete accepted transcripts equal canonical; four fresh independent full native SPR replays per dataset; fresh unique-name tiny bootstrap independently Python-projected",
                timed_io_policy="NO native export or move-log files during warmups/measured children; initialization, all moves, validation, independent snapshot verification and complete consumer remain timed",
                resource_policy="same source/control/prepared runtime counted once, four private2GiB quotas cover sample+working+snapshot; independent peak sums are envelopes not simultaneous RAM",
                cap_policy="12GiB aggregate LIMIT, four2GiB private LIMITS,128GiB VA LIMIT,21600s child limit; not observed usage",
                phase_policy="joined SPR wall is distinct from summed per-job work; sums may exceed parallel wall",
                failure_policy="exclusive epoch, append every terminal child before validation, preserve failures/partial files, no retry/redraw/overwrite",
                order="owned/direct within each backing and P1/P4, reverse complete order every even repetition; one warmup/configuration",
                cache_policy="ordinary warm filesystem cache/shared development host; no host qualification or timing gate",
                not_claimed="biological search quality, scored SPR, mutable Fitch, concurrent edits to one working tree, allocator replacement, original-inventory equality for enriched DAG, giant whole-DAG larch equality")
            save()
            sys.path.insert(0, str(args.source.resolve() / "tests"))
            from test_sampling_campaign import parse_native
            tiny = evidence / "tiny-unique-source.pb"
            contents = tiny_fixture()
            with tiny.open("xb") as stream:
                stream.write(contents)
            parsed = parse_native(tiny)
            names = [name for node, name in parsed["nodes"].items() if not parsed["outgoing"][node]]
            if len(names) != 3 or len(set(names)) != 3 or any(not name for name in names):
                raise ValueError("fresh tiny source requires three distinct explicit leaf identities")
            bootstrap_prefix = evidence / "tiny-initial"
            bootstrap_config = {"mode": "owned", "storage": "chain", "workers": 1}
            bootstrap_command = sample_command(paths["ogi"], tiny, bootstrap_config, recipe, bootstrap_prefix)
            bootstrap, bootstrap_id = invoke(bootstrap_command, "prevalidation_tiny_bootstrap", bootstrap_config, dataset="tiny")
            tiny_binding = {"source": identity(tiny), "nodes": 8, "edges": 12, "leaves": 3,
                "scientific_signature": scientific_signature(bootstrap["metrics"], recipe), "samples": []}
            for logical in logical_ids(recipe):
                candidate, mapping = (Path(f"{bootstrap_prefix}.sample-{logical}.{suffix}") for suffix in ("pb", "map"))
                prove_tiny(tiny, candidate, mapping, recipe["seed"], logical)
                tiny_binding["samples"].append({"logical_id": logical, "native": identity(candidate), "map": identity(mapping)})
            manifest["tiny_bootstrap"] = {"raw_sequence": bootstrap_id, "configuration": bootstrap_config,
                "status": "exact_independent_python_choices_projection_and_all_states", "dataset": tiny_binding}
            datasets = {"tiny": tiny_binding, **{label: inherited["datasets"][label] for label in ("real10k", "full20b")}}
            manifest["datasets"] = datasets; save()
            for label, binding in datasets.items():
                source = Path(binding["source"]["path"])
                target = manifest["prevalidation"] if label == "full20b" else manifest["bounded_prevalidation"]
                canonical = canonical_signature = None
                for config in CONFIGURATIONS:
                    name = f"{label}-{config['storage']}-workers-{config['workers']}-{config['mode']}"
                    prefix = evidence / name
                    command = command_for(paths["ogi"], source, config, recipe, prefix)
                    packet, raw_id = invoke(command, "prevalidation_sampling_spr", config, dataset=label, prefix=str(prefix))
                    common, work = check_observation(packet, config, recipe, binding, exported=True)
                    proof = {"dataset": label, "configuration": config, "prefix": str(prefix), "raw_sequence": raw_id,
                        "status": "checking", "common_signature": common, "work_signature": work,
                        "common_signature_sha256": digest_signature(common), "work_signature_sha256": digest_signature(work), "artifacts": []}
                    target.append(proof); save()
                    proof["artifacts"] = audit_artifacts(prefix, recipe, packet["metrics"], canonical, write_logs=True)
                    if canonical is None:
                        canonical, canonical_signature = proof["artifacts"], common
                        proof["independent_replay"] = []
                        for logical in logical_ids(recipe):
                            sample = next(item for item in binding["samples"] if item["logical_id"] == logical)
                            variant, log = Path(f"{prefix}.sample-{logical}.spr.pb"), Path(f"{prefix}.sample-{logical}.spr.moves.tsv")
                            checked, checked_id = invoke([str(paths["spr_verifier"]), "--storage", "chain", "--genomes", "shared",
                                "--memory-bytes", str(recipe["aggregate_bytes"]), "--replay-log", str(log), "--replay-step", str(recipe["spr_moves"]),
                                sample["native"]["path"], str(variant)], "prevalidation_independent_spr_replay", config, dataset=label, logical_id=logical)
                            if checked["metrics"].get("verified") != "exact_spr_replay":
                                raise ValueError("independent complete native SPR replay failed")
                            require_ints(checked["metrics"], {"replayed_moves": recipe["spr_moves"],
                                "nodes": int(packet["metrics"][f"sample_{logical}_spr_consumer_nodes"]),
                                "edges": int(packet["metrics"][f"sample_{logical}_spr_consumer_edges"]),
                                "genome_entries": int(packet["metrics"][f"sample_{logical}_spr_consumer_genome_entries"]),
                                "mutations": int(packet["metrics"][f"sample_{logical}_spr_consumer_mutations"])})
                            proof["independent_replay"].append({"logical_id": logical, "raw_sequence": checked_id, "metrics": checked["metrics"]})
                            save()
                    elif common != canonical_signature:
                        raise ValueError("same logical IDs changed complete choices/moves/final scientific consumer across configurations")
                    proof.update(status="exact_native_bytes_transcript_and_independent_replay", artifact_count=len(proof["artifacts"]))
                    save(); print("prevalidated " + name, file=sys.stderr, flush=True)
            recheck()
            manifest.update(status="prepared", prepared_utc=datetime.now(timezone.utc).isoformat(), raw_records=sequence,
                raw_preparation_identity=identity(raw_path), fresh_independent_replays=12, proof_artifacts=201,
                native_snapshot_artifacts=96, move_log_artifacts=96, fresh_tiny_bootstrap_artifacts=9)
            if sequence != 37:
                raise ValueError("preparation native child coverage differs from frozen recipe")
            save(); return 0
        if (manifest["executables"] != programs or not same_sources(manifest["sources"], sources)
                or manifest["input_binding"] != inherited or manifest.get("raw_records") != 37):
            raise ValueError("measurement program/source/input differs from complete preparation")
        proofs = manifest["bounded_prevalidation"] + manifest["prevalidation"]
        if (len(proofs) != 24 or any(proof["status"] != "exact_native_bytes_transcript_and_independent_replay" for proof in proofs)
                or [proof["configuration"] for proof in manifest["prevalidation"]] != CONFIGURATIONS):
            raise ValueError("complete exact ownership/backing/worker proof matrix required")
        # Check all new preparation artifacts before any timing child starts.
        for proof in proofs:
            for artifact in proof["artifacts"]:
                if identity(Path(artifact["path"])) != {key: artifact[key] for key in ("path", "bytes", "sha256")}:
                    raise ValueError("prepared native snapshot or move log changed")
        tiny_binding = manifest["tiny_bootstrap"]["dataset"]
        for artifact in [tiny_binding["source"], *[sample[kind] for sample in tiny_binding["samples"] for kind in ("native", "map")]]:
            if identity(Path(artifact["path"])) != artifact:
                raise ValueError("fresh tiny independent canonical bytes changed")
        recheck(); manifest.update(status="measuring", measuring_utc=datetime.now(timezone.utc).isoformat()); save()
        dataset = manifest["datasets"]["full20b"]

        def observe(config, phase, **order):
            packet, raw_id = invoke(command_for(paths["ogi"], native, config, recipe), phase, config, **order)
            common, work = check_observation(packet, config, recipe, dataset)
            prepared = next(proof for proof in manifest["prevalidation"] if proof["configuration"] == config)
            if common != prepared["common_signature"] or work != prepared["work_signature"]:
                raise ValueError("timed complete transcript/consumer/RNG/work differs from exactly proven preparation")
            return {**config, "raw_sequence": raw_id, **observation(packet, config, recipe)}

        for config in CONFIGURATIONS:
            observe(config, "warmup", warmup=1)
        measured = []
        for repetition in range(1, recipe["rounds"] + 1):
            ordered = CONFIGURATIONS if repetition % 2 else list(reversed(CONFIGURATIONS))
            for order, config in enumerate(ordered, 1):
                values = observe(config, "measured", round=repetition, order=order)
                measured.append({"round": repetition, "order": order, "input_sha256": dataset["source"]["sha256"],
                    "executable_sha256": programs["ogi"]["sha256"], **values})
                print(f"repetition {repetition}: {config}: whole {values['total_seconds']:.6f}s SPR {values['sampling_spr_seconds']:.6f}s", file=sys.stderr, flush=True)
        manifest.update(timing_finished_utc=datetime.now(timezone.utc).isoformat()); save()
        recheck()
        leading = ["round", "order", "mode", "storage", "workers", "total_seconds", "process_wall_seconds", "sampling_spr_seconds", "peak_rss_kib"]
        columns = leading + sorted(set().union(*(row.keys() for row in measured)) - set(leading))
        with output.open("x", newline="") as stream:
            writer = csv.DictWriter(stream, columns, delimiter="\t", lineterminator="\n")
            writer.writeheader(); writer.writerows(measured)
        manifest.update(status="complete", finished_utc=datetime.now(timezone.utc).isoformat(), measured_rows=len(measured), warmup_rows=8,
            measured_native_children=len(measured), warmup_native_children=8, raw_records=sequence,
            timed_artifacts=0, total_new_artifacts=201, raw_final_identity=identity(raw_path), output_identity=identity(output))
        if sequence != 69:
            raise ValueError("complete native child coverage differs from frozen recipe")
        save(); return 0
    except Exception as failure:
        if owned:
            manifest.update(status="failed", error=str(failure), error_type=type(failure).__name__, traceback=traceback.format_exc(),
                failed_utc=datetime.now(timezone.utc).isoformat(), raw_records=sequence)
            save()
            with failure_path.open("x") as stream:
                stream.write(json.dumps(manifest, indent=2, sort_keys=True) + "\n")
        print(f"sampling SPR benchmark failed: {failure}", file=sys.stderr, flush=True)
        return 1
    finally:
        if raw:
            raw.close()


if __name__ == "__main__":
    sys.exit(main())
