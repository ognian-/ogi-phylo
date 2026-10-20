#!/usr/bin/env python3
"""Campaign35: four finite paired discovery/retirement/restart observations.

The compact immediate C34 summary binds unchanged source bytes/runtime roots.
Existing field/genome baselines are read-only inputs, not copied or rewritten.
No history walk, warmups, separate preparation children or timing-win gate.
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
import struct
import sys
import traceback

from benchmark_loaders import build_identity, source_identity
from benchmark_spr import files_equal, identity, run_command

ARCHIVE = Path("/home/ogi-agent/github/ogi-phylo-results")
SCHEMA = "ogi-phylo-larch3-lifecycle-measurement-v1"
CONFIGURATIONS = [dict(dataset=dataset, storage=storage, workers=4)
    for dataset in ("real10k", "full20b") for storage in ("chain", "cdra")]
ROOTS = {"real10k": [8, 9, 10, 11], "full20b": [13, 19, 26, 40]}
SEEDS = (2718, 31415)
ARTIFACTS = ("result-a.pb", "result-b.pb", "trials.tsv", "jobs.tsv", "inventory.tsv", "lifecycle.tsv")
EXACT = ("independent_inventory", "exact_live_direct_controls", "source_sample_result_a_preserved",
    "source_field_genome_stream", "run_retirement_stale_handles_quota_release", "inventory_atlas_reuse_views", "zero_owned_after_cleanup")
GIB = 1 << 30
LIFECYCLE = (("sampled", 4 * GIB, 2), ("run-a-begin", 77 * (GIB // 8), 2),
    ("run-a-finish", 77 * (GIB // 8), 3), ("run-a-retire", 6 * GIB, 3),
    ("run-b-begin", 93 * (GIB // 8), 3), ("run-b-finish", 93 * (GIB // 8), 4), ("run-b-retire", 8 * GIB, 4))


def fixed_recipe():
    return {"sample_seed": 1979, "sample_id": 12, "roots": ROOTS, "query": {"cursor": 0, "min_leaves": 32,
        "max_leaves": 2048, "scan_nodes": 4096, "limit": 4}, "search_seeds": list(SEEDS),
        "runs": 2, "waves_per_run": 1, "trials_per_wave": 2, "width": 4, "publication_stride": 1,
        "valid_trials": 16, "search_queries": 24, "publications": 8, "occurrences_per_result": 5,
        "children": 4, "warmups": 0, "preparation_children": 0, "artifacts_per_child": 6,
        "timeout_seconds": 1200, "address_space_bytes": 256 << 30,
        "main_bytes": 4 * GIB, "aggregate_bytes": 12 * GIB, "output_bytes": 2 * GIB}


def keyed_seed(seed, logical):
    """Literal existing restart policy, not independent SPR/Fitch mathematics."""
    mask = (1 << 64) - 1
    value = (seed + 0x9E3779B97F4A7C15 * (logical + 1)) & mask
    value = ((value ^ (value >> 30)) * 0xBF58476D1CE4E5B9) & mask
    value = ((value ^ (value >> 27)) * 0x94D049BB133111EB) & mask
    return value ^ (value >> 31)


def audit_transcripts(trials, jobs, roots):
    """Recorded transition consistency, not an independent biological oracle."""
    if len(trials) != 16 or {(int(row["run"]), int(row["id"]), int(row["trial"])) for row in trials} != {
            (run, logical, trial) for run in range(2) for logical in range(12, 16) for trial in range(2)}:
        raise ValueError("trial transcript omits/duplicates finite run/trajectory rows")
    if len(jobs) != 8 or {(int(row["run"]), int(row["id"])) for row in jobs} != {(run, logical) for run in range(2) for logical in range(12, 16)}:
        raise ValueError("job transcript omits/duplicates finite run/trajectory rows")
    for row in [*trials, *jobs]:
        if any(not value.isdigit() for value in row.values()):
            raise ValueError("invalid normalized scientific transcript value")
    by_trial = {(int(row["run"]), int(row["id"]), int(row["trial"])): row for row in trials}
    for job in jobs:
        run, logical = int(job["run"]), int(job["id"])
        expected = {"root": roots[logical - 12], "seed": SEEDS[run], "trials": 2, "queries": 3, "exhausted": 0,
            "publication_requested": 1, "publication_phase": 2, "committed": 1}
        if any(int(job[key]) != value for key, value in expected.items()):
            raise ValueError("job differs from frozen search/publication plan")
        state, score, ua = (int(job[key]) for key in ("initial_rng", "initial_score", "initial_ua"))
        if state != keyed_seed(SEEDS[run], logical):
            raise ValueError("retired/restarted run did not use its fresh keyed seed")
        if score > int(job["original_score"]):
            raise ValueError("initial DP minimum exceeds original assignment score")
        accepted = ties = worse = 0
        for trial in range(2):
            row = by_trial[run, logical, trial]
            if (int(row["state_before"]), int(row["incumbent"]), int(row["incumbent_ua"])) != (state, score, ua):
                raise ValueError("actual trial RNG/score/UA chain is broken")
            candidate = int(row["candidate"])
            decision = int(row["accepted"])
            if decision not in (0, 1) or bool(decision) != (candidate < score) or int(row["attempts"]) < 1:
                raise ValueError("trial violates strict score acceptance/proposal policy")
            state = int(row["state_after"])
            if decision:
                accepted += 1
                score, ua = candidate, int(row["candidate_ua"])
            elif candidate == score:
                ties += 1
            else:
                worse += 1
        if (state, score, ua) != tuple(int(job[key]) for key in ("final_rng", "final_score", "final_ua")):
            raise ValueError("recorded trials do not reach job final RNG/score/UA")
        if (accepted, ties, worse) != tuple(int(job[key]) for key in ("accepted", "ties", "worse")):
            raise ValueError("job decision counts differ from actual trial records")


def audit_lifecycle(rows):
    if len(rows) != len(LIFECYCLE):
        raise ValueError("lifecycle observation has missing/extra phases")
    for row, (name, quota, count) in zip(rows, LIFECYCLE):
        if row["phase"] != name or int(row["reserved_bytes"]) != quota or int(row["objects"]) != count or int(row["loads"]) != 1:
            raise ValueError("retirement/result quota lifecycle differs from frozen recipe")
        if not 0 < int(row["main_current"]) <= int(row["owned_bytes"]) <= quota:
            raise ValueError("invalid unique live/reservation observation")
    by_name = {row["phase"]: row for row in rows}
    for run in ("a", "b"):
        selected = [by_name[f"run-{run}-{phase}"] for phase in ("begin", "finish", "retire")]
        if len({row["run_generation"] for row in selected}) != 1:
            raise ValueError("one run changed its handle generation before retirement")
        if int(selected[2]["owned_bytes"]) >= int(selected[1]["owned_bytes"]):
            raise ValueError("retirement did not release actual private owner charges")
    if int(by_name["run-b-begin"]["run_generation"]) <= int(by_name["run-a-begin"]["run_generation"]):
        raise ValueError("restart did not invalidate the previous run generation")
    held = [int(by_name[f"run-{run}-retire"]["owned_bytes"]) - int(by_name[f"run-{run}-retire"]["main_current"]) for run in ("a", "b")]
    if not 0 < held[0] < held[1]:
        raise ValueError("independent named result charges did not survive retirement/restart")


def audit_inventory(rows, binding):
    if len(rows) != 8:
        raise ValueError("inventory transcript needs cold and reused four-row pages")
    pages = [[row for row in rows if int(row["page"]) == page] for page in range(2)]
    for page in pages:
        if [int(row["node"]) for row in page] != binding["roots"]:
            raise ValueError("actual discovered runtime roots differ from frozen immediate recipe")
        for row, leaves in zip(page, binding["root_leaf_counts"]):
            if int(row["subtree_leaves"]) != leaves or int(row["fragment_nodes"]) != int(row["subtree_nodes"]) + 1 or int(row["preorder_end"]) - int(row["preorder_begin"]) != int(row["subtree_nodes"]):
                raise ValueError("inventory geometry differs from actual frozen subtree counts")
    if [{key: value for key, value in row.items() if key != "page"} for row in pages[0]] != [{key: value for key, value in row.items() if key != "page"} for row in pages[1]]:
        raise ValueError("same-source atlas reuse changed copied inventory metadata")


def archived(path):
    path = Path(path).resolve()
    if not path.is_relative_to(ARCHIVE.resolve()):
        raise ValueError("all new bulk observations must be outside Git in ogi-phylo-results")
    return path


def immediate_binding(summary_path, source, baseline_directory):
    summary = json.loads(summary_path.read_text())
    if summary.get("campaign") != 34 or summary["recipe"]["sample_seed"] != 1979 or summary["recipe"]["sample_id"] != 12:
        raise ValueError("matching compact immediate Campaign34 summary required")
    result = {}
    for dataset, roots in ROOTS.items():
        old = summary["inputs"][dataset]
        if old["roots"] != roots:
            raise ValueError("compact immediate sampled-runtime roots changed")
        actual = identity((source / old["path"]).resolve())
        if any(actual[key] != old[key] for key in ("bytes", "sha256")):
            raise ValueError("actual immediate source bytes changed")
        baseline = (baseline_directory / f"{dataset}-chain-workers-4.source-before.state").resolve()
        with baseline.open("rb") as stream:
            header = stream.read(96)
        if len(header) != 96 or struct.unpack_from("<Q", header)[0] != 0x314554415453334C or struct.unpack_from("<QQ", header, 80) != (old["source_and_sample_nodes"], old["source_and_sample_edges"]):
            raise ValueError("immediate source state header/version/geometry differs")
        result[dataset] = {"source": actual, "canonical_state": identity(baseline), "roots": roots,
            **{key: old[key] for key in ("root_leaf_counts", "unique_covered_leaves", "leaves", "source_and_sample_nodes", "source_and_sample_edges")}}
    return {"compact_summary": identity(summary_path), "datasets": result}


def required(values, key, expected=None):
    value = values.get(key, "")
    if not value.isdigit() or (expected is not None and int(value) != expected):
        raise ValueError(f"native integer absent/different: {key}={value}, expected {expected}")
    return int(value)


def phase(values, key):
    value = float(values.get(key + "_seconds", "nan"))
    if not math.isfinite(value) or value < 0:
        raise ValueError(f"native phase wall absent/invalid: {key}")
    return value


def check_packet(packet, config, binding):
    if packet["returncode"] or packet["timed_out"]:
        raise RuntimeError(f"original lifecycle child failed: {packet['command']}: {packet['stderr']}")
    native = packet["native_measurements"]
    for key in ("process_wall_seconds", "peak_rss_kib", "user_seconds", "system_seconds"):
        if not math.isfinite(float(native.get(key, "nan"))) or float(native.get(key, "-1")) < 0:
            raise ValueError("native wait4 observation absent/invalid")
    values = packet["metrics"]
    if values.get("schema") != "ogi-phylo-larch3-lifecycle-v1" or values.get("storage") != config["storage"]:
        raise ValueError("wrong/missing native lifecycle schema/storage")
    if any(values.get(key) != "pass" for key in EXACT):
        raise ValueError("native exact control/lifetime proof did not complete")
    for key, expected in {"workers": 4, "sample_seed": 1979, "sample_id": 12, "seed_a": 2718, "seed_b": 31415, "load_count": 1,
            "completed_trials": 16, "queries": 24, "publications": 8, "exhausted": 0, "run_a_occurrences": 5, "run_b_occurrences": 5,
            "workspace_reserved_bytes": 8 * GIB, "source_nodes": binding["source_and_sample_nodes"], "source_edges": binding["source_and_sample_edges"],
            "source_leaves": binding["leaves"], "unique_covered_leaves": binding["unique_covered_leaves"],
            "inventory_examined": binding["roots"][-1] + 1, "inventory_next_cursor": binding["roots"][-1] + 1}.items():
        required(values, key, expected)
    if values.get("roots") != ",".join(map(str, binding["roots"])) or sum(required(values, key) for key in ("accepted", "ties", "worse")) != 16:
        raise ValueError("actual runtime roots/decision accounting differs")
    phases = ("resident_load", "resident_sample", "resident_inventory", "resident_inventory_reuse") + tuple(
        f"run_{run}_{part}" for run in ("a", "b") for part in ("begin", "advance", "finish", "retire"))
    attributed = sum(phase(values, key) for key in phases)
    command = phase(values, "resident_command_attribution")
    whole = phase(values, "paired_total")
    for key in ("direct_controls", "proof_export", "cleanup", "inventory_prepare", "inventory_scan"):
        phase(values, key)
    if abs(attributed - command) > 1e-7 or command > whole + 1e-7 or whole > float(native["process_wall_seconds"]) + 1e-6:
        raise ValueError("paired/native command-phase accounting differs")
    for key in ("workspace_owned_live_bytes", "main_budget_peak_bytes", "workspace_peak_upper_bound_bytes", "owned_tracked_copy_bytes", "owned_allocations", "proof_peak_bytes"):
        required(values, key)
    if int(values["workspace_owned_live_bytes"]) > 8 * GIB:
        raise ValueError("unique retained owners exceed final reservation")
    science_keys = ("roots", "source_nodes", "source_edges", "source_leaves", "unique_covered_leaves", "completed_trials", "queries", "publications", "accepted", "ties", "worse", "run_a_final_nodes", "run_a_final_edges", "run_b_final_nodes", "run_b_final_edges")
    return {key: values[key] for key in science_keys}


def read_table(path):
    with Path(path).open(newline="") as stream:
        return list(csv.DictReader(stream, delimiter="\t"))


def audit_artifacts(prefix, binding):
    artifacts = {suffix: identity(Path(str(prefix) + "." + suffix)) for suffix in ARTIFACTS}
    audit_transcripts(read_table(artifacts["trials.tsv"]["path"]), read_table(artifacts["jobs.tsv"]["path"]), binding["roots"])
    audit_inventory(read_table(artifacts["inventory.tsv"]["path"]), binding)
    audit_lifecycle(read_table(artifacts["lifecycle.tsv"]["path"]))
    return artifacts


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("workload", "runner", "baseline-directory", "output", "evidence-directory"):
        parser.add_argument("--" + key, type=Path, required=True)
    parser.add_argument("--source", type=Path, default=Path(__file__).resolve().parents[1])
    parser.add_argument("--summary", type=Path, default=Path(__file__).resolve().parents[1] / "results/campaign34-summary.json")
    parser.add_argument("--libogi-source", type=Path, default=Path("/home/ogi-agent/github/libogi"))
    parser.add_argument("--ckit-source", type=Path, default=Path("/home/ogi-agent/github/ckit"))
    args = parser.parse_args(); manifest = raw = None; owned = False
    try:
        output, directory = archived(args.output), archived(args.evidence_directory)
        manifest_path, raw_path, failure_path = (Path(str(output) + suffix) for suffix in (".manifest.json", ".runs.jsonl.gz", ".failure.json"))
        if any(path.exists() for path in (output, directory, manifest_path, raw_path, failure_path)):
            raise ValueError("epoch exists; keep original failure/observations and choose fresh paths")
        recipe = fixed_recipe(); source = args.source.resolve()
        programs = {"workload": args.workload.resolve(), "runner": args.runner.resolve()}
        repositories = {"ogi_phylo": source, "libogi": args.libogi_source.resolve(), "ckit": args.ckit_source.resolve()}
        executables = {key: identity(path) | {"build": build_identity(path)} for key, path in programs.items()}
        sources = {key: source_identity(path) for key, path in repositories.items()}
        binding = immediate_binding(args.summary.resolve(), source, args.baseline_directory.resolve())
        output.parent.mkdir(parents=True, exist_ok=True); directory.mkdir()
        manifest = {"schema": SCHEMA, "status": "prepared", "started_utc": datetime.now(timezone.utc).isoformat(),
            "recipe": recipe, "configurations": CONFIGURATIONS, "executables": executables, "sources": sources,
            "input_binding": binding, "observations": [], "raw_records": 0, "platform": platform.platform(),
            "cpu_affinity": sorted(os.sched_getaffinity(0)),
            "proof_policy": "actual discovered rows versus independent graph DFS; live sample/working/trials/scores/RNG/publications/final graph fields/genomes versus separately owned direct controls; source before/after exact existing field/genome stream; held result A through run B",
            "measurement_policy": "four P4 single paired development children; command/API phase attribution interleaved with direct/proof work, not isolated product latency/RSS; process RSS includes two direct result owners and proof buffers; quota != allocation != VA != RSS",
            "scope_limits": "both large inputs are canonical trees; tiny tests supply independent DAG-choice/Sankoff controls; large direct controls share kernels; no biology, statistical timing, allocator-win or production claim",
            "failure_policy": "retain original terminal packet before validation and stop; never overwrite/restart/redraw the epoch"}
        with manifest_path.open("x") as stream:
            stream.write(json.dumps(manifest, indent=2, sort_keys=True) + "\n")
        owned = True; raw = gzip.open(raw_path, "xt", encoding="utf-8")

        def save():
            manifest_path.write_text(json.dumps(manifest, indent=2, sort_keys=True) + "\n")

        def recheck():
            for key, path in programs.items():
                if identity(path) | {"build": build_identity(path)} != executables[key]:
                    raise ValueError("frozen executable/build changed")
            for key, path in repositories.items():
                now = source_identity(path)
                if any(now[field] != sources[key][field] for field in ("commit", "source_sha256")):
                    raise ValueError("frozen source code changed")
            if immediate_binding(args.summary.resolve(), source, args.baseline_directory.resolve()) != binding:
                raise ValueError("frozen immediate source/state/compact binding changed")

        references = {}; rows = []; manifest["status"] = "running"; save()
        for config in CONFIGURATIONS:
            dataset = config["dataset"]; actual = binding["datasets"][dataset]
            prefix = directory / f"{dataset}-{config['storage']}-workers-4"
            command = [str(programs["workload"]), "--input", actual["source"]["path"], "--source-state", actual["canonical_state"]["path"],
                "--roots", ",".join(map(str, actual["roots"])), "--storage", config["storage"], "--export-prefix", str(prefix)]
            packet = run_command(command, programs["runner"], recipe["timeout_seconds"], recipe["address_space_bytes"])
            manifest["raw_records"] += 1
            raw.write(json.dumps({"raw_sequence": manifest["raw_records"], "configuration": config, **packet}, sort_keys=True) + "\n"); raw.flush(); save()
            science = check_packet(packet, config, actual); artifacts = audit_artifacts(prefix, actual)
            if dataset in references:
                old_science, old_artifacts = references[dataset]
                if science != old_science:
                    raise ValueError("actual scientific observations differ across backings")
                for suffix in ARTIFACTS[:-1]:  # Resource lifecycle bytes legitimately differ.
                    if not files_equal(Path(artifacts[suffix]["path"]), Path(old_artifacts[suffix]["path"])):
                        raise ValueError(f"actual science/inventory/output bytes differ across backings: {suffix}")
            else:
                references[dataset] = science, artifacts
            manifest["observations"].append({"configuration": config, "raw_sequence": manifest["raw_records"], "science": science, "artifacts": artifacts})
            rows.append(config | packet["metrics"] | packet["native_measurements"]); save()
            print(f"verified {dataset}-{config['storage']}-P4 command-attribution={packet['metrics']['resident_command_attribution_seconds']}s paired={packet['native_measurements']['process_wall_seconds']}s", flush=True)
            recheck()
        raw.close(); raw = None
        columns = ("dataset", "storage", "workers", "resident_command_attribution_seconds", "resident_load_seconds", "resident_sample_seconds", "resident_inventory_seconds", "resident_inventory_reuse_seconds", "direct_controls_seconds", "proof_export_seconds", "cleanup_seconds", "paired_total_seconds", "process_wall_seconds", "peak_rss_kib", "workspace_owned_live_bytes", "workspace_peak_upper_bound_bytes", "owned_tracked_copy_bytes", "owned_allocations", "unique_covered_leaves", "source_leaves")
        with output.open("x", newline="") as stream:
            writer = csv.DictWriter(stream, fieldnames=columns, delimiter="\t"); writer.writeheader()
            for row in rows:
                writer.writerow({key: row[key] for key in columns})
        manifest.update(status="complete", completed_utc=datetime.now(timezone.utc).isoformat(), raw_identity=identity(raw_path), output_identity=identity(output)); save()
        print(f"complete: {output}"); return 0
    except Exception as failure:
        if raw is not None:
            raw.close()
        if owned:
            manifest.update(status="failed", failure=str(failure), failed_utc=datetime.now(timezone.utc).isoformat())
            manifest_path.write_text(json.dumps(manifest, indent=2, sort_keys=True) + "\n")
            failure_path.write_text(json.dumps({"error": str(failure), "traceback": traceback.format_exc()}, indent=2) + "\n")
        print(f"Campaign35 failed: {failure}", file=sys.stderr); return 1


if __name__ == "__main__":
    raise SystemExit(main())
