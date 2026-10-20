#!/usr/bin/env python3
"""Four finite owned sampling-batch observations with numeric or typed path recipes.

No initial serial sample, preparations, warmups, historical walk or PB/state
exports. Pool worker capacity is not observed overlap or biological diversity.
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
SCHEMA = "ogi-phylo-larch3-sample-batch-measurement-v1"
MIB = 1 << 20
MASK = (1 << 64)-1
NO_SLOT = (1 << 32)-1
CONFIGURATIONS = [dict(dataset="real10k",storage=storage,workers=workers) for storage in ("chain","cdra") for workers in (1,4)]
ARTIFACTS = ("jobs.tsv","lifecycle.tsv")
PHASES = ("before-batch","after-batch","replay","dropped-source","cleared")
NAMES = ("source","out_0","out_1","out_2","out_3")
GRAPH_FIELDS = ("slot","generation","kind","nodes","edges","mutations","load","private_current","private_limit","private_allocations","private_copies")
COUNTERS = ("objects","loads","inspections","main_current","main_limit","main_peak","main_allocations","main_copies",
    "private_current","private_reserved","private_peak_sum","private_allocations","private_copies","owned","reserved","aggregate","has_run")
SUMMARY_FIELDS = ("seed","start","count","published","reserved_bytes","source_prepared","cancelled","workers_requested","workers_used","submitted","succeeded","failed","cancelled_jobs","native_aggregate_reserved_bytes","native_owned_live_bytes","native_owned_peak_upper_bound_bytes","native_scratch_peak_upper_bound_bytes","native_allocations","native_tracked_copy_bytes","native_planned_bytes","native_reserved_bytes","native_metadata_bytes","native_index_bytes","native_virtual_bytes","source_prepare_ns","batch_prepare_ns","batch_ns","total_ns","controller_limit_bytes","controller_current_bytes","controller_peak_bytes","controller_scratch_peak_bytes","controller_allocations","controller_tracked_copy_bytes")
JOB_FIELDS = ("status","problem","problem_offset","selected_nodes","selected_edges","selected_mutations","selected_alleles","clades","choice_groups","rng_draws","source_edges_examined","selection_signature","workspace_bytes","payload_copied_bytes","plan_ns","emit_ns","genome_ns","finalize_ns","sampling_ns","validation_nodes","validation_edges","validation_clades","validation_leaves","semantics_ns","embedding_ns","validation_ns","output_limit_bytes","output_current_bytes","output_peak_bytes","output_scratch_peak_bytes","output_allocations","output_tracked_copy_bytes")
JOB_COLUMNS = ("id","slot","generation") + JOB_FIELDS
LIFECYCLE_COLUMNS = ("phase",) + COUNTERS + tuple(name+"_"+field for name in NAMES for field in GRAPH_FIELDS)
SCIENCE_FIELDS = JOB_FIELDS[:14] + JOB_FIELDS[19:23]
COMMAND_PHASES = ("resident_load","resident_batch_prepare","resident_batch_dispatch","resident_batch_replay","resident_drop_source")
EXACT = ("four_independent_outputs","exact_post_source_drop_direct_samples","exact_sample_work_report","source_genomes_preserved",
    "consumed_replay_no_effect","stale_source_handle","unique_workspace_accounting","one_direct_output_at_a_time","zero_owned_after_cleanup")
NUMERIC_ARGUMENTS = ("literals","expressions","constants","path-constants")
BATCH_COMMANDS = {"literals":"sample_batch(out,source,1979,12,4);","expressions":"sample_batch(out,source,2000-21,3*4,2+2);",
    "constants":"const seed=2000-21; const start=3*4; const count=2+2; sample_batch(out,source,seed,start,count);"}
FRONTEND_FIELDS = ("source_bytes","regions","rule_runs","live_bytes","peak_bytes","reused_regions","invalidated_regions")
FRONTEND_STAGES = ("after_refine","after_replay")


def batch_command(numeric_arguments="literals",input_path=INPUT):
    if numeric_arguments not in NUMERIC_ARGUMENTS:
        raise ValueError("unknown explicit numeric-arguments mode")
    if numeric_arguments=="path-constants":
        path=str(input_path)
        if not path or len(path.encode("utf-8"))>4095 or any(c in path for c in ("\0","\n","\r")):
            raise ValueError("bound input path exceeds generated-source quoting bounds")
        quoted=path.replace("\\","\\\\").replace('"','\\"')
        return 'const data="'+quoted+'"; const input=data; const seed=2000-21; const start=3*4; const count=2+2; load(source,input); sample_batch(out,source,seed,start,count);'
    return BATCH_COMMANDS[numeric_arguments]


def command_phases(numeric_arguments="literals"):
    batch_command(numeric_arguments)
    return ("resident_submission_prepare","resident_submission_dispatch","resident_submission_replay","resident_drop_source") if numeric_arguments=="path-constants" else COMMAND_PHASES


def lifecycle_phases(numeric_arguments="literals"):
    batch_command(numeric_arguments)
    return ("before-submission","after-submission")+PHASES[2:] if numeric_arguments=="path-constants" else PHASES


def measurement_columns(numeric_arguments="literals"):
    batch_command(numeric_arguments)
    old=("dataset","storage","workers","sample_count","sample_published","sample_workers_used","sample_source_prepare_ns","sample_batch_prepare_ns","sample_batch_ns","sample_total_ns",
        "resident_load_seconds","resident_batch_prepare_seconds","resident_batch_dispatch_seconds","resident_batch_replay_seconds","resident_drop_source_seconds",
        "resident_command_attribution_seconds","direct_controls_seconds","proof_tsv_seconds","cleanup_seconds","paired_total_seconds","process_wall_seconds","peak_rss_kib",
        "workspace_owned_before_source_drop_bytes","workspace_owned_after_source_drop_bytes","workspace_reserved_bytes","sample_reserved_bytes","workspace_peak_upper_bound_bytes",
        "sample_controller_peak_bytes","cumulative_graph_allocations","cumulative_graph_tracked_copy_bytes","retained_output_graph_virtual_bytes","one_direct_output_budget_peak_bytes")
    if numeric_arguments!="path-constants":return old
    rename={"resident_batch_"+k+"_seconds":"resident_submission_"+k+"_seconds" for k in ("prepare","dispatch","replay")}
    return tuple(rename.get(k,k) for k in old if k!="resident_load_seconds")


def native_schema(numeric_arguments="literals"):
    batch_command(numeric_arguments)
    return "ogi-phylo-larch3-sample-batch-v1" if numeric_arguments=="literals" else "ogi-phylo-larch3-sample-batch-"+numeric_arguments+"-v1"


def fixed_recipe(numeric_arguments="literals",input_path=INPUT):
    result = {"children":4,"resident_loads":1,"initial_serial_samples":0,"sample_seed":1979,"start":12,"count":4,
        "logical_ids":[12,13,14,15],"source_preparations":1,"batch_calls":1,"independent_outputs":4,"consumed_replays":1,"dropped_source_graphs":1,
        "direct_reference_imports":1,"direct_sampler_preparations":1,"direct_samples":4,"maximum_live_direct_outputs":1,
        "job_rows":4,"lifecycle_rows":5,"artifacts_per_child":2,"new_pb_exports":0,"new_state_exports":0,
        "warmups":0,"preparation_children":0,"timeout_seconds":300,"address_space_bytes":256 << 30,
        "main_bytes":512*MIB,"controller_bytes":32*MIB,"output_bytes":128*MIB,"aggregate_bytes":2048*MIB,
        "frontend_bytes":16*MIB,"reference_bytes":128*MIB,"direct_prepare_bytes":32*MIB,"one_direct_output_bytes":128*MIB,
        "transient_admission_bytes":1056*MIB,"retained_reservation_bytes":1024*MIB,
        "typed_command":batch_command(numeric_arguments,input_path)}
    if numeric_arguments!="literals":
        result["numeric_arguments"]=numeric_arguments
    if numeric_arguments=="path-constants":result.update(resident_submissions=1,workspace_commands=2,reference_import_before_submission=True,pre_sampling_resident_stamp=False)
    return result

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
        "reference_bytes": 29903, "choice_groups": 0, "sample_seed": 1979, "start": 12,
        "source_is_tree": True, "source_alleles": 17054, "batch_samples": 4, "logical_ids": [12,13,14,15], "distinct_source_handles": 1}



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



def archived(path):
    path = Path(path).resolve()
    if path == ARCHIVE.resolve() or not path.is_relative_to(ARCHIVE.resolve()):
        raise ValueError("all new bulk observations must be outside Git in ogi-phylo-results")
    return path



def read_table(path):
    with Path(path).open(newline="") as stream:
        return list(csv.DictReader(stream,delimiter="\t"))


def audit_lifecycle(rows,binding,numeric_arguments="literals"):
    """Actual five snapshots, unique owners and source retirement."""
    columns(rows,LIFECYCLE_COLUMNS);numeric_rows(rows,("phase",))
    combined=numeric_arguments=="path-constants"
    if len(rows) != 5 or [r["phase"] for r in rows] != list(lifecycle_phases(numeric_arguments)):
        raise ValueError("sampling lifecycle omits/adds/reorders finite phases")
    before,after,replay,dropped,cleared = rows
    if {k:v for k,v in after.items() if k != "phase"} != {k:v for k,v in replay.items() if k != "phase"}:
        raise ValueError("consumed sampling replay changed actual counters/owner rows")
    for index,row in enumerate(rows):
        outputs = index in (1,2,3);source = index < 3 and not(combined and index==0);empty = index == 4 or combined and index==0
        expected = {"objects":0 if empty else 4 if index == 3 else 5 if outputs else 1,"loads":0 if combined and index==0 else 1,"inspections":0,
            "main_limit":512*MIB,"private_reserved":512*MIB if outputs else 0,"reserved":(1024 if outputs else 512)*MIB,"aggregate":2048*MIB,"has_run":0}
        if any(int(row[k]) != v for k,v in expected.items()):
            raise ValueError("actual sample counts/retained reservations differ")
        if int(row["owned"]) != int(row["main_current"])+int(row["private_current"]) or int(row["owned"]) > int(row["reserved"]):
            raise ValueError("actual shared main/private ownership does not sum once")
        if not 0 <= int(row["main_current"]) <= int(row["main_peak"]) <= 512*MIB or not 0 <= int(row["private_current"]) <= int(row["private_peak_sum"]) <= int(row["private_reserved"]):
            raise ValueError("actual owner current/peak/LIMIT differs")
        if empty:
            if any(int(row[k]) for k in ("owned","main_current","private_current","private_peak_sum","private_allocations","private_copies")):
                raise ValueError("cleared batch retains charged graph ownership")
            if combined and index==0 and any(int(row[k]) for k in ("main_peak","main_allocations","main_copies")):
                raise ValueError("empty pre-submission workspace has graph allocation/copy history")
        elif int(row["main_current"]) <= 0:
            raise ValueError("live source/output descriptors lack main owner charges")
        totals = [0,0,0,0]
        for i,name in enumerate(NAMES):
            actual = graph_identity(row,name);present = source if i == 0 else outputs
            if not present:
                if actual != (NO_SLOT,0,255,0,0,0,0,0,0,0,0):
                    raise ValueError("absent graph retains invented copied metadata")
                continue
            expected_identity = (i,1,int(i != 0),binding["nodes"],binding["edges"],binding["mutations"],int(i == 0))
            if actual[:7] != expected_identity:
                raise ValueError("source/sample graph identity/kind/counts/load differs")
            if i == 0:
                if actual != graph_identity(after if combined else before,name) or any(actual[7:]):
                    raise ValueError("source metadata or main-backed accounting changed")
            else:
                if actual != graph_identity(after,name) or not 0 < actual[7] <= actual[8] == 128*MIB or actual[9] < 1 or actual[10] < 1:
                    raise ValueError("sampled graph owner altered by replay/source drop")
                totals = [a+b for a,b in zip(totals,actual[7:])]
        if tuple(totals) != tuple(int(row[k]) for k in ("private_current","private_reserved","private_allocations","private_copies")):
            raise ValueError("actual four private owners do not sum once")
    copies_valid=int(after["main_copies"])>int(before["main_copies"]) if combined else after["main_copies"]==before["main_copies"]
    if int(after["main_current"]) <= int(before["main_current"]) or int(after["main_allocations"]) <= int(before["main_allocations"]) or not copies_valid or int(after["main_peak"]) < int(before["main_peak"]):
        raise ValueError("publication lacks output descriptors or copied shared-main data")
    if not 0 < int(dropped["main_current"]) < int((after if combined else before)["main_current"]) or not int(dropped["owned"]) < int(after["owned"]):
        raise ValueError("actual source graph storage was not dropped")
    for row in (dropped,cleared):
        if any(row[k] != after[k] for k in ("main_allocations","main_copies","main_peak")):
            raise ValueError("source drop/clear allocates/copies or erases main history")
    if any(dropped[k] != after[k] for k in ("private_current","private_reserved","private_peak_sum","private_allocations","private_copies")):
        raise ValueError("source drop changes independently retained sampled owners")
    return {"workspace_owned_before_source_drop_bytes":int(after["owned"]),"workspace_owned_after_source_drop_bytes":int(dropped["owned"]),
        "workspace_reserved_bytes":int(after["reserved"]),"main_budget_peak_bytes":int(after["main_peak"]),
        "cumulative_graph_allocations":int(after["main_allocations"])+int(after["private_allocations"]),
        "cumulative_graph_tracked_copy_bytes":int(after["main_copies"])+int(after["private_copies"])}


def audit_jobs(rows,lifecycle,values,binding):
    """Actual sample/validation work and budgets; diagnostic hashes aren't proof."""
    columns(rows,JOB_COLUMNS);numeric_rows(rows)
    if len(rows) != 4 or [int(r["id"]) for r in rows] != [12,13,14,15]:
        raise ValueError("sample transcript omits/duplicates/reorders finite IDs")
    signatures = []
    for i,row in enumerate(rows):
        actual = {k:int(v) for k,v in row.items()}
        expected = {"slot":i+1,"generation":1,"status":2,"problem":0,"problem_offset":0,"selected_nodes":binding["nodes"],
            "selected_edges":binding["edges"],"selected_mutations":binding["mutations"],"selected_alleles":binding["source_alleles"],
            "clades":binding["edges"],"choice_groups":0,"rng_draws":0,"source_edges_examined":binding["edges"],
            "validation_nodes":binding["nodes"],"validation_edges":binding["edges"],"validation_clades":binding["edges"],
            "validation_leaves":binding["leaves"],"output_limit_bytes":128*MIB}
        if any(actual[k] != v for k,v in expected.items()):
            raise ValueError("sample/validation topology/provenance/work differs from frozen no-choice input")
        if not 0 < actual["output_current_bytes"] <= actual["output_peak_bytes"] <= 128*MIB or not 0 < actual["output_scratch_peak_bytes"] <= actual["output_peak_bytes"]:
            raise ValueError("actual sampled output current/scratch/peak/LIMIT differs")
        if any(actual[k] < 1 for k in ("workspace_bytes","payload_copied_bytes","output_allocations","output_tracked_copy_bytes")):
            raise ValueError("actual private sample work/accounting absent")
        if actual["workspace_bytes"] > actual["output_peak_bytes"] or actual["payload_copied_bytes"] > actual["output_tracked_copy_bytes"]:
            raise ValueError("reported sample workspace/copy work exceeds actual owner")
        if sum(actual[k] for k in ("plan_ns","emit_ns","genome_ns","finalize_ns")) > actual["sampling_ns"] or actual["semantics_ns"]+actual["embedding_ns"] > actual["validation_ns"]:
            raise ValueError("disjoint query phases exceed actual sampling/validation")
        if actual["sampling_ns"]+actual["validation_ns"] > required(values,"sample_batch_ns"):
            raise ValueError("one query exceeds the actual joined batch interval")
        for key,field in (("output_current_bytes","current"),("output_allocations","allocations"),("output_tracked_copy_bytes","copies")):
            if actual[key] != int(lifecycle[1][f"out_{i}_private_{field}"]):
                raise ValueError("actual private output charges differ from attempt report")
        signatures.append({k:actual[k] for k in SCIENCE_FIELDS})
    if any(signature != signatures[0] for signature in signatures[1:]):
        raise ValueError("four no-choice inputs disagree on actual science/work records")
    if sum(int(r["output_peak_bytes"]) for r in rows) != int(lifecycle[1]["private_peak_sum"]):
        raise ValueError("reported output peaks differ from actual owner envelope")
    required(values,"one_direct_output_budget_peak_bytes",max(int(r["output_peak_bytes"]) for r in rows))
    envelope = int(lifecycle[1]["main_peak"])+int(lifecycle[1]["private_peak_sum"])+required(values,"sample_controller_peak_bytes")
    required(values,"workspace_peak_upper_bound_bytes",envelope)
    required(values,"sample_native_owned_peak_upper_bound_bytes",envelope)
    required(values,"sample_native_owned_live_bytes",int(lifecycle[1]["owned"]))
    required(values,"sample_native_allocations",int(lifecycle[1]["main_allocations"])+int(lifecycle[1]["private_allocations"])+required(values,"sample_controller_allocations"))
    required(values,"sample_native_tracked_copy_bytes",int(lifecycle[1]["main_copies"])+int(lifecycle[1]["private_copies"])+required(values,"sample_controller_tracked_copy_bytes"))
    return signatures


def audit_disjoint_attribution(values,numeric_arguments="literals"):
    command = phase(values,"resident_command_attribution")
    if abs(sum(phase(values,k) for k in command_phases(numeric_arguments))-command) > 1e-7:
        raise ValueError("typed commands plus direct source-drop API attribution does not sum")
    if sum(phase(values,k) for k in ("resident_command_attribution","direct_controls","proof_tsv","cleanup")) > phase(values,"paired_total")+1e-6:
        raise ValueError("disjoint command/control/proof/cleanup attribution exceeds paired wall")


def check_packet(packet,config,binding,numeric_arguments="literals"):
    if packet["returncode"] or packet["timed_out"]:
        raise RuntimeError(f"original sample-batch child failed: {packet['command']}: {packet['stderr']}")
    native = packet["native_measurements"]
    for key in ("process_wall_seconds","peak_rss_kib","user_seconds","system_seconds"):
        v = float(native.get(key,"nan"))
        if not math.isfinite(v) or v < 0:
            raise ValueError("native wait4 observation absent/invalid")
    values = packet["metrics"]
    expected_command=batch_command(numeric_arguments,binding.get("source",{}).get("path",INPUT))
    mode_matches=values.get("numeric_arguments","literals")==numeric_arguments
    command_matches=values.get("batch_command",expected_command if numeric_arguments=="literals" else None)==expected_command
    if values.get("schema") != native_schema(numeric_arguments) or not mode_matches or not command_matches or values.get("storage") != config["storage"] or any(values.get(k) != "pass" for k in EXACT):
        raise ValueError("native sampling schema/storage/exact controls incomplete")
    if numeric_arguments in ("constants","path-constants"):
        snapshots=[{key:required(values,"batch_frontend_"+stage+"_"+key) for key in FRONTEND_FIELDS} for stage in FRONTEND_STAGES]
        if snapshots[0]!=snapshots[1] or snapshots[0]["source_bytes"]!=len(expected_command.encode("utf-8")) or snapshots[0]["live_bytes"]>snapshots[0]["peak_bytes"]:
            raise ValueError("actual constant-prefix frontend bytes/work/storage changed through consumed replay")
    if numeric_arguments=="path-constants" and any(k+"_seconds" in values for k in COMMAND_PHASES[:-1]):
        raise ValueError("combined submission invents isolated load/batch phase attribution")
    expected = {"workers":config["workers"],"load_count":1,"source_nodes":binding["nodes"],"source_edges":binding["edges"],
        "source_mutations":binding["mutations"],"source_alleles":binding["source_alleles"],"source_leaves":binding["leaves"],"reference_bytes":binding["reference_bytes"],
        "sample_seed":1979,"sample_start":12,"sample_count":4,"sample_published":4,"sample_reserved_bytes":1056*MIB,
        "sample_source_prepared":1,"sample_cancelled":0,"sample_workers_requested":config["workers"],"sample_workers_used":config["workers"],
        "sample_submitted":4,"sample_succeeded":4,"sample_failed":0,"sample_cancelled_jobs":0,"sample_controller_limit_bytes":32*MIB,
        "sample_controller_current_bytes":0,"workspace_reserved_bytes":1024*MIB}
    for k,v in expected.items():
        required(values,k,v)
    for k in SUMMARY_FIELDS:
        required(values,"sample_"+k)
    peak = required(values,"sample_controller_peak_bytes")
    if not 0 < peak <= 32*MIB or not 0 <= required(values,"sample_controller_scratch_peak_bytes") <= peak or required(values,"sample_controller_allocations") < 1:
        raise ValueError("actual reused source-prepare/runtime controller differs")
    if not 512*MIB < required(values,"sample_native_aggregate_reserved_bytes") <= 1056*MIB:
        raise ValueError("native source-live/runtime reservation differs from outer workspace admission scope")
    if not 0 < required(values,"sample_native_scratch_peak_upper_bound_bytes") <= required(values,"sample_native_owned_peak_upper_bound_bytes"):
        raise ValueError("native scratch/owned envelope differs")
    for k in ("native_planned_bytes","native_reserved_bytes","native_metadata_bytes","native_index_bytes"):
        if required(values,"sample_"+k) < 1:
            raise ValueError("native acquired runtime/source/output backing observation absent")
    required(values,"sample_native_virtual_bytes")
    dispatch_phase="resident_submission_dispatch" if numeric_arguments=="path-constants" else "resident_batch_dispatch"
    if sum(required(values,"sample_"+k) for k in ("source_prepare_ns","batch_prepare_ns","batch_ns")) > required(values,"sample_total_ns") or required(values,"sample_total_ns")/1e9 > phase(values,dispatch_phase)+1e-9:
        raise ValueError("actual source/runtime/batch stages exceed wrapper/typed dispatch")
    audit_disjoint_attribution(values,numeric_arguments)
    if phase(values,"paired_total") > float(native["process_wall_seconds"])+1e-6:
        raise ValueError("paired attribution exceeds actual process wall")
    for k in ("workspace_owned_before_source_drop_bytes","workspace_owned_after_source_drop_bytes","workspace_peak_upper_bound_bytes","main_budget_peak_bytes",
            "cumulative_graph_allocations","cumulative_graph_tracked_copy_bytes","retained_output_graph_planned_bytes","retained_output_graph_reserved_bytes",
            "retained_output_graph_metadata_bytes","retained_output_graph_genome_index_bytes","frontend_memory_budget_peak_bytes","reference_budget_peak_bytes",
            "direct_prepare_budget_peak_bytes","one_direct_output_budget_peak_bytes"):
        if required(values,k) < 1:
            raise ValueError("positive distinct owner/work/resource observation absent")
    required(values,"retained_output_graph_virtual_bytes")
    for native_key,output_key in (("planned_bytes","planned_bytes"),("reserved_bytes","reserved_bytes"),
            ("metadata_bytes","metadata_bytes"),("index_bytes","genome_index_bytes"),("virtual_bytes","virtual_bytes")):
        if required(values,"sample_native_"+native_key) < required(values,"retained_output_graph_"+output_key):
            raise ValueError("native lifetime acquired backing omits retained output graph backing")
    for k,cap in (("frontend_memory_budget_peak_bytes",16*MIB),("reference_budget_peak_bytes",128*MIB),
            ("direct_prepare_budget_peak_bytes",32*MIB),("one_direct_output_budget_peak_bytes",128*MIB)):
        if required(values,k) > cap:
            raise ValueError("actual separate proof/frontend owner exceeds explicit cap")


def audit_artifacts(prefix,binding,values,numeric_arguments="literals"):
    artifacts = {suffix:identity(Path(str(prefix)+"."+suffix)) for suffix in ARTIFACTS}
    jobs,lifecycle = (read_table(artifacts[suffix]["path"]) for suffix in ARTIFACTS)
    for key,value in audit_lifecycle(lifecycle,binding,numeric_arguments).items():
        required(values,key,value)
    return artifacts,audit_jobs(jobs,lifecycle,values,binding)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("workload","runner","output","evidence-directory"):
        parser.add_argument("--"+key,type=Path,required=True)
    parser.add_argument("--input",type=Path,default=INPUT)
    parser.add_argument("--numeric-arguments",choices=NUMERIC_ARGUMENTS,default="literals")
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
        recipe = fixed_recipe(args.numeric_arguments,args.input.resolve()); source = args.source.resolve()
        programs = {"workload":args.workload.resolve(),"runner":args.runner.resolve()}
        repositories = {"ogi_phylo":source,"libogi":args.libogi_source.resolve(),"ckit":args.ckit_source.resolve()}
        executables = {key:identity(path)|{"build":build_identity(path)} for key,path in programs.items()}
        sources = {key:source_identity(path) for key,path in repositories.items()}
        binding = input_binding(args.input)
        output.parent.mkdir(parents=True,exist_ok=True); directory.mkdir()
        manifest = {"schema":SCHEMA,"status":"prepared","started_utc":datetime.now(timezone.utc).isoformat(),
            "recipe":recipe,"configurations":CONFIGURATIONS,"executables":executables,"sources":sources,"input_binding":binding,
            "observations":[],"raw_records":0,"platform":platform.platform(),"cpu_affinity":sorted(os.sched_getaffinity(0)),
            "proof_policy":"one resident load, no initial serial sample, one four-job typed batch and exact source/full-genome preservation through replay; drop actual source after retiring its helpers; afterwards one sampler on a separate reference and one fresh serial output at a time, sampling/verifying each ID exactly once versus actual retained outputs/work/private budgets; shared kernels, not independent large biological oracle",
            "measurement_policy":"prepared pool workers not observed CPU/job overlap or within-query parallelism; source preparation and runtime prepare/joined batch separate; resident_command_attribution includes typed load/batch/replay PLUS direct workspace.drop_graph API, interleaved with direct/proof work; paired wall/RSS include separate reference/import/one-at-a-time direct output/parse/proof/cleanup; native observations before wrapper discard include borrowed main/source plus controller history, not generic final workspace ownership",
            "scope_limits":"canonical real10k source is a no-choice tree; four independently owned copies are not distinct topologies or DAG enrichment and consume zero RNG draws; actual diverse C40 literal DAG/independent provenance oracle is tiny-test scope; no PB/state export or independent retained cross-process graph decode; no speed/allocator/biology/overlap gate",
            "failure_policy":"original raw child retained/flushed before validation, stop and preserve original failure/partial TSVs, never overwrite/retry/redraw; explicitly fresh paths for authorized later attempts"}
        if args.numeric_arguments=="expressions":manifest.update(schema="ogi-phylo-larch3-sample-batch-expressions-measurement-v1",numeric_arguments="expressions",
            proof_policy=manifest["proof_policy"]+"; actual typed command text is bound to checked numeric expressions, canonical captured seed1979/start12/count4 and IDs12..15, with no host evaluator",
            scope_limits="canonical real10k source is a no-choice tree; four independently owned copies are not distinct topologies or DAG enrichment and consume zero RNG draws; genuine tiny arithmetic/literal/direct choice-rich feedback covers diversity. No PB/state export or independent retained cross-process graph decode; no speed/allocator/biology/overlap gate")
        elif args.numeric_arguments=="constants":manifest.update(schema="ogi-phylo-larch3-sample-batch-constants-measurement-v1",numeric_arguments="constants",
            proof_policy=manifest["proof_policy"]+"; actual one-line owned source declares seed/start/count then dispatches one sample command, with canonical captured seed1979/start12/count4/IDs12..15 and no declaration response or host evaluator; seven actual frontend metrics after refinement equal their consumed-replay observations",
            measurement_policy=manifest["measurement_policy"]+"; constants-only frontend source/rule/region/storage counters are observations, not predicted closure callbacks or an isolated prefix-cost comparison. Ckit graph live/peak counters and external frontend implementation-budget peak are separate scopes, neither is total parser/process RSS",
            scope_limits="canonical real10k source is a no-choice tree; four independently owned copies are not distinct topologies or DAG enrichment and consume zero RNG draws; genuine tiny constant/literal/direct choice-rich feedback covers diversity. Native workload uses one owned-source begin/refine/dispatch, NOT CLI whole-file execution; actual multiline CLI coverage is separate tiny-test scope. No PB/state export or independent retained cross-process graph decode; no speed/allocator/biology/overlap gate")
        elif args.numeric_arguments=="path-constants":manifest.update(schema="ogi-phylo-larch3-sample-batch-path-constants-measurement-v1",numeric_arguments="path-constants",
            proof_policy="one actual bounded owned source defines a quoted bound input path, path alias and numeric constants, then combined typed load+four-job sample_batch; exactly two committed commands and strict loaded response plus one summary/four jobs. Independent reference is imported BEFORE dispatch; resident full scientific records/genomes match AFTER combined dispatch and replay, NOT a pre-sampling resident stamp/history. Source drop retires actual owner before one-at-a-time direct sample/verify/fulloutput/work/privatebudget comparisons; all charged owners cleaned. Shared kernels, not independent large biology",
            measurement_policy="prepared workers are pool capacity, not observed overlap/CPU or within-query parallelism. Resident command attribution sums combined source preparation/dispatch/replay plus direct source-drop API, interleaved with separate reference/direct/proof work; no isolated load or batch-dispatch claim. Native source/runtime/batch stages remain actual sampling observations. Paired wall/RSS include all separate reference/direct/parser/proof owners and cleanup; native owner-peak sums exclude those owners and are not simultaneous RSS. Fourteen actual frontend metrics cover the generated whole source, not predicted prefix callbacks or isolated parser cost",
            scope_limits="canonical real10k source is a no-choice tree, not four distinct topologies/DAG enrichment, zero RNG draws; genuine tiny path/literal/direct scientific feedback covers diversity. Finite workload is native combined API submission, NOT CLI --check or whole-file reader invocation; actual CLI checking/execution remains separate tiny-test scope. No script/PB/state export, host evaluator, historical walk, speed/allocator/biology/overlap gate")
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
            if args.numeric_arguments!="literals":command += ["--numeric-arguments",args.numeric_arguments]
            packet = run_command(command,programs["runner"],recipe["timeout_seconds"],recipe["address_space_bytes"])
            manifest["raw_records"] += 1
            raw.write(json.dumps({"raw_sequence":manifest["raw_records"],"configuration":config,**packet},sort_keys=True)+"\n"); raw.flush(); save()
            check_packet(packet,config,binding,args.numeric_arguments)
            artifacts,science = audit_artifacts(prefix,binding,packet["metrics"],args.numeric_arguments)
            if reference is not None and science != reference:
                raise ValueError("actual reported scientific records/work differ across backings/worker counts")
            reference = science
            manifest["observations"].append({"configuration":config,"raw_sequence":manifest["raw_records"],"science":science,"artifacts":artifacts})
            rows.append(config|packet["metrics"]|packet["native_measurements"]); save()
            print(f"verified real10k-{config['storage']}-poolP{config['workers']} batch={int(packet['metrics']['sample_batch_ns'])/1e9:.9f}s paired={packet['native_measurements']['process_wall_seconds']}s",flush=True)
            recheck()
        raw.close(); raw = None
        fields = measurement_columns(args.numeric_arguments)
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
        print(f"Campaign{ {'literals':41,'expressions':47,'constants':48,'path-constants':49}[args.numeric_arguments]} failed: {failure}",file=sys.stderr); return 1


if __name__ == "__main__":
    raise SystemExit(main())
