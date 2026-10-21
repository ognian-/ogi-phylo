#!/usr/bin/env python3
"""Eight fresh real10k children: ordered batch versus three singular snapshots.

Same unchanged fragment and copied science, not equal occurrence ancestry,
unique-tree counts, full graph bytes or independent biological improvement.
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

import benchmark_larch3_merge_fragment as single
from benchmark_larch3_merge_fragment import MIB, INPUT, MERGE_FIELDS, INPUT_FIELDS, OUTPUT_FIELDS, VALIDATION_FIELDS
from benchmark_larch3_merge_fragment import required, quoted, run_with_input, parse_response, schema, handle, budget
from benchmark_larch3_merge_fragment import audit_invocation, identity, build_identity, source_identity, archived

SCHEMA="ogi-phylo-larch3-merge-fragments-measurement-v1"
CONFIGURATIONS=[dict(storage=storage,workers=workers,arm=arm)
    for storage in ("chain","cdra") for workers in (1,4) for arm in ("control","batch")]
LOCAL_FIELDS=tuple("""fragment_calls fragment_successes fragment_failures fragment_local_nodes fragment_internal_edges
    fragment_context_attachments fragment_context_node_scans fragment_context_partition_probes fragment_statistics_leaf_sets
    fragment_projection_edges fragment_projection_mutations fragment_projection_alleles fragment_projection_shared_updates
    fragment_projection_copied_materializations fragment_projection_copied_builds""".split())
MEASUREMENT_FIELDS=("storage","workers","arm","process_wall_seconds","peak_rss_kib","user_seconds","system_seconds",
    "parent_sample_ns","extract_ns","merge_pipeline_ns","snapshot_count","snapshot_ns","base_add_ns","fragment_add_ns",
    "fragment_attempt_ns","fragment_local_nodes","fragment_internal_edges","fragment_context_attachments","fragment_context_node_scans",
    "fragment_context_partition_probes",*OUTPUT_FIELDS,"joined_current_bytes","intermediate_current_max_bytes",
    "merger_peak_max_bytes","merge_output_peak_max_bytes","merge_allocations_sum","merge_tracked_copy_sum_bytes",
    "merge_admission_max_bytes","survivor_validation_ns","survivor_sample_ns","final_main_bytes")


def fixed_recipe():
    return {key:value for key,value in single.fixed_recipe().items() if key not in (
        "merge_fragment_calls","merge_inputs","snapshot_count","complete_graphs_added","local_fragment_successes","expected_contexts",
        "workspace_effects","stdout_lines","inventory_graph_counts","merge_admission_bytes")}|dict(
        children=8,arms=["control","batch"],ordered_fragments=["frag_0"]*3,
        merge_inputs={"batch":["source","frag_0","frag_0","frag_0"],
            "control":[["source","frag_0"],["tmp0","frag_0"],["tmp1","frag_0"]]},
        merge_calls={"batch":1,"control":3},snapshot_count={"batch":1,"control":3},
        complete_graphs_added={"batch":1,"control":3},local_fragment_successes=3,contexts_per_fragment=1,
        workspace_effects={"batch":21,"control":29},stdout_lines={"batch":45,"control":73},
        inventory_graph_counts={"batch":[3,4,4,1,2,1,0],"control":[3,4,5,4,5,4,4,1,2,1,0]},
        merge_admission_bytes={"batch":[1152*MIB],"control":[1152*MIB,1280*MIB,1280*MIB]},
        occurrence_policy="batch keeps one complete BASE plus three local contributions; control snapshots erase ancestry between successive complete seeds; compare scientific projection, NOT occurrence equality")


def input_binding(path):
    return single.input_binding(path)|dict(ordered_fragments=["frag_0"]*3,control_complete_seeds=3,batch_complete_seeds=1)


def cli_command(workload,config):return single.cli_command(workload,config)


def stdin_source(path,arm):
    if arm not in ("control","batch"):raise ValueError("unknown frozen fragment batch arm")
    lines=["load(source,"+quoted(path)+");","sample_batch(parent,source,1979,12,1);","extract_many(frag,parent_0,12);","objects;"]
    if arm=="batch":lines += ["merge_fragments(joined,source,frag_0,frag_0,frag_0);","objects;"]
    else:lines += ["merge_fragment(tmp0,source,frag_0);","objects;","merge_fragment(tmp1,tmp0,frag_0);","objects;",
        "drop(tmp0);","objects;","merge_fragment(joined,tmp1,frag_0);","objects;","drop(tmp1);","objects;"]
    return "\n".join(lines+["validate(joined);","objects;","drop(source);","drop(parent_0);","drop(frag_0);",
        "validate(joined);","objects;","sample_batch(probe,joined,1979,12,1);","objects;","drop(joined);",
        "validate(probe_0);","objects;","drop(probe_0);","objects;","quit;"])+"\n"


def audit_merge(row,inputs,config,binding,fragment,destination,source,reservation,count):
    schema(row,MERGE_FIELDS,("handle",))
    if row["handle"]!=destination or len(inputs)!=count+1:raise ValueError("ordered merge checked destination/input count differs")
    exact=dict(count=count+1,added=count+1,published=1,reserved_bytes=reservation*MIB,workers_requested=config["workers"],workers_used=1,
        snapshot_attempted=1,snapshot_complete=1,validated=1,cancelled=0,graphs_added=1,
        source_nodes=binding["nodes"],source_edges=binding["edges"],add_calls=1,add_successes=1,add_failures=0,
        projection_edges=binding["edges"],projection_mutations=binding["mutations"],projection_alleles=binding["source_alleles"],
        projection_shared_updates=binding["mutations"],alternative_scanned_edges=binding["edges"],alternative_checks=0,
        output_nodes=binding["nodes"],output_edges=binding["edges"],output_mutations=binding["mutations"],output_alleles=binding["source_alleles"],
        snapshot_clade_assignments=binding["edges"],validated_nodes=binding["nodes"],validated_edges=binding["edges"],
        fragment_calls=count,fragment_successes=count,fragment_failures=0,fragment_local_nodes=count*696,
        fragment_internal_edges=count*695,fragment_context_attachments=count,fragment_context_node_scans=count*(binding["nodes"]-1),
        fragment_statistics_leaf_sets=0,fragment_projection_edges=count*696,
        fragment_projection_mutations=count*int(fragment["output_mutations"]),fragment_projection_alleles=count*int(fragment["output_alleles"]),
        fragment_projection_shared_updates=count*int(fragment["output_mutations"]),fragment_projection_copied_materializations=0,
        fragment_projection_copied_builds=0,snapshot_calls=1,snapshot_failures=0,anchored_calls=0,anchored_successes=0,
        anchored_outside_node_scans=0,anchored_outside_edge_scans=0,duplicate_nodes=count*696,duplicate_edges=count*696)
    for key,value in exact.items():required(row,key,value)
    if required(row,"fragment_context_partition_probes")<count:raise ValueError("actual repeated context discovery probes omitted")
    for index,(item,target) in enumerate(zip(inputs,[source]+["2:1"]*count)):
        schema(item,INPUT_FIELDS,("source",))
        if item["source"]!=target:raise ValueError("ordered BASE/fragment input handle differs")
        for key,value in dict(index=index,attempted=1,added=1,problem=0,problem_offset=0).items():required(item,key,value)
    budget(row,"merger",256*MIB,True);budget(row,"output",128*MIB,False)
    if required(row,"add_attempt_ns")>required(inputs[0],"add_ns") or required(row,"fragment_attempt_ns")>sum(required(item,"add_ns") for item in inputs[1:]):
        raise ValueError("ordinary/fragment native attempts exceed their actual outer input intervals")
    if sum(required(row,key) for key in ("fragment_setup_ns","fragment_validation_ns","fragment_local_ns","fragment_context_ns","fragment_statistics_ns"))>required(row,"fragment_attempt_ns"):
        raise ValueError("disjoint native fragment phases exceed aggregate attempt")
    if sum(required(item,"add_ns") for item in inputs)+sum(required(row,key) for key in ("initialize_ns","snapshot_ns","validation_ns"))>required(row,"total_ns"):
        raise ValueError("serial ingestion/snapshot/validation phases exceed wrapper total")
    return {key:row[key] for key in MERGE_FIELDS if key not in ("handle","workers_requested") and not key.endswith("_ns") and not any(term in key for term in ("bytes","allocations"))}


def audit_stdout(packet,config,binding):
    if packet["returncode"] or packet["timed_out"]:raise RuntimeError("original ordered fragment CLI failed: "+packet["stderr"])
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
    if loaded["handle"]!="0:1":raise ValueError("original MAIN-owned BASE handle differs")
    sample=take("sample_batch","parent");parent=take("sample_job","parent_0")
    parent_science=single.audit_sample(sample,parent,config,binding,"0:1","1:1",672)
    extraction=take("extract_many","frag");fragment=take("extract_job","frag_0");single.audit_extraction(extraction,fragment,binding)
    expected=dict(source=dict(handle="0:1",kind="loaded_dag",nodes=binding["nodes"],edges=binding["edges"],mutations=binding["mutations"]),
        parent_0=dict(handle="1:1",kind="sampled_tree",nodes=parent["selected_nodes"],edges=parent["selected_edges"],mutations=parent["selected_mutations"],
            private_owned_bytes=parent["output_current_bytes"],private_reserved_bytes=parent["output_limit_bytes"]),
        frag_0=dict(handle="2:1",kind="anchored_fragment",nodes=fragment["extraction_nodes"],edges=fragment["extraction_edges"],mutations=fragment["output_mutations"],
            private_owned_bytes=fragment["output_current_bytes"],private_reserved_bytes=fragment["output_limit_bytes"]))
    live=["source","parent_0","frag_0"];inventories=[single.owners.inventory(take,live,expected)];current=int(inventories[0][0]["owned_bytes"])
    def inventory(released=False):
        nonlocal current
        live.sort(key=lambda name:handle(expected[name]["handle"])[0])
        item=single.owners.inventory(take,live,expected)
        if released and current!=int(item[0]["owned_bytes"]):raise ValueError("inventory disagrees with actual preceding owner release")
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
    merges=[];input_rows=[];merge_science=[]
    def merge(name,destination,source,reservation,count):
        tag="merge_fragments" if config["arm"]=="batch" else "merge_fragment"
        row=take(tag,name);inputs=[take(tag+"_input",name) for _ in range(count+1)]
        merge_science.append(audit_merge(row,inputs,config,binding,fragment,destination,source,reservation,count))
        merges.append(row);input_rows.append(inputs)
        expected[name]=dict(handle=destination,kind="merged_result",nodes=row["output_nodes"],edges=row["output_edges"],mutations=row["output_mutations"],
            private_owned_bytes=row["output_current_bytes"],private_reserved_bytes=row["output_limit_bytes"])
        live.append(name);return inventory()
    if config["arm"]=="batch":joined=merge("joined","3:1","0:1",1152,3)
    elif config["arm"]=="control":
        first=merge("tmp0","3:1","0:1",1152,1)
        if first[1][:3]!=inventories[0][1]:raise ValueError("first singular wrapper changes original input observations")
        second=merge("tmp1","4:1","3:1",1280,1)
        if second[1][:-1]!=first[1]:raise ValueError("second singular wrapper changes its retained sources/intermediate")
        drop("tmp0");after_drop=inventory(True)
        if after_drop[1][:3]!=inventories[0][1] or after_drop[1][-1]!=second[1][-1]:raise ValueError("first intermediate drop changes retained rows")
        third=merge("joined","3:2","4:1",1280,1)
        if third[1][:3]!=inventories[0][1] or third[1][-1]!=second[1][-1]:raise ValueError("last singular wrapper changes retained source/tmp1")
        drop("tmp1");joined=inventory(True)
        if joined[1]!=third[1][:4]:raise ValueError("second intermediate drop changes final result/source rows")
    else:raise ValueError("unknown frozen fragment batch arm")
    if joined[1][:3]!=inventories[0][1]:raise ValueError("ordered merge changes BASE/parent/fragment observations")
    validations=[single.owners.validation(take,config,("joined",),joined[1],expected,live)]
    readonly=inventory()
    if readonly!=joined:raise ValueError("read-only validation changes source/result owners")
    for name in ("source","parent_0","frag_0"):drop(name)
    validations.append(single.owners.validation(take,config,("joined",),joined[1],expected,live));survivor=inventory(True)
    if survivor[1]!=joined[1][-1:]:raise ValueError("joined changes after ALL original inputs die")
    probe_batch=take("sample_batch","probe");probe=take("sample_job","probe_0")
    probe_science=single.audit_sample(probe_batch,probe,config,binding,expected["joined"]["handle"],"0:2",800)
    expected["probe_0"]=dict(handle="0:2",kind="sampled_tree",nodes=probe["selected_nodes"],edges=probe["selected_edges"],mutations=probe["selected_mutations"],
        private_owned_bytes=probe["output_current_bytes"],private_reserved_bytes=probe["output_limit_bytes"])
    live.append("probe_0");sampled=inventory()
    if sampled[1][1:]!=survivor[1]:raise ValueError("source-free sample changes joined owner")
    drop("joined");validations.append(single.owners.validation(take,config,("probe_0",),sampled[1],expected,live));descendant=inventory(True)
    if descendant[1]!=sampled[1][:1]:raise ValueError("sampled descendant changes after joined owner dies")
    drop("probe_0");inventory(True)
    if at!=len(rows) or len(rows)!=fixed_recipe()["stdout_lines"][config["arm"]]:raise ValueError("extra/missing actual effect/response")
    if [int(item[0]["graphs"]) for item in inventories]!=fixed_recipe()["inventory_graph_counts"][config["arm"]]:raise ValueError("frozen intermediate owner lifecycle differs")
    work=[[{key:job[key] for key in VALIDATION_FIELDS} for job in validation[1]] for validation in validations]
    if work[0]!=work[1]:raise ValueError("same joined validator work changes after source destruction")
    for entries in work:
        for key,value in dict(tree_fast_path=1,nodes_checked=binding["nodes"],edges_checked=binding["edges"]).items():required(entries[0],key,value)
    sequential=sum(required(item,"total_ns") for item in [sample,extraction,probe_batch,*merges])+sum(required(item[0],"total_ns") for item in validations)
    if sequential/1e9>float(packet["native_measurements"]["process_wall_seconds"]):raise ValueError("disjoint wrapper intervals exceed whole actual CLI wall")
    return dict(parent_science=parent_science,probe_science=probe_science,sample=sample,parent=parent,extraction_batch=extraction,fragment=fragment,
        merges=merges,merge_inputs=input_rows,merge_science=merge_science,local_work={key:sum(required(row,key) for row in merges) for key in LOCAL_FIELDS},
        probe_batch=probe_batch,probe=probe,validations=validations,validation_work=work,inventories=[item[0] for item in inventories],graphs=[item[1] for item in inventories])


def comparison(proof):
    # No complete-seed counts or occurrence ancestry comparison across arms.
    return {key:proof[key] for key in ("parent_science","probe_science","validation_work","local_work")}|dict(
        final_geometry={key:proof["merges"][-1][key] for key in OUTPUT_FIELDS})


def measurement_row(config,packet,proof):
    rows=proof["merges"];final=rows[-1]
    return config|packet["native_measurements"]|dict(parent_sample_ns=proof["sample"]["total_ns"],extract_ns=proof["extraction_batch"]["total_ns"],
        merge_pipeline_ns=sum(required(row,"total_ns") for row in rows),snapshot_count=len(rows),snapshot_ns=sum(required(row,"snapshot_ns") for row in rows),
        base_add_ns=sum(required(inputs[0],"add_ns") for inputs in proof["merge_inputs"]),fragment_add_ns=sum(required(item,"add_ns") for inputs in proof["merge_inputs"] for item in inputs[1:]),
        fragment_attempt_ns=sum(required(row,"fragment_attempt_ns") for row in rows),
        **{key:proof["local_work"][key] for key in ("fragment_local_nodes","fragment_internal_edges","fragment_context_attachments","fragment_context_node_scans","fragment_context_partition_probes")},
        **{key:final[key] for key in OUTPUT_FIELDS},joined_current_bytes=final["output_current_bytes"],
        intermediate_current_max_bytes=max((required(row,"output_current_bytes") for row in rows[:-1]),default=0),
        merger_peak_max_bytes=max(required(row,"merger_peak_bytes") for row in rows),merge_output_peak_max_bytes=max(required(row,"output_peak_bytes") for row in rows),
        merge_allocations_sum=sum(required(row,prefix+"_allocations") for row in rows for prefix in ("merger","output")),
        merge_tracked_copy_sum_bytes=sum(required(row,prefix+"_tracked_copy_bytes") for row in rows for prefix in ("merger","output")),
        merge_admission_max_bytes=max(required(row,"reserved_bytes") for row in rows),survivor_validation_ns=proof["validations"][1][0]["total_ns"],
        survivor_sample_ns=proof["probe_batch"]["total_ns"],final_main_bytes=proof["inventories"][-1]["main_owned_bytes"])


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    for key in ("workload","runner","output"):parser.add_argument("--"+key,type=Path,required=True)
    parser.add_argument("--input",type=Path,default=INPUT)
    for key,default in (("source",Path(__file__).resolve().parents[1]),("libogi-source",Path("/home/ogi-agent/github/libogi")),("ckit-source",Path("/home/ogi-agent/github/ckit"))):parser.add_argument("--"+key,type=Path,default=default)
    args=parser.parse_args();manifest=raw=None;owned=False
    try:
        output=archived(args.output)
        manifest_path,raw_path,failure_path=(Path(str(output)+suffix) for suffix in (".manifest.json",".runs.jsonl.gz",".failure.json"))
        if any(path.exists() for path in (output,manifest_path,raw_path,failure_path)):raise ValueError("epoch exists; retain original attempts and choose fresh paths")
        programs={"workload":args.workload.resolve(),"runner":args.runner.resolve()}
        executables={key:identity(path)|{"build":build_identity(path)} for key,path in programs.items()}
        repositories={"ogi_phylo":args.source.resolve(),"libogi":args.libogi_source.resolve(),"ckit":args.ckit_source.resolve()}
        sources={key:source_identity(path) for key,path in repositories.items()}
        binding=input_binding(args.input);recipe=fixed_recipe();scripts={arm:stdin_source(binding["source"]["path"],arm) for arm in ("control","batch")}
        output.parent.mkdir(parents=True,exist_ok=True)
        manifest=dict(schema=SCHEMA,status="prepared",started_utc=datetime.now(timezone.utc).isoformat(),recipe=recipe,configurations=CONFIGURATIONS,
            executables=executables,sources=sources,input_binding=binding,observations=[],raw_records=0,platform=platform.platform(),cpu_affinity=sorted(os.sched_getaffinity(0)),
            proof_policy="ZERO exports: SAME unchanged proper subtree12 repeated3; compare copied science/local work/final geometry, NOT occurrence ancestry or full graph bytes/biology. Independently owned result survives all inputs, then independently sampled descendant survives result. Tiny independent order-sensitive native literal tests own stronger science",
            measurement_policy="ONE fresh pair/config; eight whole CLI children. Batch one complete seed/merger/snapshot versus three serial singular wrappers, snapshots and real intermediates; not equal allocation/LIMIT shape or pure-kernel comparison. Both local calls3 and SERIAL1, frozen prefix/context scans actual. Sum disjoint wrapper durations, MAX owner peaks not simultaneousRSS; no statistical speed/scaling/quality/allocator gate",
            failure_policy="original argv/stdin/stdout/stderr/wait4 flushed externally BEFORE strict checking; stop first failure, no retry/redraw/overwrite/warmup/preparation/history/20B/PB/state/script exports")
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
        reference=None;per_arm={};measurements=[];manifest["status"]="running";save()
        for config in CONFIGURATIONS:
            source=scripts[config["arm"]];command=cli_command(programs["workload"],config)
            packet=run_with_input(command,programs["runner"],source,recipe["timeout_seconds"],recipe["address_space_bytes"])
            manifest["raw_records"]+=1
            raw.write(json.dumps(dict(raw_sequence=manifest["raw_records"],configuration=config,**packet),sort_keys=True)+"\n");raw.flush();save()
            audit_invocation(packet,command,source);proof=audit_stdout(packet,config,binding);common=comparison(proof)
            if reference is not None and common!=reference:raise ValueError("paired canonical copied science/local work/geometry differs")
            if reference is None:reference=common
            if config["arm"] in per_arm and proof["merge_science"]!=per_arm[config["arm"]]:raise ValueError("same-arm native work differs across backing/workers")
            per_arm[config["arm"]]=proof["merge_science"]
            manifest["observations"].append(dict(configuration=config,raw_sequence=manifest["raw_records"],**proof))
            measurements.append(measurement_row(config,packet,proof));save();recheck()
            print(f"verified {config['storage']}-P{config['workers']}-{config['arm']}",flush=True)
        raw.close();raw=None
        with output.open("x",newline="") as stream:
            writer=csv.DictWriter(stream,fieldnames=MEASUREMENT_FIELDS,delimiter="\t");writer.writeheader()
            writer.writerows({key:row[key] for key in MEASUREMENT_FIELDS} for row in measurements)
        manifest.update(status="complete",completed_utc=datetime.now(timezone.utc).isoformat(),raw_identity=identity(raw_path),output_identity=identity(output));save()
        print(f"complete: {output}");return 0
    except Exception as failure:
        if raw is not None:raw.close()
        if owned:
            manifest.update(status="failed",failure=str(failure),raw_identity=identity(raw_path))
            manifest_path.write_text(json.dumps(manifest,indent=2,sort_keys=True)+"\n")
            failure_path.write_text(json.dumps(dict(error=str(failure),traceback=traceback.format_exc()),indent=2)+"\n")
        print(f"Campaign61 failed: {failure}",file=sys.stderr);return 1


if __name__=="__main__":raise SystemExit(main())
