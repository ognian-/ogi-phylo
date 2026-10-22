#!/usr/bin/env python3
"""One tiny frozen P1/P4 pair: complete ranked alternatives, not descent."""
import argparse
import csv
from datetime import datetime,timezone
import gzip
import json
import math
import os
from pathlib import Path
import platform
import sys
import traceback

import benchmark_larch3_spr_min_feedback as common
from benchmark_larch3_spr_min_feedback import MIB,required,quoted,run_with_input,parse_response,schema,handle,budget
from benchmark_larch3_spr_min_feedback import audit_invocation,identity,build_identity,source_identity,archived
sampling=common.sampling
CONFIGURATIONS=[dict(storage="chain",workers=w) for w in (1,4)]
SCHEMA="ogi-phylo-larch3-ranked-private-collect-measurement-v1"
fixture_bytes=common.fixture_bytes
cli_command=common.cli_command


def input_binding(path):
    path=archived(path)
    if path.read_bytes()!=fixture_bytes():raise ValueError("frozen collect literal input differs")
    return dict(source=identity(path),reference="AA",nodes=11,edges=12,mutations=11,leaves=5,
        canonical_minimum=5,baseline_fitch_score=4,ranks=[dict(score=2,src=4,dst=9,index=10,lca=3),dict(score=3,src=4,dst=7,index=8,lca=3)],
        final_nodes=19,final_edges=31,final_mutations=20,world_costs=[2,3,4,5,8],
        proof_scope="Complete R3 fixed-baseline scan; TWO genuinely different ranked topologies for this literal, not global topology dedup. Independent native/actualCLI literal oracles own full graph/genomes/nonuniform weights and candidate order; finite copied reports own work, ownership and cross-worker equality.")


def stdin_source(path):
    return "\n".join(["load(source,"+quoted(path)+");","objects;","spr_min_collect(joined,source,1979,3,3,28,2,1);","objects;","drop(source);","validate(joined);",
        "sample_min_many(best,joined,1979,0,3);","objects;","drop(joined);","validate(best_0,best_1,best_2);","objects;",
        "drop(best_0);","drop(best_1);","drop(best_2);","objects;","quit;"])+"\n"


def fixed_recipe():
    return dict(children=2,storage="chain",workers=[1,4],seed=1979,count=3,radius=3,pair_cap=28,max_moves=2,rounds=1,logical_ids=[0,1,2],commands_per_child=16,responses_per_child=50,validation_jobs_per_child=4,
        baseline_ingestions=3,rank_ingestions=6,total_ingestions=10,snapshots=2,inventory_graph_counts=[1,2,4,3,0],source_handle="0:1",result_handle="1:1",sample_handles=["0:2","2:1","3:1"],
        pair_count_per_job=28,valid_per_job=20,invalid_per_job=8,profitable_per_job=6,query_count_per_job=21,rank_count_per_job=2,working_commits_per_job=0,
        final_nodes=19,final_edges=31,final_mutations=20,world_costs=[2,3,4,5,8],primary_projection_edges=91,primary_projection_mutations=34,
        main_bytes=512*MIB,parser_bytes=16*MIB,controller_bytes=32*MIB,merge_bytes=256*MIB,working_bytes=128*MIB,output_bytes=128*MIB,score_bytes=128*MIB,aggregate_bytes=2048*MIB,
        operation_admission_bytes=1696*MIB,survivor_sample_admission_bytes=1056*MIB,validation_admission_bytes=[800*MIB,1312*MIB],timeout_seconds=300,address_space_bytes=256<<30,
        proof_scope="Complete profitable records ranked(score,src,dst) on ONE restored baseline, not sequential commits. BaselineFIRST plus both verified ranked alternatives. Finite aggregate/rank wire is not full candidate trajectory/genome-byte proof.",
        cost_scope="ONE tiny functional P1/P4 pair, NOT scaling/allocator/timing rank. One generation/merger/controller and one working/assigned budget per row; rank buffers not K graphowners. Whole owner histories ONCE, copied runtime initialization ONCE; per-rank batch/add/begin/rollback work separate. Primary projections exclude alternate-incoming work.",
        exports=0,warmups=0,preparation_children=0,retries=0,history_replay=0,runs_20B=0)

# Compose unchanged concrete wire groups; collect-specific fields stay explicit.
SNAPSHOT_FIELDS=common.SNAPSHOT_FIELDS
BUDGET_FIELDS=common.BUDGET_FIELDS
BATCH_FIELDS=common.BATCH_FIELDS
ASSIGNMENT_FIELDS=common.ASSIGNMENT_FIELDS
OWNER_FIELDS=common.OWNER_FIELDS
SUMMARY_FIELDS=tuple("max_moves" if k=="max_epochs" else k for k in common.SUMMARY_FIELDS)
_round_removed={"endpoint_eligible","endpoint_added","publication_source_current_bytes","publication_controller_current_bytes"}|{"endpoint_"+k for k in BATCH_FIELDS}
ROUND_FIELDS=tuple("alternatives_added" if k=="endpoint_eligible" else k for k in common.ROUND_FIELDS if k not in _round_removed or k=="endpoint_eligible")
VIEW_FIELDS=common.VIEW_FIELDS
JOB_FIELDS=tuple("round generation index id initialized status search_status publication_status problem problem_offset scan_attempted baseline_scored complete incomplete cancelled scan_baseline_score scan_baseline_ua_score pairs invalid_pairs scored_pairs profitable_pairs ties worse query_count ranked_moves initial_nodes initial_edges initial_node_slots initial_edge_slots live_nodes live_edges node_slots edge_slots baseline_ns scan_ns rank_ns query_ns scan_total_ns scan_allocations scan_tracked_copy_bytes".split())+tuple(k for k in common.JOB_FIELDS if k.startswith("working_"))+("prepare_ns","search_ns","last_publication_ns")+tuple("baseline_"+k for k in ASSIGNMENT_FIELDS)
RANK_FIELDS=tuple("round generation rank eligible added source_current_bytes controller_current_bytes".split())+tuple("assignment_"+k for k in BATCH_FIELDS)
MOVE_FIELDS=tuple("round generation index id rank eligible begun rolled_back problem problem_offset candidate_index src dst lca score ua_score begin_ns rollback_ns".split())+tuple("assigned_"+k for k in ASSIGNMENT_FIELDS)


def check(row,**values):
    for key,value in values.items():required(row,key,value)


def assignment(row,prefix,score,compact,batch_ns):
    check(row,**{prefix+"_"+k:v for k,v in dict(status=2,attempted=1,verified=1,add_attempted=1,added=1,problem=0,problem_offset=0,score=score,ua_score=0,compact_mutations=compact,nodes=10,edges=9,mutations=score,alleles=score).items()})
    if required(row,prefix+"_assignment_ns")>batch_ns:raise ValueError("one assignment exceeds its joined rank/baseline batch")


def batch(row,prefix,workers,source,controller):
    check(row,**{prefix+"_"+k:v for k,v in dict(started=1,workers_requested=workers,workers_used=min(3,workers),submitted=3,succeeded=3,failed=0,cancelled=0,reserved_bytes=source+controller+3*256*MIB).items()})


def audit_collect(take,config):
    s=take("spr_min_collect","joined");schema(s,SUMMARY_FIELDS)
    check(s,source_slot=0,source_generation=1,result_slot=1,result_generation=1,sample_seed=1979,count=3,radius=3,pair_cap=28,max_moves=2,rounds=1,attempted_rounds=1,completed_rounds=1,
        reserved_bytes=1696*MIB,initialized=1,base_attempted=1,base_added=1,published=1,cancelled=0,problem=0,problem_offset=0,
        graphs_added=10,source_nodes=101,source_edges=93,duplicate_nodes=73,duplicate_edges=62,add_calls=10,add_successes=10,add_failures=0,snapshot_calls=2,snapshot_failures=0,
        snapshot_clade_assignments=43,snapshot_transfer_calls=2,snapshot_transfer_roots=30,projection_edges=91,projection_mutations=34,projection_alleles=34,projection_shared_updates=34)
    # Primary first-incoming projection10/7 + nine TREE inputs81/27.
    # BASE alternatives2/4 are an independent real work bucket, NOT91/34.
    for prefix,limit,released in (("controller",32,True),("merger",256,True),("output",128,False)):budget(s,prefix,limit*MIB,released)
    common.audit_snapshot(s,"initial_",11,12,11,0,1,0,required(s,"merger_peak_bytes"))
    r=take("spr_collect_round","joined");schema(r,ROUND_FIELDS);workers=config["workers"]
    check(r,round=0,generation=0,start=0,count=3,attempted=1,completed=1,phase_published=0,baseline_added=3,alternatives_added=6,phase_cancelled=0,
        minimum_attempted=1,minimum_prepared=1,minimum_cancelled=0,minimum_source_nodes=11,minimum_source_edges=12,minimum_mutations=5,
        minimum_dp_nodes=11,minimum_dp_edges=12,minimum_dp_clades=11,minimum_payload_bytes=88,minimum_problem=0,minimum_problem_offset=0,
        runtime_workers_requested=workers,runtime_workers_prepared=workers,sampling_workers_requested=workers,sampling_workers_used=workers,sampling_submitted=3,sampling_succeeded=3,sampling_failed=0,sampling_cancelled=0)
    source=required(r,"native_source_current_bytes");control=required(r,"search_controller_current_bytes")
    if not 0<source<=required(s,"output_peak_bytes") or not 0<control<required(r,"native_controller_current_bytes")<=required(s,"controller_peak_bytes"):raise ValueError("source generation CURRENT/DP retirement differs")
    check(r,baseline_source_current_bytes=source,search_source_current_bytes=source,baseline_controller_current_bytes=control,
        sampling_reserved_bytes=source+required(r,"native_controller_current_bytes")+3*128*MIB,sampling_prepare_ns=required(r,"runtime_prepare_ns"))
    if not 88<=required(r,"minimum_budget_current_bytes")<=required(r,"minimum_budget_peak_bytes")<=required(s,"controller_peak_bytes"):raise ValueError("minimum payload/owner envelope differs")
    for key in ("aggregate_reserved_bytes","owned_live_bytes","owned_peak_upper_bound_bytes","allocations","tracked_copy_bytes","index_bytes"):required(r,"runtime_"+key,0)
    for key in ("queue_bytes","stack_bytes","frame_bytes","scope_bytes","control_bytes","planned_bytes","reserved_bytes","metadata_bytes"):
        if not 0<required(r,"runtime_"+key)<=required(s,"controller_peak_bytes"):raise ValueError("reused runtime charge missing")
    for phase in ("baseline","search"):batch(r,phase,workers,source,control)
    views=[];jobs=[];ranks=[];moves=[]
    for i in range(3):
        v=take("spr_collect_view","joined");schema(v,VIEW_FIELDS)
        check(v,round=0,generation=0,index=i,id=i,status=2,problem=0,problem_offset=0,selected_nodes=10,selected_edges=9,selected_mutations=5,selected_alleles=5,
            clades=9,choice_groups=0,rng_draws=0,source_edges_examined=10,workspace_bytes=352,payload_copied_bytes=0,emit_ns=0,genome_ns=0,finalize_ns=0,validation_nodes=10,validation_edges=9,validation_clades=9,validation_leaves=5)
        if not 352<=required(v,"retained_bytes")<=128*MIB or required(v,"plan_ns")>required(v,"sampling_ns") or required(v,"sampling_ns")+required(v,"validation_ns")>required(r,"sampling_batch_ns") or required(v,"semantics_ns")+required(v,"embedding_ns")>required(v,"validation_ns"):raise ValueError("view ownership/timing differs")
        views.append(v)
    required(r,"sampling_owned_live_bytes",source+required(r,"native_controller_current_bytes")+sum(required(v,"retained_bytes") for v in views))
    for i in range(3):
        j=take("spr_collect_job","joined");schema(j,JOB_FIELDS)
        check(j,round=0,generation=0,index=i,id=i,initialized=1,status=2,search_status=2,publication_status=2,problem=0,problem_offset=0,
            scan_attempted=1,baseline_scored=1,complete=1,incomplete=0,cancelled=0,scan_baseline_score=4,scan_baseline_ua_score=0,pairs=28,invalid_pairs=8,scored_pairs=20,profitable_pairs=6,ties=14,worse=0,query_count=21,ranked_moves=2,
            initial_nodes=10,initial_edges=9,initial_node_slots=10,initial_edge_slots=9,live_nodes=10,live_edges=9,node_slots=30,edge_slots=89,
            working_attempted=30,working_applied=22,working_rejected=8,working_budget_failures=0,working_local_checks=22,working_live_nodes=10,working_live_edges=9,working_node_slots=32,working_edge_slots=97,
            working_planned_additional_node_slots=30,working_inventory_growths=0,working_inventory_copied_bytes=0,working_trial_started=22,working_trial_rolled_back=22,working_trial_committed=0)
        assignment(j,"baseline",4,5,required(r,"baseline_ns"))
        if required(j,"prepare_ns")>required(r,"phase_prepare_ns") or required(j,"search_ns")!=required(j,"scan_total_ns") or required(j,"search_ns")>required(r,"search_ns"):raise ValueError("job preparation/scan exceeds joined phase")
        if sum(required(j,k) for k in ("baseline_ns","scan_ns","rank_ns"))>required(j,"scan_total_ns") or required(j,"query_ns")>required(j,"baseline_ns")+required(j,"scan_ns"):raise ValueError("nested scan timer differs")
        jobs.append(j)
    for k,witness in enumerate(((10,4,9,3,2),(8,4,7,3,3))):
        rank=take("spr_collect_rank","joined");schema(rank,RANK_FIELDS);ranks.append(rank)
        check(rank,round=0,generation=0,rank=k,eligible=3,added=3,source_current_bytes=source,controller_current_bytes=control)
        batch(rank,"assignment",workers,source,control);group=[]
        for i in range(3):
            m=take("spr_collect_move","joined");schema(m,MOVE_FIELDS)
            check(m,round=0,generation=0,index=i,id=i,rank=k,eligible=1,begun=1,rolled_back=1,problem=0,problem_offset=0,
                candidate_index=witness[0],src=witness[1],dst=witness[2],lca=witness[3],score=witness[4],ua_score=0)
            assignment(m,"assigned",witness[4],5,required(rank,"assignment_ns"))
            group.append(m)
        moves.append(group)
    for i,j in enumerate(jobs):required(j,"last_publication_ns",required(moves[-1][i],"assigned_assignment_ns"))
    common.audit_snapshot(r,"snapshot_",19,31,20,0,1,1,required(s,"merger_peak_bytes"))
    if required(r,"minimum_validation_ns")+required(r,"minimum_dp_ns")>required(r,"minimum_total_ns") or required(r,"minimum_total_ns")>required(r,"source_prepare_ns") or required(r,"sampling_batch_ns")>required(r,"sampling_ns") or required(r,"source_prepare_ns")+required(r,"sampling_ns")>required(r,"phase_prepare_ns"):raise ValueError("round source preparation timers differ")
    active=sum(required(r,k) for k in ("phase_prepare_ns","baseline_ns","search_ns"))+sum(required(j,"baseline_add_ns") for j in jobs)
    active+=sum(required(rank,"assignment_ns") for rank in ranks)+sum(required(m,k) for group in moves for m in group for k in ("begin_ns","rollback_ns","assigned_add_ns"))
    if active>required(r,"phase_total_ns") or required(r,"phase_total_ns")+required(r,"snapshot_snapshot_ns")+required(r,"snapshot_validation_ns")>required(r,"round_total_ns"):raise ValueError("disjoint rank work exceeds round scope")
    owners=[]
    for i in range(3):
        o=take("spr_collect_owner","joined");schema(o,OWNER_FIELDS);required(o,"index",i)
        for prefix in ("working","assigned"):budget(o,prefix,128*MIB,True)
        if required(views[i],"retained_bytes")>required(o,"working_peak_bytes") or required(jobs[i],"scan_allocations")>required(o,"working_allocations")+required(o,"assigned_allocations") or required(jobs[i],"scan_tracked_copy_bytes")>required(o,"working_tracked_copy_bytes")+required(o,"assigned_tracked_copy_bytes"):raise ValueError("nested scan/view exceeds lifetime owner")
        owners.append(o)
    # Native successful aggregate nests INSIDE plan RAII, inside resident call.
    if not required(s,"snapshot_ns")<=required(s,"initial_plan_total_ns")+required(r,"snapshot_plan_total_ns")<=required(s,"initial_snapshot_ns")+required(r,"snapshot_snapshot_ns"):raise ValueError("snapshot timer scopes differ")
    if sum(required(s,k) for k in ("initialize_ns","base_add_ns","initial_snapshot_ns","initial_validation_ns"))+required(r,"runtime_prepare_ns")+required(r,"round_total_ns")>required(s,"total_ns"):raise ValueError("whole collect scope excludes disjoint work")
    return dict(summary=s,round=r,views=views,jobs=jobs,ranks=ranks,moves=moves,owners=owners)


def audit_stdout(packet,config,binding):
    if config not in CONFIGURATIONS:raise ValueError("configuration outside frozen collect pair")
    if packet["returncode"] or packet["timed_out"]:raise RuntimeError("original private collect CLI failed: "+packet["stderr"])
    if packet["stderr"]:raise ValueError("successful private collect emitted diagnostics")
    for key in ("process_wall_seconds","peak_rss_kib","user_seconds","system_seconds"):
        value=float(packet["native_measurements"].get(key,"nan"))
        if not math.isfinite(value) or value<0:raise ValueError("actual wait4 observation missing/nonfinite")
    rows=[parse_response(line) for line in packet["stdout"].splitlines()];at=0;live={};inventories=[];graphs=[];current=0
    def take(tag,name=None):
        nonlocal at
        if at==len(rows) or rows[at][:2]!=(tag,name):raise ValueError("unexpected/missing collect response "+tag+" "+str(name))
        row=rows[at][2];at+=1;return row
    def inventory(released=False):
        nonlocal current
        row=take("objects");schema(row,common.owners.OBJECT_FIELDS);private_count=sum(name!="source" for name in live)
        for key,value in dict(graphs=len(live),has_run=0,loads=1,inspections=0,main_reserved_bytes=512*MIB,private_reserved_bytes=private_count*128*MIB,run_owned_bytes=0,run_reserved_bytes=0,
                reserved_bytes=(512+private_count*128)*MIB,aggregate_limit_bytes=2048*MIB).items():required(row,key,value)
        observed=[]
        for name in sorted(live,key=lambda name:handle(live[name]["handle"])[0]):
            target=live[name];private=name!="source";g=take("object",name)
            schema(g,("handle","kind","nodes","edges","mutations","load","budget")+(("private_owned_bytes","private_reserved_bytes") if private else ()),("handle","kind","budget"))
            if any(g[k]!=str(target[k]) for k in ("handle","kind")) or g["budget"]!=("private" if private else "main"):raise ValueError("public identity/category changed")
            for key in ("nodes","edges","mutations"):required(g,key,int(target[key]))
            required(g,"load",int(not private))
            if private:
                for key in ("private_owned_bytes","private_reserved_bytes"):required(g,key,int(target[key]))
            if "observed" in target and target["observed"]!=g:raise ValueError("public source/output changed after operation or source drop")
            target["observed"]=g;observed.append(g)
        required(row,"private_owned_bytes",sum(int(g.get("private_owned_bytes",0)) for g in observed));required(row,"owned_bytes",required(row,"main_owned_bytes")+required(row,"private_owned_bytes"))
        if not 0<required(row,"main_owned_bytes")<=512*MIB or required(row,"owned_bytes")>required(row,"reserved_bytes") or released and current!=required(row,"owned_bytes"):raise ValueError("public owner/LIMIT/release accounting differs")
        current=required(row,"owned_bytes");inventories.append(row);graphs.append(observed)
    def drop(name):
        nonlocal current
        row=take("dropped",name);schema(row,("handle","retained_graphs","loads","workspace_owned_bytes","reserved_bytes"),("handle",))
        if name not in live or row["handle"]!=live[name]["handle"]:raise ValueError("drop identity/ABA differs")
        target=live.pop(name)
        for key,value in dict(retained_graphs=len(live),loads=1,reserved_bytes=(512+128*sum(n!="source" for n in live))*MIB).items():required(row,key,value)
        after=required(row,"workspace_owned_bytes")
        if not after<current or current-after<int(target.get("private_owned_bytes",0)):raise ValueError("drop failed to release private graph owner")
        current=after
    loaded=take("loaded","source");schema(loaded,("handle","loads"),("handle",));required(loaded,"loads",1)
    if loaded["handle"]!="0:1":raise ValueError("source initial handle differs")
    live["source"]=dict(handle="0:1",kind="loaded_dag",nodes=11,edges=12,mutations=11);inventory()
    collect=audit_collect(take,config);s=collect["summary"]
    live["joined"]=dict(handle="1:1",kind="merged_result",nodes=19,edges=31,mutations=20,private_owned_bytes=s["output_current_bytes"],private_reserved_bytes=s["output_limit_bytes"])
    inventory();drop("source")
    validations=[sampling.validation(take,config,("joined",),graphs[-1],live,640)];required(validations[0][1][0],"tree_fast_path",0)
    minimum=take("sample_min_many","best");schema(minimum,sampling.MINIMUM_FIELDS,("source",))
    if minimum["source"]!="1:1":raise ValueError("survivor sampler source differs")
    for key,value in dict(seed=1979,start=0,count=3,published=3,reserved_bytes=1056*MIB,source_prepared=1,cancelled=0,workers_requested=config["workers"],workers_used=config["workers"],submitted=3,succeeded=3,failed=0,cancelled_jobs=0,
            minimum_attempted=1,minimum_prepared=1,minimum_cancelled=0,minimum_source_nodes=19,minimum_source_edges=31,minimum_mutations=2,minimum_dp_nodes=19,minimum_dp_edges=31,minimum_dp_clades=27,minimum_payload_bytes=152,
            minimum_problem=0,minimum_problem_offset=0,native_source_current_bytes=required(s,"output_current_bytes")).items():required(minimum,key,value)
    budget(minimum,"controller",32*MIB,True)
    required(minimum,"native_controller_current_bytes",required(minimum,"minimum_budget_current_bytes"))
    if not 152<=required(minimum,"minimum_budget_current_bytes")<=required(minimum,"minimum_budget_peak_bytes")<=required(minimum,"controller_peak_bytes"):raise ValueError("survivor DP owner/payload bound differs")
    if required(minimum,"minimum_validation_ns")+required(minimum,"minimum_dp_ns")>required(minimum,"minimum_total_ns") or required(minimum,"minimum_total_ns")>required(minimum,"source_prepare_ns") or sum(required(minimum,k) for k in ("source_prepare_ns","batch_prepare_ns","batch_ns"))>required(minimum,"total_ns"):raise ValueError("survivor sampler timers differ")
    samples=[]
    for i,destination in enumerate(("0:2","2:1","3:1")):
        name="best_"+str(i);job=take("sample_min_job",name);schema(job,("id","handle")+sampling.sampling.JOB_FIELDS,("handle",))
        if job["handle"]!=destination:raise ValueError("survivor output ABA differs")
        for key,value in dict(id=i,status=2,problem=0,problem_offset=0,selected_nodes=10,selected_edges=9,selected_mutations=2,selected_alleles=2,clades=9,choice_groups=0,rng_draws=0,source_edges_examined=12,
                validation_nodes=10,validation_edges=9,validation_clades=9,validation_leaves=5).items():required(job,key,value)
        budget(job,"output",128*MIB,False)
        if not 0<required(job,"workspace_bytes")<=required(job,"output_peak_bytes") or not 0<required(job,"payload_copied_bytes")<=required(job,"output_tracked_copy_bytes"):raise ValueError("survivor is not independently owned")
        if sum(required(job,k) for k in ("plan_ns","emit_ns","genome_ns","finalize_ns"))>required(job,"sampling_ns") or required(job,"sampling_ns")+required(job,"validation_ns")>required(minimum,"batch_ns") or required(job,"semantics_ns")+required(job,"embedding_ns")>required(job,"validation_ns"):raise ValueError("survivor output timings differ")
        live[name]=dict(handle=destination,kind="sampled_tree",nodes=10,edges=9,mutations=2,private_owned_bytes=job["output_current_bytes"],private_reserved_bytes=job["output_limit_bytes"]);samples.append(job)
    required(minimum,"native_owned_live_bytes",required(minimum,"native_source_current_bytes")+required(minimum,"native_controller_current_bytes")+sum(required(j,"output_current_bytes") for j in samples))
    residual=required(minimum,"native_aggregate_reserved_bytes")-required(minimum,"native_source_current_bytes")-required(minimum,"native_controller_current_bytes")-3*128*MIB
    if not 0<residual<=required(minimum,"controller_peak_bytes")-required(minimum,"native_controller_current_bytes") or required(minimum,"native_aggregate_reserved_bytes")>1056*MIB:raise ValueError("observed runtime residual outside survivor controller envelope")
    inventory();drop("joined");validations.append(sampling.validation(take,config,("best_0","best_1","best_2"),graphs[-1],live,896));inventory(True)
    for name in ("best_0","best_1","best_2"):drop(name)
    inventory(True)
    if at!=len(rows) or len(rows)!=50 or [int(r["graphs"]) for r in inventories]!=[1,2,4,3,0]:raise ValueError("frozen private-collect lifecycle count differs")
    required(inventories[-1],"main_owned_bytes",192)
    disjoint=required(s,"total_ns")+required(minimum,"total_ns")+sum(required(v[0],"total_ns") for v in validations)
    if disjoint/1e9>float(packet["native_measurements"]["process_wall_seconds"]):raise ValueError("disjoint workflow intervals exceed actual CLI wall")
    return dict(collect=collect,minimum=minimum,samples=samples,validations=validations,inventories=inventories,graphs=graphs,inferred_survivor_runtime_bytes=residual)


def comparison(proof):
    def logical(row):
        return {k:v for k,v in row.items() if not k.endswith("_ns") and not any(s in k for s in ("bytes","allocations","workers")) and k not in ("peak_active_job_lifetimes","handle","source")}
    c=proof["collect"]
    return {key:logical(c[key]) for key in ("summary","round")}|{key:[logical(row) for row in c[key]] for key in ("views","jobs","ranks")}|dict(
        moves=[[logical(row) for row in group] for group in c["moves"]],samples=[logical(row) for row in proof["samples"]],
        validations=[[{k:j[k] for k in common.VALIDATION_FIELDS} for j in val[1]] for val in proof["validations"]])


MEASUREMENT_FIELDS=tuple("storage workers process_wall_seconds peak_rss_kib collect_ns baseline_batch_ns scan_batch_ns rank_assignment_ns rank_add_ns graphs_added pairs scored_pairs query_count ranked_moves output_nodes output_edges output_mutations controller_peak_bytes merger_peak_bytes generation_peak_bytes allocations tracked_copy_bytes workspace_admission_bytes survivor_sample_ns final_main_bytes".split())


def measurement_row(config,packet,proof):
    c=proof["collect"];s=c["summary"];r=c["round"];owners=c["owners"]
    def whole(suffix):
        return sum(required(s,p+"_"+suffix) for p in ("controller","merger","output"))+sum(required(o,p+"_"+suffix) for o in owners for p in ("working","assigned"))
    return config|packet["native_measurements"]|dict(collect_ns=s["total_ns"],baseline_batch_ns=r["baseline_ns"],scan_batch_ns=r["search_ns"],
        rank_assignment_ns=sum(required(rank,"assignment_ns") for rank in c["ranks"]),rank_add_ns=sum(required(m,"assigned_add_ns") for group in c["moves"] for m in group),graphs_added=s["graphs_added"],
        **{k:sum(required(j,k) for j in c["jobs"]) for k in ("pairs","scored_pairs","query_count","ranked_moves")},
        output_nodes=r["snapshot_nodes"],output_edges=r["snapshot_edges"],output_mutations=r["snapshot_mutations"],controller_peak_bytes=s["controller_peak_bytes"],merger_peak_bytes=s["merger_peak_bytes"],
        generation_peak_bytes=s["output_peak_bytes"],allocations=whole("allocations"),tracked_copy_bytes=whole("tracked_copy_bytes"),workspace_admission_bytes=s["reserved_bytes"],
        survivor_sample_ns=proof["minimum"]["total_ns"],final_main_bytes=proof["inventories"][-1]["main_owned_bytes"])


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    for key in ("workload","runner","output"):parser.add_argument("--"+key,type=Path,required=True)
    parser.add_argument("--input",type=Path)
    for key,default in (("source",Path(__file__).resolve().parents[1]),("libogi-source",Path("/home/ogi-agent/github/libogi")),("ckit-source",Path("/home/ogi-agent/github/ckit"))):parser.add_argument("--"+key,type=Path,default=default)
    args=parser.parse_args();manifest=raw=None;owned=False
    try:
        output=archived(args.output);manifest_path,raw_path,failure_path=(Path(str(output)+suffix) for suffix in (".manifest.json",".runs.jsonl.gz",".failure.json"))
        if any(path.exists() for path in (output,manifest_path,raw_path,failure_path)):raise ValueError("epoch exists; retain original attempts and choose fresh paths")
        input_path=archived(args.input or output.parent/"campaign74-collect-fixture.native.pb")
        input_path.parent.mkdir(parents=True,exist_ok=True)
        if not input_path.exists():
            with input_path.open("xb") as stream:stream.write(fixture_bytes())
        binding=input_binding(input_path)
        programs={"workload":args.workload.resolve(),"runner":args.runner.resolve()};executables={key:identity(path)|{"build":build_identity(path)} for key,path in programs.items()}
        repositories={"ogi_phylo":args.source.resolve(),"libogi":args.libogi_source.resolve(),"ckit":args.ckit_source.resolve()};sources={key:source_identity(path) for key,path in repositories.items()}
        recipe=fixed_recipe();source=stdin_source(binding["source"]["path"]);output.parent.mkdir(parents=True,exist_ok=True)
        manifest=dict(schema=SCHEMA,status="prepared",started_utc=datetime.now(timezone.utc).isoformat(),recipe=recipe,configurations=CONFIGURATIONS,executables=executables,sources=sources,input_binding=binding,observations=[],raw_records=0,platform=platform.platform(),cpu_affinity=sorted(os.sched_getaffinity(0)),
            proof_policy=recipe["proof_scope"],measurement_policy=recipe["cost_scope"],
            failure_policy="original argv/stdin/stdout/stderr/wait4 flushed BEFORE checking; stop first failure, no retry/redraw/overwrite/warmup/preparation/history/20B/exports. Literal host input is written exclusively once or byte-verified without overwrite.")
        with manifest_path.open("x") as stream:stream.write(json.dumps(manifest,indent=2,sort_keys=True)+"\n")
        owned=True;raw=gzip.open(raw_path,"xt",encoding="utf-8")
        def save():manifest_path.write_text(json.dumps(manifest,indent=2,sort_keys=True)+"\n")
        def recheck():
            if input_binding(input_path)!=binding:raise ValueError("frozen literal input changed")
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
            if common is not None and science!=common:raise ValueError("ranked collect copied logical science differs")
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
        print(f"Campaign74 failed: {failure}",file=sys.stderr);return 1


if __name__=="__main__":raise SystemExit(main())
