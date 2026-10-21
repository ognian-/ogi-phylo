#!/usr/bin/env python3
"""One frozen P1/P4 complete radius-best descent observation on a literal DAG.

The complete small trajectory has independent epoch oracles, not a truncated
large scan. Three final assigned owners must survive their source drop.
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
import struct
import sys
import traceback

import benchmark_larch3_spr_min as prior
import benchmark_larch3_spr_min_best as previous
import benchmark_larch3_merger_prepared as owners
from benchmark_larch3_merger_prepared import MIB, OUTPUT_FIELDS, VALIDATION_FIELDS, required, quoted, run_with_input, parse_response, schema, handle, budget
from benchmark_larch3_merger_prepared import audit_invocation, identity, build_identity, source_identity, archived

SCHEMA="ogi-phylo-larch3-minimum-radius-descent-measurement-v1"
CONFIGURATIONS=[dict(storage="chain",workers=workers) for workers in (1,4)]
STATES=((0,0),(0,0),(0,0),(0,0),(0,0),(1,1),(0,0),(0,0),(0,1),(1,1),(2,2))
NAMES={2:b"a",5:b"b",7:b"c",8:b"d",9:b"e"}
EDGES=((0,1,0),(1,2,0),(1,3,1),(3,4,0),(3,5,1),(4,6,0),(4,7,1),(6,8,0),(6,9,1),(4,10,0),(10,8,0),(10,9,1))


def fixture_bytes():
    # A host-only literal wire encoder, independent of the loader/optimizer.
    def varint(value):
        data=bytearray()
        while value>=128:data.append((value&127)|128);value>>=7
        return bytes(data+bytes([value]))
    def integer(field,value):return varint(field<<3)+varint(value)
    def message(field,value):return varint(field<<3|2)+varint(len(value))+value
    result=message(4,b"AA")
    for i,(parent,child,clade) in enumerate(EDGES):
        edge=integer(1,1000+i)+integer(2,parent)+integer(3,clade)+integer(4,child)
        for position,(before,after) in enumerate(zip(STATES[parent],STATES[child]),1):
            if before!=after:edge+=message(5,integer(1,position)+integer(2,before)+message(3,varint(after)))
        result+=message(1,edge+varint(6<<3|5)+struct.pack("<f",1.0))
    for i in range(len(STATES)):result+=message(2,integer(1,i)+(message(2,NAMES[i]) if i in NAMES else b""))
    return result


def input_binding(path):
    path=archived(path);data=path.read_bytes()
    if data!=fixture_bytes():raise ValueError("literal complete descent DAG bytes differ")
    return dict(source=identity(path),nodes=11,edges=12,leaves=5,mutations=11,source_alleles=11,reference="AA",reference_bytes=2,ua_state=[0,0],states=[list(state) for state in STATES],names={str(k):v.decode("ascii") for k,v in NAMES.items()},edges_literal=[list(edge)+[1.0] for edge in EDGES],
        selected_nodes=10,selected_edges=9,selected_mutations=5,alternative_costs=[5,8],radius=2,pair_cap=20,max_epochs=3,
        epoch_scores=[4,3,2,2],epoch_winners=[[5,6],[5,9],None],epoch_node_slots=[10,23,36,48],epoch_edge_slots=[9,61,113,161],final_nodes=10,final_edges=9,final_mutations=2,final_ua_score=0,
        proof_scope="Literal two-active-site AA reference, genuine alternative GG node sharing d/e. Unique stored-record minimum5 versus8 is NOT initial Fitch4. Native independent full epoch journals own ordered traversal and later-failure proof; CLI exposes aggregates plus LAST only. Finite witnesses three complete epochs4→3→2→terminal with known score,39 queries/36rollback/2commit, final assigned2 versus compact5, not full raw epoch/candidate journals.")


def cli_command(workload,config):
    return prior.cli_command(workload,config)


def stdin_source(path):
    return "\n".join(["load(source,"+quoted(path)+");","objects;","spr_min_descent_many(best,source,1979,12,3,2,20,3);","objects;","drop(source);","validate(best_0,best_1,best_2);","objects;","drop(best_0);","drop(best_1);","drop(best_2);","objects;","quit;"])+"\n"

SUMMARY_FIELDS=previous.SUMMARY_FIELDS[:4]+("max_epochs",)+previous.SUMMARY_FIELDS[4:]
VIEW_FIELDS=previous.VIEW_FIELDS
AGGREGATE_FIELDS=tuple("descent_attempted converged epoch_limit_reached cancelled score_known attempted_epochs completed_epochs committed_epochs initial_score initial_ua_score final_score final_ua_score pairs invalid_pairs scored_pairs improving ties worse query_count initial_nodes initial_edges initial_node_slots initial_edge_slots live_nodes live_edges node_slots edge_slots baseline_ns scan_ns replay_ns topology_validation_ns query_ns descent_total_ns descent_allocations descent_tracked_copy_bytes".split())
LAST_FIELDS=tuple("last_attempted last_baseline_scored last_complete last_incomplete last_selected last_committed last_cancelled last_baseline_score last_baseline_ua_score last_score last_ua_score last_best_score last_best_ua_score last_best_index last_src last_dst last_lca last_pairs last_invalid_pairs last_scored_pairs last_improving last_ties last_worse last_query_count last_initial_nodes last_initial_edges last_initial_node_slots last_initial_edge_slots last_live_nodes last_live_edges last_node_slots last_edge_slots last_baseline_ns last_scan_ns last_replay_ns last_topology_validation_ns last_query_ns last_total_ns last_allocations last_tracked_copy_bytes last_winner_old_parent last_winner_old_destination_parent last_winner_new_parent last_winner_bridge_child last_winner_removed_count last_winner_new_count last_winner_suppressed last_winner_removed_edge0 last_winner_removed_edge1 last_winner_removed_edge2 last_winner_removed_edge3 last_winner_new_edge0 last_winner_new_edge1 last_winner_new_edge2 last_winner_new_edge3".split())
JOB_FIELDS=previous.JOB_FIELDS[:9]+AGGREGATE_FIELDS+LAST_FIELDS+previous.JOB_FIELDS[previous.JOB_FIELDS.index("working_attempted"):]
MEASUREMENT_FIELDS=tuple(key for key in previous.MEASUREMENT_FIELDS if key!="committed")+("attempted_epochs","completed_epochs","committed_epochs","converged","score_known","initial_score_sum")


def fixed_recipe():
    return dict(children=2,storage="chain",workers=[1,4],count=3,logical_ids=[12,13,14],sample_seed=1979,radius=2,pair_cap=20,max_epochs=3,
        commands_per_child=12,responses_per_child=28,validation_jobs_per_child=3,inventory_graph_counts=[1,4,3,0],source_handle="0:1",output_handles=["1:1","2:1","3:1"],
        attempted_epochs_per_job=3,completed_epochs_per_job=3,committed_epochs_per_job=2,converged=True,epoch_limit_reached=False,score_known=True,epoch_scores=[4,3,2,2],epoch_winners=[[5,6],[5,9],None],
        pairs_per_job=60,invalid_pairs_per_job=24,scored_pairs_per_job=36,queries_per_job=39,candidate_rollbacks_per_job=36,winner_commits_per_job=2,
        original_node_slots=10,original_edge_slots=9,final_node_slots=48,final_edge_slots=161,planned_additional_node_slots=63,
        source_nodes=11,source_edges=12,source_mutations=11,selected_nodes=10,selected_edges=9,selected_mutations=5,compact_mutations=5,final_mutations=2,final_ua_score=0,
        main_bytes=512*MIB,parser_bytes=16*MIB,controller_bytes=32*MIB,working_bytes=128*MIB,output_bytes=128*MIB,score_bytes=128*MIB,aggregate_bytes=2048*MIB,workspace_admission_bytes=1312*MIB,
        tile_sites=16,max_search_nodes=32768,max_search_leaves=16384,max_active_sites=1000000,max_node_site_work=1000000000,max_fitch_journal_entries=1000000,
        sampling_pool_workers=[1,4],effective_search_publication_workers=[1,3],standalone_validation_workers=[1,3],
        pb_exports=0,state_exports=0,script_exports=0,warmups=0,preparation_children=0,retries=0,history_walks=0,runs_20B=0,timeout_seconds=300,address_space_bytes=256<<30,
        proof_scope="Complete literal alternative DAG, not truncated large neighborhoods. Native independent per-epoch journals own full trajectory order and later-failure semantics. CLI copies aggregate+LAST ONLY:3epochs/2commits/converged endpoint4→3→2,60pairs/36scores/39queries/36rollbacks, final10N9E2M/UA0 versus compact5. Aggregate data do NOT expose every prior epoch or independently prove every assigned genome",
        cost_scope="SMALL functional P1/P4 observation, NOT a scaling/throughput rank. One min plan/selection/working owner/executor/final assignment per trajectory; candidate journal reused, epoch reports retained once in controller. Sampling pool4 has3jobs; search/publication/validators clamp3. Native source CURRENT is whole MAIN including wrappers, not input payload. Admission uses observed CURRENT plus private LIMITs, never sizeof guesses/PEAK shortcuts. Whole owner histories counted ONCE, not cumulative epoch/query deltas. No timing/biological/allocator win gate")


def audit_stdout(packet,config,binding):
    if config not in CONFIGURATIONS:raise ValueError("configuration outside frozen P1/P4 pair")
    if packet["returncode"] or packet["timed_out"]:raise RuntimeError("original radius-descent CLI failed: "+packet["stderr"])
    if packet["stderr"]:raise ValueError("successful radius-best CLI emitted diagnostics")
    for key in ("process_wall_seconds","peak_rss_kib","user_seconds","system_seconds"):
        value=float(packet["native_measurements"].get(key,"nan"))
        if not math.isfinite(value) or value<0:raise ValueError("actual wait4 observation missing/nonfinite")
    rows=[parse_response(line) for line in packet["stdout"].splitlines()];at=0;live={};inventories=[];graphs=[];current=0;initial_main=0
    def take(tag,name=None):
        nonlocal at
        if at==len(rows) or rows[at][:2]!=(tag,name):raise ValueError(f"unexpected/missing actual response {tag} {name}")
        row=rows[at][2];at+=1;return row
    def inventory(released=False):
        nonlocal current,initial_main
        row=take("objects");schema(row,owners.OBJECT_FIELDS);private_count=sum(name!="source" for name in live)
        for key,value in dict(graphs=len(live),has_run=0,loads=1,inspections=0,main_reserved_bytes=512*MIB,private_reserved_bytes=private_count*128*MIB,run_owned_bytes=0,run_reserved_bytes=0,reserved_bytes=(512+private_count*128)*MIB,aggregate_limit_bytes=2048*MIB).items():required(row,key,value)
        observed=[]
        for name in sorted(live,key=lambda name:handle(live[name]["handle"])[0]):
            target=live[name];private=name!="source";graph=take("object",name)
            schema(graph,("handle","kind","nodes","edges","mutations","load","budget")+(("private_owned_bytes","private_reserved_bytes") if private else ()),("handle","kind","budget"))
            if graph["handle"]!=target["handle"] or graph["kind"]!=target["kind"] or graph["budget"]!=("private" if private else "main"):raise ValueError("graph identity/kind/budget differs")
            for key in ("nodes","edges","mutations"):required(graph,key,int(target[key]))
            required(graph,"load",int(not private))
            if private:
                for key in ("private_owned_bytes","private_reserved_bytes"):required(graph,key,int(target[key]))
            if "observed" in target and target["observed"]!=graph:raise ValueError("independently published graph changed")
            target["observed"]=graph;observed.append(graph)
        private=sum(int(graph.get("private_owned_bytes",0)) for graph in observed);required(row,"private_owned_bytes",private);required(row,"owned_bytes",required(row,"main_owned_bytes")+private)
        if not 0<required(row,"main_owned_bytes")<=512*MIB or required(row,"owned_bytes")>required(row,"reserved_bytes") or (released and current!=int(row["owned_bytes"])):raise ValueError("MAIN/private owner/release sum differs")
        if not inventories:initial_main=required(row,"main_owned_bytes")
        current=int(row["owned_bytes"]);inventories.append(row);graphs.append(observed)
    def drop(name):
        nonlocal current
        row=take("dropped",name);schema(row,("handle","retained_graphs","loads","workspace_owned_bytes","reserved_bytes"),("handle",))
        if name not in live or row["handle"]!=live[name]["handle"]:raise ValueError("drop checked identity differs")
        previous=live.pop(name)
        for key,value in dict(retained_graphs=len(live),loads=1,reserved_bytes=(512+128*sum(n!="source" for n in live))*MIB).items():required(row,key,value)
        after=required(row,"workspace_owned_bytes")
        if not after<current or current-after<int(previous.get("private_owned_bytes",0)):raise ValueError("drop released no graph owner")
        current=after
    loaded=take("loaded","source");schema(loaded,("handle","loads"),("handle",));required(loaded,"loads",1)
    if loaded["handle"]!="0:1":raise ValueError("literal source initial handle differs")
    live["source"]=dict(handle="0:1",kind="loaded_dag",nodes=11,edges=12,mutations=11);inventory()
    summary=take("spr_min_descent_many","best");schema(summary,SUMMARY_FIELDS)
    for key,value in dict(start=12,count=3,radius=2,pair_cap=20,max_epochs=3,published=3,reserved_bytes=1312*MIB,cancelled=0,runtime_workers_requested=config["workers"],runtime_workers_prepared=config["workers"],source_slot=0,source_generation=1,sample_seed=1979,sampling_workers_requested=config["workers"],sampling_workers_used=config["workers"],sampling_submitted=3,sampling_succeeded=3,sampling_failed=0,sampling_cancelled=0,
            minimum_attempted=1,minimum_prepared=1,minimum_cancelled=0,minimum_source_nodes=11,minimum_source_edges=12,minimum_mutations=5,minimum_dp_nodes=11,minimum_dp_edges=12,minimum_dp_clades=11,minimum_payload_bytes=88,minimum_problem=0,minimum_problem_offset=0,native_source_current_bytes=initial_main).items():required(summary,key,value)
    budget(summary,"controller",32*MIB,True)
    if not 88<=required(summary,"minimum_budget_current_bytes")<=required(summary,"minimum_budget_peak_bytes")<=required(summary,"controller_peak_bytes"):raise ValueError("DP payload/whole preparation controller bounds differ")
    for key in ("aggregate_reserved_bytes","owned_live_bytes","owned_peak_upper_bound_bytes","allocations","tracked_copy_bytes","index_bytes"):required(summary,"runtime_"+key,0)
    for key in ("queue_bytes","stack_bytes","frame_bytes","scope_bytes","control_bytes","planned_bytes","reserved_bytes","metadata_bytes"):
        if not 0<required(summary,"runtime_"+key)<=required(summary,"controller_peak_bytes"):raise ValueError("runtime backing absent/outside controller")
    for phase in ("search","publication"):
        for key,value in dict(started=1,workers_requested=config["workers"],workers_used=min(3,config["workers"]),submitted=3,succeeded=3,failed=0,cancelled=0).items():required(summary,phase+"_"+key,value)
        required(summary,phase+"_reserved_bytes",required(summary,phase+"_source_current_bytes")+required(summary,phase+"_controller_current_bytes")+3*256*MIB)
    required(summary,"sampling_reserved_bytes",required(summary,"native_source_current_bytes")+required(summary,"native_controller_current_bytes")+3*128*MIB)
    if not initial_main<=required(summary,"search_source_current_bytes")<=required(summary,"publication_source_current_bytes")<=512*MIB:raise ValueError("whole MAIN phase CURRENT is not monotonic/live")
    if not 0<required(summary,"search_controller_current_bytes")==required(summary,"publication_controller_current_bytes")<required(summary,"native_controller_current_bytes")<=required(summary,"controller_peak_bytes"):raise ValueError("DP did not retire while journal/runtime remained")
    views=[]
    for i in range(3):
        view=take("spr_min_descent_view","best_"+str(i));schema(view,VIEW_FIELDS,("source",))
        if view["source"]!="0:1":raise ValueError("view source identity differs")
        for key,value in dict(id=12+i,status=2,problem=0,problem_offset=0,selected_nodes=10,selected_edges=9,selected_mutations=5,selected_alleles=5,clades=9,choice_groups=0,rng_draws=0,source_edges_examined=10,workspace_bytes=352,payload_copied_bytes=0,emit_ns=0,genome_ns=0,finalize_ns=0,validation_nodes=10,validation_edges=9,validation_clades=9,validation_leaves=5).items():required(view,key,value)
        if not 352<=required(view,"retained_bytes")<=128*MIB or required(view,"plan_ns")>required(view,"sampling_ns") or required(view,"sampling_ns")+required(view,"validation_ns")>required(summary,"sampling_batch_ns") or required(view,"semantics_ns")+required(view,"embedding_ns")>required(view,"validation_ns"):raise ValueError("view charged CURRENT/logical workspace/timing differs")
        views.append(view)
    required(summary,"sampling_owned_live_bytes",required(summary,"native_source_current_bytes")+required(summary,"native_controller_current_bytes")+sum(required(view,"retained_bytes") for view in views))
    jobs=[]
    for i in range(3):
        name="best_"+str(i);job=take("spr_min_descent_job",name);schema(job,JOB_FIELDS,("source","handle"))
        if job["source"]!="0:1" or job["handle"]!=str(i+1)+":1":raise ValueError("radius source/final output identity differs")
        for key,value in dict(id=12+i,initialized=1,status=2,search_status=2,publication_status=2,problem=0,problem_offset=0,descent_attempted=1,converged=1,epoch_limit_reached=0,cancelled=0,score_known=1,attempted_epochs=3,completed_epochs=3,committed_epochs=2,initial_score=4,initial_ua_score=0,final_score=2,final_ua_score=0,
                pairs=60,invalid_pairs=24,scored_pairs=36,improving=4,ties=20,worse=12,query_count=39,initial_nodes=10,initial_edges=9,initial_node_slots=10,initial_edge_slots=9,live_nodes=10,live_edges=9,node_slots=48,edge_slots=161,
                last_attempted=1,last_baseline_scored=1,last_complete=1,last_incomplete=0,last_selected=0,last_committed=0,last_cancelled=0,last_baseline_score=2,last_baseline_ua_score=0,last_score=2,last_ua_score=0,last_best_score=2,last_best_ua_score=0,last_best_index=(1<<64)-1,last_src=(1<<64)-1,last_dst=(1<<64)-1,last_lca=(1<<64)-1,
                last_pairs=20,last_invalid_pairs=8,last_scored_pairs=12,last_improving=0,last_ties=4,last_worse=8,last_query_count=13,last_initial_nodes=10,last_initial_edges=9,last_initial_node_slots=36,last_initial_edge_slots=113,last_live_nodes=10,last_live_edges=9,last_node_slots=48,last_edge_slots=161,last_replay_ns=0,last_topology_validation_ns=0,
                working_attempted=62,working_applied=38,working_rejected=24,working_budget_failures=0,working_local_checks=38,working_live_nodes=10,working_live_edges=9,working_node_slots=48,working_edge_slots=161,working_planned_additional_node_slots=63,working_inventory_growths=0,working_inventory_copied_bytes=0,working_trial_started=38,working_trial_committed=2,working_trial_rolled_back=36,
                compact_nodes=10,compact_edges=9,compact_mutations=5,compact_count_edges=9,compact_write_edges=9,compact_samples=5,publication_source_score=5,publication_source_ua_score=0,assigned_mutations=2,assigned_alleles=2,assigned_dp_passes=1,assigned_leaf_lookups=10).items():required(job,key,value)
        for prefix in ("assigned_","validation_"):
            for key,value in dict(nodes=10,edges=9,leaves=5,active_sites=2,score=2,ua_score=0,node_site_cells=20,edge_site_cells=18,tiles=1).items():required(job,prefix+key,value)
        budget(job,"working",128*MIB,True);budget(job,"output",128*MIB,False)
        if required(job,"prepare_ns")>required(summary,"prepare_ns") or required(job,"search_ns")>required(summary,"search_ns") or required(job,"publication_ns")>required(summary,"publication_ns") or required(job,"descent_total_ns")>required(job,"search_ns"):raise ValueError("per-job phase exceeds joined wrapper")
        if sum(required(job,key) for key in ("baseline_ns","scan_ns","replay_ns"))>required(job,"descent_total_ns") or required(job,"topology_validation_ns")>required(job,"replay_ns") or required(job,"query_ns")>required(job,"baseline_ns")+required(job,"scan_ns") or sum(required(job,key) for key in ("compact_ns","assigned_ns","validation_ns"))>required(job,"publication_ns"):raise ValueError("radius/assignment nested timers differ")
        if required(job,"descent_allocations")>required(job,"working_allocations")+required(job,"output_allocations") or required(job,"descent_tracked_copy_bytes")>required(job,"working_tracked_copy_bytes")+required(job,"output_tracked_copy_bytes"):raise ValueError("nested query allocation delta exceeds owner history")
        if required(job,"last_total_ns")>required(job,"descent_total_ns") or sum(required(job,key) for key in ("last_baseline_ns","last_scan_ns","last_replay_ns"))>required(job,"last_total_ns") or required(job,"last_query_ns")>required(job,"last_baseline_ns")+required(job,"last_scan_ns"):raise ValueError("actual last epoch nested timers differ")
        if required(job,"last_allocations")>required(job,"descent_allocations") or required(job,"last_tracked_copy_bytes")>required(job,"descent_tracked_copy_bytes"):raise ValueError("last epoch delta exceeds whole descent observation")
        live[name]=dict(handle=job["handle"],kind="fitch_tree",nodes=10,edges=9,mutations=2,private_owned_bytes=job["output_current_bytes"],private_reserved_bytes=job["output_limit_bytes"]);jobs.append(job)
    inventory();drop("source")
    validations=prior.min_campaign.validation(take,config,("best_0","best_1","best_2"),graphs[-1],live,896);inventory(True)
    for name in ("best_0","best_1","best_2"):drop(name)
    inventory(True)
    if at!=len(rows) or len(rows)!=28 or [int(row["graphs"]) for row in inventories]!=[1,4,3,0]:raise ValueError("frozen command/response/inventory count differs")
    required(inventories[-1],"main_owned_bytes",192)
    required(summary,"sampling_prepare_ns",required(summary,"runtime_prepare_ns"))
    if required(summary,"minimum_validation_ns")+required(summary,"minimum_dp_ns")>required(summary,"minimum_total_ns") or required(summary,"minimum_total_ns")>required(summary,"source_prepare_ns") or required(summary,"sampling_batch_ns")>required(summary,"sampling_ns") or sum(required(summary,key) for key in ("source_prepare_ns","runtime_prepare_ns","sampling_ns"))>required(summary,"prepare_ns") or sum(required(summary,key) for key in ("prepare_ns","search_ns","publication_ns"))>required(summary,"total_ns"):raise ValueError("source/selection/retained phase containment differs")
    if (required(summary,"total_ns")+required(validations[0],"total_ns"))/1e9>float(packet["native_measurements"]["process_wall_seconds"]):raise ValueError("disjoint wrappers exceed CLI wall")
    return dict(summary=summary,views=views,jobs=jobs,inventories=inventories,graphs=graphs,validations=validations)



def comparison(proof):
    def logical(row):return {key:value for key,value in row.items() if key not in ("source","handle","retained_bytes") and not key.endswith("_ns") and not any(word in key for word in ("bytes","allocations"))}
    return dict(views=[logical(view) for view in proof["views"]],jobs=[logical(job) for job in proof["jobs"]],validation=[{key:job[key] for key in VALIDATION_FIELDS} for job in proof["validations"][1]])


def measurement_row(config,packet,proof):
    s=proof["summary"];jobs=proof["jobs"]
    def total(key):return sum(required(job,key) for job in jobs)
    return config|packet["native_measurements"]|{key:s[key] for key in ("total_ns","prepare_ns","source_prepare_ns","minimum_validation_ns","minimum_dp_ns","minimum_payload_bytes","sampling_ns","sampling_batch_ns","runtime_prepare_ns","search_ns","publication_ns","controller_peak_bytes")}|dict(
        pairs=total("pairs"),invalid_pairs=total("invalid_pairs"),scored_pairs=total("scored_pairs"),query_count=total("query_count"),final_score_sum=total("final_score"),initial_score_sum=total("initial_score"),**{key:total(key) for key in ("attempted_epochs","completed_epochs","committed_epochs","converged","score_known")},compact_mutations=total("compact_mutations"),output_nodes=total("assigned_nodes"),output_edges=total("assigned_edges"),output_mutations=total("assigned_mutations"),view_retained_bytes=sum(required(view,"retained_bytes") for view in proof["views"]),
        working_peak_sum_bytes=total("working_peak_bytes"),output_current_bytes=total("output_current_bytes"),output_peak_sum_bytes=total("output_peak_bytes"),allocations=total("working_allocations")+total("output_allocations")+required(s,"controller_allocations"),tracked_copy_bytes=total("working_tracked_copy_bytes")+total("output_tracked_copy_bytes")+required(s,"controller_tracked_copy_bytes"),
        native_selection_reserved_bytes=s["sampling_reserved_bytes"],native_search_reserved_bytes=s["search_reserved_bytes"],native_publication_reserved_bytes=s["publication_reserved_bytes"],selection_source_current_bytes=s["native_source_current_bytes"],selection_controller_current_bytes=s["native_controller_current_bytes"],search_source_current_bytes=s["search_source_current_bytes"],search_controller_current_bytes=s["search_controller_current_bytes"],publication_source_current_bytes=s["publication_source_current_bytes"],publication_controller_current_bytes=s["publication_controller_current_bytes"],workspace_admission_bytes=1312*MIB,survivor_validation_ns=proof["validations"][0]["total_ns"],final_main_bytes=proof["inventories"][-1]["main_owned_bytes"])



def main():
    parser=argparse.ArgumentParser(description=__doc__)
    for key in ("workload","runner","output"):parser.add_argument("--"+key,type=Path,required=True)
    parser.add_argument("--input",type=Path)
    for key,default in (("source",Path(__file__).resolve().parents[1]),("libogi-source",Path("/home/ogi-agent/github/libogi")),("ckit-source",Path("/home/ogi-agent/github/ckit"))):parser.add_argument("--"+key,type=Path,default=default)
    args=parser.parse_args();manifest=raw=None;owned=False
    try:
        output=archived(args.output);manifest_path,raw_path,failure_path=(Path(str(output)+suffix) for suffix in (".manifest.json",".runs.jsonl.gz",".failure.json"))
        if any(path.exists() for path in (output,manifest_path,raw_path,failure_path)):raise ValueError("epoch exists; retain original attempts and choose fresh paths")
        input_path=archived(args.input or output.parent/"campaign72-descent-fixture.native.pb")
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
            if common is not None and science!=common:raise ValueError("complete radius-descent copied logical science differs")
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
        print(f"Campaign72 failed: {failure}",file=sys.stderr);return 1


if __name__=="__main__":raise SystemExit(main())
