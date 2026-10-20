#!/usr/bin/env python3
"""Campaign40: two finite serial named-merge observations with live controls.

Three identical ordered input topologies test multiplicity and ownership, not
DAG enrichment. No history walk, preparation/warmup children or PB/state export.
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
SCHEMA = "ogi-phylo-larch3-named-merge-measurement-v1"
MIB = 1 << 20
MASK = (1 << 64)-1
NO_SLOT = (1 << 32)-1
CONFIGURATIONS = [dict(dataset="real10k",storage=storage,workers=4) for storage in ("chain","cdra")]
ARTIFACTS = ("merge.tsv","lifecycle.tsv")
PHASES = ("before-merge","after-merge","replay","dropped-inputs","cleared")
NAMES = ("source","tree","joined")
GRAPH_FIELDS = ("slot","generation","kind","nodes","edges","mutations","load","private_current","private_limit","private_allocations","private_copies")
COUNTERS = ("objects","loads","inspections","main_current","main_limit","main_peak","main_allocations","main_copies",
    "private_current","private_reserved","private_peak_sum","private_allocations","private_copies","owned","reserved","aggregate","has_run")
INPUT_COLUMNS = ("index","source_slot","source_generation","attempted","added","problem","problem_offset","add_ns","nodes","edges","kind")
LIFECYCLE_COLUMNS = ("phase",) + COUNTERS + tuple(name+"_"+field for name in NAMES for field in GRAPH_FIELDS)
SUMMARY_FIELDS = ("count","added","published","output_nodes","output_edges","output_mutations","output_alleles","reserved_bytes","workers_requested","workers_used","snapshot_attempted","snapshot_complete","validated","cancelled","graphs_added","source_nodes","source_edges","duplicate_nodes","duplicate_edges","add_calls","add_successes","add_failures","projection_edges","projection_mutations","projection_alleles","projection_shared_updates","alternative_scanned_edges","alternative_checks","snapshot_clade_assignments","validated_nodes","validated_edges","initialize_ns","add_attempt_ns","snapshot_ns","validation_ns","total_ns","merger_limit_bytes","merger_current_bytes","merger_peak_bytes","merger_scratch_peak_bytes","merger_allocations","merger_tracked_copy_bytes","output_limit_bytes","output_current_bytes","output_peak_bytes","output_scratch_peak_bytes","output_allocations","output_tracked_copy_bytes")
SCIENCE_FIELDS = SUMMARY_FIELDS[:31]
EXACT = ("exact_live_direct_merge","exact_native_work_report","source_sample_genomes_preserved","consumed_replay_no_effect",
    "independent_output_after_input_drop","unique_workspace_accounting","stale_input_handles","zero_owned_after_cleanup")
COMMAND_PHASES = ("resident_load","resident_sample","resident_merge_prepare","resident_merge_dispatch","resident_merge_replay","resident_drop_inputs")


def fixed_recipe():
    return {"children":2,"workspace_workers":4,"native_merge_workers":1,"resident_loads":1,"resident_samples":1,
        "sample_seed":1979,"sample_id":12,"ordered_input_names":["source","tree","tree"],"ordered_input_slots":[0,1,1],
        "input_occurrences":3,"distinct_input_handles":2,"distinct_input_topologies":1,"published_outputs":1,
        "typed_command":"merge(joined,source,tree,tree);","consumed_replays":1,"dropped_input_graphs":2,
        "input_rows":3,"lifecycle_rows":5,"artifacts_per_child":2,"new_pb_exports":0,"new_state_exports":0,
        "warmups":0,"preparation_children":0,"timeout_seconds":300,"address_space_bytes":256 << 30,
        "main_bytes":512*MIB,"merge_bytes":256*MIB,"output_bytes":128*MIB,"aggregate_bytes":2048*MIB,
        "frontend_bytes":16*MIB,"reference_bytes":128*MIB,"direct_sample_bytes":128*MIB,"direct_output_bytes":128*MIB,
        "direct_merge_bytes":256*MIB,"transient_admission_bytes":896*MIB,"retained_reservation_bytes":640*MIB}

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
        "source_is_tree": True, "ordered_source_occurrences": 3, "distinct_source_handles": 2,
        "distinct_source_topologies": 1}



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



def audit_lifecycle(rows,binding):
    """Actual five-row owner/reservation/source metadata, not just native flags."""
    columns(rows,LIFECYCLE_COLUMNS); numeric_rows(rows,("phase",))
    if len(rows) != 5 or [row["phase"] for row in rows] != list(PHASES):
        raise ValueError("named merge lifecycle omits/adds/reorders finite phases")
    if {k:v for k,v in rows[1].items() if k != "phase"} != {k:v for k,v in rows[2].items() if k != "phase"}:
        raise ValueError("consumed merge replay changed actual owners/metadata/counters")
    before,after,replay,dropped,cleared = rows
    original = {name:graph_identity(before,name) for name in ("source","tree")}
    output = graph_identity(after,"joined")
    for index,row in enumerate(rows):
        result,inputs = index in (1,2,3),index < 3
        empty = index == 4
        expected = {"objects":0 if empty else 1 if index == 3 else 3 if result else 2,"loads":1,"inspections":0,
            "main_limit":512*MIB,"private_reserved":128*MIB if result else 0,"reserved":(640 if result else 512)*MIB,
            "aggregate":2048*MIB,"has_run":0}
        if any(int(row[key]) != value for key,value in expected.items()):
            raise ValueError("actual counts/retained reservation differ from the merge recipe")
        main,current,peak,limit = (int(row[k]) for k in ("main_current","private_current","private_peak_sum","private_reserved"))
        if int(row["owned"]) != main+current or int(row["owned"]) > int(row["reserved"]) or not 0 <= main <= int(row["main_peak"]) <= 512*MIB:
            raise ValueError("actual main/private owner sums/peaks differ")
        if not current <= peak <= limit:
            raise ValueError("private output current/peak/LIMIT differs")
        if empty:
            if any(int(row[k]) for k in ("owned","main_current","private_current","private_peak_sum","private_allocations","private_copies")):
                raise ValueError("cleared workspace retains charged graph owners")
        elif main <= 0:
            raise ValueError("live sources/output descriptor has no actual main owner")
        for name,slot,kind in (("source",0,0),("tree",1,1),("joined",2,2)):
            actual = graph_identity(row,name)
            present = result if name == "joined" else inputs
            if not present:
                if actual != (NO_SLOT,0,255,0,0,0,0,0,0,0,0):
                    raise ValueError("absent graph has invented identity/storage metadata")
                continue
            if actual[:3] != (slot,1,kind) or actual[6] != int(name == "source"):
                raise ValueError("actual graph kind/handle/load identity differs")
            if name != "joined":
                if actual != original[name] or actual[3:6] != (binding["nodes"],binding["edges"],binding["mutations"]) or any(actual[7:]):
                    raise ValueError("source/sample metadata or main-backed accounting changed")
            elif actual != output or not 0 < actual[7] <= actual[8] == 128*MIB or actual[9] < 1:
                raise ValueError("merged graph private identity/current/LIMIT changed after replay/drop")
        actual_private = graph_identity(row,"joined")[7:] if result else (0,0,0,0)
        if actual_private != tuple(int(row[k]) for k in ("private_current","private_reserved","private_allocations","private_copies")):
            raise ValueError("actual unique private output charge/allocation/copy differs")
    if int(after["main_current"]) <= int(before["main_current"]) or int(after["main_allocations"]) <= int(before["main_allocations"]):
        raise ValueError("merge publication acquired no independently owned result descriptors")
    if int(after["main_peak"]) < int(before["main_peak"]) or after["main_copies"] != before["main_copies"]:
        raise ValueError("merge publication copied shared-main payload or lost its peak")
    if not 0 < int(dropped["main_current"]) < int(before["main_current"]) or not int(dropped["owned"]) < int(after["owned"]):
        raise ValueError("dropping both actual input graphs released no main ownership")
    for row in (dropped,cleared):
        if any(row[key] != after[key] for key in ("main_allocations","main_copies","main_peak")):
            raise ValueError("input drop/clear allocates/copies main data or loses cumulative observations")
    if any(dropped[key] != after[key] for key in ("private_current","private_reserved","private_peak_sum","private_allocations","private_copies")):
        raise ValueError("input drop changes independently retained result owner charges")
    return {"workspace_owned_before_input_drop_bytes":int(after["owned"]),"workspace_owned_after_input_drop_bytes":int(dropped["owned"]),
        "workspace_reserved_bytes":int(after["reserved"]),"main_budget_peak_bytes":int(after["main_peak"]),
        "cumulative_graph_allocations":int(after["main_allocations"])+int(after["private_allocations"]),
        "cumulative_graph_tracked_copy_bytes":int(after["main_copies"])+int(after["private_copies"])}


def audit_inputs(rows,lifecycle,values,binding):
    """Ordered actual successful prefix plus native-count/owner corroboration."""
    columns(rows,INPUT_COLUMNS); numeric_rows(rows)
    if len(rows) != 3 or [int(r["index"]) for r in rows] != [0,1,2]:
        raise ValueError("ordered merge input transcript is missing/duplicated/reordered")
    for i,row in enumerate(rows):
        expected = {"source_slot":int(i != 0),"source_generation":1,"attempted":1,"added":1,"problem":0,"problem_offset":0,
            "nodes":binding["nodes"],"edges":binding["edges"],"kind":int(i != 0)}
        if any(int(row[key]) != value for key,value in expected.items()):
            raise ValueError("actual ordered handle/kind/input outcome differs from the recipe")
    if sum(int(r["add_ns"]) for r in rows) > required(values,"merge_total_ns"):
        raise ValueError("ordered add-attempt durations exceed the actual wrapper attempt")
    if required(values,"merge_add_attempt_ns") > sum(int(r["add_ns"]) for r in rows):
        raise ValueError("native add-attempt durations exceed actual per-input attempt durations")
    after = lifecycle[1]
    for field in ("nodes","edges","mutations"):
        required(values,"merge_output_"+field,int(after["joined_"+field]))
    for field,key in (("current_bytes","private_current"),("peak_bytes","private_peak_sum"),("allocations","private_allocations"),("tracked_copy_bytes","private_copies")):
        required(values,"merge_output_"+field,int(after[key]))
    required(values,"merge_output_limit_bytes",int(after["private_reserved"]))
    nodes,edges,mutations,alleles = (required(values,"merge_output_"+k) for k in ("nodes","edges","mutations","alleles"))
    for key,value in (("direct_nodes",nodes),("direct_edges",edges),("direct_mutations",mutations),("direct_alleles",alleles),
            ("merge_validated_nodes",nodes),("merge_validated_edges",edges),("merge_snapshot_clade_assignments",edges)):
        required(values,key,value)
    # Source occurrences minus native duplicate counts equal the resulting
    # canonical graph. Occurrences are diagnostic counts, not snapshot ancestry.
    if nodes != 1+required(values,"merge_source_nodes")-3-required(values,"merge_duplicate_nodes") or edges != required(values,"merge_source_edges")-required(values,"merge_duplicate_edges"):
        raise ValueError("native occurrence/duplicate counts disagree with final graph sizes")
    if edges != nodes-1 or mutations != alleles:
        raise ValueError("identical tree inputs unexpectedly changed scientific projection shape")
    required(values,"workspace_peak_upper_bound_bytes",int(after["main_peak"])+int(after["private_peak_sum"])+required(values,"merge_merger_peak_bytes"))
    return {key:required(values,"merge_"+key) for key in SCIENCE_FIELDS}


def audit_disjoint_attribution(values):
    command = phase(values,"resident_command_attribution")
    if abs(sum(phase(values,key) for key in COMMAND_PHASES)-command) > 1e-7:
        raise ValueError("resident command/API attribution does not sum")
    if sum(phase(values,key) for key in ("resident_command_attribution","direct_controls","proof_tsv","cleanup")) > phase(values,"paired_total")+1e-6:
        raise ValueError("disjoint command/control/proof/cleanup attribution exceeds paired wall")


def check_packet(packet,config,binding):
    if packet["returncode"] or packet["timed_out"]:
        raise RuntimeError(f"original named-merge child failed: {packet['command']}: {packet['stderr']}")
    native = packet["native_measurements"]
    for key in ("process_wall_seconds","peak_rss_kib","user_seconds","system_seconds"):
        value = float(native.get(key,"nan"))
        if not math.isfinite(value) or value < 0:
            raise ValueError("native wait4 observation absent/invalid")
    values = packet["metrics"]
    if values.get("schema") != "ogi-phylo-larch3-named-merge-v1" or values.get("storage") != config["storage"] or any(values.get(k) != "pass" for k in EXACT):
        raise ValueError("native merge schema/storage/exact live controls incomplete")
    expected = {"workers":4,"sample_seed":1979,"sample_id":12,"load_count":1,"source_nodes":binding["nodes"],"source_edges":binding["edges"],
        "source_mutations":binding["mutations"],"reference_bytes":binding["reference_bytes"],"merge_count":3,"merge_added":3,"merge_published":1,
        "merge_reserved_bytes":896*MIB,"merge_workers_requested":4,"merge_workers_used":1,"merge_snapshot_attempted":1,"merge_snapshot_complete":1,
        "merge_validated":1,"merge_cancelled":0,"merge_graphs_added":3,"merge_source_nodes":3*binding["nodes"],"merge_source_edges":3*binding["edges"],
        "merge_add_calls":3,"merge_add_successes":3,"merge_add_failures":0,"merge_projection_edges":3*binding["edges"],
        "merge_alternative_scanned_edges":3*binding["edges"],"merge_alternative_checks":0,"merge_merger_limit_bytes":256*MIB,
        "merge_merger_current_bytes":0,"merge_output_limit_bytes":128*MIB,"workspace_reserved_bytes":640*MIB,
        "direct_leaves":binding["leaves"],"result_choice_groups":0}
    for key,value in expected.items():
        required(values,key,value)
    for key in SUMMARY_FIELDS:
        required(values,"merge_"+key)
    for kind,cap in (("merger",256*MIB),("output",128*MIB)):
        current,peak,scratch = (required(values,f"merge_{kind}_{field}_bytes") for field in ("current","peak","scratch_peak"))
        if not 0 <= current <= peak <= cap or peak < 1 or not 0 <= scratch <= peak or required(values,f"merge_{kind}_allocations") < 1:
            raise ValueError("actual temporary/persistent owner current/scratch/peak/cap differs")
    if required(values,"merge_output_current_bytes") < 1:
        raise ValueError("published result has no retained private graph")
    if required(values,"merge_projection_shared_updates") != required(values,"merge_projection_mutations") or required(values,"merge_projection_alleles") < required(values,"merge_projection_mutations"):
        raise ValueError("shared input projection mutation/update work differs")
    phases = ("initialize_ns","add_attempt_ns","snapshot_ns","validation_ns")
    if sum(required(values,"merge_"+key) for key in phases) > required(values,"merge_total_ns") or required(values,"merge_total_ns")/1e9 > phase(values,"resident_merge_dispatch")+1e-9:
        raise ValueError("native merge disjoint attempt phases exceed attempt/typed dispatch")
    audit_disjoint_attribution(values)
    if phase(values,"paired_total") > float(native["process_wall_seconds"])+1e-6:
        raise ValueError("paired attribution exceeds actual process wall")
    for key in ("workspace_owned_before_input_drop_bytes","workspace_owned_after_input_drop_bytes","workspace_peak_upper_bound_bytes","main_budget_peak_bytes",
            "cumulative_graph_allocations","cumulative_graph_tracked_copy_bytes","result_graph_planned_bytes","result_graph_reserved_bytes",
            "result_graph_metadata_bytes","result_graph_genome_index_bytes","frontend_memory_budget_peak_bytes","reference_budget_peak_bytes",
            "direct_sample_budget_peak_bytes","direct_output_budget_peak_bytes"):
        if required(values,key) < 1:
            raise ValueError("positive owner/resource observation absent")
    required(values,"result_graph_retained_virtual_bytes")
    for key,cap in (("frontend_memory_budget_peak_bytes",16*MIB),("reference_budget_peak_bytes",128*MIB),
            ("direct_sample_budget_peak_bytes",128*MIB),("direct_output_budget_peak_bytes",128*MIB)):
        if required(values,key) > cap:
            raise ValueError("separate proof/frontend charged owner exceeds its explicit limit")


def audit_artifacts(prefix,binding,values):
    artifacts = {suffix:identity(Path(str(prefix)+"."+suffix)) for suffix in ARTIFACTS}
    inputs,lifecycle = (read_table(artifacts[suffix]["path"]) for suffix in ARTIFACTS)
    observed = audit_lifecycle(lifecycle,binding)
    for key,value in observed.items():
        required(values,key,value)
    return artifacts,audit_inputs(inputs,lifecycle,values,binding)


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
            "proof_policy":"one resident load/sample; typed ordered source,tree,tree merge versus separate reference import/sample/direct three adds/snapshot/final validator; exact live output fields/payload/genomes/native work/actual budgets, unchanged source/sample before actual drops; independent output still exact after input drops; consumed replay actual owner/counter equality; shared kernels, not independent real10k biology",
            "measurement_policy":"two workspaceP4 children; native add/snapshot/validation serial workers1, no ingestion/snapshot scaling claim; attempt phases inside typed dispatch; resident_command_attribution sums typed load/sample/merge/replay PLUS the direct workspace.drop_graph API for both inputs, interleaved with direct/proof work; paired wait4 includes all reference/sample/direct/proof/parse/cleanup owners; temporary merger current0, final private output current retained; quota/current/owner-peak envelope/retained result VA/processRSS are separate measures",
            "scope_limits":"three ordered occurrences have identical canonical tree topology, zero alternatives claimed; source and sampled handles are distinct, repeated tree is deliberate; tiny exact distinct-topology DAG/multiplicity/first-float oracles cover enrichment/order; snapshot scientific projection is not archival metadata/occurrence ancestry; zero PB/state exports and no independent retained cross-process output serialization oracle; no timing/allocator/biology gate",
            "failure_policy":"retain and flush original child before validation; stop and preserve original failure/partial TSVs, never overwrite/retry/redraw epoch; choose explicitly fresh paths for any later authorized retry"}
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
            prefix = directory/f"real10k-{config['storage']}-workers-4"
            command = [str(programs["workload"]),"--input",binding["source"]["path"],"--storage",config["storage"],"--export-prefix",str(prefix)]
            packet = run_command(command,programs["runner"],recipe["timeout_seconds"],recipe["address_space_bytes"])
            manifest["raw_records"] += 1
            raw.write(json.dumps({"raw_sequence":manifest["raw_records"],"configuration":config,**packet},sort_keys=True)+"\n");raw.flush();save()
            check_packet(packet,config,binding);artifacts,science = audit_artifacts(prefix,binding,packet["metrics"])
            if reference is not None and science != reference:
                raise ValueError("actual scientific records/native work differ across backings")
            reference = science
            manifest["observations"].append({"configuration":config,"raw_sequence":manifest["raw_records"],"science":science,"artifacts":artifacts})
            rows.append(config|packet["metrics"]|packet["native_measurements"]);save()
            print(f"verified real10k-{config['storage']}-workspaceP4/nativeP1 command={packet['metrics']['resident_command_attribution_seconds']}s paired={packet['native_measurements']['process_wall_seconds']}s",flush=True)
            recheck()
        raw.close();raw = None
        fields = ("dataset","storage","workers","merge_workers_used","merge_count","merge_added","merge_published","merge_output_nodes","merge_output_edges",
            "merge_output_mutations","merge_output_alleles","merge_source_nodes","merge_source_edges","merge_duplicate_nodes","merge_duplicate_edges",
            "merge_initialize_ns","merge_add_attempt_ns","merge_snapshot_ns","merge_validation_ns","merge_total_ns",
            "resident_load_seconds","resident_sample_seconds","resident_merge_prepare_seconds","resident_merge_dispatch_seconds","resident_merge_replay_seconds",
            "resident_drop_inputs_seconds","resident_command_attribution_seconds","direct_controls_seconds","proof_tsv_seconds","cleanup_seconds","paired_total_seconds",
            "process_wall_seconds","peak_rss_kib","workspace_owned_before_input_drop_bytes","workspace_owned_after_input_drop_bytes","workspace_reserved_bytes",
            "merge_reserved_bytes","workspace_peak_upper_bound_bytes","merge_merger_peak_bytes","merge_output_peak_bytes","cumulative_graph_allocations",
            "cumulative_graph_tracked_copy_bytes","result_graph_retained_virtual_bytes","result_choice_groups")
        with output.open("x",newline="") as stream:
            writer = csv.DictWriter(stream,fieldnames=fields,delimiter="\t");writer.writeheader()
            for row in rows:
                writer.writerow({key:row[key] for key in fields})
        manifest.update(status="complete",completed_utc=datetime.now(timezone.utc).isoformat(),raw_identity=identity(raw_path),output_identity=identity(output));save()
        print(f"complete: {output}");return 0
    except Exception as failure:
        if raw is not None:
            raw.close()
        if owned:
            manifest.update(status="failed",failure=str(failure),failed_utc=datetime.now(timezone.utc).isoformat())
            manifest_path.write_text(json.dumps(manifest,indent=2,sort_keys=True)+"\n")
            failure_path.write_text(json.dumps({"error":str(failure),"traceback":traceback.format_exc()},indent=2)+"\n")
        print(f"Campaign40 failed: {failure}",file=sys.stderr);return 1


if __name__ == "__main__":
    raise SystemExit(main())
