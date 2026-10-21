#!/usr/bin/env python3
"""Two frozen P1/P4 children sample stored-mutation minima from a genuine DAG.

One fixed whole Fitch projection is merged with BASE; no SPR or accepted-move
hunt. Tiny exhaustive models own objective/tie correctness. This larger pair
proves reported work, copied science, admission scopes and owned lifetimes.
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

import benchmark_larch3_merger_add as base
import benchmark_larch3_merge_fragment as sampling
import benchmark_larch3_merger_prepared as owners
import benchmark_larch3_merge_clade as validator
import benchmark_larch3_fitch_batch as fitch
from benchmark_larch3_merger_prepared import MIB, INPUT, OUTPUT_FIELDS, VALIDATION_FIELDS, required, quoted, run_with_input, parse_response, schema, handle, budget
from benchmark_larch3_merger_prepared import audit_invocation, identity, build_identity, source_identity, archived

SCHEMA="ogi-phylo-larch3-minimum-sampling-measurement-v1"
CONFIGURATIONS=[dict(storage="chain",workers=p) for p in (1,4)]
PREPARATION_FIELDS=tuple("minimum_"+key for key in "attempted prepared cancelled source_nodes source_edges minimum_mutations dp_nodes dp_edges dp_clades payload_bytes validation_ns dp_ns total_ns budget_current_bytes budget_peak_bytes problem problem_offset".split())
# Native field minimum_mutations already contains its policy word, so the wire
# renderer intentionally spells this one minimum_mutations, not minimum_minimum.
PREPARATION_FIELDS=tuple("minimum_mutations" if key=="minimum_minimum_mutations" else key for key in PREPARATION_FIELDS)
MINIMUM_FIELDS=("source",)+sampling.SUMMARY_FIELDS+PREPARATION_FIELDS+("native_source_current_bytes","native_controller_current_bytes")
FITCH_FIELDS=fitch.SUMMARY_FIELDS
FITCH_JOB_FIELDS=("source","handle")+fitch.JOB_FIELDS
MERGE_FIELDS=base.ORDINARY_FIELDS
INPUT_FIELDS=base.INPUT_FIELDS
MEASUREMENT_FIELDS=tuple("storage workers process_wall_seconds peak_rss_kib user_seconds system_seconds parent_sample_ns fitch_initialization_ns fitch_batch_ns fitch_reassignment_ns fitch_score fitch_ua_score merge_total_ns merge_snapshot_ns merge_validation_ns source_nodes source_edges source_mutations source_current_bytes minimum_total_ns source_prepare_ns minimum_validation_ns minimum_dp_ns minimum_mutations minimum_dp_nodes minimum_dp_edges minimum_dp_clades minimum_payload_bytes minimum_budget_current_bytes minimum_budget_peak_bytes native_source_current_bytes native_controller_current_bytes inferred_runtime_owned_bytes native_admission_bytes selected_nodes selected_edges selected_mutations selected_current_bytes selected_allocations selected_tracked_copy_bytes selected_peak_sum_bytes survivor_validation_ns controller_peak_bytes final_main_bytes minimum_batch_prepare_ns minimum_batch_ns workers_used".split())


def fixed_recipe():
    return dict(children=2,storage="chain",workers=[1,4],minimum_workers_used=[1,4],minimum_workers_used_scope="prepared pool threads, NOT observed task concurrency",resident_loads=1,parent_seed=1979,parent_id=12,parent_count=1,
        whole_fitch_count=1,parent_dropped_before_merge=True,ordinary_ingestions=2,merge_snapshots=1,minimum_seed=1979,minimum_start=12,minimum_count=3,
        workspace_effects=22,stdout_lines=48,validation_jobs=4,inventory_graph_counts=[3,2,3,1,4,3,0],joined_handle="1:2",minimum_handles=["0:2","2:2","3:1"],
        main_bytes=512*MIB,parser_bytes=16*MIB,controller_bytes=32*MIB,merge_bytes=256*MIB,output_bytes=128*MIB,aggregate_bytes=2048*MIB,
        tile_sites=16,max_active_sites=1000000,max_node_site_work=1000000000,max_fitch_journal_entries=1000000,genome_access="stream-bulk",emission="journal",
        parent_admission_bytes=672*MIB,fitch_admission_bytes=800*MIB,merge_admission_bytes=1024*MIB,minimum_admission_bytes=1056*MIB,
        validation_scratch_default_bytes=128*MIB,validation_scratch_option="workspace_options default; frozen argv intentionally omits --score-bytes",
        validation_admission_bytes=[(512+128+32+128)*MIB,(512+3*128+32+3*128)*MIB],
        pb_exports=0,state_exports=0,script_exports=0,spr_calls=0,warmups=0,preparation_children=0,retries=0,history_walks=0,runs_20B=0,timeout_seconds=300,address_space_bytes=256<<30,
        proof_scope="Genuine ordinary BASE+whole-Fitch union must contain alternatives. Three independently owned stored-mutation-minimum projections survive ALL source drops; P1/P4 copied records/validator work agree. Tiny exhaustive DAG models own non-greedy/tie/objective science. Stored record sum is NOT globally reoptimized Fitch score or globally uniform optimal-tree sampling",
        cost_scope="One prepared read-only DP and one three-job joined batch per child; P4 prepares a FOUR-worker POOL for THREE jobs, NOT observed four-way task concurrency. Parent sampling/Fitch likewise report pool threads; standalone validators clamp workers to job count. Detailed preparation nests source_prepare_ns; Fitch has only initialization_ns/batch_ns, NOT an invented complete total. Source/controller CURRENT and private LIMITs differ from workspace quotas/validation PEAK. Runtime-owned residual is inferred from reported admission, NOT an independent runtime-byte oracle; native tests use public requirements. Whole CLI/RSS and payload/private owner/peaks remain distinct; no timing/biology/allocator-ranking gate")


def input_binding(path):
    return base.input_binding(path)


def cli_command(workload,config):
    return [str(workload),"--storage",config["storage"],"--workers",str(config["workers"]),"--memory-bytes",str(512*MIB),"--parser-bytes",str(16*MIB),"--controller-bytes",str(32*MIB),
        "--output-bytes",str(128*MIB),"--aggregate-bytes",str(2048*MIB),"--merge-bytes",str(256*MIB),"--tile-sites","16","--fitch-genome-access","stream-bulk","--fitch-emission","journal",
        "--max-active-sites","1000000","--max-node-site-work","1000000000","--max-fitch-journal-entries","1000000"]


def stdin_source(path):
    return "\n".join(["load(source,"+quoted(path)+");","sample_batch(parent,source,1979,12,1);","fitch(assigned,parent_0);","objects;","drop(parent_0);","objects;",
        "merge(joined,source,assigned_0);","objects;","drop(source);","drop(assigned_0);","validate(joined);","objects;","sample_min_many(best,joined,1979,12,3);","objects;",
        "drop(joined);","validate(best_0,best_1,best_2);","objects;","drop(best_0);","drop(best_1);","drop(best_2);","objects;","quit;"])+"\n"


def audit_parent(summary,job,config,binding):
    schema(summary,("source",)+sampling.SUMMARY_FIELDS,("source",));schema(job,("id","handle")+sampling.JOB_FIELDS,("handle",))
    if summary["source"]!="0:1" or job["handle"]!="1:1":raise ValueError("parent sample source/output identity differs")
    for key,value in dict(seed=1979,start=12,count=1,published=1,reserved_bytes=672*MIB,source_prepared=1,cancelled=0,workers_requested=config["workers"],workers_used=config["workers"],submitted=1,succeeded=1,failed=0,cancelled_jobs=0).items():required(summary,key,value)
    for key,value in dict(id=12,status=2,problem=0,problem_offset=0,selected_nodes=binding["nodes"],selected_edges=binding["edges"],selected_mutations=binding["mutations"],selected_alleles=binding["source_alleles"],clades=binding["edges"],choice_groups=0,rng_draws=0,source_edges_examined=binding["edges"],validation_nodes=binding["nodes"],validation_edges=binding["edges"],validation_clades=binding["edges"],validation_leaves=binding["leaves"]).items():required(job,key,value)
    budget(summary,"controller",32*MIB,True);budget(job,"output",128*MIB,False)
    if not 128*MIB<required(summary,"native_aggregate_reserved_bytes")<=672*MIB or not 0<required(job,"workspace_bytes")<=required(job,"output_peak_bytes") or not 0<required(job,"payload_copied_bytes")<=required(job,"output_tracked_copy_bytes"):raise ValueError("parent native admission/charged work differs")
    if sum(required(summary,key) for key in ("source_prepare_ns","batch_prepare_ns","batch_ns"))>required(summary,"total_ns") or sum(required(job,key) for key in ("plan_ns","emit_ns","genome_ns","finalize_ns"))>required(job,"sampling_ns") or required(job,"sampling_ns")+required(job,"validation_ns")>required(summary,"batch_ns") or required(job,"semantics_ns")+required(job,"embedding_ns")>required(job,"validation_ns"):raise ValueError("parent sample nested timings differ")
    return {key:job[key] for key in sampling.SCIENCE_FIELDS}


def validation(take,config,names,graphs,expected,held_mib):
    # This frozen argv omits --score-bytes. workspace_options defaults to128MiB
    # per validation scratch owner; the historical shared helper's32MiB belongs
    # to other explicit-flag recipes. Preserve this argv and check EXACT defaults.
    summary=take("validated");schema(summary,validator.VALIDATION_SUMMARY_FIELDS);count=len(names)
    reservation=(held_mib+32+count*128)*MIB
    for key,value in dict(count=count,workers_requested=config["workers"],workers_used=min(count,config["workers"]),submitted=count,succeeded=count,failed=0,cancelled=0,reserved_bytes=reservation,controller_limit_bytes=32*MIB,controller_current_bytes=0).items():required(summary,key,value)
    budget(summary,"controller",32*MIB,True)
    if not 1<=required(summary,"peak_active_job_lifetimes")<=min(count,config["workers"]) or not 0<required(summary,"control_bytes")<=required(summary,"controller_peak_bytes") or required(summary,"prepare_ns")+required(summary,"batch_ns")>required(summary,"total_ns"):raise ValueError("validator worker/controller/nested phases differ")
    observed={g["handle"]:g for g in graphs};jobs=[]
    for i,name in enumerate(names):
        graph=expected[name];slot,generation=handle(graph["handle"]);job=take("validation_job",name);schema(job,validator.VALIDATION_JOB_FIELDS)
        for key,value in dict(input=i,source_slot=slot,source_generation=generation,status=2,problem=0,problem_offset=0,scratch_limit_bytes=128*MIB,scratch_current_bytes=0,nodes_checked=int(graph["nodes"]),edges_checked=int(graph["edges"])).items():required(job,key,value)
        if graph["kind"]!="merged_result":
            required(job,"tree_fast_path",1)
            for key in VALIDATION_FIELDS[3:11]:required(job,key,0)
        elif required(job,"tree_fast_path") not in (0,1):raise ValueError("native tree-fast-path observation is not boolean")
        budget(job,"scratch",128*MIB,True,"tagged_peak_bytes")
        if required(job,"validation_ns")>required(summary,"batch_ns"):raise ValueError("one validator exceeds joined batch")
        jobs.append(job)
    required(summary,"native_aggregate_reserved_bytes",sum(int(observed[expected[name]["handle"]]["private_owned_bytes"]) for name in names)+count*128*MIB+required(summary,"control_bytes"))
    return summary,jobs


def audit_stdout(packet,config,binding):
    if config not in CONFIGURATIONS:raise ValueError("configuration outside frozen P1/P4 pair")
    if packet["returncode"] or packet["timed_out"]:raise RuntimeError("original minimum-sampling CLI failed: "+packet["stderr"])
    if packet["stderr"]:raise ValueError("successful actual CLI emitted diagnostics")
    for key in ("process_wall_seconds","peak_rss_kib","user_seconds","system_seconds"):
        value=float(packet["native_measurements"].get(key,"nan"))
        if not math.isfinite(value) or value<0:raise ValueError("actual wait4 observation missing/nonfinite")
    rows=[parse_response(line) for line in packet["stdout"].splitlines()];at=0
    def take(tag,name=None):
        nonlocal at
        if at==len(rows) or rows[at][:2]!=(tag,name):raise ValueError(f"unexpected/missing actual response {tag} {name}")
        row=rows[at][2];at+=1;return row
    loaded=take("loaded","source");schema(loaded,("handle","loads"),("handle",));required(loaded,"loads",1)
    if loaded["handle"]!="0:1":raise ValueError("MAIN source identity differs")
    parent_batch=take("sample_batch","parent");parent=take("sample_job","parent_0")
    parent_science=audit_parent(parent_batch,parent,config,binding)
    assigned_batch=take("fitch","assigned");assigned=take("fitch_job","assigned_0")
    schema(assigned_batch,FITCH_FIELDS);schema(assigned,FITCH_JOB_FIELDS,("source","handle"))
    if assigned["source"]!="1:1" or assigned["handle"]!="2:1":raise ValueError("whole Fitch checked source/output differs")
    for key,value in dict(count=1,initialized_sources=1,published=1,reserved_bytes=800*MIB,submitted=1,succeeded=1,failed=0,cancelled=0,workers_requested=config["workers"],workers_used=config["workers"],peak_active_job_lifetimes=1).items():required(assigned_batch,key,value)
    budget(assigned_batch,"controller",32*MIB,True);budget(assigned,"output",128*MIB,False)
    n,e,l,s=(binding[key] for key in ("nodes","edges","leaves","active_sites"));score=required(assigned,"score")
    for key,value in dict(status=2,nodes=n,edges=e,leaves=l,active_sites=s,source_score=binding["mutations"],mutations=score,alleles=score,tiles=(s+15)//16,dp_passes=1,node_site_cells=n*s,edge_site_cells=e*s,leaf_lookups=l*s,validation_score=score,validation_ua_score=required(assigned,"ua_score"),validation_node_site_cells=n*s,validation_edge_site_cells=e*s).items():required(assigned,key,value)
    if not 0<=score<=binding["mutations"] or not 0<=required(assigned,"ua_score")<=score or required(assigned,"source_ua_score")>binding["mutations"] or required(assigned,"reassignment_ns")+required(assigned,"validation_ns")>required(assigned_batch,"batch_ns"):raise ValueError("whole Fitch objective/work/nested intervals differ")
    expected=dict(source=dict(handle="0:1",kind="loaded_dag",nodes=n,edges=e,mutations=binding["mutations"]),parent_0=dict(handle="1:1",kind="sampled_tree",nodes=n,edges=e,mutations=binding["mutations"],private_owned_bytes=parent["output_current_bytes"],private_reserved_bytes=parent["output_limit_bytes"]),
        assigned_0=dict(handle="2:1",kind="fitch_tree",nodes=n,edges=e,mutations=score,private_owned_bytes=assigned["output_current_bytes"],private_reserved_bytes=assigned["output_limit_bytes"]))
    live=["source","parent_0","assigned_0"];current=0;inventories=[];graphs=[]
    def inventory(released=False):
        nonlocal current
        row=take("objects");schema(row,owners.OBJECT_FIELDS);private_count=sum(name!="source" for name in live)
        for key,value in dict(graphs=len(live),has_run=0,loads=1,inspections=0,main_reserved_bytes=512*MIB,private_reserved_bytes=private_count*128*MIB,run_owned_bytes=0,run_reserved_bytes=0,reserved_bytes=(512+128*private_count)*MIB,aggregate_limit_bytes=2048*MIB).items():required(row,key,value)
        observed=[]
        for name in sorted(live,key=lambda name:handle(expected[name]["handle"])[0]):
            graph=take("object",name);target=expected[name];private=name!="source"
            schema(graph,("handle","kind","nodes","edges","mutations","load","budget")+(("private_owned_bytes","private_reserved_bytes") if private else ()),("handle","kind","budget"))
            if graph["handle"]!=target["handle"] or graph["kind"]!=target["kind"] or graph["budget"]!=("private" if private else "main"):raise ValueError("graph role/category/ABA differs")
            for key in ("nodes","edges","mutations"):required(graph,key,int(target[key]))
            required(graph,"load",int(not private))
            if private:
                for key in ("private_owned_bytes","private_reserved_bytes"):required(graph,key,int(target[key]))
                if not 0<required(graph,"private_owned_bytes")<=required(graph,"private_reserved_bytes",128*MIB):raise ValueError("private graph outside output LIMIT")
            if "observed" in target and target["observed"]!=graph:raise ValueError("independent graph changed after publication")
            target["observed"]=graph;observed.append(graph)
        private=sum(int(graph.get("private_owned_bytes",0)) for graph in observed);required(row,"private_owned_bytes",private);required(row,"owned_bytes",required(row,"main_owned_bytes")+private)
        if not 0<required(row,"main_owned_bytes")<=512*MIB or required(row,"owned_bytes")>required(row,"reserved_bytes") or (released and current!=int(row["owned_bytes"])):raise ValueError("workspace owner/release sum differs")
        current=int(row["owned_bytes"]);inventories.append(row);graphs.append(observed)
    def drop(name):
        nonlocal current
        row=take("dropped",name);schema(row,("handle","retained_graphs","loads","workspace_owned_bytes","reserved_bytes"),("handle",))
        if name not in live or row["handle"]!=expected[name]["handle"]:raise ValueError("drop checked name/generation differs")
        live.remove(name)
        for key,value in dict(retained_graphs=len(live),loads=1,reserved_bytes=(512+128*sum(n!="source" for n in live))*MIB).items():required(row,key,value)
        after=required(row,"workspace_owned_bytes")
        if not after<current or current-after<int(expected[name].get("private_owned_bytes",0)):raise ValueError("drop released no actual graph owner")
        current=after
    inventory();drop("parent_0");inventory(True)
    merged=take("merged","joined");schema(merged,MERGE_FIELDS,("handle",));inputs=[take("merge_input","joined") for _ in range(2)]
    if merged["handle"]!="1:2":raise ValueError("whole union destination ABA differs")
    for key,value in dict(count=2,added=2,published=1,reserved_bytes=1024*MIB,workers_requested=config["workers"],workers_used=1,graphs_added=2,source_nodes=2*n,source_edges=2*e,add_calls=2,add_successes=2,add_failures=0,projection_edges=2*e,projection_mutations=binding["mutations"]+score,projection_alleles=binding["source_alleles"]+score,projection_shared_updates=binding["mutations"]+score,alternative_scanned_edges=2*e,alternative_checks=0,snapshot_attempted=1,snapshot_complete=1,validated=1,cancelled=0).items():required(merged,key,value)
    for i,(row,source) in enumerate(zip(inputs,("0:1","2:1"))):
        schema(row,INPUT_FIELDS,("source",))
        if row["source"]!=source:raise ValueError("ordinary BASE/Fitch ingestion order differs")
        for key,value in dict(index=i,attempted=1,added=1,problem=0,problem_offset=0).items():required(row,key,value)
    dn,de,dm=(required(merged,"output_"+key) for key in ("nodes","edges","mutations"))
    if not n<=dn<=2*n or not dn<=de<=2*e or dm>binding["mutations"]+score:raise ValueError("fixture is not a genuine bounded union DAG with alternatives")
    for key,value in dict(output_alleles=dm,snapshot_clade_assignments=de,validated_nodes=dn,validated_edges=de).items():required(merged,key,value)
    budget(merged,"merger",256*MIB,True);budget(merged,"output",128*MIB,False)
    if required(merged,"add_attempt_ns")>sum(required(row,"add_ns") for row in inputs) or sum(required(row,"add_ns") for row in inputs)+sum(required(merged,key) for key in ("initialize_ns","snapshot_ns","validation_ns"))>required(merged,"total_ns"):raise ValueError("ordinary union nested native times differ")
    expected["joined"]=dict(handle="1:2",kind="merged_result",nodes=dn,edges=de,mutations=dm,private_owned_bytes=merged["output_current_bytes"],private_reserved_bytes=merged["output_limit_bytes"]);live.append("joined");inventory()
    drop("source");drop("assigned_0")
    validations=[validation(take,config,("joined",),graphs[-1],expected,640)];required(validations[0][1][0],"tree_fast_path",0);inventory(True)
    minimum=take("sample_min_many","best");schema(minimum,MINIMUM_FIELDS,("source",))
    if minimum["source"]!="1:2":raise ValueError("minimum source checked ABA differs")
    for key,value in dict(seed=1979,start=12,count=3,published=3,reserved_bytes=1056*MIB,source_prepared=1,cancelled=0,workers_requested=config["workers"],workers_used=config["workers"],submitted=3,succeeded=3,failed=0,cancelled_jobs=0,
            minimum_attempted=1,minimum_prepared=1,minimum_cancelled=0,minimum_source_nodes=dn,minimum_source_edges=de,minimum_dp_nodes=dn,minimum_dp_edges=de,minimum_payload_bytes=8*dn,minimum_problem=0,minimum_problem_offset=0,native_source_current_bytes=int(merged["output_current_bytes"])).items():required(minimum,key,value)
    budget(minimum,"controller",32*MIB,True);optimum=required(minimum,"minimum_mutations")
    if optimum>min(binding["mutations"],score) or not 0<required(minimum,"minimum_dp_clades")<=de or not required(minimum,"minimum_payload_bytes")<=required(minimum,"minimum_budget_current_bytes")<=required(minimum,"minimum_budget_peak_bytes")<=required(minimum,"controller_peak_bytes"):raise ValueError("prepared objective/DP/payload/budget scope differs")
    required(minimum,"native_controller_current_bytes",required(minimum,"minimum_budget_current_bytes"))
    if required(minimum,"minimum_validation_ns")+required(minimum,"minimum_dp_ns")>required(minimum,"minimum_total_ns") or required(minimum,"minimum_total_ns")>required(minimum,"source_prepare_ns") or sum(required(minimum,key) for key in ("source_prepare_ns","batch_prepare_ns","batch_ns"))>required(minimum,"total_ns"):raise ValueError("nested preparation or disjoint sampling phases differ")
    jobs=[]
    for i,destination in enumerate(("0:2","2:2","3:1")):
        name="best_"+str(i);job=take("sample_min_job",name);schema(job,("id","handle")+sampling.JOB_FIELDS,("handle",))
        if job["handle"]!=destination:raise ValueError("three minimum output ABA identities differ")
        for key,value in dict(id=12+i,status=2,problem=0,problem_offset=0,selected_mutations=optimum,selected_alleles=optimum,validation_leaves=l).items():required(job,key,value)
        sn,se=required(job,"selected_nodes"),required(job,"selected_edges")
        if not l+2<=sn<=dn or se!=sn-1 or not se<=required(job,"source_edges_examined")<=de or required(job,"rng_draws")<required(job,"choice_groups"):raise ValueError("minimum tree/eligible-tie observations outside source bounds")
        for key,value in dict(clades=se,validation_nodes=sn,validation_edges=se,validation_clades=se).items():required(job,key,value)
        budget(job,"output",128*MIB,False)
        if sum(required(job,key) for key in ("plan_ns","emit_ns","genome_ns","finalize_ns"))>required(job,"sampling_ns") or required(job,"sampling_ns")+required(job,"validation_ns")>required(minimum,"batch_ns") or required(job,"semantics_ns")+required(job,"embedding_ns")>required(job,"validation_ns"):raise ValueError("private minimum-output nested phases differ")
        expected[name]=dict(handle=destination,kind="sampled_tree",nodes=sn,edges=se,mutations=optimum,private_owned_bytes=job["output_current_bytes"],private_reserved_bytes=job["output_limit_bytes"]);live.append(name);jobs.append(job)
    source_current=required(minimum,"native_source_current_bytes");controller_current=required(minimum,"native_controller_current_bytes")
    required(minimum,"native_owned_live_bytes",source_current+controller_current+sum(required(job,"output_current_bytes") for job in jobs))
    # check_jobs admits controller CURRENT + distinct source CURRENT + private
    # LIMITs + PUBLIC executor requirements.owned_bytes. The opaque runtime plan
    # is NOT rendered: this residual is an observation, NOT an independent exact
    # runtime-byte oracle. Native tests compute requirements explicitly. A prior
    # validation PEAK may exceed the runtime CURRENT; never substitute it here.
    residual=required(minimum,"native_aggregate_reserved_bytes")-source_current-controller_current-3*128*MIB
    if not 0<residual<=required(minimum,"controller_peak_bytes")-controller_current or required(minimum,"native_aggregate_reserved_bytes")>1056*MIB:raise ValueError("inferred runtime admission outside actual controller envelope")
    inventory();drop("joined");validations.append(validation(take,config,("best_0","best_1","best_2"),graphs[-1],expected,896));inventory(True)
    for name in ("best_0","best_1","best_2"):drop(name)
    inventory(True)
    if at!=len(rows) or len(rows)!=48 or [int(row["graphs"]) for row in inventories]!=[3,2,3,1,4,3,0]:raise ValueError("frozen commands/responses/lifecycle differs")
    reported=sum(required(row,"total_ns") for row in (parent_batch,merged,minimum))+required(assigned_batch,"initialization_ns")+required(assigned_batch,"batch_ns")+sum(required(item[0],"total_ns") for item in validations)
    if reported/1e9>float(packet["native_measurements"]["process_wall_seconds"]):raise ValueError("disjoint reported intervals exceed CLI wall")
    return dict(parent_batch=parent_batch,parent=parent,parent_science=parent_science,assigned_batch=assigned_batch,assigned=assigned,merged=merged,inputs=inputs,minimum=minimum,jobs=jobs,validations=validations,inventories=inventories,graphs=graphs,inferred_runtime_owned_bytes=residual)


def comparison(proof):
    def science(row):return {key:value for key,value in row.items() if key not in ("source","handle") and not key.endswith("_ns") and not any(word in key for word in ("bytes","allocations"))}
    return dict(parent=proof["parent_science"],assigned=science(proof["assigned"]),geometry={key:proof["merged"][key] for key in OUTPUT_FIELDS},minimum={key:proof["minimum"][key] for key in PREPARATION_FIELDS if not key.endswith("_ns") and "bytes" not in key},jobs=[science(row) for row in proof["jobs"]],
        validation=[[{key:job[key] for key in VALIDATION_FIELDS} for job in group[1]] for group in proof["validations"]])


def measurement_row(config,packet,proof):
    a,f,m,j=proof["assigned_batch"],proof["assigned"],proof["minimum"],proof["merged"];jobs=proof["jobs"]
    return config|packet["native_measurements"]|dict(parent_sample_ns=proof["parent_batch"]["total_ns"],fitch_initialization_ns=a["initialization_ns"],fitch_batch_ns=a["batch_ns"],fitch_reassignment_ns=f["reassignment_ns"],fitch_score=f["score"],fitch_ua_score=f["ua_score"],merge_total_ns=j["total_ns"],merge_snapshot_ns=j["snapshot_ns"],merge_validation_ns=j["validation_ns"],source_nodes=j["output_nodes"],source_edges=j["output_edges"],source_mutations=j["output_mutations"],source_current_bytes=j["output_current_bytes"],
        minimum_total_ns=m["total_ns"],source_prepare_ns=m["source_prepare_ns"],**{key:m[key] for key in ("minimum_validation_ns","minimum_dp_ns","minimum_mutations","minimum_dp_nodes","minimum_dp_edges","minimum_dp_clades","minimum_payload_bytes","minimum_budget_current_bytes","minimum_budget_peak_bytes","native_source_current_bytes","native_controller_current_bytes")},
        inferred_runtime_owned_bytes=proof["inferred_runtime_owned_bytes"],native_admission_bytes=m["native_aggregate_reserved_bytes"],**{"selected_"+suffix:sum(required(job,"selected_"+suffix) for job in jobs) for suffix in ("nodes","edges","mutations")},selected_current_bytes=sum(required(job,"output_current_bytes") for job in jobs),selected_allocations=sum(required(job,"output_allocations") for job in jobs),selected_tracked_copy_bytes=sum(required(job,"output_tracked_copy_bytes") for job in jobs),selected_peak_sum_bytes=sum(required(job,"output_peak_bytes") for job in jobs),survivor_validation_ns=proof["validations"][1][0]["total_ns"],controller_peak_bytes=m["controller_peak_bytes"],final_main_bytes=proof["inventories"][-1]["main_owned_bytes"],minimum_batch_prepare_ns=m["batch_prepare_ns"],minimum_batch_ns=m["batch_ns"],workers_used=m["workers_used"])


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
        binding=input_binding(args.input);recipe=fixed_recipe();source=stdin_source(binding["source"]["path"]);output.parent.mkdir(parents=True,exist_ok=True)
        manifest=dict(schema=SCHEMA,status="prepared",started_utc=datetime.now(timezone.utc).isoformat(),recipe=recipe,configurations=CONFIGURATIONS,executables=executables,sources=sources,input_binding=binding,observations=[],raw_records=0,platform=platform.platform(),cpu_affinity=sorted(os.sched_getaffinity(0)),
            proof_policy=recipe["proof_scope"],measurement_policy=recipe["cost_scope"]+" Whole CLI wall/RSS are distinct from nested native/current-call times. Owner peaks are not simultaneous RSS. Plan charged once in controller; three outputs own independent budgets. No timing/quality/statistical gate",
            failure_policy="original argv/stdin/stdout/stderr/wait4 flushed BEFORE checking; stop first failure, no retry/redraw/overwrite/warmup/preparation/history/20B/exports")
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
            command=cli_command(programs["workload"],config);packet=run_with_input(command,programs["runner"],source,recipe["timeout_seconds"],recipe["address_space_bytes"])
            manifest["raw_records"]+=1;raw.write(json.dumps(dict(raw_sequence=manifest["raw_records"],configuration=config,**packet),sort_keys=True)+"\n");raw.flush();save()
            audit_invocation(packet,command,source);proof=audit_stdout(packet,config,binding);science=comparison(proof)
            if common is not None and science!=common:raise ValueError("minimum-sampling copied producer/union/selection/survivor science differs")
            if common is None:common=science
            manifest["observations"].append(dict(configuration=config,raw_sequence=manifest["raw_records"],**proof));measurements.append(measurement_row(config,packet,proof));save();recheck();print(f"verified chain-P{config['workers']}",flush=True)
        raw.close();raw=None
        with output.open("x",newline="") as stream:
            writer=csv.DictWriter(stream,fieldnames=MEASUREMENT_FIELDS,delimiter="\t");writer.writeheader();writer.writerows({key:row[key] for key in MEASUREMENT_FIELDS} for row in measurements)
        manifest.update(status="complete",completed_utc=datetime.now(timezone.utc).isoformat(),raw_identity=identity(raw_path),output_identity=identity(output));save();print(f"complete: {output}");return 0
    except Exception as failure:
        if raw is not None:raw.close()
        if owned:
            manifest.update(status="failed",failure=str(failure),raw_identity=identity(raw_path));manifest_path.write_text(json.dumps(manifest,indent=2,sort_keys=True)+"\n");failure_path.write_text(json.dumps(dict(error=str(failure),traceback=traceback.format_exc()),indent=2)+"\n")
        print(f"Campaign69 failed: {failure}",file=sys.stderr);return 1


if __name__=="__main__":raise SystemExit(main())
