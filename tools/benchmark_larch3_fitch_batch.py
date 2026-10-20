#!/usr/bin/env python3
"""Campaign39: four finite repeated-input resident Fitch-batch observations.

One canonical real10k tree, four independently owned outputs per invocation.
No history walk, preparations, warmups, PB/state exports, or performance gate.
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
from benchmark_spr import identity, run_command


ARCHIVE = Path("/home/ogi-agent/github/ogi-phylo-results")
INPUT = Path("/home/ogi-agent/github/ogi-phylo/build/workloads/campaign4/real-10k.native.pb")
INPUT_BYTES = 956827
INPUT_SHA256 = "6a6dcf1723af523d406a11b048ecb144993e88938c1bc9d28861351483fef9a8"
SCHEMA = "ogi-phylo-larch3-fitch-batch-measurement-v1"
MIB = 1 << 20
MASK = (1 << 64)-1
NO_SLOT = (1 << 32)-1
CONFIGURATIONS = [dict(dataset="real10k", storage=storage, workers=workers)
    for storage in ("chain", "cdra") for workers in (1, 4)]
ARTIFACTS = ("jobs.tsv", "lifecycle.tsv")
PHASES = ("before-fitch", "after-fitch", "replay", "cleared")
NAMES = ("source", "tree", "out_0", "out_1", "out_2", "out_3")
GRAPH_FIELDS = ("slot", "generation", "kind", "nodes", "edges", "mutations", "load",
    "private_current", "private_limit", "private_allocations", "private_copies")
COUNTERS = ("objects", "loads", "inspections", "main_current", "main_limit", "main_peak",
    "main_allocations", "main_copies", "private_current", "private_reserved", "private_peak_sum",
    "private_allocations", "private_copies", "owned", "reserved", "aggregate", "has_run")
SUMMARY_FIELDS = ("count", "initialized_sources", "published", "reserved_bytes", "submitted", "succeeded", "failed", "cancelled",
    "workers_requested", "workers_used", "peak_active_job_lifetimes", "initialization_ns", "batch_ns", "controller_limit_bytes",
    "controller_current_bytes", "controller_peak_bytes", "controller_scratch_peak_bytes", "controller_allocations", "controller_tracked_copy_bytes")
JOB_FIELDS = ("status", "nodes", "edges", "leaves", "active_sites", "source_score", "source_ua_score", "score", "ua_score", "mutations",
    "alleles", "tiles", "dp_passes", "node_site_cells", "edge_site_cells", "leaf_lookups", "workspace_bytes", "payload_copied_bytes", "reassignment_ns",
    "validation_score", "validation_ua_score", "validation_node_site_cells", "validation_edge_site_cells", "validation_ns",
    "output_limit_bytes", "output_current_bytes", "output_peak_bytes", "output_scratch_peak_bytes", "output_allocations", "output_tracked_copy_bytes")
JOB_COLUMNS = ("id", "source_slot", "source_generation", "slot", "generation") + JOB_FIELDS
LIFECYCLE_COLUMNS = ("phase",) + COUNTERS + tuple(name+"_"+field for name in NAMES for field in GRAPH_FIELDS)
SCIENCE_FIELDS = JOB_FIELDS[:16] + JOB_FIELDS[19:23]
EXACT = ("four_independent_outputs", "repeated_source_handle", "exact_live_direct_fitch", "exact_scientific_work_report",
    "source_sample_genomes_preserved", "consumed_replay_no_effect", "unique_workspace_accounting", "zero_owned_after_cleanup")
COMMAND_PHASES = ("resident_load", "resident_sample", "resident_fitch_prepare", "resident_fitch_dispatch", "resident_fitch_replay")


def fixed_recipe():
    return {"children": 4, "sample_seed": 1979, "sample_id": 12, "resident_loads": 1, "resident_samples": 1,
        "batch_jobs": 4, "distinct_input_handles": 1, "independent_outputs": 4, "direct_serial_outputs": 1,
        "typed_command": "fitch(out,tree,tree,tree,tree);", "consumed_replays": 1,
        "job_rows": 4, "lifecycle_rows": 4, "artifacts_per_child": 2, "new_pb_exports": 0, "new_state_exports": 0,
        "warmups": 0, "preparation_children": 0, "timeout_seconds": 300, "address_space_bytes": 256 << 30,
        "main_bytes": 512*MIB, "output_bytes": 128*MIB, "controller_bytes": 32*MIB, "aggregate_bytes": 2048*MIB,
        "frontend_bytes": 16*MIB, "reference_bytes": 128*MIB, "direct_sample_bytes": 128*MIB, "direct_output_bytes": 128*MIB,
        "direct_initialization_bytes": 32*MIB, "tile_sites": 16, "site_limit": 1000000, "node_site_work_limit": 1000000000}


def numeric_rows(rows, text=()):
    for row in rows:
        for key, value in row.items():
            if key not in text and (not isinstance(value, str) or not value.isascii() or not value.isdigit() or int(value) > MASK):
                raise ValueError("invalid normalized unsigned record value")


def columns(rows, expected):
    if any(set(row) != set(expected) for row in rows):
        raise ValueError("actual transcript fields differ from the fixed schema")


def input_binding(path):
    """One direct input identity only; no compact/historical manifest traversal."""
    path = Path(path).resolve()
    actual = identity(path)
    if path != INPUT.resolve() or actual["bytes"] != INPUT_BYTES or actual["sha256"] != INPUT_SHA256:
        raise ValueError("frozen canonical real10k input path/bytes/hash changed")
    return {"source": actual, "nodes": 13299, "edges": 13298, "leaves": 9984, "mutations": 17054,
        "reference_bytes": 29903, "choice_groups": 0, "sample_seed": 1979, "sample_id": 12,
        "source_is_tree": True, "repeated_source_jobs": 4, "distinct_source_handles": 1}


def required(values, key, expected=None):
    value = values.get(key, "")
    if not isinstance(value, str) or not value.isascii() or not value.isdigit() or int(value) > MASK or (expected is not None and int(value) != expected):
        raise ValueError(f"native integer absent/different: {key}={value}, expected {expected}")
    return int(value)


def phase(values, key):
    value = float(values.get(key+"_seconds", "nan"))
    if not math.isfinite(value) or value < 0:
        raise ValueError(f"native phase wall absent/invalid: {key}")
    return value


def graph_identity(row, name):
    return tuple(int(row[name+"_"+field]) for field in GRAPH_FIELDS)


def audit_lifecycle(rows, binding):
    """Actual graph owners/counters and replay observations, not just flags."""
    columns(rows, LIFECYCLE_COLUMNS); numeric_rows(rows, ("phase",))
    if len(rows) != 4 or [row["phase"] for row in rows] != list(PHASES):
        raise ValueError("Fitch lifecycle omits/adds/reorders finite phases")
    if {k:v for k,v in rows[1].items() if k != "phase"} != {k:v for k,v in rows[2].items() if k != "phase"}:
        raise ValueError("consumed replay changed actual graph/owner/counter records")
    before, after, replay, cleared = rows
    for index,row in enumerate(rows):
        outputs = index in (1,2); clear = index == 3
        expected = {"objects": 0 if clear else 6 if outputs else 2, "loads": 1, "inspections": 0,
            "main_limit": 512*MIB, "private_reserved": 512*MIB if outputs else 0,
            "reserved": (1024 if outputs else 512)*MIB, "aggregate": 2048*MIB, "has_run": 0}
        if any(int(row[key]) != value for key,value in expected.items()):
            raise ValueError("actual Fitch counts/retained reservations differ from recipe")
        if int(row["owned"]) != int(row["main_current"])+int(row["private_current"]) or int(row["owned"]) > int(row["reserved"]):
            raise ValueError("actual main/private ownership does not sum once")
        if not 0 <= int(row["main_current"]) <= int(row["main_peak"]) <= 512*MIB:
            raise ValueError("actual main current/peak/limit is invalid")
        if clear:
            if any(int(row[key]) for key in ("owned", "main_current", "private_current", "private_peak_sum", "private_allocations", "private_copies")):
                raise ValueError("clear retains graph/private ownership")
        elif int(row["main_current"]) <= 0:
            raise ValueError("live resident graphs lack main owner charges")
        private_current = private_limits = private_allocations = private_copies = 0
        for i,name in enumerate(NAMES):
            present = not clear and (i < 2 or outputs)
            actual = graph_identity(row,name)
            if not present:
                if actual != (NO_SLOT,0,255,0,0,0,0,0,0,0,0):
                    raise ValueError("absent graph has invented identity/storage metadata")
                continue
            expected_kind = 0 if i == 0 else 1 if i == 1 else 3
            if actual[:3] != (i,1,expected_kind) or actual[3:5] != (binding["nodes"],binding["edges"]) or actual[6] != int(i == 0):
                raise ValueError("graph identity/kind/geometry/load differs from actual recipe")
            if i < 2:
                if actual[5] != binding["mutations"] or any(actual[7:]):
                    raise ValueError("source/sample mutation or shared-main accounting changed")
                if actual != graph_identity(before,name):
                    raise ValueError("Fitch/replay changed existing source/sample metadata")
            else:
                current, limit, allocations, copies = actual[7:]
                if limit != 128*MIB or not 0 < current <= limit or allocations < 1 or copies < 1:
                    raise ValueError("Fitch output lacks distinct actual private owner charges")
                private_current += current; private_limits += limit
                private_allocations += allocations; private_copies += copies
        if (private_current,private_limits,private_allocations,private_copies) != tuple(int(row[key]) for key in ("private_current","private_reserved","private_allocations","private_copies")):
            raise ValueError("private output ownership/allocation/copy sum differs")
        if not private_current <= int(row["private_peak_sum"]) <= private_limits:
            raise ValueError("actual private owner-peak envelope is invalid")
    if int(after["main_current"]) <= int(before["main_current"]) or int(after["main_allocations"]) <= int(before["main_allocations"]):
        raise ValueError("publication did not acquire resident output descriptors")
    if after["main_copies"] != before["main_copies"] or int(after["main_peak"]) < int(before["main_peak"]):
        raise ValueError("publication copied shared-main payload or lost its historical peak")
    if any(cleared[key] != after[key] for key in ("main_allocations","main_copies","main_peak")):
        raise ValueError("clear allocated/copied main payload or erased historical observations")
    return {"workspace_owned_live_bytes": int(after["owned"]), "workspace_reserved_bytes": int(after["reserved"]),
        "main_budget_peak_bytes": int(after["main_peak"]),
        "cumulative_graph_allocations": int(after["main_allocations"])+int(after["private_allocations"]),
        "cumulative_graph_tracked_copy_bytes": int(after["main_copies"])+int(after["private_copies"])}


def audit_jobs(jobs, lifecycle, values, binding):
    """Check exact reported Fitch work/owners, not independent phylogenetic math."""
    columns(jobs, JOB_COLUMNS); numeric_rows(jobs)
    if len(jobs) != 4 or [int(row["id"]) for row in jobs] != list(range(4)):
        raise ValueError("Fitch job transcript omits/duplicates/reorders the four jobs")
    signatures = []
    for i,row in enumerate(jobs):
        actual = {key:int(value) for key,value in row.items()}
        expected = {"source_slot":1,"source_generation":1,"slot":i+2,"generation":1,"status":2,
            "nodes":binding["nodes"],"edges":binding["edges"],"leaves":binding["leaves"],"dp_passes":2,"output_limit_bytes":128*MIB}
        if any(actual[key] != value for key,value in expected.items()):
            raise ValueError("reported source/output identities or frozen job geometry differ")
        if not 0 < actual["active_sites"] <= fixed_recipe()["site_limit"] or not 0 <= actual["ua_score"] <= actual["score"] <= actual["source_score"] or actual["source_ua_score"] > actual["source_score"]:
            raise ValueError("actual active-site/minimum/UA score observations are invalid")
        expected_work = {"tiles":2*((actual["active_sites"]+15)//16),"node_site_cells":2*actual["nodes"]*actual["active_sites"],
            "edge_site_cells":2*actual["edges"]*actual["active_sites"],"leaf_lookups":2*actual["leaves"]*actual["active_sites"],
            "validation_node_site_cells":actual["nodes"]*actual["active_sites"],"validation_edge_site_cells":actual["edges"]*actual["active_sites"],
            "mutations":actual["score"],"alleles":actual["score"],"validation_score":actual["score"],"validation_ua_score":actual["ua_score"]}
        if any(actual[key] != value for key,value in expected_work.items()):
            raise ValueError("actual two-pass/verification work or exact score record is inconsistent")
        if not 0 < actual["output_current_bytes"] <= actual["output_peak_bytes"] <= actual["output_limit_bytes"] or not 0 < actual["output_scratch_peak_bytes"] <= actual["output_peak_bytes"]:
            raise ValueError("actual per-output current/scratch/peak/limit is inconsistent")
        if any(actual[key] < 1 for key in ("workspace_bytes","payload_copied_bytes","output_allocations","output_tracked_copy_bytes")):
            raise ValueError("actual Fitch work/resource observations are missing")
        if actual["workspace_bytes"] > actual["output_peak_bytes"] or actual["payload_copied_bytes"] > actual["output_tracked_copy_bytes"]:
            raise ValueError("reported workspace/payload work exceeds the actual charged owner")
        for field in ("current", "allocations", "copies"):
            key = {"current":"output_current_bytes","allocations":"output_allocations","copies":"output_tracked_copy_bytes"}[field]
            if actual[key] != int(lifecycle[1][f"out_{i}_private_{field}"]):
                raise ValueError("actual retained output accounting differs from the attempt report")
        if actual["mutations"] != int(lifecycle[1][f"out_{i}_mutations"]):
            raise ValueError("actual retained graph mutation count differs from the attempt report")
        for key in ("nodes","edges","leaves","active_sites","source_score","source_ua_score","score","ua_score","mutations","alleles","dp_passes"):
            required(values,"direct_"+key,actual[key])
        signatures.append({key:actual[key] for key in SCIENCE_FIELDS})
    if any(signature != signatures[0] for signature in signatures[1:]):
        raise ValueError("four repeated-input jobs disagree on exact scientific work")
    if sum(int(row["output_peak_bytes"]) for row in jobs) != int(lifecycle[1]["private_peak_sum"]):
        raise ValueError("attempt output peaks differ from the actual private-owner envelope")
    envelope = int(lifecycle[1]["main_peak"])+int(lifecycle[1]["private_peak_sum"])+required(values,"fitch_controller_peak_bytes")
    required(values,"workspace_peak_upper_bound_bytes",envelope)
    return signatures


def audit_disjoint_attribution(values):
    command = phase(values,"resident_command_attribution")
    if abs(sum(phase(values,key) for key in COMMAND_PHASES)-command) > 1e-7:
        raise ValueError("resident command attribution does not sum")
    total = sum(phase(values,key) for key in ("resident_command_attribution","direct_controls","proof_tsv","cleanup"))
    if total > phase(values,"paired_total")+1e-6:
        raise ValueError("disjoint command/control/proof/cleanup attribution exceeds paired wall")


def check_packet(packet, config, binding):
    if packet["returncode"] or packet["timed_out"]:
        raise RuntimeError(f"original Fitch-batch child failed: {packet['command']}: {packet['stderr']}")
    native = packet["native_measurements"]
    for key in ("process_wall_seconds","peak_rss_kib","user_seconds","system_seconds"):
        value = float(native.get(key,"nan"))
        if not math.isfinite(value) or value < 0:
            raise ValueError("native wait4 observation absent/invalid")
    values = packet["metrics"]
    if values.get("schema") != "ogi-phylo-larch3-fitch-batch-v1" or values.get("storage") != config["storage"] or any(values.get(key) != "pass" for key in EXACT):
        raise ValueError("native Fitch-batch schema/storage/exact controls incomplete")
    expected = {"workers":config["workers"],"sample_seed":1979,"sample_id":12,"load_count":1,
        "source_nodes":binding["nodes"],"source_edges":binding["edges"],"source_mutations":binding["mutations"],"reference_bytes":binding["reference_bytes"],
        "fitch_count":4,"fitch_initialized_sources":1,"fitch_published":4,"fitch_reserved_bytes":1056*MIB,
        "fitch_submitted":4,"fitch_succeeded":4,"fitch_failed":0,"fitch_cancelled":0,
        "fitch_workers_requested":config["workers"],"fitch_workers_used":config["workers"],
        "fitch_controller_limit_bytes":32*MIB,"fitch_controller_current_bytes":0,"workspace_reserved_bytes":1024*MIB}
    for key,value in expected.items():
        required(values,key,value)
    for key in SUMMARY_FIELDS:
        required(values,"fitch_"+key)
    if not 1 <= required(values,"fitch_peak_active_job_lifetimes") <= config["workers"]:
        raise ValueError("observed job-lifetime overlap exceeds the actual worker bound")
    peak = required(values,"fitch_controller_peak_bytes")
    if not 0 < peak <= 32*MIB or not 0 <= required(values,"fitch_controller_scratch_peak_bytes") <= peak or required(values,"fitch_controller_allocations") < 1:
        raise ValueError("actual reused controller budget observation is invalid")
    if sum(required(values,"fitch_"+key) for key in ("initialization_ns","batch_ns"))/1e9 > phase(values,"resident_fitch_dispatch")+1e-9:
        raise ValueError("actual initialization/batch execution exceeds typed dispatch")
    audit_disjoint_attribution(values)
    if phase(values,"paired_total") > float(native["process_wall_seconds"])+1e-6:
        raise ValueError("paired attribution exceeds actual native process wall")
    for key in ("workspace_owned_live_bytes","workspace_peak_upper_bound_bytes","main_budget_peak_bytes","cumulative_graph_allocations",
            "cumulative_graph_tracked_copy_bytes","graph_planned_bytes","graph_reserved_bytes","graph_metadata_bytes","graph_genome_index_bytes",
            "frontend_memory_budget_peak_bytes","reference_budget_peak_bytes","direct_sample_budget_peak_bytes","direct_output_budget_peak_bytes"):
        if required(values,key) < 1:
            raise ValueError("positive owner/work/resource observation absent")
    required(values,"graph_retained_virtual_bytes")  # chain need not retain VA.
    for key,cap in (("frontend_memory_budget_peak_bytes",16*MIB),("reference_budget_peak_bytes",128*MIB),
            ("direct_sample_budget_peak_bytes",128*MIB),("direct_output_budget_peak_bytes",128*MIB)):
        if required(values,key) > cap:
            raise ValueError("actual separately scoped proof/frontend owner exceeds its cap")


def archived(path):
    path = Path(path).resolve()
    if path == ARCHIVE.resolve() or not path.is_relative_to(ARCHIVE.resolve()):
        raise ValueError("all new bulk observations must be outside Git in ogi-phylo-results")
    return path


def read_table(path):
    with Path(path).open(newline="") as stream:
        return list(csv.DictReader(stream,delimiter="\t"))


def audit_artifacts(prefix,binding,values):
    artifacts = {suffix:identity(Path(str(prefix)+"."+suffix)) for suffix in ARTIFACTS}
    jobs,lifecycle = (read_table(artifacts[suffix]["path"]) for suffix in ARTIFACTS)
    observed = audit_lifecycle(lifecycle,binding)
    for key,value in observed.items():
        required(values,key,value)
    science = audit_jobs(jobs,lifecycle,values,binding)
    return artifacts,science


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("workload","runner","output","evidence-directory"):
        parser.add_argument("--"+key,type=Path,required=True)
    parser.add_argument("--input",type=Path,default=INPUT)
    parser.add_argument("--source",type=Path,default=Path(__file__).resolve().parents[1])
    parser.add_argument("--libogi-source",type=Path,default=Path("/home/ogi-agent/github/libogi"))
    parser.add_argument("--ckit-source",type=Path,default=Path("/home/ogi-agent/github/ckit"))
    args = parser.parse_args(); manifest = raw = None; owned = False
    try:
        output,directory = archived(args.output),archived(args.evidence_directory)
        manifest_path,raw_path,failure_path = (Path(str(output)+suffix) for suffix in (".manifest.json",".runs.jsonl.gz",".failure.json"))
        if any(path.exists() for path in (output,directory,manifest_path,raw_path,failure_path)):
            raise ValueError("epoch exists; retain original attempts and choose fresh paths")
        if directory == output or output.is_relative_to(directory) or directory.is_relative_to(output):
            raise ValueError("distinct output and evidence-directory paths required")
        recipe = fixed_recipe(); source = args.source.resolve()
        programs = {"workload":args.workload.resolve(),"runner":args.runner.resolve()}
        repositories = {"ogi_phylo":source,"libogi":args.libogi_source.resolve(),"ckit":args.ckit_source.resolve()}
        executables = {key:identity(path)|{"build":build_identity(path)} for key,path in programs.items()}
        sources = {key:source_identity(path) for key,path in repositories.items()}
        binding = input_binding(args.input)
        output.parent.mkdir(parents=True,exist_ok=True); directory.mkdir()
        manifest = {"schema":SCHEMA,"status":"prepared","started_utc":datetime.now(timezone.utc).isoformat(),
            "recipe":recipe,"configurations":CONFIGURATIONS,"executables":executables,"sources":sources,"input_binding":binding,
            "observations":[],"raw_records":0,"platform":platform.platform(),"cpu_affinity":sorted(os.sched_getaffinity(0)),
            "proof_policy":"one resident load/sample, four repeated source handles and independently owned Fitch outputs; actual five-line typed attempt report versus actual live outputs/private budgets and one separately imported/sampled serial direct result; explicit field/payload/genome equality and unchanged source/sample; consumed replay exact counters; shared kernels, not independent real10k biological oracle",
            "measurement_policy":"four single paired children, no warmups; initialization_ns and joined batch_ns separate; command attribution is inside paired direct/proof context, not isolated product latency/RSS; wait4 includes reference import/sample/direct Fitch, parse, proof and cleanup; native batch accounting before wrapper discard includes borrowed input budget history, not final workspace ownership; quota/current/owner-peak envelope/graph-retained VA/process RSS are different measures",
            "scope_limits":"canonical no-choice real10k input is a tree and all four jobs repeat the identical source handle/topology; genuine separate jobs/owners, not within-tree parallelism or diverse-tree throughput; peak_active_job_lifetimes observes overlap, not simultaneous CPU; P4 overlap1 is valid; diversity and independent dense Sankoff are tiny-test scope; no PB/state exports or independent retained cross-process graph-byte claim; no timing/scaling/allocator/biology gate",
            "failure_policy":"raw original child retained and flushed before validation; stop and preserve failed/partial original packet and TSVs, choose fresh paths for any explicitly authorized retry, never overwrite/redraw"}
        with manifest_path.open("x") as stream:
            stream.write(json.dumps(manifest,indent=2,sort_keys=True)+"\n")
        owned = True; raw = gzip.open(raw_path,"xt",encoding="utf-8")

        def save():
            manifest_path.write_text(json.dumps(manifest,indent=2,sort_keys=True)+"\n")

        def recheck():
            for key,path in programs.items():
                if identity(path)|{"build":build_identity(path)} != executables[key]:
                    raise ValueError("frozen executable/build changed")
            for key,path in repositories.items():
                now = source_identity(path)
                if any(now[field] != sources[key][field] for field in ("commit","source_sha256")):
                    raise ValueError("frozen source code changed")
            if input_binding(args.input) != binding:
                raise ValueError("frozen direct input bytes/identity changed")

        reference = None; rows = []; manifest["status"] = "running"; save()
        for config in CONFIGURATIONS:
            prefix = directory/f"real10k-{config['storage']}-workers-{config['workers']}"
            command = [str(programs["workload"]),"--input",binding["source"]["path"],"--storage",config["storage"],
                "--workers",str(config["workers"]),"--export-prefix",str(prefix)]
            packet = run_command(command,programs["runner"],recipe["timeout_seconds"],recipe["address_space_bytes"])
            manifest["raw_records"] += 1
            raw.write(json.dumps({"raw_sequence":manifest["raw_records"],"configuration":config,**packet},sort_keys=True)+"\n"); raw.flush(); save()
            check_packet(packet,config,binding)
            artifacts,science = audit_artifacts(prefix,binding,packet["metrics"])
            if reference is not None and science != reference:
                raise ValueError("actual reported scientific records/work differ across backings/worker counts")
            reference = science
            manifest["observations"].append({"configuration":config,"raw_sequence":manifest["raw_records"],"science":science,"artifacts":artifacts})
            rows.append(config|packet["metrics"]|packet["native_measurements"]); save()
            print(f"verified real10k-{config['storage']}-P{config['workers']} batch={int(packet['metrics']['fitch_batch_ns'])/1e9:.9f}s overlap={packet['metrics']['fitch_peak_active_job_lifetimes']} paired={packet['native_measurements']['process_wall_seconds']}s",flush=True)
            recheck()
        raw.close(); raw = None
        fields = ("dataset","storage","workers","fitch_count","fitch_initialized_sources","fitch_published","fitch_workers_used","fitch_peak_active_job_lifetimes",
            "fitch_initialization_ns","fitch_batch_ns","resident_load_seconds","resident_sample_seconds","resident_fitch_prepare_seconds",
            "resident_fitch_dispatch_seconds","resident_fitch_replay_seconds","resident_command_attribution_seconds","direct_controls_seconds","proof_tsv_seconds",
            "cleanup_seconds","paired_total_seconds","process_wall_seconds","peak_rss_kib","workspace_owned_live_bytes","workspace_reserved_bytes",
            "workspace_peak_upper_bound_bytes","fitch_reserved_bytes","fitch_controller_peak_bytes","cumulative_graph_allocations","cumulative_graph_tracked_copy_bytes",
            "graph_retained_virtual_bytes","direct_nodes","direct_edges","direct_leaves","direct_active_sites","direct_source_score","direct_source_ua_score","direct_score","direct_ua_score")
        with output.open("x",newline="") as stream:
            writer = csv.DictWriter(stream,fieldnames=fields,delimiter="\t"); writer.writeheader()
            for row in rows:
                writer.writerow({key:row[key] for key in fields})
        manifest.update(status="complete",completed_utc=datetime.now(timezone.utc).isoformat(),raw_identity=identity(raw_path),output_identity=identity(output)); save()
        print(f"complete: {output}"); return 0
    except Exception as failure:
        if raw is not None:
            raw.close()
        if owned:
            manifest.update(status="failed",failure=str(failure),failed_utc=datetime.now(timezone.utc).isoformat())
            manifest_path.write_text(json.dumps(manifest,indent=2,sort_keys=True)+"\n")
            failure_path.write_text(json.dumps({"error":str(failure),"traceback":traceback.format_exc()},indent=2)+"\n")
        print(f"Campaign39 failed: {failure}",file=sys.stderr); return 1


if __name__ == "__main__":
    raise SystemExit(main())
