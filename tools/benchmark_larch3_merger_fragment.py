#!/usr/bin/env python3
"""One compact fixed-UA TREE feedback pair: immediate versus retained staging.

A frozen proper clade is extracted, its parent dies, then one anchored SPR/Fitch
projection feeds merge. No accepted-move, timing, memory or biological gate;
tiny independent models own the stronger boundary/context/backfill science.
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

import benchmark_larch3_merger_add as whole
import benchmark_larch3_merger_prepared as previous
import benchmark_larch3_merge_fragment as fragment
import benchmark_larch3_merge_clade as validator
import benchmark_larch3_spr_batch as native
from benchmark_larch3_merger_prepared import MIB, INPUT, OUTPUT_FIELDS, VALIDATION_FIELDS, required, quoted, run_with_input, parse_response, schema, handle, budget
from benchmark_larch3_merger_prepared import audit_invocation, identity, build_identity, source_identity, archived

SCHEMA="ogi-phylo-larch3-merger-fragment-measurement-v1"
CONFIGURATIONS=[dict(storage="chain",workers=1,arm=arm) for arm in ("fresh","retained")]
STAGE_FIELDS=previous.STATUS_FIELDS+tuple("source cancelled total_ns source_nodes source_edges stage_attempted stage_local_staged stage_retained stage_intent_index stage_intent_count stage_problem stage_problem_offset stage_total_ns".split())+tuple("stage_"+key for key in previous.WORK_FIELDS)
LEGACY_FIELDS=fragment.MERGE_FIELDS
INPUT_FIELDS=fragment.INPUT_FIELDS
MEASUREMENT_FIELDS=tuple("storage workers arm process_wall_seconds peak_rss_kib user_seconds system_seconds parent_sample_ns extract_ns spr_total_ns spr_search_ns spr_publication_ns spr_accepted spr_initial_score spr_final_score feedback_nodes feedback_edges feedback_mutations extracted_fragment_current_bytes merge_workflow_ns base_add_ns fragment_ingest_ns small_validation_ns local_nodes internal_edges context_ns context_attachments context_node_scans preflight_node_scans snapshot_ns output_validation_ns output_nodes output_edges output_mutations output_alleles joined_current_bytes merger_peak_bytes output_peak_bytes merge_allocations merge_tracked_copy_bytes merge_admission_max_bytes plan_reported plan_builds plan_hits plan_payload_bytes survivor_validation_ns survivor_sample_ns final_main_bytes".split())


def fixed_recipe():
    return dict(children=2,arms=["fresh","retained"],storage="chain",workers=1,resident_loads=1,parent_seed=1979,parent_id=12,parent_count=1,
        selection_rule="Use runtime root12 of canonical sample(seed1979,id12); verify frozen proper geometry and bounds, never hunt/redraw another clade",
        runtime_root=12,source_wire_edge_is_not_runtime_root=True,minimum_clade_leaves=4,maximum_clade_leaves=2048,maximum_clade_nodes=4096,
        extracted_nodes=697,extracted_edges=696,extracted_leaves=516,boundary_entries=31,parent_dropped_before_fragment_SPR=True,
        spr_seed=2718,spr_id=12,spr_trials=1,spr_queries=2,spr_attempts=1000,spr_outputs=1,complete_base_ingestions=1,local_fragment_stages=1,snapshot_count=1,
        workspace_effects={"fresh":25,"retained":31},stdout_lines={"fresh":51,"retained":61},validation_jobs=3,
        inventory_graph_counts={"fresh":[3,2,3,2,3,1,2,1,0],"retained":[3,2,3,2,2,2,0,1,1,2,1,0]},
        final_handles={"fresh":"2:2","retained":"0:2"},probe_handles={"fresh":"0:2","retained":"1:3"},feedback_handle="1:2",fragment_handle="2:1",
        main_bytes=512*MIB,parser_bytes=16*MIB,controller_bytes=32*MIB,score_bytes=32*MIB,working_bytes=128*MIB,merge_bytes=256*MIB,output_bytes=128*MIB,aggregate_bytes=2048*MIB,
        max_search_nodes=4096,max_search_leaves=2048,tile_sites=16,max_active_sites=1000000,max_node_site_work=1000000000,max_fitch_journal_entries=1000000,
        genome_access="stream-bulk",emission="journal",parent_admission_bytes=672*MIB,extraction_admission_bytes=800*MIB,spr_admission_bytes=928*MIB,
        fresh_merge_admission_bytes=1024*MIB,retained_begin_stage_bytes=896*MIB,retained_sourcefree_publish_bytes=896*MIB,
        validation_admission_bytes=[704*MIB]*3,probe_admission_bytes=800*MIB,retained_source_free_before_publish=True,prepared_builds=1,prepared_hits=0,
        pb_exports=0,state_exports=0,script_exports=0,warmups=0,preparation_children=0,retries=0,history_walks=0,runs_20B=0,timeout_seconds=300,address_space_bytes=256<<30,
        proof_scope="Actual proper compact anchored TREE extract→SPR/final Fitch. Own fixed UA (including legitimate empty boundary generally) is never zeroed or a context-parent filter. Rejected/unchanged moves are valid; tiny mixed-context TREE/DAG/whole oracles own independent changed science/history",
        cost_scope="Both BASE1/local fragment1/context attachment1/snapshot1/full output validation1. Retained source dies before publication and pays first prepared build with ZERO hits. Immediate context scans BASE prefix; retained preflight/commit scan POSTstage prefix, so scan equality is NOT required. Small own-UA TREE validation is NOT whole-DONOR/selection work. Count merger history ONCE at retirement or transient release plus ONE output. Payload is not whole owner/RSS; no speed/memory/biology gate")


def input_binding(path):
    common=whole.input_binding(path)
    return {key:value for key,value in common.items() if key!="active_sites"}|dict(source_active_sites=common["active_sites"],selected_runtime_root=12,clade=dict(nodes=697,edges=696,leaves=516,boundary_entries=31),
        clade_bounds=dict(min_leaves=4,max_leaves=2048,max_nodes=4096))


def cli_command(workload,config):
    command=whole.cli_command(workload,config)
    command[command.index("--max-search-nodes")+1]="4096";command[command.index("--max-search-leaves")+1]="2048"
    return command


def stdin_source(path,arm):
    if arm not in ("fresh","retained"):raise ValueError("unknown compact-fragment feedback arm")
    lines=["load(source,"+quoted(path)+");","sample_batch(parent,source,1979,12,1);","extract_many(frag,parent_0,12);","objects;",
        "drop(parent_0);","objects;","spr(feedback,2718,12,1,frag_0);","objects;","drop(frag_0);","validate(feedback_0);","objects;"]
    if arm=="fresh":lines += ["merge_fragment(joined,source,feedback_0);","objects;","drop(source);","drop(feedback_0);"]
    else:lines += ["merger_begin(grow,source);","objects;","merger_stage_fragment(grow,feedback_0);","objects;","drop(source);","drop(feedback_0);","objects;","merger_publish_prepared(joined,grow);","objects;","merger_retire(grow);"]
    return "\n".join(lines+["validate(joined);","objects;","sample_batch(probe,joined,1979,12,1);","objects;","drop(joined);","validate(probe_0);","objects;","drop(probe_0);","objects;","quit;"])+"\n"


def audit_spr(summary,job,trial,binding,fragment_current_bytes):
    schema(summary,native.SUMMARY_FIELDS);schema(job,("id","source","handle")+native.JOB_FIELDS,("source","handle"));schema(trial,("id","trial")+native.TRIAL_FIELDS)
    if job["source"]!="2:1" or job["handle"]!="1:2":raise ValueError("compact anchored SPR checked source/output identity differs")
    for key,value in dict(seed=2718,start=12,trials=1,count=1,published=1,reserved_bytes=928*MIB,cancelled=0,runtime_workers_requested=1,runtime_workers_prepared=1).items():required(summary,key,value)
    budget(summary,"controller",32*MIB,True)
    # sampling_batch.cpp check_retained_spr_jobs/check_working_fitch_jobs
    # count actual distinct source current + working/output LIMITs + controller
    # current, NOT the enclosing workspace's held MAIN/source LIMITs. In THIS
    # one-job lifecycle journal + executor owner + three runtime roots coexist
    # through both phases; nothing else allocates from controller, so its peak
    # is exactly the current at both admission checks.
    native_reservation=fragment_current_bytes+256*MIB+required(summary,"controller_peak_bytes")
    for phase in ("search","publication"):
        for key,value in dict(started=1,workers_requested=1,workers_used=1,submitted=1,succeeded=1,failed=0,cancelled=0).items():required(summary,phase+"_"+key,value)
        required(summary,phase+"_reserved_bytes",native_reservation)
    for key in ("aggregate_reserved_bytes","owned_live_bytes","owned_peak_upper_bound_bytes","allocations","tracked_copy_bytes","index_bytes"):required(summary,"runtime_"+key,0)
    for key in ("queue_bytes","stack_bytes","frame_bytes","scope_bytes","control_bytes","planned_bytes","reserved_bytes","metadata_bytes"):
        if not 0<required(summary,"runtime_"+key)<=required(summary,"controller_peak_bytes"):raise ValueError("SPR runtime root absent/outside controller")
    if sum(required(summary,key) for key in ("prepare_ns","runtime_prepare_ns","search_ns","publication_ns"))>required(summary,"total_ns"):raise ValueError("SPR disjoint phases exceed wrapper")
    j={key:int(value) for key,value in job.items() if key not in ("source","handle")};t={key:int(value) for key,value in trial.items()}
    n,e,l,s=(binding[key] for key in ("nodes","edges","leaves","active_sites"))
    for key,value in dict(id=12,initialized=1,status=2,search_status=2,publication_status=2,problem=0,problem_offset=0,initial_node_slots=n,initial_edge_slots=e,completed_trials=1,query_count=2,exhausted=0,working_planned_additional_node_slots=1,working_inventory_growths=0,working_inventory_copied_bytes=0,working_budget_failures=0,working_trial_started=1,working_local_checks=1).items():required(job,key,value)
    state=native.keyed(2718,12);required(job,"initial_rng_state",state);required(trial,"state_before",state)
    attempts=required(trial,"attempts")
    if not 1<=attempts<=1000 or required(trial,"invalid_proposals")+1!=attempts:raise ValueError("compact fragment valid-trial attempt budget differs")
    for _ in range(attempts):state,a=native.draw(state);state,b=native.draw(state)
    required(trial,"state_after",state);required(job,"final_rng_state",state)
    for key,value in dict(id=12,trial=0,src=a%n,dst=b%n,new_parent=n,incumbent_score=j["initial_score"],incumbent_ua_score=j["initial_ua_score"]).items():required(trial,key,value)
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
    if not 0<=j["initial_ua_score"]<=j["initial_score"] or not 0<=t["candidate_ua_score"]<=t["candidate_score"] or not final_score<=j["publication_source_score"] or not 0<=j["publication_source_ua_score"]<=j["publication_source_score"]:raise ValueError("actual endpoint/optimum score bounds differ")
    budget(job,"working",128*MIB,True);budget(job,"output",128*MIB,False)
    if j["prepare_ns"]>required(summary,"prepare_ns") or j["search_ns"]>required(summary,"search_ns") or j["publication_ns"]>required(summary,"publication_ns") or sum(t[key] for key in ("proposal_ns","query_ns","decision_ns"))>j["search_ns"] or sum(j[key] for key in ("compact_ns","assigned_ns","validation_ns"))>j["publication_ns"]:raise ValueError("compact anchored SPR nested timings exceed joined intervals")
    return dict(job=native.science_signature({key:value for key,value in job.items() if key not in ("source","handle")}),trial=native.science_signature(trial))


def audit_probe(summary,job,config,joined,binding,destination):
    schema(summary,("source",)+fragment.SUMMARY_FIELDS,("source",));schema(job,("id","handle")+fragment.JOB_FIELDS,("handle",))
    if summary["source"]!=joined["handle"] or job["handle"]!=destination:raise ValueError("source-free sample ABA differs")
    for key,value in dict(seed=1979,start=12,count=1,published=1,reserved_bytes=800*MIB,source_prepared=1,cancelled=0,workers_requested=1,workers_used=1,submitted=1,succeeded=1,failed=0,cancelled_jobs=0).items():required(summary,key,value)
    for key,value in dict(id=12,status=2,problem=0,problem_offset=0,validation_leaves=binding["leaves"]).items():required(job,key,value)
    n=required(job,"selected_nodes");e=required(job,"selected_edges")
    if not binding["leaves"]+2<=n<=int(joined["nodes"]) or e!=n-1 or not e<=required(job,"source_edges_examined")<=int(joined["edges"]) or required(job,"selected_mutations")>int(joined["mutations"]):raise ValueError("sample is outside actual joined tree/union bounds")
    for key,value in dict(selected_alleles=required(job,"selected_mutations"),clades=e,validation_nodes=n,validation_edges=e,validation_clades=e).items():required(job,key,value)
    if required(job,"rng_draws")<required(job,"choice_groups"):raise ValueError("sample omitted a required non-singleton draw")
    budget(summary,"controller",32*MIB,True);budget(job,"output",128*MIB,False)
    for keys,enclosing in ((("source_prepare_ns","batch_prepare_ns","batch_ns"),"total_ns"),):
        if sum(required(summary,key) for key in keys)>required(summary,enclosing):raise ValueError("sample disjoint timings exceed wrapper")
    if sum(required(job,key) for key in ("plan_ns","emit_ns","genome_ns","finalize_ns"))>required(job,"sampling_ns") or required(job,"sampling_ns")+required(job,"validation_ns")>required(summary,"batch_ns") or required(job,"semantics_ns")+required(job,"embedding_ns")>required(job,"validation_ns"):raise ValueError("sample nested native timings differ")
    return {key:job[key] for key in fragment.SCIENCE_FIELDS}


def audit_stdout(packet,config,binding):
    if config not in CONFIGURATIONS:raise ValueError("configuration outside frozen pair")
    if packet["returncode"] or packet["timed_out"]:raise RuntimeError("original compact-fragment-feedback CLI failed: "+packet["stderr"])
    if packet["stderr"]:raise ValueError("successful actual CLI emitted diagnostics")
    for key in ("process_wall_seconds","peak_rss_kib","user_seconds","system_seconds"):
        value=float(packet["native_measurements"].get(key,"nan"))
        if not math.isfinite(value) or value<0:raise ValueError("actual wait4 observation missing/nonfinite")
    rows=[parse_response(line) for line in packet["stdout"].splitlines()];at=0;retained=config["arm"]=="retained"
    def take(tag,name=None):
        nonlocal at
        if at==len(rows) or rows[at][:2]!=(tag,name):raise ValueError(f"unexpected/missing actual response {tag} {name}")
        row=rows[at][2];at+=1;return row
    loaded=take("loaded","source");schema(loaded,("handle","loads"),("handle",));required(loaded,"loads",1)
    if loaded["handle"]!="0:1":raise ValueError("MAIN source identity differs")
    parent_batch=take("sample_batch","parent");parent=take("sample_job","parent_0")
    parent_science=fragment.audit_sample(parent_batch,parent,config,binding,"0:1","1:1",672)
    extraction=take("extract_many","frag");extracted=take("extract_job","frag_0");fragment.audit_extraction(extraction,extracted,binding)
    if not 4<=required(extracted,"extraction_leaves")<=2048 or required(extracted,"extraction_nodes")>4096:raise ValueError("frozen clade is outside declared proper bounds")
    expected=dict(source=dict(handle="0:1",kind="loaded_dag",nodes=binding["nodes"],edges=binding["edges"],mutations=binding["mutations"]),
        parent_0=dict(handle="1:1",kind="sampled_tree",nodes=parent["selected_nodes"],edges=parent["selected_edges"],mutations=parent["selected_mutations"],private_owned_bytes=parent["output_current_bytes"],private_reserved_bytes=parent["output_limit_bytes"]))
    expected["frag_0"]=dict(handle="2:1",kind="anchored_fragment",nodes=extracted["extraction_nodes"],edges=extracted["extraction_edges"],mutations=extracted["output_mutations"],private_owned_bytes=extracted["output_current_bytes"],private_reserved_bytes=extracted["output_limit_bytes"])
    live=["source","parent_0","frag_0"];active=False;last_status=None;current=0;inventories=[];graphs=[];merger_rows=[]
    def inventory(released=False):
        nonlocal current
        row=take("objects");schema(row,previous.OBJECT_FIELDS);private_count=sum(name!="source" for name in live)
        for key,value in dict(graphs=len(live),has_run=0,loads=1,inspections=0,main_reserved_bytes=512*MIB,private_reserved_bytes=private_count*128*MIB,run_owned_bytes=0,run_reserved_bytes=0,reserved_bytes=(512+128*private_count+256*active)*MIB,aggregate_limit_bytes=2048*MIB).items():required(row,key,value)
        observed=[]
        for name in sorted(live,key=lambda name:handle(expected[name]["handle"])[0]):
            graph=take("object",name);target=expected[name];private=name!="source"
            schema(graph,("handle","kind","nodes","edges","mutations","load","budget")+(("private_owned_bytes","private_reserved_bytes") if private else ()),("handle","kind","budget"))
            if any(graph[key]!=target[key] for key in ("handle","kind")) or graph["budget"]!=("private" if private else "main"):raise ValueError("graph name/kind/ABA/ownership role differs")
            for key in ("nodes","edges","mutations"):required(graph,key,int(target[key]))
            required(graph,"load",int(not private))
            if private:
                for key in ("private_owned_bytes","private_reserved_bytes"):required(graph,key,int(target[key]))
                if not 0<required(graph,"private_owned_bytes")<=required(graph,"private_reserved_bytes",128*MIB):raise ValueError("independent graph exceeds output limit")
            if "observed" in target and target["observed"]!=graph:raise ValueError("published graph changed after another operation")
            target["observed"]=graph;observed.append(graph)
        owner=0
        if active:
            status=take("merger","grow");schema(status,previous.STATUS_FIELDS,("phase",))
            for key in previous.STATUS_FIELDS:
                if not key.startswith("workspace_") and status[key]!=last_status[key]:raise ValueError("inventory native history/state differs")
            owner=required(status,"merger_current_bytes");required(status,"workspace_owned_bytes",required(row,"owned_bytes"));required(status,"workspace_reserved_bytes",required(row,"reserved_bytes"));merger_rows.append(status)
        private=sum(int(graph.get("private_owned_bytes",0)) for graph in observed);required(row,"private_owned_bytes",private);required(row,"owned_bytes",required(row,"main_owned_bytes")+private+owner)
        if not 0<required(row,"main_owned_bytes")<=512*MIB or required(row,"owned_bytes")>required(row,"reserved_bytes"):raise ValueError("workspace exact owner sum exceeds LIMIT")
        if released and current!=int(row["owned_bytes"]):raise ValueError("release disagrees with inventory")
        current=int(row["owned_bytes"]);inventories.append(row);graphs.append(observed);return row,observed
    def drop(name):
        nonlocal current
        row=take("dropped",name);schema(row,("handle","retained_graphs","loads","workspace_owned_bytes","reserved_bytes"),("handle",))
        if name not in live or row["handle"]!=expected[name]["handle"]:raise ValueError("drop identity differs")
        live.remove(name)
        for key,value in dict(retained_graphs=len(live),loads=1,reserved_bytes=(512+128*sum(n!="source" for n in live)+256*active)*MIB).items():required(row,key,value)
        after=required(row,"workspace_owned_bytes")
        if not after<current or current-after<int(expected[name].get("private_owned_bytes",0)):raise ValueError("drop releases no actual graph owner")
        current=after
    def owner(row,fields,n,e,reserved,intents=0,matched=0,dirty=0,phase="ready"):
        nonlocal current,last_status
        schema(row,fields,[key for key in ("phase","source","builder","result") if key in fields])
        previous.audit_status(row,dict(nodes=n,edges=e),intents,matched,0 if dirty else n,dirty,phase);required(row,"workspace_reserved_bytes",reserved*MIB)
        if last_status:
            for key in ("merger_peak_bytes","merger_allocations","merger_tracked_copy_bytes"):
                if required(row,key)<required(last_status,key):raise ValueError("cumulative retained history decreased")
        last_status=row;current=required(row,"workspace_owned_bytes")
    def install(name,row,destination,kind):
        expected[name]=dict(handle=destination,kind=kind,nodes=row["output_nodes"],edges=row["output_edges"],mutations=row["output_mutations"],private_owned_bytes=row["output_current_bytes"],private_reserved_bytes=row["output_limit_bytes"]);live.append(name)
    inventory();drop("parent_0");inventory(True)
    spr=take("spr","feedback");feedback=take("spr_job","feedback_0");trial=take("spr_trial","feedback_0")
    sites=required(feedback,"initial_active_sites")
    if not 0<sites<=binding["reference_bytes"]:raise ValueError("actual fragment active-site geometry is outside reference bounds")
    local_binding=dict(nodes=697,edges=696,leaves=516,active_sites=sites)
    spr_science=audit_spr(spr,feedback,trial,local_binding,required(extracted,"output_current_bytes"))
    install("feedback_0",dict(output_nodes=feedback["assigned_nodes"],output_edges=feedback["assigned_edges"],output_mutations=feedback["assigned_mutations"],output_current_bytes=feedback["output_current_bytes"],output_limit_bytes=feedback["output_limit_bytes"]),"1:2","anchored_fragment")
    inventory();drop("frag_0")
    def validate(name):return validator.validation(take,config,(name,),graphs[-1],expected,704)
    validations=[validate("feedback_0")];inventory(True);begin=added=retire=None;inputs=[]
    if retained:
        begin=take("merger_begin","grow");active=True;owner(begin,previous.BEGIN_FIELDS,binding["nodes"],binding["edges"],896)
        if begin["source"]!="0:1":raise ValueError("retained BASE differs")
        for key,value in dict(initialized=1,base_attempted=1,base_added=1,cancelled=0).items():required(begin,key,value)
        if required(begin,"initialize_ns")+required(begin,"add_ns")>required(begin,"total_ns"):raise ValueError("begin nested timing differs")
        inventory();added=take("merger_stage_fragment","grow");n=required(added,"nodes");stage_e=required(added,"edges")
        owner(added,STAGE_FIELDS,n,stage_e,896,1,0,1,"staged")
        if not binding["nodes"]<=n<=binding["nodes"]+int(feedback["assigned_nodes"])-1 or not binding["edges"]<=stage_e<=binding["edges"]+int(feedback["assigned_edges"])-1 or added["source"]!="1:2":raise ValueError("local fragment shape/source outside compact union bounds")
        for key,value in dict(cancelled=0,source_nodes=int(feedback["assigned_nodes"]),source_edges=int(feedback["assigned_edges"]),stage_attempted=1,stage_local_staged=1,stage_retained=1,stage_intent_index=0,stage_intent_count=1,stage_problem=0,stage_problem_offset=0).items():required(added,key,value)
        previous.audit_work(added,"stage_",dict(local_nodes=int(feedback["assigned_nodes"])-1,internal_edges=int(feedback["assigned_edges"])-1,statistics_leaf_sets=required(added,"stage_statistics_leaf_sets"),
            projection_edges=int(feedback["assigned_edges"]),projection_mutations=int(feedback["assigned_mutations"]),projection_alleles=int(feedback["assigned_alleles"]),projection_shared_updates=int(feedback["assigned_mutations"])),required(added,"stage_total_ns"))
        if required(added,"stage_total_ns")>required(added,"total_ns"):raise ValueError("small fixed-UA validation/local staging exceed resident wrapper")
        inventory();drop("source");drop("feedback_0");inventory(True)
        final=take("merger_publish_prepared","joined");e=required(final,"edges")
        if not stage_e<=e<=stage_e+1:raise ValueError("one compact-root attachment grows canonical edges by at most one")
        owner(final,previous.PREPARED_FIELDS,n,e,896,1,1)
        if final["builder"]!="grow" or final["result"]!="0:2":raise ValueError("source-free publication builder/ABA differs")
        for key,value in dict(reconcile_attempted=1,waiting=0,ready=1,reconcile_intent_count=1,waiting_intents=0,first_waiting=native.MASK,reconcile_prefix_nodes=n,
                preflight_root_visits=1,preflight_node_scans=n-1,preflight_matches=1,processed_intents=1,reconcile_problem=0,reconcile_problem_offset=0).items():required(final,key,value)
        if not required(final,"preflight_partition_probes") or not required(final,"reconcile_context_partition_probes"):raise ValueError("actual proper-clade discovery probes omitted")
        previous.audit_work(final,"reconcile_",dict(context_attachments=1,context_node_scans=n-1,context_partition_probes=required(final,"reconcile_context_partition_probes")),required(final,"reconcile_total_ns")-required(final,"preflight_ns"))
        for key,value in dict(plan_attempted=1,plan_hit=0,plan_built=1,plan_invalidated=0,plan_valid=1,plan_source_nodes=n,plan_source_edges=e,plan_active_edges=required(final,"output_edges"),plan_mutations=required(final,"output_mutations"),
                plan_clade_assignments=required(final,"output_edges"),plan_sort_calls=1,plan_mutation_count_edges=required(final,"output_edges"),plan_mutation_write_edges=required(final,"output_edges"),plan_transfer_calls=1,plan_transfer_roots=n,plan_problem=0,plan_problem_offset=0).items():required(final,key,value)
        if not 8*n+32*e<=required(final,"plan_bytes")<required(final,"merger_current_bytes"):raise ValueError("plan capacity is not actual private payload")
        if sum(required(final,"plan_"+k+"_ns") for k in ("key","order","clade","edge_sort","mutation_count"))>required(final,"plan_prepare_ns") or required(final,"plan_prepare_ns")+sum(required(final,"plan_"+k+"_ns") for k in ("emit","mutation_write","transfer","finalize"))>required(final,"plan_total_ns") or required(final,"plan_total_ns")>required(final,"snapshot_ns") or required(final,"plan_transfer_plan_ns")>required(final,"plan_transfer_ns") or required(final,"plan_seed_check_ns")>required(final,"plan_finalize_ns"):raise ValueError("current prepared snapshot phase containment differs")
        if required(final,"output_nodes")!=n or required(final,"output_edges")>e:raise ValueError("snapshot is outside canonical/UA suppression bounds")
    else:
        final=take("merge_fragment","joined");schema(final,LEGACY_FIELDS,("handle",));inputs=[take("merge_fragment_input","joined") for _ in range(2)]
        if final["handle"]!="2:2":raise ValueError("immediate fragment merge ABA differs")
        exact=dict(count=2,added=2,reserved_bytes=1024*MIB,workers_requested=1,workers_used=1,graphs_added=1,source_nodes=binding["nodes"],source_edges=binding["edges"],
            add_calls=1,add_successes=1,add_failures=0,projection_edges=binding["edges"],projection_mutations=binding["mutations"],projection_alleles=binding["source_alleles"],projection_shared_updates=binding["mutations"],
            alternative_scanned_edges=binding["edges"],alternative_checks=0,fragment_calls=1,fragment_successes=1,fragment_failures=0,
            fragment_local_nodes=int(feedback["assigned_nodes"])-1,fragment_internal_edges=int(feedback["assigned_edges"])-1,fragment_context_attachments=1,fragment_context_node_scans=binding["nodes"]-1,
            fragment_projection_edges=int(feedback["assigned_edges"]),fragment_projection_mutations=int(feedback["assigned_mutations"]),fragment_projection_alleles=int(feedback["assigned_alleles"]),fragment_projection_shared_updates=int(feedback["assigned_mutations"]),
            fragment_projection_copied_materializations=0,fragment_projection_copied_builds=0,snapshot_calls=1,snapshot_failures=0,anchored_calls=0,anchored_successes=0,anchored_outside_node_scans=0,anchored_outside_edge_scans=0)
        for key,value in exact.items():required(final,key,value)
        if not required(final,"fragment_context_partition_probes") or required(final,"duplicate_nodes")>int(feedback["assigned_nodes"])-1 or required(final,"duplicate_edges")>int(feedback["assigned_edges"]):raise ValueError("local fragment duplicate/discovery work outside source bounds")
        for index,(row,source) in enumerate(zip(inputs,("0:1","1:2"))):
            schema(row,INPUT_FIELDS,("source",))
            if row["source"]!=source:raise ValueError("BASE/anchored-fragment input order differs")
            for key,value in dict(index=index,attempted=1,added=1,problem=0,problem_offset=0).items():required(row,key,value)
        budget(final,"merger",256*MIB,True)
        if required(final,"add_attempt_ns")>required(inputs[0],"add_ns") or required(final,"fragment_attempt_ns")>required(inputs[1],"add_ns") or sum(required(final,"fragment_"+phase+"_ns") for phase in ("setup","validation","local","context","statistics"))>required(final,"fragment_attempt_ns") or sum(required(row,"add_ns") for row in inputs)+sum(required(final,key) for key in ("initialize_ns","snapshot_ns","validation_ns"))>required(final,"total_ns"):raise ValueError("immediate fragment/BASE/snapshot timing containment differs")
    for key,value in dict(published=1,snapshot_attempted=1,snapshot_complete=1,validated=1,cancelled=0,validated_nodes=required(final,"output_nodes"),validated_edges=required(final,"output_edges")).items():required(final,key,value)
    if retained and sum(required(final,key) for key in ("reconcile_total_ns","snapshot_ns","validation_ns"))>required(final,"total_ns"):raise ValueError("current reconcile/snapshot/validation exceed publication")
    budget(final,"output",128*MIB,False)
    if not binding["nodes"]<=required(final,"output_nodes")<=binding["nodes"]+int(feedback["assigned_nodes"])-1 or not required(final,"output_nodes")-1<=required(final,"output_edges")<=binding["edges"]+int(feedback["assigned_edges"]) or required(final,"output_mutations")>binding["mutations"]+int(feedback["assigned_mutations"])+binding["reference_bytes"]:raise ValueError("compact fragment union output outside complete/local input bounds")
    required(final,"output_alleles",required(final,"output_mutations"));install("joined",final,"0:2" if retained else "2:2","merged_result");inventory()
    if retained:
        retire=take("merger_retire","grow");owner(retire,previous.RETIRE_FIELDS,n,e,896,1,1);budget(retire,"released",256*MIB,True)
        for key in ("peak_bytes","scratch_peak_bytes","allocations","tracked_copy_bytes"):required(retire,"released_"+key,required(retire,"merger_"+key))
        active=False
    else:drop("source");drop("feedback_0")
    validations.append(validate("joined"));inventory()
    probe_batch=take("sample_batch","probe");probe=take("sample_job","probe_0");probe_science=audit_probe(probe_batch,probe,config,expected["joined"],binding,"1:3" if retained else "0:2")
    install("probe_0",dict(output_nodes=probe["selected_nodes"],output_edges=probe["selected_edges"],output_mutations=probe["selected_mutations"],output_current_bytes=probe["output_current_bytes"],output_limit_bytes=probe["output_limit_bytes"]),"1:3" if retained else "0:2","sampled_tree")
    inventory();drop("joined");validations.append(validate("probe_0"));inventory(True);drop("probe_0");inventory(True)
    recipe=fixed_recipe()
    if at!=len(rows) or len(rows)!=recipe["stdout_lines"][config["arm"]] or [int(row["graphs"]) for row in inventories]!=recipe["inventory_graph_counts"][config["arm"]] or len(merger_rows)!=(4 if retained else 0):raise ValueError("frozen actual effects/response/ownership lifecycle differs")
    validation_work=[[{key:job[key] for key in VALIDATION_FIELDS} for job in item[1]] for item in validations]
    bridge=required(final,"total_ns")+(sum(required(row,"total_ns") for row in (begin,added,retire)) if retained else 0)
    if (bridge+required(parent_batch,"total_ns")+required(extraction,"total_ns")+required(spr,"total_ns")+required(probe_batch,"total_ns")+sum(required(item[0],"total_ns") for item in validations))/1e9>float(packet["native_measurements"]["process_wall_seconds"]):raise ValueError("disjoint complete workflow exceeds whole CLI wall")
    return dict(extraction=extraction,extracted=extracted,local_binding=local_binding,parent_batch=parent_batch,parent=parent,parent_science=parent_science,spr=spr,feedback=feedback,trial=trial,spr_science=spr_science,begin=begin,added=added,final=final,inputs=inputs,retire=retire,merger_rows=merger_rows,inventories=inventories,graphs=graphs,validations=validations,validation_work=validation_work,probe_batch=probe_batch,probe=probe,probe_science=probe_science)


def comparison(proof):
    return {key:proof[key] for key in ("parent_science","spr_science","validation_work","probe_science","local_binding")}|dict(
        extraction_science={key:proof["extracted"][key] for key in ("source_node","source_parent","source_edge","subtree_nodes","subtree_leaves","boundary_entries","extraction_nodes","extraction_edges","extraction_leaves","output_mutations","output_alleles")},
        final_geometry={key:proof["final"][key] for key in OUTPUT_FIELDS})


def measurement_row(config,packet,proof):
    retained=config["arm"]=="retained";final=proof["final"];owner=proof["retire"] if retained else final;prefix="released" if retained else "merger"
    stage=proof["added"] if retained else final;work="stage_" if retained else "fragment_";context="reconcile_" if retained else "fragment_"
    return config|packet["native_measurements"]|dict(parent_sample_ns=proof["parent_batch"]["total_ns"],extract_ns=proof["extraction"]["total_ns"],
        spr_total_ns=proof["spr"]["total_ns"],spr_search_ns=proof["spr"]["search_ns"],spr_publication_ns=proof["spr"]["publication_ns"],spr_accepted=proof["feedback"]["accepted"],spr_initial_score=proof["feedback"]["initial_score"],spr_final_score=proof["feedback"]["final_score"],
        feedback_nodes=proof["feedback"]["assigned_nodes"],feedback_edges=proof["feedback"]["assigned_edges"],feedback_mutations=proof["feedback"]["assigned_mutations"],extracted_fragment_current_bytes=proof["extracted"]["output_current_bytes"],
        merge_workflow_ns=required(final,"total_ns")+(sum(required(row,"total_ns") for row in (proof["begin"],proof["added"],proof["retire"])) if retained else 0),base_add_ns=proof["begin"]["add_ns"] if retained else proof["inputs"][0]["add_ns"],
        fragment_ingest_ns=stage["total_ns"] if retained else proof["inputs"][1]["add_ns"],small_validation_ns=stage[work+"validation_ns"],local_nodes=stage[work+"local_nodes"],internal_edges=stage[work+"internal_edges"],
        context_ns=final[context+"context_ns"],context_attachments=final[context+"context_attachments"],context_node_scans=final[context+"context_node_scans"],preflight_node_scans=final["preflight_node_scans"] if retained else 0,
        snapshot_ns=final["snapshot_ns"],output_validation_ns=final["validation_ns"],**{key:final[key] for key in OUTPUT_FIELDS},joined_current_bytes=final["output_current_bytes"],merger_peak_bytes=owner["merger_peak_bytes"],output_peak_bytes=final["output_peak_bytes"],
        merge_allocations=required(owner,prefix+"_allocations")+required(final,"output_allocations"),merge_tracked_copy_bytes=required(owner,prefix+"_tracked_copy_bytes")+required(final,"output_tracked_copy_bytes"),
        merge_admission_max_bytes=1024*MIB if not retained else max(required(row,"workspace_reserved_bytes") for row in (proof["begin"],proof["added"],final)),plan_reported=int(retained),plan_builds=final["plan_built"] if retained else "",plan_hits=final["plan_hit"] if retained else "",plan_payload_bytes=final["plan_bytes"] if retained else "",
        survivor_validation_ns=proof["validations"][1][0]["total_ns"],survivor_sample_ns=proof["probe_batch"]["total_ns"],final_main_bytes=proof["inventories"][-1]["main_owned_bytes"])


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
        binding=input_binding(args.input);recipe=fixed_recipe();scripts={arm:stdin_source(binding["source"]["path"],arm) for arm in recipe["arms"]};output.parent.mkdir(parents=True,exist_ok=True)
        manifest=dict(schema=SCHEMA,status="prepared",started_utc=datetime.now(timezone.utc).isoformat(),recipe=recipe,configurations=CONFIGURATIONS,executables=executables,sources=sources,input_binding=binding,observations=[],raw_records=0,platform=platform.platform(),cpu_affinity=sorted(os.sched_getaffinity(0)),
            proof_policy=recipe["proof_scope"],measurement_policy=recipe["cost_scope"]+" Whole CLI wall/RSS are distinct from nested native/current-call times. Owner peaks are not simultaneous RSS. Private builder history counted once at retire plus one independent output. No timing/quality/statistical gate",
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
            if common is not None and science!=common:raise ValueError("compact-fragment-feedback copied producer/union/survivor science differs")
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
        print(f"Campaign68 failed: {failure}",file=sys.stderr);return 1


if __name__=="__main__":raise SystemExit(main())

