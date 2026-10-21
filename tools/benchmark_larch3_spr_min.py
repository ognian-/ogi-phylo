#!/usr/bin/env python3
"""One frozen owned-minimum versus fused-minimum/SPR workflow pair.

Both use the same genuine BASE/Fitch union, three logical IDs and one retained
trial followed by final Fitch assignment. Tiny literal fixtures own biological
equivalence; this packet checks copied logical work and explicit owner lifetimes.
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

import benchmark_larch3_sample_min as min_campaign
import benchmark_larch3_merge_fragment as sampling
import benchmark_larch3_merger_prepared as owners
import benchmark_larch3_spr_batch as native
from benchmark_larch3_merger_prepared import MIB, INPUT, OUTPUT_FIELDS, VALIDATION_FIELDS, required, quoted, run_with_input, parse_response, schema, handle, budget
from benchmark_larch3_merger_prepared import audit_invocation, identity, build_identity, source_identity, archived

SCHEMA="ogi-phylo-larch3-minimum-spr-measurement-v1"
CONFIGURATIONS=[dict(storage="chain",workers=4,arm=arm) for arm in ("owned","fused")]
FITCH_FIELDS=min_campaign.FITCH_FIELDS
FITCH_JOB_FIELDS=min_campaign.FITCH_JOB_FIELDS
MERGE_FIELDS=min_campaign.MERGE_FIELDS
INPUT_FIELDS=min_campaign.INPUT_FIELDS
MINIMUM_FIELDS=min_campaign.MINIMUM_FIELDS
PREPARATION_FIELDS=min_campaign.PREPARATION_FIELDS
SPR_FIELDS=native.SUMMARY_FIELDS
JOB_FIELDS=("id","source","handle")+native.JOB_FIELDS
TRIAL_FIELDS=("id","trial")+native.TRIAL_FIELDS
FUSED_EXTRA_FIELDS=tuple("source_slot source_generation sample_seed minimum_attempted minimum_prepared minimum_cancelled minimum_source_nodes minimum_source_edges minimum_mutations minimum_dp_nodes minimum_dp_edges minimum_dp_clades minimum_payload_bytes minimum_validation_ns minimum_dp_ns minimum_total_ns minimum_budget_current_bytes minimum_budget_peak_bytes minimum_problem minimum_problem_offset source_prepare_ns sampling_ns native_source_current_bytes native_controller_current_bytes search_source_current_bytes search_controller_current_bytes publication_source_current_bytes publication_controller_current_bytes sampling_workers_requested sampling_workers_used sampling_submitted sampling_succeeded sampling_failed sampling_cancelled sampling_reserved_bytes sampling_owned_live_bytes sampling_owned_peak_upper_bound_bytes sampling_scratch_peak_upper_bound_bytes sampling_allocations sampling_tracked_copy_bytes sampling_planned_bytes sampling_runtime_reserved_bytes sampling_metadata_bytes sampling_index_bytes sampling_virtual_bytes sampling_prepare_ns sampling_batch_ns".split())
FUSED_FIELDS=SPR_FIELDS+FUSED_EXTRA_FIELDS
VIEW_FIELDS=tuple("id source status problem problem_offset selected_nodes selected_edges selected_mutations selected_alleles clades choice_groups rng_draws source_edges_examined selection_signature workspace_bytes payload_copied_bytes plan_ns emit_ns genome_ns finalize_ns sampling_ns validation_nodes validation_edges validation_clades validation_leaves semantics_ns embedding_ns validation_ns retained_bytes".split())
MEASUREMENT_FIELDS=tuple("storage workers arm process_wall_seconds peak_rss_kib user_seconds system_seconds parent_sample_ns fitch_initialization_ns fitch_batch_ns merge_total_ns source_nodes source_edges source_mutations minimum_mutations workflow_ns minimum_wrapper_ns minimum_prepare_ns minimum_validation_ns minimum_dp_ns minimum_payload_bytes sampling_ns sampling_batch_ns spr_total_ns spr_prepare_ns runtime_prepare_ns spr_search_ns spr_publication_ns completed_trials accepted final_score_sum final_ua_score_sum initial_sample_current_bytes initial_sample_allocations initial_sample_copies initial_sample_peak_sum_bytes view_retained_bytes working_peak_sum_bytes working_allocations working_copies output_nodes output_edges output_mutations output_current_bytes output_peak_sum_bytes output_allocations output_copies controller_peak_sum_bytes native_selection_reserved_bytes native_search_reserved_bytes native_publication_reserved_bytes selection_source_current_bytes selection_controller_current_bytes search_source_current_bytes search_controller_current_bytes publication_source_current_bytes publication_controller_current_bytes workspace_peak_admission_bytes survivor_validation_ns final_main_bytes".split())


def fixed_recipe():
    return dict(children=2,storage="chain",workers=4,arms=["owned","fused"],sample_seed=1979,spr_seed=2718,start=12,count=3,trials=1,attempts=1000,
        workspace_effects=dict(owned=27,fused=22),stdout_lines=dict(owned=66,fused=54),validation_jobs=4,
        inventory_graph_counts=dict(owned=[3,2,3,1,4,7,3,0],fused=[3,2,3,1,4,3,0]),joined_handle="1:2",
        initial_sample_handles=["0:2","2:2","3:1"],output_handles=dict(owned=["4:1","5:1","6:1"],fused=["0:2","2:2","3:1"]),
        main_bytes=512*MIB,parser_bytes=16*MIB,controller_bytes=32*MIB,merge_bytes=256*MIB,working_bytes=128*MIB,output_bytes=128*MIB,score_bytes=128*MIB,aggregate_bytes=2048*MIB,
        max_search_nodes=32768,max_search_leaves=16384,max_active_sites=1000000,max_node_site_work=1000000000,max_fitch_journal_entries=1000000,tile_sites=16,genome_access="stream-bulk",emission="journal",
        minimum_admission_bytes=1056*MIB,spr_admission_bytes=dict(owned=1824*MIB,fused=1440*MIB),validation_admission_bytes=[800*MIB,1312*MIB],
        source_held_through_final_assignment=True,independent_final_outputs=3,sampling_pool_workers=4,sampling_jobs=3,search_workers_used=3,publication_workers_used=3,
        runtime_preparations=dict(owned=2,fused=1),pb_exports=0,state_exports=0,script_exports=0,warmups=0,preparation_children=0,retries=0,history_walks=0,runs_20B=0,timeout_seconds=300,address_space_bytes=256<<30,
        proof_scope="Genuine ordinary BASE+whole-Fitch DAG, minimum stored-record objective including UA, same three IDs/SPR RNG/trials and final fixed-UA Fitch assignment. Source-free final outputs pass sparse scientific validation. Tiny literal fixtures own exact chosen topology/genomes, cross-policy rejection and changed-move science; larger copied logical reports are NOT an independent graph-byte oracle or global Fitch optimizer",
        cost_scope="Compound owned min materialization plus SPR versus min views plus SPR, TWO runtime preparations versus ONE. FOUR-worker sampling pool for THREE jobs, retained search/publication clamp to THREE, validators clamp1/3, merge serial. Final assignment and independent output/validation remain fresh. Physical source IDs, genome sharing/cursor visits and allocation work can differ; compare logical DP/topology/RNG science only. Phase source/controller CURRENT differs from workspace LIMIT and historical PEAK. Fused current observations already include runtime; old min runtime residual is inferred, not an opaque ABI oracle. No timing/acceptance/biology/allocator-ranking gate")


def input_binding(path):
    return min_campaign.input_binding(path)


def cli_command(workload,config):
    return min_campaign.cli_command(workload,config)+["--working-bytes",str(128*MIB),"--score-bytes",str(128*MIB),"--max-search-nodes","32768","--max-search-leaves","16384"]


def stdin_source(path,arm):
    if arm not in ("owned","fused"):raise ValueError("unknown minimum-SPR arm")
    lines=["load(source,"+quoted(path)+");","sample_batch(parent,source,1979,12,1);","fitch(assigned,parent_0);","objects;","drop(parent_0);","objects;",
        "merge(joined,source,assigned_0);","objects;","drop(source);","drop(assigned_0);","validate(joined);","objects;"]
    if arm=="owned":lines+=["sample_min_many(best,joined,1979,12,3);","objects;","spr(improved,2718,12,1,best_0,best_1,best_2);","objects;","drop(joined);","drop(best_0);","drop(best_1);","drop(best_2);"]
    else:lines+=["spr_min_many(improved,joined,1979,2718,12,3,1);","objects;","drop(joined);"]
    return "\n".join(lines+["validate(improved_0,improved_1,improved_2);","objects;","drop(improved_0);","drop(improved_1);","drop(improved_2);","objects;","quit;"])+"\n"


def audit_preparation(row,n,e,upper,controller_peak):
    for key,value in dict(minimum_attempted=1,minimum_prepared=1,minimum_cancelled=0,minimum_source_nodes=n,minimum_source_edges=e,minimum_dp_nodes=n,minimum_dp_edges=e,minimum_payload_bytes=8*n,minimum_problem=0,minimum_problem_offset=0).items():required(row,key,value)
    if not required(row,"minimum_mutations")<=upper or not 0<required(row,"minimum_dp_clades")<=e or not required(row,"minimum_payload_bytes")<=required(row,"minimum_budget_current_bytes")<=required(row,"minimum_budget_peak_bytes")<=controller_peak:raise ValueError("minimum objective/DP/payload/budget scope differs")
    if required(row,"minimum_validation_ns")+required(row,"minimum_dp_ns")>required(row,"minimum_total_ns") or required(row,"minimum_total_ns")>required(row,"source_prepare_ns"):raise ValueError("minimum preparation nested phases differ")


def audit_selection(job,n,e,l,optimum,view=False):
    for key,value in dict(status=2,problem=0,problem_offset=0,selected_mutations=optimum,selected_alleles=optimum,validation_leaves=l).items():required(job,key,value)
    sn,se=required(job,"selected_nodes"),required(job,"selected_edges")
    if not l+2<=sn<=n or se!=sn-1 or not se<=required(job,"source_edges_examined")<=e or required(job,"rng_draws")<required(job,"choice_groups"):raise ValueError("minimum eligible-tree selection bounds differ")
    for key,value in dict(clades=se,validation_nodes=sn,validation_edges=se,validation_clades=se).items():required(job,key,value)
    if sum(required(job,key) for key in ("plan_ns","emit_ns","genome_ns","finalize_ns"))>required(job,"sampling_ns") or required(job,"semantics_ns")+required(job,"embedding_ns")>required(job,"validation_ns"):raise ValueError("minimum selection nested work differs")
    if view:
        required(job,"payload_copied_bytes",0)
        for key in ("emit_ns","genome_ns","finalize_ns"):required(job,key,0)
        if not 0<required(job,"workspace_bytes")<=required(job,"retained_bytes")<=128*MIB:raise ValueError("view logical payload is not actual private owner current")
    else:budget(job,"output",128*MIB,False)


def audit_spr_job(summary,job,trial,index,selected,leaves,reference_bytes):
    schema(job,JOB_FIELDS,("source","handle"));schema(trial,TRIAL_FIELDS)
    j={key:int(value) for key,value in job.items() if key not in ("source","handle")};t={key:int(value) for key,value in trial.items()}
    n,e=required(selected,"selected_nodes"),required(selected,"selected_edges");l=leaves;s=required(job,"initial_active_sites")
    if not 0<s<=reference_bytes:raise ValueError("selected tree active-site geometry outside reference bounds")
    for key,value in dict(id=12+index,initialized=1,status=2,search_status=2,publication_status=2,problem=0,problem_offset=0,initial_node_slots=n,initial_edge_slots=e,completed_trials=1,query_count=2,exhausted=0,working_planned_additional_node_slots=1,working_inventory_growths=0,working_inventory_copied_bytes=0,working_budget_failures=0,working_trial_started=1,working_local_checks=1).items():required(job,key,value)
    state=native.keyed(2718,12+index);required(job,"initial_rng_state",state);required(trial,"state_before",state)
    attempts=required(trial,"attempts")
    if not 1<=attempts<=1000 or required(trial,"invalid_proposals")+1!=attempts:raise ValueError("SPR valid-trial attempt budget differs")
    for _ in range(attempts):state,a=native.draw(state);state,b=native.draw(state)
    required(trial,"state_after",state);required(job,"final_rng_state",state)
    for key,value in dict(id=12+index,trial=0,src=a%n,dst=b%n,new_parent=n,incumbent_score=j["initial_score"],incumbent_ua_score=j["initial_ua_score"]).items():required(trial,key,value)
    if not 0<t["src"]<n or not 0<t["dst"]<n or t["src"]==t["dst"] or not 0<t["old_parent"]<n or not 0<t["old_destination_parent"]<n:raise ValueError("SPR endpoints are not distinct live non-UA records")
    suppress=t["suppressed"]
    if suppress not in (0,1):raise ValueError("SPR suppression is not boolean")
    added=4 if suppress else 3;removed=4 if suppress else 2;candidate=n+1-suppress;accepted=int(t["candidate_score"]<j["initial_score"]);final_n=candidate if accepted else n;final_score=t["candidate_score"] if accepted else j["initial_score"]
    for key,value in dict(removed_count=removed,new_count=added,node_slots=n+1,edge_slots=e+added,candidate_nodes=candidate,candidate_edges=candidate-1,accepted=accepted,retained_nodes=final_n,retained_edges=final_n-1,query_score=t["candidate_score"],query_ua_score=t["candidate_ua_score"]).items():required(trial,key,value)
    old=[t["removed_edge"+str(i)] for i in range(removed)];new=[t["new_edge"+str(i)] for i in range(added)]
    if len(set(old))!=removed or any(v>=e for v in old) or new!=list(range(e,e+added)) or any(t["removed_edge"+str(i)] for i in range(removed,4)) or any(t["new_edge"+str(i)] for i in range(added,4)) or (not 0<=t["bridge_child"]<n if suppress else t["bridge_child"]!=native.MASK):raise ValueError("SPR physical edge journal differs")
    native.direct_work(j|dict(initial_node_slots=j["initial_query_node_slots"],initial_edge_slots=j["initial_query_edge_slots"]),"initial_",n,e,l,s,n,e)
    native.direct_work(t,"query_",candidate,candidate-1,l,s,n+1,e+added)
    for key,value in dict(accepted=accepted,ties=int(t["candidate_score"]==j["initial_score"]),worse=int(t["candidate_score"]>j["initial_score"]),final_score=final_score,final_ua_score=t["candidate_ua_score"] if accepted else j["initial_ua_score"],working_attempted=attempts,working_rejected=attempts-1,working_applied=1,working_trial_committed=accepted,working_trial_rolled_back=1-accepted,working_node_slots=n+1,working_edge_slots=e+added,working_live_nodes=final_n,working_live_edges=final_n-1,compact_nodes=final_n,compact_edges=final_n-1,compact_count_edges=final_n-1,compact_write_edges=final_n-1,compact_mutations=j["publication_source_score"],compact_samples=l,assigned_dp_passes=1,assigned_mutations=final_score,assigned_alleles=final_score,assigned_leaf_lookups=l*s).items():required(job,key,value)
    for prefix in ("assigned_","validation_"):
        for key,value in dict(nodes=final_n,edges=final_n-1,leaves=l,active_sites=s,score=final_score,ua_score=j["final_ua_score"],node_site_cells=final_n*s,edge_site_cells=(final_n-1)*s,tiles=(s+15)//16).items():required(job,prefix+key,value)
    if not 0<=j["initial_ua_score"]<=j["initial_score"]<=required(selected,"selected_mutations") or not 0<=t["candidate_ua_score"]<=t["candidate_score"] or not final_score<=j["publication_source_score"] or not 0<=j["publication_source_ua_score"]<=j["publication_source_score"]:raise ValueError("stored minimum versus actual fixed-UA optimum bounds differ")
    budget(job,"working",128*MIB,True);budget(job,"output",128*MIB,False)
    if j["prepare_ns"]>required(summary,"prepare_ns") or j["search_ns"]>required(summary,"search_ns") or j["publication_ns"]>required(summary,"publication_ns") or sum(t[key] for key in ("proposal_ns","query_ns","decision_ns"))>j["search_ns"] or sum(j[key] for key in ("compact_ns","assigned_ns","validation_ns"))>j["publication_ns"]:raise ValueError("SPR nested job phases exceed joined intervals")


def audit_stdout(packet,config,binding):
    if config not in CONFIGURATIONS:raise ValueError("configuration outside frozen owned/fused pair")
    if packet["returncode"] or packet["timed_out"]:raise RuntimeError("original minimum-SPR CLI failed: "+packet["stderr"])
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
    parent_science=min_campaign.audit_parent(parent_batch,parent,config,binding)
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
    validations=[min_campaign.validation(take,config,("joined",),graphs[-1],expected,640)];required(validations[0][1][0],"tree_fast_path",0);inventory(True)
    fused=config["arm"]=="fused";minimum=None;selections=[];residual=None
    if not fused:
        minimum=take("sample_min_many","best");schema(minimum,MINIMUM_FIELDS,("source",))
        if minimum["source"]!="1:2":raise ValueError("minimum source checked ABA differs")
        for key,value in dict(seed=1979,start=12,count=3,published=3,reserved_bytes=1056*MIB,source_prepared=1,cancelled=0,workers_requested=4,workers_used=4,submitted=3,succeeded=3,failed=0,cancelled_jobs=0,native_source_current_bytes=int(merged["output_current_bytes"])).items():required(minimum,key,value)
        budget(minimum,"controller",32*MIB,True);audit_preparation(minimum,dn,de,min(binding["mutations"],score),required(minimum,"controller_peak_bytes"))
        required(minimum,"native_controller_current_bytes",required(minimum,"minimum_budget_current_bytes"))
        if sum(required(minimum,key) for key in ("source_prepare_ns","batch_prepare_ns","batch_ns"))>required(minimum,"total_ns"):raise ValueError("owned minimum disjoint phases exceed wrapper")
        for i,destination in enumerate(("0:2","2:2","3:1")):
            name="best_"+str(i);job=take("sample_min_job",name);schema(job,("id","handle")+sampling.JOB_FIELDS,("handle",));required(job,"id",12+i)
            if job["handle"]!=destination:raise ValueError("owned minimum output ABA differs")
            audit_selection(job,dn,de,l,required(minimum,"minimum_mutations"))
            if required(job,"sampling_ns")+required(job,"validation_ns")>required(minimum,"batch_ns"):raise ValueError("owned selection exceeds joined batch")
            expected[name]=dict(handle=destination,kind="sampled_tree",nodes=job["selected_nodes"],edges=job["selected_edges"],mutations=job["selected_mutations"],private_owned_bytes=job["output_current_bytes"],private_reserved_bytes=job["output_limit_bytes"]);live.append(name);selections.append(job)
        sc,cc=(required(minimum,key) for key in ("native_source_current_bytes","native_controller_current_bytes"))
        required(minimum,"native_owned_live_bytes",sc+cc+sum(required(job,"output_current_bytes") for job in selections))
        residual=required(minimum,"native_aggregate_reserved_bytes")-sc-cc-3*128*MIB
        if not 0<residual<=required(minimum,"controller_peak_bytes")-cc or required(minimum,"native_aggregate_reserved_bytes")>1056*MIB:raise ValueError("owned minimum inferred runtime charge outside controller envelope")
        inventory()
    spr=take("spr_min_many" if fused else "spr","improved");schema(spr,FUSED_FIELDS if fused else SPR_FIELDS)
    for key,value in dict(seed=2718,start=12,trials=1,count=3,published=3,reserved_bytes=(1440 if fused else 1824)*MIB,cancelled=0,runtime_workers_requested=4,runtime_workers_prepared=4).items():required(spr,key,value)
    budget(spr,"controller",32*MIB,True)
    for key in ("aggregate_reserved_bytes","owned_live_bytes","owned_peak_upper_bound_bytes","allocations","tracked_copy_bytes","index_bytes"):required(spr,"runtime_"+key,0)
    for key in ("queue_bytes","stack_bytes","frame_bytes","scope_bytes","control_bytes","planned_bytes","reserved_bytes","metadata_bytes"):
        if not 0<required(spr,"runtime_"+key)<=required(spr,"controller_peak_bytes"):raise ValueError("SPR runtime backing absent/outside controller")
    for phase in ("search","publication"):
        for key,value in dict(started=1,workers_requested=4,workers_used=3,submitted=3,succeeded=3,failed=0,cancelled=0).items():required(spr,phase+"_"+key,value)
    if fused:
        for key,value in dict(source_slot=1,source_generation=2,sample_seed=1979,sampling_workers_requested=4,sampling_workers_used=4,sampling_submitted=3,sampling_succeeded=3,sampling_failed=0,sampling_cancelled=0,native_source_current_bytes=int(merged["output_current_bytes"]),search_source_current_bytes=int(merged["output_current_bytes"]),publication_source_current_bytes=int(merged["output_current_bytes"])).items():required(spr,key,value)
        audit_preparation(spr,dn,de,min(binding["mutations"],score),required(spr,"controller_peak_bytes"))
        for i in range(3):
            name="improved_"+str(i);view=take("spr_min_view",name);schema(view,VIEW_FIELDS,("source",));required(view,"id",12+i)
            if view["source"]!="1:2":raise ValueError("minimum view source differs")
            audit_selection(view,dn,de,l,required(spr,"minimum_mutations"),True);selections.append(view)
            if required(view,"sampling_ns")+required(view,"validation_ns")>required(spr,"sampling_batch_ns"):raise ValueError("minimum view exceeds joined sampling phase")
        sc,cc=(required(spr,key) for key in ("native_source_current_bytes","native_controller_current_bytes"))
        # Runtime is ALREADY acquired at these CURRENT observations.
        required(spr,"sampling_reserved_bytes",sc+cc+3*128*MIB)
        required(spr,"sampling_owned_live_bytes",sc+cc+sum(required(view,"retained_bytes") for view in selections))
        if not required(spr,"minimum_budget_current_bytes")<cc<=required(spr,"controller_peak_bytes"):raise ValueError("selection CURRENT must include runtime plus preparation")
        for phase in ("search","publication"):
            control=required(spr,phase+"_controller_current_bytes");source=required(spr,phase+"_source_current_bytes")
            required(spr,phase+"_reserved_bytes",source+control+3*256*MIB)
            if not 0<control<cc or control>required(spr,"controller_peak_bytes"):raise ValueError("view/DP controller not retired before retained phases")
        required(spr,"search_controller_current_bytes",required(spr,"publication_controller_current_bytes"))
        # run() copies the executor's ORIGINAL preparation observation. It is
        # not work repeated inside sampling_ns, which starts AFTER initialize.
        required(spr,"sampling_prepare_ns",required(spr,"runtime_prepare_ns"))
        if required(spr,"sampling_batch_ns")>required(spr,"sampling_ns") or sum(required(spr,key) for key in ("source_prepare_ns","runtime_prepare_ns","sampling_ns"))>required(spr,"prepare_ns"):raise ValueError("fused preparation/selection containment differs")
        if sum(required(spr,key) for key in ("prepare_ns","search_ns","publication_ns"))>required(spr,"total_ns"):raise ValueError("fused disjoint phases exceed wrapper")
    else:
        # Old path controller contains ONLY fixed journal and reusable runtime
        # roots through both phases; no preparation validation/view/DP exists.
        # In this specifically source-audited lifecycle its peak equals CURRENT.
        native_reserved=sum(required(job,"output_current_bytes") for job in selections)+3*256*MIB+required(spr,"controller_peak_bytes")
        for phase in ("search","publication"):required(spr,phase+"_reserved_bytes",native_reserved)
        if sum(required(spr,key) for key in ("prepare_ns","runtime_prepare_ns","search_ns","publication_ns"))>required(spr,"total_ns"):raise ValueError("owned SPR disjoint phases exceed wrapper")
    jobs=[take("spr_min_job" if fused else "spr_job","improved_"+str(i)) for i in range(3)]
    trials=[take("spr_min_trial" if fused else "spr_trial","improved_"+str(i)) for i in range(3)]
    destinations=fixed_recipe()["output_handles"][config["arm"]]
    for i,(job,trial,selected,destination) in enumerate(zip(jobs,trials,selections,destinations)):
        schema(job,JOB_FIELDS,("source","handle"))
        source="1:2" if fused else fixed_recipe()["initial_sample_handles"][i]
        if job["source"]!=source or job["handle"]!=destination:raise ValueError("SPR checked source/final ABA differs")
        audit_spr_job(spr,job,trial,i,selected,l,binding["reference_bytes"])
        expected["improved_"+str(i)]=dict(handle=destination,kind="fitch_tree",nodes=job["assigned_nodes"],edges=job["assigned_edges"],mutations=job["assigned_mutations"],private_owned_bytes=job["output_current_bytes"],private_reserved_bytes=job["output_limit_bytes"]);live.append("improved_"+str(i))
    inventory();drop("joined")
    if not fused:
        for name in ("best_0","best_1","best_2"):drop(name)
    validations.append(min_campaign.validation(take,config,("improved_0","improved_1","improved_2"),graphs[-1],expected,896));inventory(True)
    for name in ("improved_0","improved_1","improved_2"):drop(name)
    inventory(True)
    recipe=fixed_recipe()
    if at!=len(rows) or len(rows)!=recipe["stdout_lines"][config["arm"]] or [int(row["graphs"]) for row in inventories]!=recipe["inventory_graph_counts"][config["arm"]]:raise ValueError("frozen command/response/lifecycle count differs")
    reported=sum(required(row,"total_ns") for row in (parent_batch,merged,spr))+required(assigned_batch,"initialization_ns")+required(assigned_batch,"batch_ns")+sum(required(item[0],"total_ns") for item in validations)+(required(minimum,"total_ns") if minimum else 0)
    if reported/1e9>float(packet["native_measurements"]["process_wall_seconds"]):raise ValueError("disjoint native intervals exceed CLI wall")
    return dict(parent_batch=parent_batch,parent=parent,parent_science=parent_science,assigned_batch=assigned_batch,assigned=assigned,merged=merged,inputs=inputs,minimum=minimum,selections=selections,spr=spr,jobs=jobs,trials=trials,validations=validations,inventories=inventories,graphs=graphs,inferred_runtime_owned_bytes=residual)


def comparison(proof):
    def logical(row):
        return {key:value for key,value in row.items() if key not in ("source","handle","retained_bytes") and not key.endswith("_ns") and not any(word in key for word in ("bytes","allocations","genome_","branch_visits","leaf_visits","shared_","cursor_"))}
    # View and owned modes have deliberately different physical emit/ownership
    # and source-ID domains. Compare copied logical selection and retained DP,
    # topology, local journal and RNG. Literal native fixtures own graph science.
    selection_keys=tuple("id selected_nodes selected_edges selected_mutations selected_alleles clades choice_groups rng_draws source_edges_examined selection_signature validation_nodes validation_edges validation_clades validation_leaves".split())
    prepared=proof["minimum"] or proof["spr"]
    return dict(parent=proof["parent_science"],assigned=logical(proof["assigned"]),geometry={key:proof["merged"][key] for key in OUTPUT_FIELDS},
        minimum={key:prepared[key] for key in PREPARATION_FIELDS if not key.endswith("_ns") and "bytes" not in key},
        selection=[{key:row[key] for key in selection_keys} for row in proof["selections"]],jobs=[logical(row) for row in proof["jobs"]],trials=[logical(row) for row in proof["trials"]],
        validation=[[{key:job[key] for key in VALIDATION_FIELDS} for job in group[1]] for group in proof["validations"]])


def measurement_row(config,packet,proof):
    fused=config["arm"]=="fused";s=proof["spr"];m=proof["minimum"] or s;selected=proof["selections"];jobs=proof["jobs"];a=proof["assigned_batch"];merged=proof["merged"]
    def total(prefix):return sum(required(job,prefix) for job in jobs)
    row=config|packet["native_measurements"]|dict(parent_sample_ns=proof["parent_batch"]["total_ns"],fitch_initialization_ns=a["initialization_ns"],fitch_batch_ns=a["batch_ns"],merge_total_ns=merged["total_ns"],source_nodes=merged["output_nodes"],source_edges=merged["output_edges"],source_mutations=merged["output_mutations"],
        minimum_mutations=m["minimum_mutations"],workflow_ns=required(s,"total_ns")+(required(m,"total_ns") if not fused else 0),minimum_wrapper_ns="" if fused else m["total_ns"],minimum_prepare_ns=m["source_prepare_ns"],minimum_validation_ns=m["minimum_validation_ns"],minimum_dp_ns=m["minimum_dp_ns"],minimum_payload_bytes=m["minimum_payload_bytes"],
        sampling_ns=s["sampling_ns"] if fused else m["batch_ns"],sampling_batch_ns=s["sampling_batch_ns"] if fused else m["batch_ns"],spr_total_ns=s["total_ns"],spr_prepare_ns=s["prepare_ns"],runtime_prepare_ns=s["runtime_prepare_ns"],spr_search_ns=s["search_ns"],spr_publication_ns=s["publication_ns"],
        completed_trials=total("completed_trials"),accepted=total("accepted"),final_score_sum=total("final_score"),final_ua_score_sum=total("final_ua_score"),
        initial_sample_current_bytes="" if fused else sum(required(j,"output_current_bytes") for j in selected),initial_sample_allocations="" if fused else sum(required(j,"output_allocations") for j in selected),initial_sample_copies="" if fused else sum(required(j,"output_tracked_copy_bytes") for j in selected),initial_sample_peak_sum_bytes="" if fused else sum(required(j,"output_peak_bytes") for j in selected),view_retained_bytes=sum(required(j,"retained_bytes") for j in selected) if fused else "",
        working_peak_sum_bytes=total("working_peak_bytes"),working_allocations=total("working_allocations"),working_copies=total("working_tracked_copy_bytes"),output_nodes=total("assigned_nodes"),output_edges=total("assigned_edges"),output_mutations=total("assigned_mutations"),output_current_bytes=total("output_current_bytes"),output_peak_sum_bytes=total("output_peak_bytes"),output_allocations=total("output_allocations"),output_copies=total("output_tracked_copy_bytes"),
        controller_peak_sum_bytes=required(s,"controller_peak_bytes")+(required(m,"controller_peak_bytes") if not fused else 0),native_selection_reserved_bytes=s["sampling_reserved_bytes"] if fused else m["native_aggregate_reserved_bytes"],native_search_reserved_bytes=s["search_reserved_bytes"],native_publication_reserved_bytes=s["publication_reserved_bytes"],
        selection_source_current_bytes=m["native_source_current_bytes"],selection_controller_current_bytes=m["native_controller_current_bytes"],search_source_current_bytes=s["search_source_current_bytes"] if fused else sum(required(j,"output_current_bytes") for j in selected),search_controller_current_bytes=s["search_controller_current_bytes"] if fused else s["controller_peak_bytes"],publication_source_current_bytes=s["publication_source_current_bytes"] if fused else sum(required(j,"output_current_bytes") for j in selected),publication_controller_current_bytes=s["publication_controller_current_bytes"] if fused else s["controller_peak_bytes"],
        workspace_peak_admission_bytes=fixed_recipe()["spr_admission_bytes"][config["arm"]],survivor_validation_ns=proof["validations"][1][0]["total_ns"],final_main_bytes=proof["inventories"][-1]["main_owned_bytes"])
    return row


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
        binding=input_binding(args.input);recipe=fixed_recipe();scripts={arm:stdin_source(binding["source"]["path"],arm) for arm in ("owned","fused")};output.parent.mkdir(parents=True,exist_ok=True)
        manifest=dict(schema=SCHEMA,status="prepared",started_utc=datetime.now(timezone.utc).isoformat(),recipe=recipe,configurations=CONFIGURATIONS,executables=executables,sources=sources,input_binding=binding,observations=[],raw_records=0,platform=platform.platform(),cpu_affinity=sorted(os.sched_getaffinity(0)),
            proof_policy=recipe["proof_scope"],measurement_policy=recipe["cost_scope"]+" Whole CLI/RSS and sums of historical owner peaks are distinct. Baseline materializes three initial samples; fused retains temporary selection views only. Both final outputs own independent budgets. No timing/quality/statistical gate",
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
            source=scripts[config["arm"]];command=cli_command(programs["workload"],config);packet=run_with_input(command,programs["runner"],source,recipe["timeout_seconds"],recipe["address_space_bytes"])
            manifest["raw_records"]+=1;raw.write(json.dumps(dict(raw_sequence=manifest["raw_records"],configuration=config,**packet),sort_keys=True)+"\n");raw.flush();save()
            audit_invocation(packet,command,source);proof=audit_stdout(packet,config,binding);science=comparison(proof)
            if common is not None and science!=common:raise ValueError("owned/fused minimum-SPR copied logical science differs")
            if common is None:common=science
            manifest["observations"].append(dict(configuration=config,raw_sequence=manifest["raw_records"],**proof));measurements.append(measurement_row(config,packet,proof));save();recheck();print(f"verified chain-P4-{config['arm']}",flush=True)
        raw.close();raw=None
        with output.open("x",newline="") as stream:
            writer=csv.DictWriter(stream,fieldnames=MEASUREMENT_FIELDS,delimiter="\t");writer.writeheader();writer.writerows({key:row[key] for key in MEASUREMENT_FIELDS} for row in measurements)
        manifest.update(status="complete",completed_utc=datetime.now(timezone.utc).isoformat(),raw_identity=identity(raw_path),output_identity=identity(output));save();print(f"complete: {output}");return 0
    except Exception as failure:
        if raw is not None:raw.close()
        if owned:
            manifest.update(status="failed",failure=str(failure),raw_identity=identity(raw_path));manifest_path.write_text(json.dumps(manifest,indent=2,sort_keys=True)+"\n");failure_path.write_text(json.dumps(dict(error=str(failure),traceback=traceback.format_exc()),indent=2)+"\n")
        print(f"Campaign70 failed: {failure}",file=sys.stderr);return 1


if __name__=="__main__":raise SystemExit(main())

