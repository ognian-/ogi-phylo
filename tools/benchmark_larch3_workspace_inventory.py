#!/usr/bin/env python3
"""Campaign37: two finite copied workspace-inventory observations.

The compact immediate C36 summary selects unchanged source bytes and one state.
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
SCHEMA = "ogi-phylo-larch3-workspace-inventory-measurement-v1"
CONFIGURATIONS = [dict(dataset="full20b", storage=storage, workers=4) for storage in ("chain", "cdra")]
ROOTS = [13, 19, 26, 40]
SEED = 161803
ARTIFACTS = ("objects.tsv", "states.tsv", "trials.tsv", "jobs.tsv")
EXACT = ("exact_live_direct_controls", "source_field_genome_stream", "copied_inventory_preserved",
    "read_only_counters_views", "same_slot_fresh_generation", "source_helpers_retired_before_drop", "zero_owned_after_cleanup")
GIB = 1 << 30
NO_SLOT = (1 << 32) - 1
MASK = (1 << 64) - 1
# phase, graph count, optional run phase, private result quotas, run reservation.
CHECKPOINTS = (("empty", 0, None, 0, 0), ("loaded", 1, None, 0, 0), ("sampled", 2, None, 0, 0),
    ("ready", 2, 0, 0, 45*(GIB//8)), ("exhausted", 2, 2, 0, 45*(GIB//8)),
    ("parent-dropped", 1, 2, 0, 45*(GIB//8)), ("finalized", 2, 4, 2*GIB, 29*(GIB//8)),
    ("retired", 2, None, 2*GIB, 0), ("cleared", 0, None, 0, 0))
COUNTERS = ("owned", "reserved", "main_current", "main_allocations", "main_copies", "loads", "inspections", "objects",
    "session_allocations", "session_copies", "trials", "queries", "publications", "accepted", "ties", "worse", "exhausted",
    "private_current", "private_allocations", "private_copies")


def fixed_recipe():
    return {"sample_seed": 1979, "sample_id": 12, "roots": ROOTS, "search_seed": SEED,
        "runs": 1, "waves_per_run": 1, "trials_per_wave": 1, "width": 4, "publication_stride": 1,
        "valid_trials": 4, "search_queries": 8, "publications": 4, "occurrences_per_result": 5,
        "children": 2, "warmups": 0, "preparation_children": 0, "artifacts_per_child": 4,
        "new_pb_exports": 0, "new_state_exports": 0, "snapshot_checkpoints": 9, "graph_rows": 12, "run_rows": 4,
        "timeout_seconds": 1200, "address_space_bytes": 256 << 30, "main_bytes": 4*GIB,
        "aggregate_bytes": 12*GIB, "output_bytes": 2*GIB, "frontend_bytes": 16 << 20}


def numeric_rows(rows, text=()):
    for row in rows:
        for key, value in row.items():
            if key not in text and (not isinstance(value, str) or not value.isascii() or not value.isdigit() or int(value) > MASK):
                raise ValueError("invalid normalized unsigned record value")


def keyed_seed(seed, logical):
    """Existing keyed policy, not independent phylogenetic mathematics."""
    value = (seed + 0x9E3779B97F4A7C15 * (logical + 1)) & MASK
    value = ((value ^ (value >> 30)) * 0xBF58476D1CE4E5B9) & MASK
    value = ((value ^ (value >> 27)) * 0x94D049BB133111EB) & MASK
    return value ^ (value >> 31)


def rng_step(state):
    """Literal existing xorshift state transition; output multiplier not state."""
    state = state or 0x9E3779B97F4A7C15
    state ^= state >> 12
    state = (state ^ (state << 25)) & MASK
    return state ^ (state >> 27)


def audit_transcripts(trials, jobs, roots):
    """Check actual finite record/RNG/decision consistency, not a biology oracle."""
    numeric_rows([*trials, *jobs])
    if len(trials) != 4 or {(int(r["run"]), int(r["id"]), int(r["trial"])) for r in trials} != {(0, i, 0) for i in range(12, 16)}:
        raise ValueError("trial transcript omits/duplicates the four finite trajectories")
    if len(jobs) != 4 or {(int(r["run"]), int(r["id"])) for r in jobs} != {(0, i) for i in range(12, 16)}:
        raise ValueError("job transcript omits/duplicates finite trajectories")
    by_id = {int(r["id"]): r for r in trials}
    for job in jobs:
        logical = int(job["id"])
        expected = {"root": roots[logical-12], "seed": SEED, "trials": 1, "queries": 2, "exhausted": 0,
            "prior_score": 0, "prior_ua": 0, "publication_requested": 1, "publication_phase": 2, "committed": 1}
        if any(int(job[key]) != value for key, value in expected.items()):
            raise ValueError("job differs from frozen one-wave search/publication recipe")
        state, score, ua = (int(job[key]) for key in ("initial_rng", "initial_score", "initial_ua"))
        if state != keyed_seed(SEED, logical) or score > int(job["original_score"]):
            raise ValueError("initial keyed RNG or actual initial DP score is invalid")
        trial = by_id[logical]
        if tuple(int(trial[key]) for key in ("state_before", "incumbent", "incumbent_ua")) != (state, score, ua):
            raise ValueError("actual trial RNG/score/UA chain is broken")
        candidate, decision, attempts, invalid = (int(trial[key]) for key in ("candidate", "accepted", "attempts", "invalid"))
        if decision not in (0, 1) or bool(decision) != (candidate < score) or not 1 <= attempts <= 1000 or invalid != attempts-1:
            raise ValueError("trial violates strict acceptance or bounded valid-proposal policy")
        for _ in range(2*attempts):
            state = rng_step(state)
        if int(trial["state_after"]) != state:
            raise ValueError("trial RNG state does not include exactly two draws per proposal")
        accepted, ties, worse = int(candidate < score), int(candidate == score), int(candidate > score)
        if decision:
            score, ua = candidate, int(trial["candidate_ua"])
        if (state, score, ua) != tuple(int(job[key]) for key in ("final_rng", "final_score", "final_ua")):
            raise ValueError("actual trial does not reach final RNG/score/UA")
        if (accepted, ties, worse) != tuple(int(job[key]) for key in ("accepted", "ties", "worse")):
            raise ValueError("job decisions differ from actual trial record")


def normalized_objects(rows):
    """Allocator-independent copied scientific identities, not private charges."""
    return [{key: value for key, value in row.items() if key not in ("private_owned_bytes", "private_reserved_bytes")} for row in rows]


def audit_inventory(objects, states, binding):
    numeric_rows(objects, ("phase", "type", "name"))
    numeric_rows(states, ("phase",))
    if len(objects) != 16 or sum(r["type"] == "graph" for r in objects) != 12 or sum(r["type"] == "run" for r in objects) != 4:
        raise ValueError("copied object transcript differs from twelve graph/four run rows")
    if len(states) != 9 or [r["phase"] for r in states] != [x[0] for x in CHECKPOINTS]:
        raise ValueError("copied inventory has missing/extra/reordered checkpoints")
    if [r["phase"] for r in objects] != [name for name, graphs, run, _, _ in CHECKPOINTS for _ in range(graphs+(run is not None))]:
        raise ValueError("object rows are not in checkpoint order")
    grouped = {name: [r for r in objects if r["phase"] == name] for name, *_ in CHECKPOINTS}
    tree_identity = None; source_identity = None; run_identity = None; replacement_identity = None
    for state, (name, count, phase, private_quota, run_quota) in zip(states, CHECKPOINTS):
        graphs = [r for r in grouped[name] if r["type"] == "graph"]
        runs = [r for r in grouped[name] if r["type"] == "run"]
        if len(graphs) != count or len(runs) != (phase is not None) or int(state["graph_count"]) != count or int(state["has_run"]) != (phase is not None):
            raise ValueError("actual copied row count/run presence differs")
        if [int(r["slot"]) for r in graphs] != sorted({int(r["slot"]) for r in graphs}) or any(int(r["slot"]) >= 16 or int(r["generation"]) < 1 for r in graphs):
            raise ValueError("graphs are not in unique physical-slot order")
        if any(state["before_"+key] != state["after_"+key] for key in COUNTERS):
            raise ValueError("read-only inventory changed actual accounting/allocation/copy/science counters")
        expected = {"main_reserved_bytes": 4*GIB, "private_reserved_bytes": private_quota, "run_reserved_bytes": run_quota,
            "reserved_bytes": 4*GIB+private_quota+run_quota, "aggregate_limit_bytes": 12*GIB,
            "load_count": 0 if name == "empty" else 1, "inspection_count": 0}
        if any(int(state[key]) != value for key, value in expected.items()):
            raise ValueError("copied owner reservation/load/inspection accounting differs from recipe")
        summary = {key: int(state[key]) for key in ("main_owned_bytes", "private_owned_bytes", "run_owned_bytes", "owned_bytes")}
        if summary["owned_bytes"] != sum(summary[key] for key in ("main_owned_bytes", "private_owned_bytes", "run_owned_bytes")) or summary["owned_bytes"] > int(state["reserved_bytes"]):
            raise ValueError("shared main/private/unique run accounting does not sum once")
        for key, observed in (("owned", summary["owned_bytes"]), ("reserved", int(state["reserved_bytes"])),
                ("main_current", summary["main_owned_bytes"]), ("loads", int(state["load_count"])), ("inspections", 0), ("objects", count)):
            if int(state["before_"+key]) != observed:
                raise ValueError("copied summary does not match actual before/after counters")
        if sum(int(r["private_owned_bytes"]) for r in graphs) != summary["private_owned_bytes"] or sum(int(r["private_reserved_bytes"]) for r in graphs) != private_quota:
            raise ValueError("private graph rows do not match single summary charges")
        if int(state["before_private_current"]) != summary["private_owned_bytes"] or any(
                bool(int(state["before_"+key])) != bool(private_quota) for key in ("private_allocations", "private_copies")):
            raise ValueError("actual private-result counters do not follow graph lifetime")
        if name in ("empty", "cleared"):
            if summary["owned_bytes"] or any(int(state["before_"+key]) for key in ("trials", "queries", "publications")):
                raise ValueError("empty/cleared inventory retains actual graph/science ownership")
        elif not 0 < summary["main_owned_bytes"] <= summary["owned_bytes"]:
            raise ValueError("live workspace lacks actual main-backed storage")
        if bool(summary["run_owned_bytes"]) != (phase is not None):
            raise ValueError("unique run-owned bytes do not follow run lifetime")
        for row in graphs:
            private = int(row["private_budget"])
            if int(row["run_phase"]) != 255 or int(row["source_slot"]) != NO_SLOT or int(row["source_generation"]) != 0:
                raise ValueError("graph row contains invented run metadata")
            if private not in (0, 1) or bool(private) != (int(row["kind"]) == 2) or (not private and (int(row["private_owned_bytes"]) or int(row["private_reserved_bytes"]))):
                raise ValueError("main-backed graph has invented exclusive attribution")
            identity = tuple(row[key] for key in ("name", "slot", "generation", "kind", "nodes", "edges", "mutations", "load_number"))
            if row["name"] == "tree":
                if int(row["kind"]) != 1 or int(row["load_number"]) or (int(row["nodes"]), int(row["edges"])) != (binding["source_and_sample_nodes"], binding["source_and_sample_edges"]):
                    raise ValueError("sampled tree metadata changed")
                tree_identity = tree_identity or identity
                if identity != tree_identity:
                    raise ValueError("unrelated sampled tree row changed across lifecycle")
            elif row["name"] == "source" and name in ("loaded", "sampled", "ready", "exhausted"):
                if int(row["kind"]) != 0 or int(row["load_number"]) != 1 or (int(row["nodes"]), int(row["edges"])) != (binding["source_and_sample_nodes"], binding["source_and_sample_edges"]):
                    raise ValueError("loaded source copied row changed")
                source_identity = source_identity or identity
                if identity != source_identity:
                    raise ValueError("loaded source metadata changed before its drop")
            elif row["name"] == "source" and name in ("finalized", "retired"):
                if int(row["kind"]) != 2 or int(row["load_number"]) or not private or int(row["private_reserved_bytes"]) != 2*GIB or int(row["private_owned_bytes"]) <= 0:
                    raise ValueError("replacement source is not an independently budgeted merged result")
                if (row["slot"], int(row["generation"])) != (source_identity[1], int(source_identity[2])+1):
                    raise ValueError("replacement did not reuse old source name/slot with fresh generation")
                replacement_identity = replacement_identity or identity
                if identity != replacement_identity:
                    raise ValueError("merged result row changed after run retirement")
            else:
                raise ValueError("unexpected graph name/kind at copied checkpoint")
        expected_names = [] if count == 0 else ["source"] if name == "loaded" else ["tree"] if name == "parent-dropped" else ["source", "tree"]
        if sorted(r["name"] for r in graphs) != sorted(expected_names):
            raise ValueError("graph names differ from frozen lifecycle")
        expected_science = (0, 0, 0) if phase in (None, 0) else (4, 8, 4)
        if tuple(int(state["before_"+key]) for key in ("trials", "queries", "publications")) != expected_science or int(state["before_exhausted"]):
            raise ValueError("inventory changed/completes unexpected scientific work")
        if runs:
            row = runs[0]
            if row["name"] != "search" or int(row["run_phase"]) != phase or int(row["slot"]) != NO_SLOT or int(row["kind"]) != 3:
                raise ValueError("copied run name/kind/phase is invalid")
            identity = tuple(row[key] for key in ("name", "generation", "source_slot", "source_generation"))
            run_identity = run_identity or identity
            if identity != run_identity or (row["source_slot"], row["source_generation"]) != tree_identity[1:3]:
                raise ValueError("retained run identity/source changed or borrowed loaded parent")
            if any(int(row[key]) for key in ("nodes", "edges", "mutations", "load_number", "private_budget", "private_owned_bytes", "private_reserved_bytes")):
                raise ValueError("run row invents graph/private-result charges")
        elif any(int(state["before_"+key]) for key in ("session_allocations", "session_copies", "accepted", "ties", "worse", "exhausted")):
            raise ValueError("retired/absent run still reports session counters")
    by_phase = {r["phase"]: r for r in states}
    exhausted, dropped = by_phase["exhausted"], by_phase["parent-dropped"]
    if not 0 < int(dropped["main_owned_bytes"]) < int(exhausted["main_owned_bytes"]):
        raise ValueError("loaded-parent drop did not release its actual main charges")
    if dropped["run_owned_bytes"] != exhausted["run_owned_bytes"] or any(dropped["before_"+key] != exhausted["before_"+key] for key in ("main_allocations", "main_copies", "session_allocations", "session_copies", "trials", "queries", "publications", "accepted", "ties", "worse", "exhausted")):
        raise ValueError("parent drop changed run/scientific or allocation/copy records")
    final, retired = by_phase["finalized"], by_phase["retired"]
    if final["private_owned_bytes"] != retired["private_owned_bytes"] or int(retired["owned_bytes"]) >= int(final["owned_bytes"]):
        raise ValueError("retirement lost result storage or failed to release run ownership")
    if any(final["before_"+key] != retired["before_"+key] for key in ("private_current", "private_allocations", "private_copies")):
        raise ValueError("retirement mutated independently owned result budget counters")
    return {"old_source_slot": int(source_identity[1]), "old_source_generation": int(source_identity[2]),
        "new_result_slot": int(replacement_identity[1]), "new_result_generation": int(replacement_identity[2]),
        "copied_source_kind": int(source_identity[3]), "copied_source_nodes": int(source_identity[4]),
        "final_nodes": int(replacement_identity[4]), "final_edges": int(replacement_identity[5]),
        "owned_allocations": int(final["before_session_allocations"])+int(final["before_private_allocations"]),
        "owned_tracked_copy_bytes": int(final["before_session_copies"])+int(final["before_private_copies"]),
        "workspace_owned_live_bytes": int(retired["owned_bytes"]), "workspace_reserved_bytes": int(retired["reserved_bytes"])}

def archived(path):
    path = Path(path).resolve()
    if not path.is_relative_to(ARCHIVE.resolve()):
        raise ValueError("all new bulk observations must be outside Git in ogi-phylo-results")
    return path



def immediate_binding(summary_path, source):
    """Only Campaign36's immediate input entry; never follow historical links."""
    summary = json.loads(summary_path.read_text())
    if summary.get("campaign") != 36 or summary["recipe"]["sample_seed"] != 1979 or summary["recipe"]["sample_id"] != 12:
        raise ValueError("matching compact immediate Campaign36 summary required")
    old = summary["input"]
    if old["roots"] != ROOTS or old["leaves"] != 588825 or old["unique_covered_leaves"] != 374 or old["root_leaf_counts"] != [211, 68, 95, 204]:
        raise ValueError("frozen source/sample root identities changed")
    actual = identity((source/old["path"]).resolve())
    state = identity((ARCHIVE/old["read_only_state"]["path"]).resolve())
    if any(actual[k] != old[k] for k in ("bytes", "sha256")) or any(state[k] != old["read_only_state"][k] for k in ("bytes", "sha256")):
        raise ValueError("actual immediate source/state bytes changed")
    with Path(state["path"]).open("rb") as stream:
        header = stream.read(96)
    if len(header) != 96 or struct.unpack_from("<Q", header)[0] != 0x314554415453334C or struct.unpack_from("<QQ", header, 80) != (772581, 772580) or (old["nodes"], old["edges"]) != (772581, 772580):
        raise ValueError("bound canonical source state/geometry is invalid")
    return {"compact_summary": identity(summary_path), "source": actual, "canonical_state": state, "roots": ROOTS,
        "root_leaf_counts": [211, 68, 95, 204], "leaves": 588825, "unique_covered_leaves": 374,
        "source_and_sample_nodes": 772581, "source_and_sample_edges": 772580}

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
        raise RuntimeError(f"original inventory child failed: {packet['command']}: {packet['stderr']}")
    native = packet["native_measurements"]
    for key in ("process_wall_seconds", "peak_rss_kib", "user_seconds", "system_seconds"):
        if not math.isfinite(float(native.get(key, "nan"))) or float(native[key]) < 0:
            raise ValueError("native wait4 observation absent/invalid")
    values = packet["metrics"]
    if values.get("schema") != "ogi-phylo-larch3-workspace-inventory-v1" or values.get("storage") != config["storage"] or any(values.get(key) != "pass" for key in EXACT):
        raise ValueError("native observation schema/storage/exact controls incomplete")
    for key, expected in {"workers": 4, "sample_seed": 1979, "sample_id": 12, "search_seed": SEED, "load_count": 1,
            "completed_trials": 4, "queries": 8, "publications": 4, "exhausted": 0, "occurrences": 5,
            "source_nodes": binding["source_and_sample_nodes"], "source_edges": binding["source_and_sample_edges"],
            "source_leaves": binding["leaves"], "workspace_reserved_bytes": 6*GIB}.items():
        required(values, key, expected)
    if values.get("roots") != ",".join(map(str, ROOTS)) or sum(required(values, key) for key in ("accepted", "ties", "worse")) != 4:
        raise ValueError("runtime roots or decision count differs")
    components = ("resident_load", "resident_sample", "resident_begin", "resident_advance", "resident_drop", "resident_finish", "resident_retire", "resident_objects")
    if abs(sum(phase(values, key) for key in components)-phase(values, "resident_command_attribution")) > 1e-7:
        raise ValueError("command phase attribution does not sum")
    audit_disjoint_attribution(values)
    if phase(values, "paired_total") > float(native["process_wall_seconds"])+1e-6:
        raise ValueError("paired attribution exceeds native process wall")
    for key in ("workspace_owned_live_bytes", "workspace_peak_upper_bound_bytes", "main_budget_peak_bytes",
            "frontend_peak_bytes", "owned_tracked_copy_bytes", "owned_allocations", "active_session_retained_virtual_bytes"):
        if required(values, key) < 1:
            raise ValueError("positive resource observation missing")
    return {key: values[key] for key in ("roots", "source_nodes", "source_edges", "source_leaves", "completed_trials", "queries",
        "publications", "accepted", "ties", "worse", "final_nodes", "final_edges", "occurrences", "old_source_slot",
        "old_source_generation", "new_result_slot", "new_result_generation")}


def read_table(path):
    with Path(path).open(newline="") as stream:
        return list(csv.DictReader(stream, delimiter="\t"))


def corroborate_metrics(metrics, jobs, states, observed):
    actual = observed | {key: sum(int(row[key]) for row in jobs) for key in ("accepted", "ties", "worse")}
    for key, value in actual.items():
        required(metrics, key, value)
    for state in states:
        phase = state["phase"]
        if phase in ("exhausted", "parent-dropped", "finalized"):
            for key in ("accepted", "ties", "worse"):
                if int(state["before_"+key]) != actual[key]:
                    raise ValueError("inventory scientific counters differ from actual job decisions")


def audit_artifacts(prefix, binding, metrics):
    artifacts = {suffix: identity(Path(str(prefix)+"."+suffix)) for suffix in ARTIFACTS}
    trials, jobs, objects, states = (read_table(artifacts[suffix]["path"]) for suffix in ("trials.tsv", "jobs.tsv", "objects.tsv", "states.tsv"))
    audit_transcripts(trials, jobs, binding["roots"])
    observed = audit_inventory(objects, states, binding)
    corroborate_metrics(metrics, jobs, states, observed)
    return artifacts


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("workload", "runner", "output", "evidence-directory"):
        parser.add_argument("--"+key, type=Path, required=True)
    parser.add_argument("--source", type=Path, default=Path(__file__).resolve().parents[1])
    parser.add_argument("--summary", type=Path, default=Path(__file__).resolve().parents[1]/"results/campaign36-summary.json")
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
            "proof_policy": "copied metadata/accounting against actual graph/run owners and read-only counter/view records; live sample/working/trial/score/UA/RNG/publication/final payload against independent direct owners; full source field/genome stream before/after search BEFORE intentional parent drop",
            "measurement_policy": "two P4 single paired children; command/API attribution interleaved with direct/proof work, not isolated product latency/RSS; RSS includes independently owned direct sample/final result, copied metadata and read-only baseline work; quota != actual allocation != VA != RSS",
            "scope_limits": "large source is a canonical tree; ready/exhausted/finalized only, active/failed are tiny-test scope; live controls share scientific kernels, not independent biology; zero new PB/state exports, no independently retained large output-byte claim",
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
                for suffix in ("trials.tsv", "jobs.tsv"):
                    if not files_equal(Path(artifacts[suffix]["path"]), Path(old_artifacts[suffix]["path"])):
                        raise ValueError(f"actual scientific transcript bytes differ across backings: {suffix}")
                if normalized_objects(read_table(artifacts["objects.tsv"]["path"])) != normalized_objects(read_table(old_artifacts["objects.tsv"]["path"])):
                    raise ValueError("copied scientific object identities differ across backings")
            else:
                reference = science, artifacts
            manifest["observations"].append({"configuration": config, "raw_sequence": manifest["raw_records"], "science": science, "artifacts": artifacts})
            rows.append(config|packet["metrics"]|packet["native_measurements"]); save()
            print(f"verified full20b-{config['storage']}-P4 command-attribution={packet['metrics']['resident_command_attribution_seconds']}s paired={packet['native_measurements']['process_wall_seconds']}s", flush=True)
            recheck()
        raw.close(); raw = None
        columns = ("dataset", "storage", "workers", "resident_command_attribution_seconds", "resident_load_seconds",
            "resident_sample_seconds", "resident_objects_seconds", "resident_begin_seconds", "resident_advance_seconds",
            "resident_drop_seconds", "resident_finish_seconds", "resident_retire_seconds", "direct_controls_seconds",
            "proof_export_seconds", "cleanup_seconds", "paired_total_seconds", "process_wall_seconds", "peak_rss_kib",
            "workspace_owned_live_bytes", "workspace_reserved_bytes", "workspace_peak_upper_bound_bytes",
            "owned_tracked_copy_bytes", "owned_allocations", "completed_trials", "queries", "publications", "accepted", "ties", "worse")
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
        print(f"Campaign37 failed: {failure}", file=sys.stderr); return 1


if __name__ == "__main__":
    raise SystemExit(main())


