#!/usr/bin/env python3
"""Campaign38: two finite typed native save/projected-reload observations.

The compact immediate C37 summary selects unchanged source bytes and one state.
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
import re
import struct
import sys
import traceback

from benchmark_loaders import build_identity, source_identity
from benchmark_spr import files_equal, identity, run_command



ARCHIVE = Path("/home/ogi-agent/github/ogi-phylo-results")
SCHEMA = "ogi-phylo-larch3-save-reload-measurement-v1"
CONFIGURATIONS = [dict(dataset="full20b", storage=storage, workers=4) for storage in ("chain", "cdra")]
ROOTS = [13, 19, 26, 40]
SEED = 161803
GIB = 1 << 30
NO_SLOT = (1 << 32)-1
MASK = (1 << 64)-1
ARTIFACTS = ("resident.pb", "trials.tsv", "jobs.tsv", "lifecycle.tsv")
EXACT = ("exact_live_direct_controls", "source_sample_result_preserved", "source_field_genome_stream",
    "save_read_only_counters_views", "consumed_save_replay", "projected_reload_reference", "normal_reload_validation", "zero_owned_after_cleanup")
PHASES = ("save-before", "save-after", "save-replay", "retired", "reloaded", "cleared")
COUNTERS = ("owned", "reserved", "main_current", "main_allocations", "main_copies", "loads", "inspections", "objects",
    "session_allocations", "session_copies", "trials", "queries", "publications", "accepted", "ties", "worse", "exhausted",
    "private_current", "private_allocations", "private_copies")
GRAPH_FIELDS = ("slot", "generation", "kind", "nodes", "edges", "mutations", "load")
SAVE_FIELDS = ("nodes", "edges", "mutations", "alleles", "encoded_bytes", "bytes_written", "write_calls",
    "buffer_bytes", "scratch_charge_bytes", "allocations", "tracked_copy_bytes", "total_ns")
SAVE_PATTERN = re.compile(r"saved result handle=(?P<slot>[0-9]+):(?P<generation>[0-9]+)" +
    "".join(" "+key+r"=(?P<"+key+r">[0-9]+)" for key in SAVE_FIELDS))


def fixed_recipe():
    return {"sample_seed": 1979, "sample_id": 12, "roots": ROOTS, "search_seed": SEED, "runs": 1,
        "waves_per_run": 1, "trials_per_wave": 1, "width": 4, "publication_stride": 1,
        "valid_trials": 4, "search_queries": 8, "publications": 4, "occurrences_per_result": 5,
        "children": 2, "source_loads": 1, "resident_reloads": 1, "final_load_count": 2, "typed_saves": 1,
        "consumed_save_replays": 1, "warmups": 0, "preparation_children": 0, "artifacts_per_child": 4,
        "new_pb_exports": 1, "new_state_exports": 0, "lifecycle_rows": 6,
        "timeout_seconds": 1200, "address_space_bytes": 256 << 30, "main_bytes": 4*GIB,
        "aggregate_bytes": 12*GIB, "output_bytes": 2*GIB, "frontend_bytes": 16 << 20,
        "proof_scratch_cap_bytes": 256 << 20, "typed_writer_limit_bytes": 128 << 10}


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



def graph_identity(row, name):
    return tuple(int(row[name+"_"+key]) for key in GRAPH_FIELDS)


def audit_lifecycle(rows, binding):
    """Actual six-row counters/owners, not only native pass flags."""
    numeric_rows(rows, ("phase",))
    if len(rows) != 6 or [row["phase"] for row in rows] != list(PHASES):
        raise ValueError("save/reload lifecycle omits/adds/reorders frozen phases")
    before = rows[0]
    for row in rows[1:3]:
        if {k:v for k,v in row.items() if k != "phase"} != {k:v for k,v in before.items() if k != "phase"}:
            raise ValueError("typed save/consumed replay changed actual workspace/science records")
    identities = {}
    for i, row in enumerate(rows):
        live_run = i < 3
        empty = i == 5
        quota = 77*(GIB//8) if live_run else 4*GIB if empty else 6*GIB
        expected = {"reserved": quota, "main_reserved": 4*GIB, "private_reserved": 0 if empty else 2*GIB,
            "run_reserved": 29*(GIB//8) if live_run else 0, "objects": 0 if empty else 4 if i == 4 else 3,
            "loads": 2 if i >= 4 else 1, "inspections": 0, "has_run": int(live_run),
            "run_phase": 4 if live_run else 255, "run_generation": 1 if live_run else 0,
            "run_source_slot": 1 if live_run else NO_SLOT, "run_source_generation": 1 if live_run else 0}
        if any(int(row[key]) != value for key, value in expected.items()):
            raise ValueError("save/reload actual count/phase/handle/reservation differs from recipe")
        if int(row["owned"]) != sum(int(row[k]) for k in ("main_current", "private_current", "run_owned")) or int(row["owned"]) > quota:
            raise ValueError("actual shared main/private/run ownership does not sum once")
        if bool(int(row["run_owned"])) != live_run:
            raise ValueError("run-owned storage does not follow explicit retirement")
        if empty:
            if any(int(row[key]) for key in ("owned", "main_current", "private_current", "private_allocations", "private_copies")):
                raise ValueError("cleared workflow retains graph/result ownership")
        elif not 0 < int(row["main_current"]) < int(row["owned"]) or any(int(row[k]) <= 0 for k in ("private_current", "private_allocations", "private_copies")):
            raise ValueError("live source/sample/result has no actual main/private storage")
        for key, expected_science in (("trials",4), ("queries",8), ("publications",4)):
            if int(row[key]) != (expected_science if live_run else 0):
                raise ValueError("save/reload changed scientific counters or repeated search")
        if int(row["exhausted"]) or (not live_run and any(int(row[k]) for k in ("session_allocations", "session_copies", "accepted", "ties", "worse"))):
            raise ValueError("absent run retains science counters or completed trials exhausted")
        for name, slot, kind, load in (("source",0,0,1), ("tree",1,1,0), ("result",2,2,0), ("reloaded",3,0,2)):
            identity = graph_identity(row,name)
            present = not empty and (name != "reloaded" or i == 4)
            if not present:
                if identity != (NO_SLOT,0,255,0,0,0,0):
                    raise ValueError("absent graph retains invented copied metadata")
                continue
            if identity[:3] != (slot,1,kind) or identity[6] != load or identity[3] < 1 or identity[4] < 1:
                raise ValueError("actual graph kind/name-slot/generation/load identity differs")
            if name in ("source","tree") and identity[3:5] != (binding["source_and_sample_nodes"],binding["source_and_sample_edges"]):
                raise ValueError("source/sample geometry changed")
            identities[name] = identities.get(name,identity)
            if identity != identities[name]:
                raise ValueError("save/reload changed an existing graph row")
        if i == 4 and graph_identity(row,"reloaded")[3:5] != graph_identity(row,"result")[3:5]:
            # Mutation/allele pool layout is not archival identity; the explicit
            # live projected oracle checks the encoded per-edge ordered values.
            raise ValueError("actual full20B reload topology counts differ from saved result")
    retired, reloaded, cleared = rows[3:]
    if not int(retired["owned"]) < int(before["owned"]) or not int(retired["main_current"]) < int(before["main_current"]):
        raise ValueError("retirement did not release session/controller owner charges")
    for row in (retired,reloaded):
        if any(row[key] != before[key] for key in ("private_current","private_allocations","private_copies")):
            raise ValueError("save/reload/retirement mutated independent saved result budget")
    if any(retired[key] != before[key] for key in ("main_allocations","main_copies")):
        raise ValueError("session retirement unexpectedly allocates/copies main graph payload")
    if int(reloaded["owned"]) <= int(retired["owned"]) or int(reloaded["main_current"]) <= int(retired["main_current"]) or int(reloaded["main_allocations"]) <= int(retired["main_allocations"]) or int(reloaded["main_copies"]) < int(retired["main_copies"]):
        raise ValueError("resident reload did not acquire its independently owned graph")
    if any(cleared[key] != reloaded[key] for key in ("main_allocations","main_copies")):
        raise ValueError("clear unexpectedly allocated/copied graph payload")
    return {"workspace_owned_live_bytes": int(reloaded["owned"]), "workspace_reserved_bytes": int(reloaded["reserved"]),
        "final_nodes": identities["result"][3], "final_edges": identities["result"][4], "final_mutations": identities["result"][5],
        "reloaded_nodes": identities["reloaded"][3], "reloaded_edges": identities["reloaded"][4], "reloaded_mutations": identities["reloaded"][5],
        "owned_allocations": int(reloaded["main_allocations"])+int(before["session_allocations"])-int(before["main_allocations"])+int(reloaded["private_allocations"]),
        "owned_tracked_copy_bytes": int(reloaded["main_copies"])+int(before["session_copies"])-int(before["main_copies"])+int(reloaded["private_copies"])}


def audit_save_response(values, pb_bytes, result_identity=(2,1)):
    match = SAVE_PATTERN.fullmatch(values.get("save_response",""))
    if not match:
        raise ValueError("actual committed save response is missing/malformed")
    row = match.groupdict(); numeric_rows([row])
    if (int(row["slot"]),int(row["generation"])) != result_identity:
        raise ValueError("committed save response identifies the wrong resident graph")
    for key in SAVE_FIELDS:
        required(values,"save_"+key,int(row[key]))
    expected = {"buffer_bytes":65536, "scratch_charge_bytes":65552, "allocations":1,
        "tracked_copy_bytes":0, "encoded_bytes":pb_bytes, "bytes_written":pb_bytes}
    if any(int(row[key]) != value for key,value in expected.items()) or pb_bytes <= 0 or int(row["write_calls"]) < (pb_bytes+65535)//65536:
        raise ValueError("actual writer staging/allocation/write/file observations differ")
    for key in ("nodes","edges","mutations","alleles"):
        required(values,"reloaded_"+key,int(row[key]))
    if int(row["total_ns"])/1e9 > phase(values,"resident_save_dispatch")+1e-9:
        raise ValueError("writer attempt time exceeds typed save phase")
    required(values,"resident_pb_bytes",pb_bytes)
    return {key:int(row[key]) for key in SAVE_FIELDS}


def archived(path):
    path = Path(path).resolve()
    if not path.is_relative_to(ARCHIVE.resolve()):
        raise ValueError("all new bulk observations must be outside Git in ogi-phylo-results")
    return path



def immediate_binding(summary_path, source):
    """Only Campaign37's immediate input entry; never follow historical links."""
    summary = json.loads(summary_path.read_text())
    if summary.get("campaign") != 37 or summary["recipe"]["sample_seed"] != 1979 or summary["recipe"]["sample_id"] != 12:
        raise ValueError("matching compact immediate Campaign37 summary required")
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
    attributed = sum(phase(values, key) for key in ("resident_command_attribution", "direct_controls", "proof_tsv", "cleanup"))
    if attributed > phase(values, "paired_total") + 1e-6:
        raise ValueError("disjoint command/control/proof/cleanup attribution exceeds paired wall")




def check_packet(packet, config, binding):
    if packet["returncode"] or packet["timed_out"]:
        raise RuntimeError(f"original save/reload child failed: {packet['command']}: {packet['stderr']}")
    native = packet["native_measurements"]
    for key in ("process_wall_seconds","peak_rss_kib","user_seconds","system_seconds"):
        value = float(native.get(key,"nan"))
        if not math.isfinite(value) or value < 0:
            raise ValueError("native wait4 observation absent/invalid")
    values = packet["metrics"]
    if values.get("schema") != "ogi-phylo-larch3-save-reload-v1" or values.get("storage") != config["storage"] or any(values.get(key) != "pass" for key in EXACT):
        raise ValueError("native save/reload schema/storage/exact controls incomplete")
    for key, expected in {"workers":4,"sample_seed":1979,"sample_id":12,"search_seed":SEED,"load_count":2,"completed_trials":4,
            "queries":8,"publications":4,"exhausted":0,"occurrences":5,"workspace_reserved_bytes":6*GIB,
            "source_nodes":binding["source_and_sample_nodes"],"source_edges":binding["source_and_sample_edges"],"source_leaves":binding["leaves"]}.items():
        required(values,key,expected)
    if values.get("roots") != ",".join(map(str,ROOTS)) or sum(required(values,k) for k in ("accepted","ties","worse")) != 4:
        raise ValueError("actual roots/decision counts differ")
    components = ("resident_load","resident_sample","resident_begin","resident_advance","resident_finish",
        "resident_save_prepare","resident_save_dispatch","resident_save_replay","resident_retire","resident_reload")
    if abs(sum(phase(values,key) for key in components)-phase(values,"resident_command_attribution")) > 1e-7:
        raise ValueError("typed command/API phase attribution does not sum")
    audit_disjoint_attribution(values)
    if phase(values,"paired_total") > float(native["process_wall_seconds"])+1e-6:
        raise ValueError("paired attribution exceeds actual native process wall")
    for key in ("workspace_owned_live_bytes","workspace_peak_upper_bound_bytes","main_budget_peak_bytes","frontend_memory_budget_peak_bytes",
            "proof_memory_peak_bytes","owned_tracked_copy_bytes","owned_allocations","active_session_retained_virtual_bytes"):
        if required(values,key) < 1:
            raise ValueError("positive distinct owner/resource observation absent")
    return {key:values[key] for key in ("roots","source_nodes","source_edges","source_leaves","completed_trials","queries","publications",
        "accepted","ties","worse","final_nodes","final_edges","final_mutations","reloaded_nodes","reloaded_edges","reloaded_mutations","reloaded_alleles","occurrences")}


def read_table(path):
    with Path(path).open(newline="") as stream:
        return list(csv.DictReader(stream,delimiter="\t"))


def corroborate_metrics(values, jobs, lifecycle, observed):
    actual = observed | {key:sum(int(row[key]) for row in jobs) for key in ("accepted","ties","worse")}
    for key,value in actual.items():
        required(values,key,value)
    for row in lifecycle[:3]:
        if any(int(row[key]) != actual[key] for key in ("accepted","ties","worse")):
            raise ValueError("save lifecycle scientific counters differ from actual job decisions")


def audit_artifacts(prefix,binding,values):
    artifacts = {suffix:identity(Path(str(prefix)+"."+suffix)) for suffix in ARTIFACTS}
    trials,jobs,lifecycle = (read_table(artifacts[suffix]["path"]) for suffix in ("trials.tsv","jobs.tsv","lifecycle.tsv"))
    audit_transcripts(trials,jobs,binding["roots"])
    observed = audit_lifecycle(lifecycle,binding)
    corroborate_metrics(values,jobs,lifecycle,observed)
    audit_save_response(values,artifacts["resident.pb"]["bytes"],(int(lifecycle[0]["result_slot"]),int(lifecycle[0]["result_generation"])))
    return artifacts


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("workload", "runner", "output", "evidence-directory"):
        parser.add_argument("--"+key, type=Path, required=True)
    parser.add_argument("--source", type=Path, default=Path(__file__).resolve().parents[1])
    parser.add_argument("--summary", type=Path, default=Path(__file__).resolve().parents[1]/"results/campaign37-summary.json")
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
            "proof_policy": "live sample/working/trial/score/UA/RNG/publication/final payload against separate direct owners; source complete field/genome stream before/after full workflow; one typed save actual response/metrics versus actual PB, unchanged owner/science/view state, consumed replay, sessions retired before explicit reload; independent expected projected-wire fields from live direct result",
            "measurement_policy": "two P4 single paired children; typed command/API attribution interleaved with direct/proof work, not isolated product latency/RSS; RSS includes live source/sample/result/reload, separate direct sample/final, parser/baseline/256MiB-cap proof scratch and transient writer; graph quota != actual allocation != VA != RSS",
            "scope_limits": "large source is a canonical tree; finalized save only, other kinds/phases/failures are tiny-test scope; live controls share scientific kernels, not independent biology; one actual resident PB/child compared exactly across backings, projected reload is not full metadata/genome archival fidelity or atomic/durable publication",
            "failure_policy": "retain original packet before validation, stop and keep failure including any NEW partial output from a failed save; failed command prefix is not filesystem rollback; never overwrite/restart/redraw epoch"}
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
                for suffix in ("resident.pb", "trials.tsv", "jobs.tsv"):
                    if not files_equal(Path(artifacts[suffix]["path"]), Path(old_artifacts[suffix]["path"])):
                        raise ValueError(f"actual scientific transcript bytes differ across backings: {suffix}")
            else:
                reference = science, artifacts
            manifest["observations"].append({"configuration": config, "raw_sequence": manifest["raw_records"], "science": science, "artifacts": artifacts})
            rows.append(config|packet["metrics"]|packet["native_measurements"]); save()
            print(f"verified full20b-{config['storage']}-P4 command-attribution={packet['metrics']['resident_command_attribution_seconds']}s paired={packet['native_measurements']['process_wall_seconds']}s", flush=True)
            recheck()
        raw.close(); raw = None
        columns = ("dataset", "storage", "workers", "resident_command_attribution_seconds", "resident_load_seconds",
            "resident_sample_seconds", "resident_begin_seconds", "resident_advance_seconds", "resident_finish_seconds",
            "resident_save_prepare_seconds", "resident_save_dispatch_seconds", "resident_save_replay_seconds", "resident_retire_seconds",
            "resident_reload_seconds", "direct_controls_seconds", "proof_tsv_seconds", "cleanup_seconds", "paired_total_seconds",
            "process_wall_seconds", "peak_rss_kib", "workspace_owned_live_bytes", "workspace_reserved_bytes",
            "workspace_peak_upper_bound_bytes", "proof_memory_peak_bytes", "owned_tracked_copy_bytes", "owned_allocations",
            "save_encoded_bytes", "save_write_calls", "save_scratch_charge_bytes", "completed_trials", "queries", "publications",
            "accepted", "ties", "worse")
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
        print(f"Campaign38 failed: {failure}", file=sys.stderr); return 1


if __name__ == "__main__":
    raise SystemExit(main())



