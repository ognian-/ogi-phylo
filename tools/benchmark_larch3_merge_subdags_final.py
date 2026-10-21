#!/usr/bin/env python3
"""One chain/P1 pair: final selected-DAG batch versus three singular bridges.

Both reuse the ORIGINAL immutable DONOR. This TREE-degenerate control tests
validation/BASE/snapshot reuse and ownership, not general DAG scaling, pure
kernel speed or equality of occurrence ancestry across materialized snapshots.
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

import benchmark_larch3_merge_subdag as single
from benchmark_larch3_merge_subdag import MIB, INPUT, OUTPUT_FIELDS, VALIDATION_FIELDS, INPUT_FIELDS, FRAGMENT_FIELDS, BATCH_FIELDS, SUBDAG_FIELDS
from benchmark_larch3_merge_subdag import required, quoted, run_with_input, parse_response, schema, handle, budget
from benchmark_larch3_merge_subdag import audit_invocation, identity, build_identity, source_identity, archived

SCHEMA="ogi-phylo-larch3-merge-subdags-final-measurement-v1"
CONFIGURATIONS=[dict(storage="chain",workers=1,arm=arm) for arm in ("control","batch")]
VALIDATION_FIELDS_EXTRA=("unique_donors","donor_validation_attempts","donors_validated","donor_validation_reuses","donor_validation_ns")
MERGE_FIELDS=single.reference.owners.ORDINARY_FIELDS+BATCH_FIELDS+VALIDATION_FIELDS_EXTRA
SELECTION_FIELDS=("index","source")+SUBDAG_FIELDS+("validation_input","validation_attempted","validation_reused","donor_validation_ns")
MEASUREMENT_FIELDS=("storage","workers","arm","process_wall_seconds","peak_rss_kib","user_seconds","system_seconds",
    "merge_pipeline_ns","snapshot_count","snapshot_ns","base_add_ns","native_batch_ns","stage_validation_ns",
    "donor_validation_attempts","donor_validation_reuses","batch_donor_validation_ns","selection_ns","source_node_scans",
    "local_nodes","internal_edges","context_attachments","context_node_scans",*OUTPUT_FIELDS,"joined_current_bytes",
    "intermediate_current_max_bytes","merger_peak_max_bytes","output_peak_max_bytes","merge_allocations_sum",
    "merge_tracked_copy_sum_bytes","merge_admission_max_bytes","survivor_validation_ns","survivor_sample_ns","final_main_bytes")


def fixed_recipe():
    return {key:value for key,value in single.fixed_recipe().items() if key not in (
        "arms","parent_seed","parent_id","parent_count","parent_sample_admission_bytes","extraction_admission_bytes",
        "clade","unchanged_fragment","expected_contexts","local_fragment_successes","extraction_calls","extraction_jobs","merge_calls","merge_inputs","workspace_effects","stdout_lines",
        "inventory_graph_counts","merge_admission_bytes","snapshot_count","validation_admission_bytes","complete_graphs_added",
        "direct_source_node_scans","direct_selection_node_visits","direct_selection_edge_visits","direct_selection_incoming_scans",
        "direct_alternative_scanned_edges","direct_alternative_checks")}|dict(
        arms=["control","batch"],selected_requests=[dict(donor="source",edge=13252)]*3,
        merge_calls={"control":3,"batch":1},complete_base_adds={"control":3,"batch":1},snapshot_count={"control":3,"batch":1},
        donor_validation_attempts={"control":3,"batch":1},donor_validation_reuses={"control":0,"batch":2},
        original_donor_retained=True,workspace_effects={"control":25,"batch":17},stdout_lines={"control":56,"batch":39},
        inventory_graph_counts={"control":[1,2,3,2,3,2,2,1,2,1,0],"batch":[1,2,2,1,2,1,0]},
        merge_admission_bytes={"control":[n*MIB for n in (896,1024,1024)],"batch":[896*MIB]},
        validation_admission_bytes=[704*MIB]*3,parent_samples=0,extraction_calls=0,extraction_jobs=0,
        source_node_scans_per_selection=13299,selection_node_visits=696,selection_edge_visits=695,selection_incoming_scans=695,
        alternative_scanned_edges=696,alternative_checks=0,local_occurrences=3,local_fragment_successes=3,
        contexts_per_selection=1,unchanged_selected_projection=True,
        proof_scope="same original TREE DONOR edge13252 three times. Batch reuses validation within ONE request only and stages all before final contexts. Control repeats full donor validation, BASE seed and snapshot three times; compound workflow, NOT identical kernel/lifetime/occurrence ancestry or general DAG scaling")


def input_binding(path):
    # Current corrected +0 descriptor; original Campaign63 manifest stays intact.
    return single.input_binding(path)|dict(selected_requests=[dict(donor="source",edge=13252)]*3,donor_is_original_source=True)
def cli_command(workload,config):return single.cli_command(workload,config)


def stdin_source(path,arm):
    if arm not in ("control","batch"):raise ValueError("unknown frozen subdag batch arm")
    lines=["load(source,"+quoted(path)+");","objects;"]
    if arm=="batch":lines += ["merge_subdags_final(joined,source,source,13252,source,13252,source,13252);","objects;"]
    else:lines += ["merge_subdag(tmp0,source,source,13252);","objects;","merge_subdag(tmp1,tmp0,source,13252);","objects;",
        "drop(tmp0);","objects;","merge_subdag(joined,tmp1,source,13252);","objects;","drop(tmp1);","objects;"]
    return "\n".join(lines+["validate(joined);","objects;","drop(source);","validate(joined);","objects;",
        "sample_batch(probe,joined,1979,12,1);","objects;","drop(joined);","validate(probe_0);","objects;",
        "drop(probe_0);","objects;","quit;"])+"\n"


def audit_selection(row,binding,peak):
    exact=dict(source_edge=13252,source_parent=5,source_root=12,source_nodes=binding["nodes"],source_edges=binding["edges"],
        selected_nodes=696,selected_edges=696,selected_leaves=516,boundary_entries=31,source_validated=1,selection_complete=1,
        source_node_scans=binding["nodes"],selection_node_visits=696,selection_edge_visits=695,selection_incoming_scans=695,
        alternative_scanned_edges=696,alternative_checks=0)
    for suffix in ("edges","mutations","alleles","shared_updates","copied_materializations","copied_builds"):
        exact["alternative_projection_"+suffix]=0
    for key,value in exact.items():required(row,"subdag_"+key,value)
    if not 0<required(row,"subdag_selection_scratch_bytes")<=peak:raise ValueError("selector capacity exceeds actual merger owner peak")


def audit_common(row,inputs,stages,binding,destination,base,reservation,count):
    if row["handle"]!=destination or len(inputs)!=count+1 or len(stages)!=count:raise ValueError("selected-DAG destination/input/phase count differs")
    exact=dict(count=count+1,added=count+1,published=1,reserved_bytes=reservation*MIB,workers_requested=1,workers_used=1,
        snapshot_attempted=1,snapshot_complete=1,validated=1,cancelled=0,graphs_added=1,
        source_nodes=binding["nodes"],source_edges=binding["edges"],add_calls=1,add_successes=1,add_failures=0,
        projection_edges=binding["edges"],projection_mutations=binding["mutations"],projection_alleles=binding["source_alleles"],
        projection_shared_updates=binding["mutations"],alternative_scanned_edges=binding["edges"],alternative_checks=0,
        output_nodes=binding["nodes"],output_edges=binding["edges"],output_mutations=binding["mutations"],output_alleles=binding["source_alleles"],
        snapshot_clade_assignments=binding["edges"],validated_nodes=binding["nodes"],validated_edges=binding["edges"],duplicate_nodes=count*696,duplicate_edges=count*696,
        batch_attempted=1,batch_complete=1,batch_count=count,batch_stage_attempted=count,batch_staged=count,batch_attach_attempted=count,batch_attached=count,
        batch_final_prefix_nodes=binding["nodes"],batch_problem=0,batch_problem_offset=0,batch_local_nodes=count*696,batch_internal_edges=count*695,
        batch_context_attachments=count,batch_context_node_scans=count*(binding["nodes"]-1),batch_statistics_leaf_sets=0,batch_projection_edges=count*696,
        batch_projection_mutations=count*1057,batch_projection_alleles=count*1057,batch_projection_shared_updates=count*1057,
        batch_projection_copied_materializations=0,batch_projection_copied_builds=0)
    for key,value in exact.items():required(row,key,value)
    if required(row,"batch_context_partition_probes")<count:raise ValueError("native context discovery omitted")
    for index,(item,source) in enumerate(zip(inputs,[base]+["0:1"]*count)):
        schema(item,INPUT_FIELDS,("source",))
        if item["source"]!=source:raise ValueError("BASE chain or ORIGINAL DONOR handle differs")
        for key,value in dict(index=index,attempted=1,added=1,problem=0,problem_offset=0).items():required(item,key,value)
    for index,(item,common) in enumerate(zip(stages,inputs[1:])):
        schema(item,FRAGMENT_FIELDS,("source",))
        if item["source"]!="0:1":raise ValueError("staged DONOR must remain original source")
        for key,value in dict(index=index,stage_attempted=1,staged=1,attach_attempted=1,attached=1,problem=0,problem_offset=0).items():required(item,key,value)
        required(common,"add_ns",required(item,"stage_ns")+required(item,"attach_ns"))
    budget(row,"merger",256*MIB,True);budget(row,"output",128*MIB,False)
    total=required(row,"batch_total_ns")
    if sum(required(row,"batch_"+phase+"_ns") for phase in ("setup","validation","local","context","statistics"))>total:
        raise ValueError("disjoint native phases exceed batch total")
    if sum(required(item,"stage_ns")+required(item,"attach_ns") for item in stages)+required(row,"batch_statistics_ns")>total:
        raise ValueError("active stage/attach/statistics exceed batch total")
    if required(row,"add_attempt_ns")>required(inputs[0],"add_ns") or required(inputs[0],"add_ns")+total+sum(required(row,key) for key in ("initialize_ns","snapshot_ns","validation_ns"))>required(row,"total_ns"):
        raise ValueError("BASE/native/snapshot/validation timing containment differs")


def audit_merge(row,inputs,selections,stages,config,binding,destination,base,reservation):
    batch=config["arm"]=="batch";count=3 if batch else 1
    schema(row,MERGE_FIELDS if batch else single.MERGE_FIELDS,("handle",))
    audit_common(row,inputs,stages,binding,destination,base,reservation,count)
    if batch:
        if len(selections)!=3:raise ValueError("missing copied selection reports")
        for key,value in dict(unique_donors=1,donor_validation_attempts=1,donors_validated=1,donor_validation_reuses=2).items():required(row,key,value)
        for index,item in enumerate(selections):
            schema(item,SELECTION_FIELDS,("source",))
            if item["source"]!="0:1":raise ValueError("selection DONOR is not original source")
            for key,value in dict(index=index,validation_input=0,validation_attempted=int(index==0),validation_reused=int(index!=0)).items():required(item,key,value)
            audit_selection(item,binding,required(row,"merger_peak_bytes"))
            if index:required(item,"donor_validation_ns",0)
        required(row,"donor_validation_ns",sum(required(item,"donor_validation_ns") for item in selections))
        if required(row,"donor_validation_ns")>required(row,"batch_validation_ns"):raise ValueError("shared donor validation exceeds containing stage validation")
    else:
        if selections:raise ValueError("legacy singular schema has no copied selection rows")
        audit_selection(row,binding,required(row,"merger_peak_bytes"))
    reports=selections if batch else [row]
    if sum(required(item,"subdag_selection_ns") for item in reports)>required(row,"batch_setup_ns") or sum(required(item,"subdag_alternative_ns") for item in reports)>required(row,"batch_local_ns"):
        raise ValueError("nested selector/alternative views exceed setup/local phases")
    return {key:value for key,value in row.items() if key not in ("handle","workers_requested") and not key.endswith("_ns") and not any(term in key for term in ("bytes","allocations"))}


def audit_stdout(packet,config,binding):
    if packet["returncode"] or packet["timed_out"]:raise RuntimeError("original final subdags CLI failed: "+packet["stderr"])
    if packet["stderr"]:raise ValueError("successful actual CLI emitted diagnostics")
    for key in ("process_wall_seconds","peak_rss_kib","user_seconds","system_seconds"):
        value=float(packet["native_measurements"].get(key,"nan"))
        if not math.isfinite(value) or value<0:raise ValueError("actual wait4 observation missing/nonfinite")
    rows=[parse_response(line) for line in packet["stdout"].splitlines()];at=0
    def take(kind,name=None):
        nonlocal at
        if at==len(rows) or rows[at][:2]!=(kind,name):raise ValueError(f"unexpected/missing actual response {kind} {name}")
        row=rows[at][2];at+=1;return row
    loaded=take("loaded","source");schema(loaded,("handle","loads"),("handle",));required(loaded,"loads",1)
    if loaded["handle"]!="0:1":raise ValueError("MAIN source identity differs")
    expected=dict(source=dict(handle="0:1",kind="loaded_dag",nodes=binding["nodes"],edges=binding["edges"],mutations=binding["mutations"]))
    live=["source"];inventories=[single.reference.owners.inventory(take,live,expected)];current=int(inventories[0][0]["owned_bytes"])
    def inventory(released=False):
        nonlocal current
        live.sort(key=lambda name:handle(expected[name]["handle"])[0]);item=single.reference.owners.inventory(take,live,expected)
        if released and current!=int(item[0]["owned_bytes"]):raise ValueError("preceding owner release disagrees with inventory")
        inventories.append(item);current=int(item[0]["owned_bytes"]);return item
    def drop(name):
        nonlocal current
        row=take("dropped",name);schema(row,("handle","retained_graphs","loads","workspace_owned_bytes","reserved_bytes"),("handle",))
        if row["handle"]!=expected[name]["handle"] or name not in live:raise ValueError("drop checked name/generation differs")
        live.remove(name)
        for key,value in dict(retained_graphs=len(live),loads=1,reserved_bytes=(512+128*sum(name!="source" for name in live))*MIB).items():required(row,key,value)
        after=required(row,"workspace_owned_bytes")
        if not after<current or current-after<int(expected[name].get("private_owned_bytes",0)):raise ValueError("drop releases no actual complete owner")
        current=after
    merges=[];input_rows=[];selection_rows=[];stage_rows=[];merge_science=[]
    def merge(name,destination,base,reservation):
        batch=config["arm"]=="batch";tag="merge_subdags_final" if batch else "merge_subdag";count=3 if batch else 1
        row=take(tag,name);inputs=[take(tag+"_input",name) for _ in range(count+1)]
        selections=[take(tag+"_selection",name) for _ in range(count)] if batch else []
        stages=[take(tag+"_fragment",name) for _ in range(count)]
        merge_science.append(audit_merge(row,inputs,selections,stages,config,binding,destination,base,reservation))
        merges.append(row);input_rows.append(inputs);selection_rows.append(selections);stage_rows.append(stages)
        expected[name]=dict(handle=destination,kind="merged_result",nodes=row["output_nodes"],edges=row["output_edges"],mutations=row["output_mutations"],
            private_owned_bytes=row["output_current_bytes"],private_reserved_bytes=row["output_limit_bytes"])
        live.append(name);return inventory()
    if config["arm"]=="batch":joined=merge("joined","1:1","0:1",896)
    elif config["arm"]=="control":
        first=merge("tmp0","1:1","0:1",896);second=merge("tmp1","2:1","1:1",1024)
        if first[1][:1]!=inventories[0][1] or second[1][:-1]!=first[1]:raise ValueError("control wrapper alters retained DONOR/preceding result")
        drop("tmp0");kept=inventory(True)
        if kept[1]!=[second[1][0],second[1][-1]]:raise ValueError("first intermediate retirement changes survivors")
        third=merge("joined","1:2","2:1",1024)
        if third[1][0]!=kept[1][0] or third[1][-1]!=kept[1][-1]:raise ValueError("last singular changes original DONOR/tmp1")
        drop("tmp1");joined=inventory(True)
        if joined[1]!=third[1][:-1]:raise ValueError("second intermediate retirement changes final result")
    else:raise ValueError("unknown frozen subdag batch arm")
    if joined[1][:1]!=inventories[0][1]:raise ValueError("ingestion changes original DONOR")
    validations=[single.reference.owners.validation(take,config,("joined",),joined[1],expected,live)];readonly=inventory()
    if readonly!=joined:raise ValueError("read-only validation changes owners")
    drop("source");validations.append(single.reference.owners.validation(take,config,("joined",),joined[1],expected,live));survivor=inventory(True)
    if survivor[1]!=joined[1][-1:]:raise ValueError("joined changes after original DONOR/BASE dies")
    probe_batch=take("sample_batch","probe");probe=take("sample_job","probe_0")
    probe_science=single.reference.audit_sample(probe_batch,probe,config,binding,expected["joined"]["handle"],"0:2",800)
    expected["probe_0"]=dict(handle="0:2",kind="sampled_tree",nodes=probe["selected_nodes"],edges=probe["selected_edges"],mutations=probe["selected_mutations"],
        private_owned_bytes=probe["output_current_bytes"],private_reserved_bytes=probe["output_limit_bytes"])
    live.append("probe_0");sampled=inventory()
    if sampled[1][1:]!=survivor[1]:raise ValueError("source-free sample changes joined owner")
    drop("joined");validations.append(single.reference.owners.validation(take,config,("probe_0",),sampled[1],expected,live));descendant=inventory(True)
    if descendant[1]!=sampled[1][:1]:raise ValueError("sampled descendant changes after joined dies")
    drop("probe_0");inventory(True)
    if at!=len(rows) or len(rows)!=fixed_recipe()["stdout_lines"][config["arm"]] or [int(item[0]["graphs"]) for item in inventories]!=fixed_recipe()["inventory_graph_counts"][config["arm"]]:raise ValueError("frozen response/effect/owner lifecycle differs")
    work=[[{key:job[key] for key in VALIDATION_FIELDS} for job in validation[1]] for validation in validations]
    if work[0]!=work[1]:raise ValueError("joined validation changes after source destruction")
    for entries in work:
        for key,value in dict(tree_fast_path=1,nodes_checked=binding["nodes"],edges_checked=binding["edges"]).items():required(entries[0],key,value)
    sequential=sum(required(row,"total_ns") for row in merges)+required(probe_batch,"total_ns")+sum(required(item[0],"total_ns") for item in validations)
    if sequential/1e9>float(packet["native_measurements"]["process_wall_seconds"]):raise ValueError("disjoint wrapper intervals exceed whole actual CLI wall")
    return dict(merges=merges,merge_inputs=input_rows,selections=selection_rows,stages=stage_rows,merge_science=merge_science,probe_batch=probe_batch,
        probe=probe,probe_science=probe_science,validations=validations,validation_work=work,inventories=[item[0] for item in inventories],graphs=[item[1] for item in inventories])


def comparison(proof):return {key:proof[key] for key in ("probe_science","validation_work")}|dict(final_geometry={key:proof["merges"][-1][key] for key in OUTPUT_FIELDS})


def measurement_row(config,packet,proof):
    rows=proof["merges"];final=rows[-1];batch=config["arm"]=="batch";selections=[item for group in proof["selections"] for item in group] if batch else rows
    return config|packet["native_measurements"]|dict(merge_pipeline_ns=sum(required(row,"total_ns") for row in rows),snapshot_count=len(rows),snapshot_ns=sum(required(row,"snapshot_ns") for row in rows),
        base_add_ns=sum(required(group[0],"add_ns") for group in proof["merge_inputs"]),native_batch_ns=sum(required(row,"batch_total_ns") for row in rows),stage_validation_ns=sum(required(row,"batch_validation_ns") for row in rows),
        donor_validation_attempts=required(final,"donor_validation_attempts") if batch else 3,donor_validation_reuses=required(final,"donor_validation_reuses") if batch else 0,
        batch_donor_validation_ns=final["donor_validation_ns"] if batch else 0,selection_ns=sum(required(item,"subdag_selection_ns") for item in selections),source_node_scans=sum(required(item,"subdag_source_node_scans") for item in selections),
        **{key:sum(required(row,"batch_"+key) for row in rows) for key in ("local_nodes","internal_edges","context_attachments","context_node_scans")},**{key:final[key] for key in OUTPUT_FIELDS},
        joined_current_bytes=final["output_current_bytes"],intermediate_current_max_bytes=max((required(row,"output_current_bytes") for row in rows[:-1]),default=0),
        merger_peak_max_bytes=max(required(row,"merger_peak_bytes") for row in rows),output_peak_max_bytes=max(required(row,"output_peak_bytes") for row in rows),
        merge_allocations_sum=sum(required(row,prefix+"_allocations") for row in rows for prefix in ("merger","output")),merge_tracked_copy_sum_bytes=sum(required(row,prefix+"_tracked_copy_bytes") for row in rows for prefix in ("merger","output")),
        merge_admission_max_bytes=max(required(row,"reserved_bytes") for row in rows),survivor_validation_ns=proof["validations"][1][0]["total_ns"],survivor_sample_ns=proof["probe_batch"]["total_ns"],final_main_bytes=proof["inventories"][-1]["main_owned_bytes"])


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    for key in ("workload","runner","output"):parser.add_argument("--"+key,type=Path,required=True)
    parser.add_argument("--input",type=Path,default=INPUT)
    for key,default in (("source",Path(__file__).resolve().parents[1]),("libogi-source",Path("/home/ogi-agent/github/libogi")),("ckit-source",Path("/home/ogi-agent/github/ckit"))):parser.add_argument("--"+key,type=Path,default=default)
    args=parser.parse_args();manifest=raw=None;owned=False
    try:
        output=archived(args.output);manifest_path,raw_path,failure_path=(Path(str(output)+suffix) for suffix in (".manifest.json",".runs.jsonl.gz",".failure.json"))
        if any(path.exists() for path in (output,manifest_path,raw_path,failure_path)):raise ValueError("epoch exists; retain original attempts and choose fresh paths")
        programs={"workload":args.workload.resolve(),"runner":args.runner.resolve()};executables={key:identity(path)|{"build":build_identity(path)} for key,path in programs.items()}
        repositories={"ogi_phylo":args.source.resolve(),"libogi":args.libogi_source.resolve(),"ckit":args.ckit_source.resolve()};sources={key:source_identity(path) for key,path in repositories.items()}
        binding=input_binding(args.input);recipe=fixed_recipe();scripts={arm:stdin_source(binding["source"]["path"],arm) for arm in ("control","batch")};output.parent.mkdir(parents=True,exist_ok=True)
        manifest=dict(schema=SCHEMA,status="prepared",started_utc=datetime.now(timezone.utc).isoformat(),recipe=recipe,configurations=CONFIGURATIONS,executables=executables,sources=sources,input_binding=binding,observations=[],raw_records=0,platform=platform.platform(),cpu_affinity=sorted(os.sched_getaffinity(0)),
            proof_policy="ZERO exports; TREE-degenerate SAME original immutable DONOR/source edge13252 repeated3. Compare copied final science/geometry/source-free ownership, NOT general DAG scaling, exact graph bytes or snapshot occurrence ancestry. Tiny literal DAG tests own reverse-prerequisite/shared-descendant science. Current +0 absent-field6 metadata does not alter original C63 epoch",
            measurement_policy="ONE chain/P1 pair, two fresh whole CLI children. Batch BASE/snapshot/unique-DONORvalidation1 versus control3; all3 local selections/scans remain. Different lifetime/LIMIT/materialization shapes, not equal kernels. donor_validation_ns is new shared-validation-only subset of batch stage validation; control lacks that isolated timer, so batch_donor_validation_ns0 there means unreported, NOT no validation cost. Active/phase/nested selector/alternative times overlap; do not double-add or sum owner peaks as simultaneousRSS. No timing/quality/statistical gate",
            failure_policy="original argv/stdin/stdout/stderr/wait4 flushed BEFORE strict checking; stop first failure, no retry/redraw/overwrite/warmup/preparation/history/20B/PB/state/script exports")
        with manifest_path.open("x") as stream:stream.write(json.dumps(manifest,indent=2,sort_keys=True)+"\n")
        owned=True;raw=gzip.open(raw_path,"xt",encoding="utf-8")
        def save():manifest_path.write_text(json.dumps(manifest,indent=2,sort_keys=True)+"\n")
        def recheck():
            if input_binding(args.input)!=binding:raise ValueError("frozen canonical input changed")
            for key,path in programs.items():
                if identity(path)|{"build":build_identity(path)}!=executables[key]:raise ValueError("frozen executable/build changed")
            for key,path in repositories.items():
                now=source_identity(path)
                if any(now[field]!=sources[key][field] for field in ("commit","source_sha256")):raise ValueError("frozen source changed")
        common=None;measurements=[];manifest["status"]="running";save()
        for config in CONFIGURATIONS:
            source=scripts[config["arm"]];command=cli_command(programs["workload"],config);packet=run_with_input(command,programs["runner"],source,recipe["timeout_seconds"],recipe["address_space_bytes"])
            manifest["raw_records"]+=1;raw.write(json.dumps(dict(raw_sequence=manifest["raw_records"],configuration=config,**packet),sort_keys=True)+"\n");raw.flush();save()
            audit_invocation(packet,command,source);proof=audit_stdout(packet,config,binding);science=comparison(proof)
            if common is not None and science!=common:raise ValueError("TREE-degenerate copied final science/geometry differs")
            if common is None:common=science
            manifest["observations"].append(dict(configuration=config,raw_sequence=manifest["raw_records"],**proof));measurements.append(measurement_row(config,packet,proof));save();recheck();print(f"verified chain-P1-{config['arm']}",flush=True)
        raw.close();raw=None
        with output.open("x",newline="") as stream:
            writer=csv.DictWriter(stream,fieldnames=MEASUREMENT_FIELDS,delimiter="\t");writer.writeheader();writer.writerows({key:row[key] for key in MEASUREMENT_FIELDS} for row in measurements)
        manifest.update(status="complete",completed_utc=datetime.now(timezone.utc).isoformat(),raw_identity=identity(raw_path),output_identity=identity(output));save();print(f"complete: {output}");return 0
    except Exception as failure:
        if raw is not None:raw.close()
        if owned:
            manifest.update(status="failed",failure=str(failure),raw_identity=identity(raw_path));manifest_path.write_text(json.dumps(manifest,indent=2,sort_keys=True)+"\n");failure_path.write_text(json.dumps(dict(error=str(failure),traceback=traceback.format_exc()),indent=2)+"\n")
        print(f"Campaign64 failed: {failure}",file=sys.stderr);return 1


if __name__=="__main__":raise SystemExit(main())
