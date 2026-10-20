#!/usr/bin/env python3
"""Campaign36: two finite paired graph-drop/quota-recovery observations.

The compact immediate C35 summary selects unchanged source bytes and one state.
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
SCHEMA = "ogi-phylo-larch3-graph-drop-measurement-v1"
CONFIGURATIONS = [dict(dataset="full20b", storage=storage, workers=4) for storage in ("chain", "cdra")]
ROOTS = [13, 19, 26, 40]
SEEDS = (2718, 31415, 161803)
ARTIFACTS = ("result-c.pb", "trials.tsv", "jobs.tsv", "inventory.tsv", "lifecycle.tsv")
EXACT = ("independent_inventory", "exact_live_direct_controls", "source_sample_held_b_preserved",
    "source_field_genome_stream", "rejected_admission_no_work", "exact_drop_release",
    "same_slot_fresh_generation", "stale_handle_old_drop_replay", "inventory_atlas_reuse_views", "zero_owned_after_cleanup")
GIB = 1 << 30
NO_SLOT = (1 << 32) - 1
LIFECYCLE = (("sampled", 4*GIB, 2), ("run-a-begin", 77*(GIB//8), 2),
    ("run-a-finish", 77*(GIB//8), 3), ("run-a-retire", 6*GIB, 3),
    ("run-b-begin", 93*(GIB//8), 3), ("run-b-finish", 93*(GIB//8), 4), ("run-b-retire", 8*GIB, 4),
    ("run-c-reject-before", 8*GIB, 4), ("run-c-reject-after", 8*GIB, 4),
    ("drop-a-before", 8*GIB, 4), ("drop-a-after", 6*GIB, 3),
    ("run-c-begin", 93*(GIB//8), 3), ("run-c-finish", 93*(GIB//8), 4), ("run-c-retire", 8*GIB, 4),
    ("old-a-stale-replay-before", 8*GIB, 4), ("old-a-stale-replay-after", 8*GIB, 4))


def fixed_recipe():
    return {"sample_seed": 1979, "sample_id": 12, "roots": ROOTS, "query": {"cursor": 0, "min_leaves": 32,
        "max_leaves": 2048, "scan_nodes": 4096, "limit": 4}, "search_seeds": list(SEEDS),
        "runs": 3, "waves_per_run": 1, "trials_per_wave": 2, "width": 4, "publication_stride": 1,
        "valid_trials": 24, "search_queries": 36, "publications": 12, "occurrences_per_result": 5,
        "children": 2, "warmups": 0, "preparation_children": 0, "artifacts_per_child": 5,
        "rejected_c_requested_bytes": 109*(GIB//8), "drop_quota_bytes": 2*GIB,
        "timeout_seconds": 1200, "address_space_bytes": 256 << 30,
        "main_bytes": 4*GIB, "aggregate_bytes": 12*GIB, "output_bytes": 2*GIB}


def keyed_seed(seed, logical):
    """Literal existing restart policy, not independent SPR/Fitch mathematics."""
    mask = (1 << 64) - 1
    value = (seed + 0x9E3779B97F4A7C15 * (logical + 1)) & mask
    value = ((value ^ (value >> 30)) * 0xBF58476D1CE4E5B9) & mask
    value = ((value ^ (value >> 27)) * 0x94D049BB133111EB) & mask
    return value ^ (value >> 31)


def audit_transcripts(trials, jobs, roots):
    """Recorded transition consistency, not an independent biological oracle."""
    if len(trials) != 24 or {(int(row["run"]), int(row["id"]), int(row["trial"])) for row in trials} != {
            (run, logical, trial) for run in range(3) for logical in range(12, 16) for trial in range(2)}:
        raise ValueError("trial transcript omits/duplicates finite run/trajectory rows")
    if len(jobs) != 12 or {(int(row["run"]), int(row["id"])) for row in jobs} != {(run, logical) for run in range(3) for logical in range(12, 16)}:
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
    """Audit actual owner/counter snapshots, not only native pass flags."""
    if len(rows) != len(LIFECYCLE):
        raise ValueError("drop lifecycle has missing/extra phases")
    for row, (name, quota, count) in zip(rows, LIFECYCLE):
        if row["phase"] != name or int(row["reserved_bytes"]) != quota or int(row["objects"]) != count or int(row["loads"]) != 1:
            raise ValueError("drop/recovery owner reservation differs from frozen phases")
        if not 0 < int(row["main_current"]) <= int(row["owned_bytes"]) <= quota:
            raise ValueError("invalid unique owner/reservation observation")
        if any(not value.isdigit() for key, value in row.items() if key != "phase"):
            raise ValueError("invalid actual lifecycle counter/handle observation")
    phases = {row["phase"]: row for row in rows}
    for run in ("a", "b", "c"):
        selected = [phases[f"run-{run}-{part}"] for part in ("begin", "finish", "retire")]
        if len({row["run_generation"] for row in selected}) != 1 or int(selected[2]["owned_bytes"]) >= int(selected[1]["owned_bytes"]):
            raise ValueError("run generation changed early or retirement did not release private charges")
    generations = [int(phases[f"run-{run}-begin"]["run_generation"]) for run in ("a", "b", "c")]
    if any(after != before + 1 for before, after in zip(generations, generations[1:])):
        raise ValueError("rejected admission or reuse incorrectly changed run generation")
    for first, second in (("run-c-reject-before", "run-c-reject-after"), ("old-a-stale-replay-before", "old-a-stale-replay-after")):
        if {key: value for key, value in phases[first].items() if key != "phase"} != {key: value for key, value in phases[second].items() if key != "phase"}:
            raise ValueError("rejected begin/stale drop/replay mutated actual counters, owners or handles")
    before, after = phases["drop-a-before"], phases["drop-a-after"]
    main_release = int(before["main_current"]) - int(after["main_current"])
    owned_release = int(before["owned_bytes"]) - int(after["owned_bytes"])
    private_release = owned_release - main_release
    if not 0 < main_release < owned_release or private_release <= 0:
        raise ValueError("graph/private budget drop did not release actual owned charges")
    if before["main_allocations"] != after["main_allocations"] or before["main_copies"] != after["main_copies"]:
        raise ValueError("drop unexpectedly allocated/copied graph data")
    if int(before["a_slot"]) == NO_SLOT or int(after["a_slot"]) != NO_SLOT or int(after["a_generation"]) != 0:
        raise ValueError("drop did not release its graph name/slot")
    b = phases["run-b-finish"]
    b_identity = b["b_slot"], b["b_generation"]
    if int(b["b_slot"]) == NO_SLOT or int(b["b_generation"]) < 1:
        raise ValueError("held B has no valid graph identity")
    for row in rows[5:]:
        if (row["b_slot"], row["b_generation"]) != b_identity:
            raise ValueError("dropping/reusing A changed independent held B handle")
    a = phases["run-a-finish"]
    a_identity = a["a_slot"], a["a_generation"]
    for name in ("run-a-retire", "run-b-begin", "run-b-finish", "run-b-retire", "run-c-reject-before", "run-c-reject-after", "drop-a-before"):
        row = phases[name]
        if (row["a_slot"], row["a_generation"]) != a_identity:
            raise ValueError("A handle changed before its explicit drop")
    replacement = phases["run-c-finish"]
    if replacement["a_slot"] != a["a_slot"] or int(replacement["a_generation"]) != int(a["a_generation"]) + 1:
        raise ValueError("C did not reuse dropped A slot/name with the next generation")
    for name in ("run-c-retire", "old-a-stale-replay-before", "old-a-stale-replay-after"):
        row = phases[name]
        if (row["a_slot"], row["a_generation"]) != (replacement["a_slot"], replacement["a_generation"]):
            raise ValueError("old A/stale replay changed replacement C handle")
    held_b = int(after["owned_bytes"]) - int(after["main_current"])
    held_bc = int(phases["run-c-retire"]["owned_bytes"]) - int(phases["run-c-retire"]["main_current"])
    if not 0 < held_b < held_bc:
        raise ValueError("independent B/C result charges did not survive")
    return {"drop_private_released_bytes": private_release, "drop_main_released_bytes": main_release,
        "drop_owned_released_bytes": owned_release, "old_a_slot": int(a["a_slot"]), "old_a_generation": int(a["a_generation"]),
        "new_c_slot": int(replacement["a_slot"]), "new_c_generation": int(replacement["a_generation"])}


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


def immediate_binding(summary_path, source):
    """Select only full20B PB/state from one compact immediate C35 summary."""
    summary = json.loads(summary_path.read_text())
    if summary.get("campaign") != 35 or summary["recipe"]["sample_seed"] != 1979 or summary["recipe"]["sample_id"] != 12:
        raise ValueError("matching immediate compact Campaign35 summary required")
    old = summary["inputs"]["full20b"]
    if old["roots"] != ROOTS or old["leaves"] != 588825 or old["unique_covered_leaves"] != 374:
        raise ValueError("frozen full20B sampled-runtime roots/coverage changed")
    actual = identity((source / old["path"]).resolve())
    state = identity((ARCHIVE / old["read_only_state"]["path"]).resolve())
    if any(actual[key] != old[key] for key in ("bytes", "sha256")) or any(state[key] != old["read_only_state"][key] for key in ("bytes", "sha256")):
        raise ValueError("actual immediate full20B source/state bytes changed")
    with Path(state["path"]).open("rb") as stream:
        header = stream.read(96)
    if len(header) != 96 or struct.unpack_from("<Q", header)[0] != 0x314554415453334C:
        raise ValueError("read-only field/genome baseline version is invalid")
    nodes, edges = struct.unpack_from("<QQ", header, 80)
    if (nodes, edges) != (772581, 772580):
        raise ValueError("frozen source-tree geometry changed")
    return {"compact_summary": identity(summary_path), "source": actual, "canonical_state": state,
        "roots": ROOTS, "root_leaf_counts": [211, 68, 95, 204], "leaves": 588825,
        "unique_covered_leaves": 374, "source_and_sample_nodes": nodes, "source_and_sample_edges": edges}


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


def audit_disjoint_attribution(values):
    attributed = sum(phase(values, key) for key in ("resident_command_attribution", "direct_controls", "proof_export", "cleanup"))
    if attributed > phase(values, "paired_total") + 1e-6:
        raise ValueError("disjoint command/control/proof/cleanup attribution exceeds paired wall")


def check_packet(packet, config, binding):
    if packet["returncode"] or packet["timed_out"]:
        raise RuntimeError(f"original graph-drop child failed: {packet['command']}: {packet['stderr']}")
    native = packet["native_measurements"]
    for key in ("process_wall_seconds", "peak_rss_kib", "user_seconds", "system_seconds"):
        value = float(native.get(key, "nan"))
        if not math.isfinite(value) or value < 0:
            raise ValueError("native wait4 observation absent/invalid")
    values = packet["metrics"]
    if values.get("schema") != "ogi-phylo-larch3-graph-drop-v1" or values.get("storage") != config["storage"]:
        raise ValueError("wrong/missing graph-drop observation schema/storage")
    if any(values.get(key) != "pass" for key in EXACT):
        raise ValueError("native exact lifetime/scientific controls did not complete")
    for key, expected in {"workers": 4, "sample_seed": 1979, "sample_id": 12, "seed_a": 2718, "seed_b": 31415,
            "seed_c": 161803, "load_count": 1, "completed_trials": 24, "queries": 36, "publications": 12, "exhausted": 0,
            "run_a_occurrences": 5, "run_b_occurrences": 5, "run_c_occurrences": 5, "workspace_reserved_bytes": 8*GIB,
            "source_nodes": binding["source_and_sample_nodes"], "source_edges": binding["source_and_sample_edges"],
            "source_leaves": binding["leaves"], "unique_covered_leaves": 374, "inventory_examined": 41, "inventory_next_cursor": 41,
            "rejected_begin_requested_bytes": 109*(GIB//8), "aggregate_limit_bytes": 12*GIB, "direct_released_a_bytes": 0}.items():
        required(values, key, expected)
    if values.get("roots") != ",".join(map(str, ROOTS)) or sum(required(values, key) for key in ("accepted", "ties", "worse")) != 24:
        raise ValueError("actual runtime roots/decision counts differ")
    phases = ("resident_load", "resident_sample", "resident_inventory", "resident_inventory_reuse",
        "resident_rejected_begin_prepare", "resident_rejected_begin_dispatch", "resident_drop_prepare", "resident_drop_dispatch") + tuple(
        f"run_{run}_{part}" for run in ("a", "b", "c") for part in ("begin", "advance", "finish", "retire"))
    attributed = sum(phase(values, key) for key in phases)
    whole, command = phase(values, "paired_total"), phase(values, "resident_command_attribution")
    for key in ("direct_controls", "proof_export", "cleanup", "inventory_prepare", "inventory_scan"):
        phase(values, key)
    audit_disjoint_attribution(values)
    if abs(attributed-command) > 1e-7 or command > whole+1e-7 or whole > float(native["process_wall_seconds"])+1e-6:
        raise ValueError("mixed paired-command/native phase accounting differs")
    for key in ("workspace_owned_live_bytes", "main_budget_peak_bytes", "workspace_peak_upper_bound_bytes",
            "owned_tracked_copy_bytes", "owned_allocations", "proof_peak_bytes", "drop_private_released_bytes",
            "drop_main_released_bytes", "drop_owned_released_bytes", "direct_held_result_b_bytes", "direct_held_result_c_bytes"):
        if required(values, key) < 1:
            raise ValueError("missing positive lifetime/resource observation")
    if int(values["workspace_owned_live_bytes"]) > 8*GIB:
        raise ValueError("unique retained ownership exceeds final reservation")
    science_keys = ("roots", "source_nodes", "source_edges", "source_leaves", "unique_covered_leaves",
        "completed_trials", "queries", "publications", "accepted", "ties", "worse",
        "run_a_final_nodes", "run_a_final_edges", "run_b_final_nodes", "run_b_final_edges", "run_c_final_nodes", "run_c_final_edges")
    return {key: values[key] for key in science_keys}


def read_table(path):
    with Path(path).open(newline="") as stream:
        return list(csv.DictReader(stream, delimiter="\t"))


def corroborate_metrics(metrics, jobs, lifecycle, observations):
    """Actual transcript records corroborate native scalar summaries."""
    actual = observations | {key: sum(int(row[key]) for row in jobs) for key in ("accepted", "ties", "worse")}
    actual.update(workspace_owned_live_bytes=int(lifecycle[-1]["owned_bytes"]),
        workspace_reserved_bytes=int(lifecycle[-1]["reserved_bytes"]))
    for key, observed in actual.items():
        required(metrics, key, observed)


def audit_artifacts(prefix, binding, metrics):
    artifacts = {suffix: identity(Path(str(prefix)+"."+suffix)) for suffix in ARTIFACTS}
    jobs = read_table(artifacts["jobs.tsv"]["path"])
    lifecycle = read_table(artifacts["lifecycle.tsv"]["path"])
    audit_transcripts(read_table(artifacts["trials.tsv"]["path"]), jobs, binding["roots"])
    audit_inventory(read_table(artifacts["inventory.tsv"]["path"]), binding)
    actual = audit_lifecycle(lifecycle)
    corroborate_metrics(metrics, jobs, lifecycle, actual)
    return artifacts


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("workload", "runner", "output", "evidence-directory"):
        parser.add_argument("--"+key, type=Path, required=True)
    parser.add_argument("--source", type=Path, default=Path(__file__).resolve().parents[1])
    parser.add_argument("--summary", type=Path, default=Path(__file__).resolve().parents[1]/"results/campaign35-summary.json")
    parser.add_argument("--libogi-source", type=Path, default=Path("/home/ogi-agent/github/libogi"))
    parser.add_argument("--ckit-source", type=Path, default=Path("/home/ogi-agent/github/ckit"))
    args = parser.parse_args(); manifest = raw = None; owned = False
    try:
        output, directory = archived(args.output), archived(args.evidence_directory)
        manifest_path, raw_path, failure_path = (Path(str(output)+suffix) for suffix in (".manifest.json", ".runs.jsonl.gz", ".failure.json"))
        if any(path.exists() for path in (output, directory, manifest_path, raw_path, failure_path)):
            raise ValueError("epoch exists; retain original attempts and choose fresh paths")
        recipe = fixed_recipe(); source = args.source.resolve()
        programs = {"workload": args.workload.resolve(), "runner": args.runner.resolve()}
        repositories = {"ogi_phylo": source, "libogi": args.libogi_source.resolve(), "ckit": args.ckit_source.resolve()}
        executables = {key: identity(path)|{"build": build_identity(path)} for key, path in programs.items()}
        sources = {key: source_identity(path) for key, path in repositories.items()}
        binding = immediate_binding(args.summary.resolve(), source)
        output.parent.mkdir(parents=True, exist_ok=True); directory.mkdir()
        manifest = {"schema": SCHEMA, "status": "prepared", "started_utc": datetime.now(timezone.utc).isoformat(),
            "recipe": recipe, "configurations": CONFIGURATIONS, "executables": executables, "sources": sources,
            "input_binding": binding, "observations": [], "raw_records": 0, "platform": platform.platform(),
            "cpu_affinity": sorted(os.sched_getaffinity(0)),
            "proof_policy": "actual inventory versus independent DFS; live sample/working/trials/scores/RNG/publications/results versus independently owned direct controls; source complete field/genome stream before/after; actual admission/drop/reuse/counter/handle transcripts and held B through C",
            "measurement_policy": "two P4 single paired children; mixed command/API attribution interleaved with direct/proof work, not isolated product latency/RSS; process RSS includes independent sample/B+C results and proof buffers; quota != allocation != VA != RSS",
            "scope_limits": "large source is a canonical tree; tiny controls exercise diversity/algorithm semantics; large controls share kernels and establish lifetime/adapter equivalence; only C is newly exported/cross-backing compared as native bytes",
            "failure_policy": "retain original packet before validation, stop and keep failure; never overwrite/restart/redraw epoch"}
        with manifest_path.open("x") as stream:
            stream.write(json.dumps(manifest, indent=2, sort_keys=True)+"\n")
        owned = True; raw = gzip.open(raw_path, "xt", encoding="utf-8")

        def save():
            manifest_path.write_text(json.dumps(manifest, indent=2, sort_keys=True)+"\n")

        def recheck():
            for key, path in programs.items():
                if identity(path)|{"build": build_identity(path)} != executables[key]:
                    raise ValueError("frozen executable/build changed")
            for key, path in repositories.items():
                now = source_identity(path)
                if any(now[field] != sources[key][field] for field in ("commit", "source_sha256")):
                    raise ValueError("frozen source code changed")
            if immediate_binding(args.summary.resolve(), source) != binding:
                raise ValueError("frozen immediate PB/state/compact binding changed")

        reference = None; rows = []; manifest["status"] = "running"; save()
        for config in CONFIGURATIONS:
            prefix = directory/f"full20b-{config['storage']}-workers-4"
            command = [str(programs["workload"]), "--input", binding["source"]["path"], "--source-state", binding["canonical_state"]["path"],
                "--roots", ",".join(map(str, ROOTS)), "--storage", config["storage"], "--export-prefix", str(prefix)]
            packet = run_command(command, programs["runner"], recipe["timeout_seconds"], recipe["address_space_bytes"])
            manifest["raw_records"] += 1
            raw.write(json.dumps({"raw_sequence": manifest["raw_records"], "configuration": config, **packet}, sort_keys=True)+"\n"); raw.flush(); save()
            science = check_packet(packet, config, binding); artifacts = audit_artifacts(prefix, binding, packet["metrics"])
            if reference:
                old_science, old_artifacts = reference
                if science != old_science:
                    raise ValueError("actual scientific observations differ across backings")
                for suffix in ARTIFACTS[:-1]:
                    if not files_equal(Path(artifacts[suffix]["path"]), Path(old_artifacts[suffix]["path"])):
                        raise ValueError(f"actual C/inventory/scientific bytes differ across backings: {suffix}")
            else:
                reference = science, artifacts
            manifest["observations"].append({"configuration": config, "raw_sequence": manifest["raw_records"], "science": science, "artifacts": artifacts})
            rows.append(config|packet["metrics"]|packet["native_measurements"]); save()
            print(f"verified full20b-{config['storage']}-P4 command-attribution={packet['metrics']['resident_command_attribution_seconds']}s paired={packet['native_measurements']['process_wall_seconds']}s", flush=True)
            recheck()
        raw.close(); raw = None
        columns = ("dataset", "storage", "workers", "resident_command_attribution_seconds", "resident_load_seconds", "resident_sample_seconds",
            "resident_inventory_seconds", "resident_rejected_begin_prepare_seconds", "resident_rejected_begin_dispatch_seconds", "resident_drop_prepare_seconds",
            "resident_drop_dispatch_seconds", "direct_controls_seconds", "proof_export_seconds", "cleanup_seconds", "paired_total_seconds",
            "process_wall_seconds", "peak_rss_kib", "workspace_owned_live_bytes", "workspace_peak_upper_bound_bytes", "owned_tracked_copy_bytes",
            "owned_allocations", "drop_private_released_bytes", "drop_main_released_bytes", "drop_owned_released_bytes", "unique_covered_leaves", "source_leaves")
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
            manifest_path.write_text(json.dumps(manifest, indent=2, sort_keys=True)+"\n")
            failure_path.write_text(json.dumps({"error": str(failure), "traceback": traceback.format_exc()}, indent=2)+"\n")
        print(f"Campaign36 failed: {failure}", file=sys.stderr); return 1


if __name__ == "__main__":
    raise SystemExit(main())

