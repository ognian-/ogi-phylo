#!/usr/bin/env python3
"""One tiny P1/P4 retained-collector lifecycle; not a timing comparison."""
import argparse
import csv
from datetime import datetime,timezone
import gzip
import json
import math
import os
from pathlib import Path
import sys
import traceback

import benchmark_larch3_spr_min_collect as collect
import benchmark_larch3_merger as retained
from benchmark_larch3_spr_min_collect import MIB,required,quoted,run_with_input,parse_response,schema,handle,budget
from benchmark_larch3_spr_min_collect import audit_invocation,identity,build_identity,source_identity,archived

SCHEMA="ogi-phylo-larch3-retained-ranked-collection-measurement-v1"
CONFIGURATIONS=collect.CONFIGURATIONS
fixture_bytes=collect.fixture_bytes
cli_command=collect.cli_command


def input_binding(path):
    path=archived(path)
    if path.read_bytes()!=fixture_bytes():raise ValueError("frozen retained-collect literal input differs")
    return dict(source=identity(path),reference="AA",nodes=11,edges=12,mutations=11,leaves=5,
        call_starts=[0,3],call_minima=[5,2],baseline_scores=[4,2],baseline_ingestions=[3,3],rank_ingestions=[6,0],
        final_nodes=19,final_edges=31,final_mutations=20,world_costs=[2,3,4,5,8],
        proof_scope="Current retained builder sampled twice after BASE drop; copied complete scan/rank/ownership proof, not exported whole-genome/candidate journal or reference ordering parity.")


def stdin_source(path):
    return "\n".join(["load(source,"+quoted(path)+");","merger_begin(grow,source);","drop(source);","objects;",
        "merger_collect(grow,1979,0,3,3,28,2);","objects;","merger_collect(grow,1979,3,3,3,28,2);","objects;",
        "merger_publish_prepared(joined,grow);","merger_retire(grow);","validate(joined);","sample_min_many(best,joined,1979,0,3);","objects;",
        "drop(joined);","validate(best_0,best_1,best_2);","objects;","drop(best_0);","drop(best_1);","drop(best_2);","objects;","quit;"])+"\n"


def fixed_recipe():
    return dict(children=2,storage="chain",workers=[1,4],seed=1979,starts=[0,3],count=3,radius=3,pair_cap=28,max_moves=2,
        commands_per_child=21,responses_per_child=77,validation_jobs_per_child=4,inventory_graphs=[0,0,0,4,3,0],base_seeds=1,hidden_end_snapshots=0,new_merge_owners=0,public_intermediate_outputs=0,
        final_nodes=19,final_edges=31,final_mutations=20,total_ingestions=13,whole_collect_admission_bytes=1696*MIB,
        main_bytes=512*MIB,merge_bytes=256*MIB,controller_bytes=32*MIB,output_bytes=128*MIB,working_bytes=128*MIB,score_bytes=128*MIB,aggregate_bytes=2048*MIB,
        timeout_seconds=300,address_space_bytes=256<<30,exports=0,warmups=0,preparation_children=0,retries=0,history_replay=0,runs_20B=0,
        proof_scope="Retained public-prefix semantics, not private ALL/NONE. Frozen BASE once; current min5→2, two complete batches, explicit final publish and source-free survivors.",
        cost_scope="Tiny functional P1/P4 only, not scaling/allocator/timing rank. Count each call temporary histories separately and cumulative retained MERGE history ONCE at retirement; no hidden final temporary snapshot or new MERGE budget.")

# Exact unchanged concrete groups, with only real retained-call coordinates.
SUMMARY_FIELDS=tuple("builder_generation sample_seed start count radius pair_cap max_moves reserved_bytes attempted completed cancelled problem problem_offset total_ns baseline_added alternatives_added cumulative_graphs_added cumulative_source_nodes cumulative_source_edges cumulative_duplicate_nodes cumulative_duplicate_edges cumulative_add_calls cumulative_add_successes cumulative_add_failures cumulative_add_attempt_ns cumulative_snapshot_calls cumulative_snapshot_failures cumulative_snapshot_ns cumulative_projection_edges cumulative_projection_mutations cumulative_projection_alleles cumulative_projection_shared_updates".split())+tuple("initial_"+k for k in collect.SNAPSHOT_FIELDS)+tuple(p+"_"+k for p in ("temporary_source","controller") for k in collect.BUDGET_FIELDS)
_phase_removed={"round","generation","attempted","completed","phase_published","baseline_added","alternatives_added","round_total_ns"}|{"snapshot_"+k for k in collect.SNAPSHOT_FIELDS}
PHASE_FIELDS=tuple(k for k in collect.ROUND_FIELDS if k not in _phase_removed)
VIEW_FIELDS=tuple(k for k in collect.VIEW_FIELDS if k not in ("round","generation"))
JOB_FIELDS=tuple(k for k in collect.JOB_FIELDS if k not in ("round","generation"))
RANK_FIELDS=tuple(k for k in collect.RANK_FIELDS if k not in ("round","generation"))
MOVE_FIELDS=tuple(k for k in collect.MOVE_FIELDS if k not in ("round","generation"))
OWNER_FIELDS=collect.OWNER_FIELDS
PUBLISH_FIELDS=collect.common.owners.PREPARED_FIELDS
check=collect.check


def status(row,nodes,edges):
    check(row,generation=1,intent_count=0,matched_intents=0,dirty=0,nodes=nodes,edges=edges,problem=0,problem_offset=0)
    if row["phase"]!="ready":raise ValueError("intents-free collection owner not READY")
    budget(row,"merger",256*MIB,False)
    if not 0<required(row,"workspace_owned_bytes")<=required(row,"workspace_reserved_bytes")<=2048*MIB:raise ValueError("global builder accounting differs")


def call(take,index,workers,previous=None,*,tag="merger_collect",summary_fields=SUMMARY_FIELDS,witnesses=None,after_geometry=(19,31),extra_summary=None):
    # Concrete shared row reader: explicit consumers supply actual tags and
    # independent witness literals; no raw response is renamed or normalized.
    s=take(tag,"grow");schema(s,summary_fields);start=3*index;baseline=(4,2)[index]
    witnesses=(((10,4,9,3,2),(8,4,7,3,3)) if index==0 else ()) if witnesses is None else witnesses
    ranked=len(witnesses);active=bool(ranked);prior=previous["summary"] if previous else None
    inputs=(required(prior,"cumulative_graphs_added") if prior else 1)+3*(1+ranked)
    nodes=(required(prior,"cumulative_source_nodes") if prior else 11)+30*(1+ranked)
    edges=(required(prior,"cumulative_source_edges") if prior else 12)+27*(1+ranked)
    projection_edges=(required(prior,"cumulative_projection_edges") if prior else 10)+27*(1+ranked)
    projection_mutations=(required(prior,"cumulative_projection_mutations") if prior else 7)+3*(baseline+sum(w[-1] for w in witnesses))
    check(s,builder_generation=1,sample_seed=1979,start=start,count=3,radius=3,pair_cap=28,max_moves=2,reserved_bytes=1696*MIB,
        attempted=1,completed=1,cancelled=0,problem=0,problem_offset=0,baseline_added=3,alternatives_added=3*ranked,
        cumulative_graphs_added=inputs,cumulative_source_nodes=nodes,cumulative_source_edges=edges,
        cumulative_duplicate_nodes=nodes-inputs-after_geometry[0]+1,cumulative_duplicate_edges=edges-after_geometry[1],cumulative_add_calls=inputs,cumulative_add_successes=inputs,cumulative_add_failures=0,
        cumulative_snapshot_calls=index+1,cumulative_snapshot_failures=0,cumulative_projection_edges=projection_edges,cumulative_projection_mutations=projection_mutations,cumulative_projection_alleles=projection_mutations,cumulative_projection_shared_updates=projection_mutations)
    if extra_summary:check(s,**extra_summary)
    before=take(tag+"_before","grow");after=take(tag+"_after","grow")
    for row in (before,after):schema(row,retained.STATUS_FIELDS,("phase",))
    status(before,(11,19)[index],(12,31)[index]);status(after,*after_geometry)
    for p,limit in (("temporary_source",128),("controller",32)):budget(s,p,limit*MIB,True)
    collect.common.audit_snapshot(s,"initial_",(11,19)[index],(12,31)[index],(11,20)[index],0,1,index,required(after,"merger_peak_bytes"))
    if previous is not None:
        for k in retained.STATUS_FIELDS:
            if k.startswith("merger_") and not k.endswith("current_bytes") and required(before,k)<required(previous["after"],k):raise ValueError("retained history reset between calls")
    delta=required(s,"cumulative_snapshot_ns")-(required(previous["summary"],"cumulative_snapshot_ns") if previous else 0)
    if not 0<=delta<=required(s,"initial_plan_total_ns")<=required(s,"initial_snapshot_ns"):raise ValueError("current native/plan/wrapper snapshot nesting differs")
    r=take(tag+"_phase","grow");schema(r,PHASE_FIELDS)
    check(r,start=start,count=3,phase_cancelled=0,minimum_attempted=1,minimum_prepared=1,minimum_cancelled=0,
        minimum_source_nodes=(11,19)[index],minimum_source_edges=(12,31)[index],minimum_mutations=(5,2)[index],
        minimum_dp_nodes=(11,19)[index],minimum_dp_edges=(12,31)[index],minimum_dp_clades=(11,27)[index],minimum_payload_bytes=(88,152)[index],minimum_problem=0,minimum_problem_offset=0,
        runtime_workers_requested=workers,runtime_workers_prepared=workers,sampling_workers_requested=workers,sampling_workers_used=workers,sampling_submitted=3,sampling_succeeded=3,sampling_failed=0,sampling_cancelled=0)
    source=required(r,"native_source_current_bytes");control=required(r,"search_controller_current_bytes")
    if not 0<source<=required(s,"temporary_source_peak_bytes") or not 0<control<required(r,"native_controller_current_bytes")<=required(s,"controller_peak_bytes"):raise ValueError("source/controller CURRENT differs")
    check(r,baseline_source_current_bytes=source,search_source_current_bytes=source,baseline_controller_current_bytes=control,
        sampling_reserved_bytes=source+required(r,"native_controller_current_bytes")+3*128*MIB,sampling_prepare_ns=required(r,"runtime_prepare_ns"))
    for phase in ("baseline","search"):collect.batch(r,phase,workers,source,control)
    views=[];jobs=[];ranks=[];moves=[]
    for i in range(3):
        v=take(tag+"_view","grow");schema(v,VIEW_FIELDS)
        check(v,index=i,id=start+i,status=2,problem=0,problem_offset=0,selected_nodes=10,selected_edges=9,selected_mutations=(5,2)[index],selected_alleles=(5,2)[index],
            clades=9,choice_groups=0,rng_draws=0,source_edges_examined=(10,12)[index],workspace_bytes=(352,608)[index],payload_copied_bytes=0,emit_ns=0,genome_ns=0,finalize_ns=0,
            validation_nodes=10,validation_edges=9,validation_clades=9,validation_leaves=5)
        if not required(v,"workspace_bytes")<=required(v,"retained_bytes")<=128*MIB or required(v,"plan_ns")>required(v,"sampling_ns") or required(v,"sampling_ns")+required(v,"validation_ns")>required(r,"sampling_batch_ns"):raise ValueError("current min-view ownership/timing differs")
        views.append(v)
    required(r,"sampling_owned_live_bytes",source+required(r,"native_controller_current_bytes")+sum(required(v,"retained_bytes") for v in views))
    for i in range(3):
        j=take(tag+"_job","grow");schema(j,JOB_FIELDS)
        check(j,index=i,id=start+i,initialized=1,status=2,search_status=2,publication_status=2*active,problem=0,problem_offset=0,scan_attempted=1,baseline_scored=1,complete=1,incomplete=0,cancelled=0,
            scan_baseline_score=baseline,scan_baseline_ua_score=0,pairs=28,invalid_pairs=8,scored_pairs=20,profitable_pairs=6*(index==0),ties=(14,4)[index],worse=16*index,query_count=21,ranked_moves=ranked,
            initial_nodes=10,initial_edges=9,initial_node_slots=10,initial_edge_slots=9,live_nodes=10,live_edges=9,node_slots=30,edge_slots=89,
            working_attempted=28+ranked,working_applied=20+ranked,working_rejected=8,working_budget_failures=0,working_live_nodes=10,working_live_edges=9,working_node_slots=30+ranked,working_edge_slots=89+4*ranked,
            working_planned_additional_node_slots=30,working_inventory_growths=0,working_trial_started=20+ranked,working_trial_rolled_back=20+ranked,working_trial_committed=0)
        collect.assignment(j,"baseline",baseline,(5,2)[index],required(r,"baseline_ns"))
        if not active:required(j,"last_publication_ns",0)
        if required(j,"search_ns")!=required(j,"scan_total_ns") or required(j,"search_ns")>required(r,"search_ns") or sum(required(j,k) for k in ("baseline_ns","scan_ns","rank_ns"))>required(j,"scan_total_ns"):raise ValueError("scan phase nesting differs")
        jobs.append(j)
    for k in range(2):
        eligible=k<ranked
        rank=take(tag+"_rank","grow");schema(rank,RANK_FIELDS);check(rank,rank=k,eligible=3*eligible,added=3*eligible);ranks.append(rank);group=[]
        if eligible:
            check(rank,source_current_bytes=source,controller_current_bytes=control);collect.batch(rank,"assignment",workers,source,control)
        else:
            for key in ("source_current_bytes","controller_current_bytes")+tuple("assignment_"+v for v in collect.BATCH_FIELDS):required(rank,key,0)
        for i in range(3):
            move=take(tag+"_move","grow");schema(move,MOVE_FIELDS);check(move,index=i,id=start+i,rank=k,eligible=int(eligible),begun=int(eligible),rolled_back=int(eligible),problem=0,problem_offset=0)
            if eligible:
                witness=witnesses[k]
                for key,value in zip(("candidate_index","src","dst","lca","score"),witness):required(move,key,value)
                required(move,"ua_score",0);collect.assignment(move,"assigned",witness[-1],(5,2)[index],required(rank,"assignment_ns"))
                if k==1:required(jobs[i],"last_publication_ns",required(move,"assigned_assignment_ns"))
            else:
                for key in ("candidate_index","src","dst","lca"):required(move,key,(1<<64)-1)
                for key in ("score","ua_score","begin_ns","rollback_ns")+tuple("assigned_"+v for v in collect.ASSIGNMENT_FIELDS):required(move,key,0)
            group.append(move)
        moves.append(group)
    owners=[]
    for i in range(3):
        owner=take(tag+"_owner","grow");schema(owner,OWNER_FIELDS);required(owner,"index",i)
        for p in ("working","assigned"):budget(owner,p,128*MIB,True)
        if required(views[i],"retained_bytes")>required(owner,"working_peak_bytes"):raise ValueError("view exceeds actual working owner")
        owners.append(owner)
    if required(r,"minimum_validation_ns")+required(r,"minimum_dp_ns")>required(r,"minimum_total_ns") or required(r,"minimum_total_ns")>required(r,"source_prepare_ns") or required(r,"source_prepare_ns")+required(r,"sampling_ns")>required(r,"phase_prepare_ns"):raise ValueError("minimum preparation timing differs")
    active_ns=sum(required(r,k) for k in ("phase_prepare_ns","baseline_ns","search_ns"))+sum(required(j,"baseline_add_ns") for j in jobs)+sum(required(rank,"assignment_ns") for rank in ranks)+sum(required(m,key) for group in moves for m in group for key in ("begin_ns","rollback_ns","assigned_add_ns"))
    if active_ns>required(r,"phase_total_ns") or required(s,"initial_snapshot_ns")+required(s,"initial_validation_ns")+required(r,"runtime_prepare_ns")+required(r,"phase_total_ns")>required(s,"total_ns"):raise ValueError("per-call disjoint work/timer scope differs")
    return dict(summary=s,before=before,after=after,phase=r,views=views,jobs=jobs,ranks=ranks,moves=moves,owners=owners)



def minimum_survivors(take,config,pub,live,*,geometry=(19,31,20),choices=0,draws=(0,0,0),probes=(12,12,12)):
    minimum=take("sample_min_many","best");schema(minimum,collect.sampling.MINIMUM_FIELDS,("source",))
    if minimum["source"]!="0:2":raise ValueError("final minimum source differs")
    check(minimum,seed=1979,start=0,count=3,published=3,reserved_bytes=1056*MIB,source_prepared=1,cancelled=0,workers_requested=config["workers"],workers_used=config["workers"],submitted=3,succeeded=3,failed=0,cancelled_jobs=0,
        minimum_attempted=1,minimum_prepared=1,minimum_cancelled=0,minimum_source_nodes=geometry[0],minimum_source_edges=geometry[1],minimum_mutations=2,minimum_dp_nodes=geometry[0],minimum_dp_edges=geometry[1],minimum_dp_clades=2*(geometry[0]-6)+1,minimum_payload_bytes=8*geometry[0],minimum_problem=0,minimum_problem_offset=0,
        native_source_current_bytes=required(pub,"output_current_bytes"),native_controller_current_bytes=required(minimum,"minimum_budget_current_bytes"))
    budget(minimum,"controller",32*MIB,True);samples=[]
    for i,destination in enumerate(("1:1","2:1","3:1")):
        name="best_"+str(i);job=take("sample_min_job",name);schema(job,("id","handle")+collect.sampling.sampling.JOB_FIELDS,("handle",))
        if job["handle"]!=destination:raise ValueError("source-free survivor ABA differs")
        check(job,id=i,status=2,problem=0,problem_offset=0,selected_nodes=10,selected_edges=9,selected_mutations=2,selected_alleles=2,clades=9,choice_groups=choices,rng_draws=draws[i],source_edges_examined=probes[i],validation_nodes=10,validation_edges=9,validation_clades=9,validation_leaves=5)
        budget(job,"output",128*MIB,False);samples.append(job)
        live[name]=dict(handle=destination,kind="sampled_tree",nodes="10",edges="9",mutations="2",load="0",budget="private",private_owned_bytes=job["output_current_bytes"],private_reserved_bytes=job["output_limit_bytes"])
    required(minimum,"native_owned_live_bytes",required(minimum,"native_source_current_bytes")+required(minimum,"native_controller_current_bytes")+sum(required(j,"output_current_bytes") for j in samples))
    residual=required(minimum,"native_aggregate_reserved_bytes")-required(minimum,"native_source_current_bytes")-required(minimum,"native_controller_current_bytes")-3*128*MIB
    if not 0<residual<=required(minimum,"controller_peak_bytes")-required(minimum,"native_controller_current_bytes"):raise ValueError("observed survivor runtime residual differs")
    return minimum,samples,residual


def audit_stdout(packet,config,binding,*,read_call=None,read_samples=None,geometry=(19,31,20),read_plan=None,response_count=77):
    read_call=read_call or call;read_samples=read_samples or minimum_survivors
    if config not in CONFIGURATIONS:raise ValueError("outside frozen pair")
    if packet["returncode"] or packet["timed_out"] or packet["stderr"]:raise ValueError("original retained collection child failed: "+packet["stderr"])
    if any(not math.isfinite(float(packet["native_measurements"].get(k,"nan"))) or float(packet["native_measurements"][k])<0 for k in ("process_wall_seconds","peak_rss_kib","user_seconds","system_seconds")):raise ValueError("invalid wait4 measurement")
    rows=[parse_response(line) for line in packet["stdout"].splitlines()];at=0;live={};inventories=[];active=True
    def take(tag,name=None):
        nonlocal at
        if at==len(rows) or rows[at][:2]!=(tag,name):raise ValueError("unexpected retained lifecycle row "+tag)
        row=rows[at][2];at+=1;return row
    def inventory(expected_status=None):
        h=take("objects");schema(h,retained.OBJECT_FIELDS);private=sum(int(g["private_owned_bytes"]) for g in live.values())
        check(h,graphs=len(live),has_run=0,loads=1,inspections=0,main_reserved_bytes=512*MIB,private_owned_bytes=private,private_reserved_bytes=len(live)*128*MIB,
            run_owned_bytes=0,run_reserved_bytes=0,reserved_bytes=(512+128*len(live)+256*active)*MIB,aggregate_limit_bytes=2048*MIB)
        for name in sorted(live,key=lambda n:handle(live[n]["handle"])[0]):
            row=take("object",name);schema(row,("handle","kind","nodes","edges","mutations","load","budget","private_owned_bytes","private_reserved_bytes"),("handle","kind","budget"))
            if row!=live[name]:raise ValueError("published graph identity/science/budget changed")
        merger=take("merger","grow") if active else None
        if merger:
            schema(merger,retained.STATUS_FIELDS,("phase",));status(merger,required(expected_status,"nodes"),required(expected_status,"edges"))
            if merger!=expected_status:raise ValueError("builder changed after returned observation")
        check(h,owned_bytes=required(h,"main_owned_bytes")+private+(required(merger,"merger_current_bytes") if merger else 0))
        if not 0<required(h,"owned_bytes")<=required(h,"reserved_bytes"):raise ValueError("workspace envelope differs")
        inventories.append(h);return [dict(name=name,**g) for name,g in live.items()]
    def drop(name):
        row=take("dropped",name);schema(row,("handle","retained_graphs","loads","workspace_owned_bytes","reserved_bytes"),("handle",))
        if row["handle"]!=live.pop(name)["handle"]:raise ValueError("drop ABA differs")
        check(row,retained_graphs=len(live),loads=1,reserved_bytes=(512+128*len(live))*MIB)
        if required(row,"workspace_owned_bytes")<sum(int(g["private_owned_bytes"]) for g in live.values()):raise ValueError("drop owner accounting differs")
    loaded=take("loaded","source");schema(loaded,("handle","loads"),("handle",));check(loaded,loads=1)
    if loaded["handle"]!="0:1":raise ValueError("BASE handle differs")
    begin=take("merger_begin","grow");schema(begin,retained.BEGIN_FIELDS,("phase","source"));status(begin,11,12)
    check(begin,initialized=1,base_attempted=1,base_added=1,cancelled=0,workspace_reserved_bytes=768*MIB)
    if begin["source"]!="0:1":raise ValueError("seeded BASE differs")
    dropped=take("dropped","source");schema(dropped,("handle","retained_graphs","loads","workspace_owned_bytes","reserved_bytes"),("handle",));check(dropped,retained_graphs=0,loads=1,reserved_bytes=768*MIB)
    if dropped["handle"]!="0:1":raise ValueError("BASE release differs")
    if required(dropped,"workspace_owned_bytes")>=required(begin,"workspace_owned_bytes"):raise ValueError("BASE drop retained its MAIN ownership")
    # First inventory is after BASE drop: adjust only the truthful GLOBAL owner
    # observation, not a wire tag/field or copied science/private budget.
    initial={k:begin[k] for k in retained.STATUS_FIELDS};initial["workspace_owned_bytes"]=dropped["workspace_owned_bytes"]
    inventory(initial);calls=[]
    for i in range(2):calls.append(read_call(take,i,config["workers"],calls[-1] if calls else None));inventory(calls[-1]["after"])
    pub=take("merger_publish_prepared","joined");schema(pub,PUBLISH_FIELDS,("builder","result","phase"));status(pub,*geometry[:2])
    if pub["builder"]!="grow" or pub["result"]!="0:2":raise ValueError("explicit publication/ABA differs")
    check(pub,published=1,snapshot_attempted=1,snapshot_complete=1,validated=1,cancelled=0,output_nodes=geometry[0],output_edges=geometry[1],output_mutations=geometry[2],output_alleles=geometry[2])
    budget(pub,"output",128*MIB,False)
    if read_plan:read_plan(pub)
    else:collect.common.owners.audit_plan(pub,dict(nodes=19,edges=31,mutations=20),2)
    retire=take("merger_retire","grow");schema(retire,retained.RETIRE_FIELDS,("phase",));status(retire,*geometry[:2])
    for key in collect.BUDGET_FIELDS:required(retire,"released_"+key,0 if key=="current_bytes" else required(retire,"merger_"+key))
    active=False
    live["joined"]=dict(handle="0:2",kind="merged_result",nodes=str(geometry[0]),edges=str(geometry[1]),mutations=str(geometry[2]),load="0",budget="private",private_owned_bytes=pub["output_current_bytes"],private_reserved_bytes=pub["output_limit_bytes"])
    validations=[collect.sampling.validation(take,config,("joined",),list(live.values()),live,640)]
    minimum,samples,residual=read_samples(take,config,pub,live)
    graphs=inventory();drop("joined");validations.append(collect.sampling.validation(take,config,("best_0","best_1","best_2"),graphs,live,896));inventory()
    for name in ("best_0","best_1","best_2"):drop(name)
    inventory()
    if at!=len(rows) or len(rows)!=response_count or [required(h,"graphs") for h in inventories]!=[0,0,0,4,3,0]:raise ValueError("exact retained lifecycle counts differ")
    required(inventories[-1],"main_owned_bytes",192)
    disjoint=required(begin,"total_ns")+sum(required(c["summary"],"total_ns") for c in calls)+required(pub,"total_ns")+required(retire,"total_ns")+required(minimum,"total_ns")+sum(required(v[0],"total_ns") for v in validations)
    if disjoint/1e9>float(packet["native_measurements"]["process_wall_seconds"]):raise ValueError("disjoint operation times exceed CLI")
    return dict(begin=begin,calls=calls,published=pub,retired=retire,minimum=minimum,samples=samples,validations=validations,inventories=inventories,observed_survivor_runtime_residual_bytes=residual)


MEASUREMENT_FIELDS=tuple("storage workers process_wall_seconds peak_rss_kib collect_ns baseline_ingestions rank_ingestions cumulative_inputs scan_pairs scan_queries assigned_ranks final_nodes final_edges final_mutations private_allocations private_copied_bytes".split())


def measurement_row(config,packet,proof):
    calls=proof["calls"]
    def whole(suffix):
        return required(proof["retired"],"released_"+suffix)+required(proof["published"],"output_"+suffix)+sum(
            sum(required(c["summary"],p+"_"+suffix) for p in ("temporary_source","controller"))+sum(required(o,p+"_"+suffix) for o in c["owners"] for p in ("working","assigned")) for c in calls)
    return config|packet["native_measurements"]|dict(collect_ns=sum(required(c["summary"],"total_ns") for c in calls),baseline_ingestions=sum(required(c["summary"],"baseline_added") for c in calls),rank_ingestions=sum(required(c["summary"],"alternatives_added") for c in calls),cumulative_inputs=calls[-1]["summary"]["cumulative_graphs_added"],
        scan_pairs=sum(required(j,"pairs") for c in calls for j in c["jobs"]),scan_queries=sum(required(j,"query_count") for c in calls for j in c["jobs"]),assigned_ranks=sum(required(j,"ranked_moves") for c in calls for j in c["jobs"]),
        final_nodes=proof["published"]["output_nodes"],final_edges=proof["published"]["output_edges"],final_mutations=proof["published"]["output_mutations"],private_allocations=whole("allocations"),private_copied_bytes=whole("tracked_copy_bytes"))


def comparison(proof):
    def logical(row):return {k:v for k,v in row.items() if not k.endswith("_ns") and not any(s in k for s in ("bytes","allocations","workers")) and k not in ("peak_active_job_lifetimes","handle","source")}
    return dict(calls=[{k:logical(c[k]) for k in ("summary","phase")}|{k:[logical(r) for r in c[k]] for k in ("views","jobs","ranks")}|dict(moves=[[logical(r) for r in group] for group in c["moves"]]) for c in proof["calls"]],
        samples=[logical(j) for j in proof["samples"]],validations=[[{k:j[k] for k in collect.common.VALIDATION_FIELDS} for j in v[1]] for v in proof["validations"]])



def main(*,schema_name=None,input_name="campaign75-retained-collect-fixture.native.pb",bind_input=None,make_recipe=None,make_script=None,audit_packet=None,measure_packet=None,compare_packet=None,measurement_fields=None,label="Campaign75"):
    # Shared capture/lifecycle shell with strict defaults. The neutral consumer
    # passes concrete readers; original argv/stdin/stdout remain untouched.
    schema_name=schema_name or SCHEMA;bind_input=bind_input or input_binding
    make_recipe=make_recipe or fixed_recipe;make_script=make_script or stdin_source;audit_packet=audit_packet or audit_stdout
    measure_packet=measure_packet or measurement_row;compare_packet=compare_packet or comparison;measurement_fields=measurement_fields or MEASUREMENT_FIELDS
    parser=argparse.ArgumentParser(description=__doc__)
    for key in ("workload","runner","output"):parser.add_argument("--"+key,type=Path,required=True)
    parser.add_argument("--input",type=Path)
    for key,value in (("source",Path(__file__).resolve().parents[1]),("libogi-source",Path("/home/ogi-agent/github/libogi")),("ckit-source",Path("/home/ogi-agent/github/ckit"))):parser.add_argument("--"+key,type=Path,default=value)
    args=parser.parse_args();raw=None;owned=False
    try:
        output=archived(args.output);mp,rp,fp=(Path(str(output)+suffix) for suffix in (".manifest.json",".runs.jsonl.gz",".failure.json"))
        if any(p.exists() for p in (output,mp,rp,fp)):raise ValueError("epoch exists; preserve originals and choose a fresh output")
        inputpath=archived(args.input or output.parent/input_name);inputpath.parent.mkdir(parents=True,exist_ok=True)
        if not inputpath.exists():
            with inputpath.open("xb") as f:f.write(fixture_bytes())
        binding=bind_input(inputpath);programs={"workload":args.workload.resolve(),"runner":args.runner.resolve()}
        executables={k:identity(p)|{"build":build_identity(p)} for k,p in programs.items()}
        repos={"ogi_phylo":args.source.resolve(),"libogi":args.libogi_source.resolve(),"ckit":args.ckit_source.resolve()};sources={k:source_identity(p) for k,p in repos.items()}
        recipe=make_recipe();script=make_script(inputpath);output.parent.mkdir(parents=True,exist_ok=True)
        manifest=dict(schema=schema_name,status="running",started_utc=datetime.now(timezone.utc).isoformat(),recipe=recipe,configurations=CONFIGURATIONS,input_binding=binding,executables=executables,sources=sources,raw_records=0,observations=[],
            failure_policy="Flush original argv/stdin/stdout/stderr/wait4 BEFORE checking; stop first failure, no retry/redraw/overwrite/native preparation/warmup/export/history replay.",
            cpu_affinity=sorted(os.sched_getaffinity(0)))
        with mp.open("x") as f:f.write(json.dumps(manifest,indent=2,sort_keys=True)+"\n")
        owned=True;raw=gzip.open(rp,"xt");measurements=[];science=None
        def save():mp.write_text(json.dumps(manifest,indent=2,sort_keys=True)+"\n")
        for config in CONFIGURATIONS:
            command=cli_command(programs["workload"],config);packet=run_with_input(command,programs["runner"],script,recipe["timeout_seconds"],recipe["address_space_bytes"])
            manifest["raw_records"]+=1;raw.write(json.dumps(dict(raw_sequence=manifest["raw_records"],configuration=config,**packet),sort_keys=True)+"\n");raw.flush();save()
            audit_invocation(packet,command,script);proof=audit_packet(packet,config,binding);current=compare_packet(proof)
            if science is not None and science!=current:raise ValueError("cross-worker copied retained science differs")
            science=current;manifest["observations"].append(dict(configuration=config,raw_sequence=manifest["raw_records"],**proof));measurements.append(measure_packet(config,packet,proof));save()
            if bind_input(inputpath)!=binding:raise ValueError("input changed during acquisition")
            for k,p in programs.items():
                if identity(p)|{"build":build_identity(p)}!=executables[k]:raise ValueError("binary/build identity changed")
            for k,p in repos.items():
                now=source_identity(p)
                if any(now[field]!=sources[k][field] for field in ("commit","source_sha256")):raise ValueError("source identity changed")
            print("verified chain-P"+str(config["workers"]),flush=True)
        raw.close();raw=None
        with output.open("x",newline="") as f:
            writer=csv.DictWriter(f,fieldnames=measurement_fields,delimiter="\t");writer.writeheader();writer.writerows({k:r[k] for k in measurement_fields} for r in measurements)
        manifest.update(status="complete",completed_utc=datetime.now(timezone.utc).isoformat(),output_identity=identity(output),raw_identity=identity(rp));save();return 0
    except Exception as failure:
        if raw is not None:raw.close()
        if owned:
            manifest.update(status="failed",failure=str(failure),raw_identity=identity(rp));save()
            with fp.open("x") as f:f.write(json.dumps(dict(error=str(failure),traceback=traceback.format_exc()),indent=2)+"\n")
        print(label+" failed: "+str(failure),file=sys.stderr);return 1


if __name__=="__main__":raise SystemExit(main())
