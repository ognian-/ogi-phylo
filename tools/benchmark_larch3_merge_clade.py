#!/usr/bin/env python3
"""Four checked clade-to-whole-DAG CLI workflows, with no graph exports.

Copied native work and independent owner survival are NOT full scientific-byte
or independent biology proof. Tiny native controls own those stronger checks.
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
import benchmark_larch3_fragment_spr as prior
from benchmark_larch3_fragment_spr import MIB, CONFIGURATIONS, INPUT, CLADES, INPUT_NAMES, OUTPUT_NAMES, IMPROVED, previous, native
from benchmark_larch3_fragment_spr import required, quoted, run_with_input, parse_response, schema, handle, audit_invocation, identity, build_identity, source_identity, archived
from benchmark_larch3_fragment_spr import OBJECT_FIELDS, VALIDATION_FIELDS, VALIDATION_SUMMARY_FIELDS, VALIDATION_JOB_FIELDS

SCHEMA="ogi-phylo-larch3-merge-clade-measurement-v1"
SPR_SLOTS=(0,2,3)
MERGE_FIELDS=tuple("""handle_slot handle_generation parent_slot parent_generation fragment_slot fragment_generation source_node source_parent source_edge preorder_begin preorder_end subtree_nodes subtree_leaves boundary_entries reserved_bytes output_nodes output_edges output_mutations output_alleles workers_requested workers_used atlas_prepared merger_initialized source_bound anchor_prepared added snapshot_attempted snapshot_complete validated published cancelled atlas_prepare_ns initialize_ns bind_ns anchor_prepare_ns add_ns validation_ns total_ns atlas_nodes atlas_edges atlas_leaves atlas_index_bytes atlas_validation_ns atlas_plan_ns atlas_total_ns graphs_added source_nodes source_edges duplicate_nodes duplicate_edges unique_leaf_sets unique_partitions merge_index_bytes stored_genome_nodes stored_genome_entries add_calls add_successes add_failures anchored_calls anchored_successes anchored_failures anchored_local_nodes anchored_local_edges anchored_clade_edges anchored_outside_node_scans anchored_outside_edge_scans anchored_outside_nodes anchored_outside_edges anchored_logical_nodes anchored_logical_edges anchored_map_bytes snapshot_calls snapshot_failures add_rank_sort_calls add_rank_sort_comparisons add_rank_sort_workspace_bytes merge_add_attempt_ns merge_add_ranks_ns merge_anchored_attempt_ns merge_anchored_bind_ns merge_anchored_mapping_ns merge_anchored_local_ns merge_anchored_count_ns merge_snapshot_ns tree_fast_path nodes_checked edges_checked leaf_set_nodes leaf_set_index_bytes leaf_union_visits leaf_multiway_calls leaf_multiway_operands leaf_multiway_node_visits leaf_multiway_new_branches leaf_multiway_workspace_bytes genome_branch_visits genome_leaf_visits genome_shared_subtrees_skipped genome_shared_entries_skipped controller_limit_bytes controller_current_bytes controller_peak_bytes controller_scratch_peak_bytes controller_allocations controller_tracked_copy_bytes merger_limit_bytes merger_current_bytes merger_peak_bytes merger_scratch_peak_bytes merger_allocations merger_tracked_copy_bytes output_limit_bytes output_current_bytes output_peak_bytes output_scratch_peak_bytes output_allocations output_tracked_copy_bytes""".split())
MEASUREMENT_FIELDS=("storage","workers","process_wall_seconds","peak_rss_kib","user_seconds","system_seconds","sample_batch_ns","extract_batch_ns","fitch_batch_ns","spr_total_ns",
    "merge_atlas_prepare_ns","merge_bind_ns","merge_add_ns","merge_snapshot_ns","merge_validation_ns","merge_total_ns","output_nodes","output_edges","output_mutations","output_alleles",
    "joined_validation_before_ns","joined_validation_survivor_ns","joined_current_bytes","merger_peak_bytes","merge_controller_peak_bytes","final_main_bytes")


def fixed_recipe():
    return prior.fixed_recipe()|dict(workspace_effects=35,stdout_lines=131,inventory_graph_counts=[8,8,4,7,7,4,5,5,1,0],validation_counts=[3,3,3,3,1,1],validation_jobs=14,
        merge_bytes=256*MIB,retained_parent=True,spr_admission_bytes=1824*MIB,spr_retained_bytes=1408*MIB,spr_validation_before_drops_bytes=1536*MIB,
        spr_validation_after_drops_bytes=1152*MIB,merge_clade_calls=1,merge_node=12,merge_fragment="improved_0",merge_admission_bytes=1440*MIB,
        joined_retained_bytes=1152*MIB,joined_validation_before_drops_bytes=1216*MIB,joined_survivor_bytes=640*MIB,joined_validation_survivor_bytes=704*MIB)


def input_binding(path):
    return prior.input_binding(path)|dict(merge_parent="parent_0",merge_node=12,merge_fragment="improved_0")


def cli_command(workload,config):
    return prior.cli_command(workload,config)+["--merge-bytes",str(256*MIB)]


def stdin_source(path):
    lines=["load(source,"+quoted(path)+");","sample_batch(parent,source,1979,12,1);","extract_many(frag,parent_0,12,13,15);","fitch(assigned,frag_0,frag_1,frag_2);",
        "objects;","validate(assigned_0,assigned_1,assigned_2);","objects;","drop(source);","drop(frag_0);","drop(frag_1);","drop(frag_2);",
        "validate(assigned_0,assigned_1,assigned_2);","objects;","spr(improved,2718,12,8,assigned_0,assigned_1,assigned_2);","objects;","validate(improved_0,improved_1,improved_2);","objects;"]
    lines += [f"drop({n});" for n in OUTPUT_NAMES]
    lines += ["validate(improved_0,improved_1,improved_2);","objects;","merge_clade(joined,parent_0,12,improved_0);","objects;","validate(joined);","objects;"]
    lines += [f"drop({n});" for n in ("parent_0",)+IMPROVED]
    return "\n".join(lines+["validate(joined);","objects;","drop(joined);","objects;","quit;"])+"\n"


# This bounded local copy deliberately checks C56's ACTUAL admission and ABA
# identities. Historical C55 helpers are not changed or fed fabricated handles.
def audit_spr(summary,jobs,trials,config,sources):
    schema(summary,native.SUMMARY_FIELDS)
    for k,n in dict(seed=2718,start=12,trials=8,count=3,published=3,reserved_bytes=1824*MIB,cancelled=0,
            runtime_workers_requested=config["workers"],runtime_workers_prepared=config["workers"],controller_limit_bytes=32*MIB,controller_current_bytes=0).items():required(summary,k,n)
    previous.flow.extraction.budget(summary,"controller",32*MIB,True)
    for k in ("aggregate_reserved_bytes","owned_live_bytes","owned_peak_upper_bound_bytes","allocations","tracked_copy_bytes","index_bytes"):required(summary,"runtime_"+k,0)
    for k in ("queue_bytes","stack_bytes","frame_bytes","scope_bytes","control_bytes","planned_bytes","reserved_bytes","metadata_bytes"):
        if not required(summary,"runtime_"+k):raise ValueError("prepared runtime geometry absent")
    if any(required(summary,"runtime_"+k)>required(summary,"controller_peak_bytes") for k in ("reserved_bytes","control_bytes")):raise ValueError("runtime charged roots exceed controller peak")
    for phase in ("search","publication"):
        for k,n in dict(started=1,workers_requested=config["workers"],workers_used=min(3,config["workers"]),submitted=3,succeeded=3,failed=0,cancelled=0).items():required(summary,phase+"_"+k,n)
        if not 768*MIB<required(summary,phase+"_reserved_bytes")<=1824*MIB:raise ValueError("native current/private-LIMIT admission exceeds workspace LIMIT scope")
    if sum(required(summary,k) for k in ("prepare_ns","runtime_prepare_ns","search_ns","publication_ns"))>required(summary,"total_ns"):raise ValueError("disjoint SPR phases exceed wrapper total")
    normalized=[];journal=[]
    for i,(row,source) in enumerate(zip(jobs,sources)):
        schema(row,("id","source","handle")+native.JOB_FIELDS,("source","handle"))
        if handle(row["source"])!=(5+i,1) or handle(row["handle"])!=((0,2,3)[i],2):raise ValueError("SPR source or fresh ABA publication identity differs")
        j={k:int(v) for k,v in row.items() if k not in ("source","handle")};n,e,l,s=(int(source[k]) for k in ("nodes","edges","leaves","active_sites"))
        # Both kernels count the fixed-boundary root optimum, independently of
        # tie reconstruction. Bind to this verified input, NOT boundary size31.
        expected=dict(id=12+i,initialized=1,status=2,search_status=2,publication_status=2,problem=0,problem_offset=0,initial_score=int(source["score"]),initial_ua_score=int(source["ua_score"]),
            initial_node_slots=n,initial_edge_slots=e,completed_trials=8,query_count=9,exhausted=0,working_planned_additional_node_slots=8,working_inventory_growths=0,
            working_inventory_copied_bytes=0,working_budget_failures=0,working_trial_started=8,working_local_checks=8)
        for k,v in expected.items():required(row,k,v)
        if not 0<=j["initial_ua_score"]<=j["initial_score"]:raise ValueError("initial query UA component outside its exact optimum")
        state=native.keyed(2718,12+i);required(row,"initial_rng_state",state)
        initial=j|dict(initial_node_slots=j["initial_query_node_slots"],initial_edge_slots=j["initial_query_edge_slots"])
        native.direct_work(initial,"initial_",n,e,l,s,n,e)
        active=list(range(n));edges=set(range(e));node_slots=n;edge_slots=e;score=j["initial_score"];ua=j["initial_ua_score"];accepted=ties=worse=attempts=invalid=0;elapsed=0
        for tindex,trow in enumerate(trials[i*8:(i+1)*8]):
            schema(trow,("id","trial")+native.TRIAL_FIELDS);t={k:int(v) for k,v in trow.items()}
            for k,v in dict(id=12+i,trial=tindex,state_before=state,incumbent_score=score,incumbent_ua_score=ua).items():required(trow,k,v)
            if not 1<=t["attempts"]<=1000 or t["invalid_proposals"]+1!=t["attempts"]:raise ValueError("valid trial attempt prefix differs")
            for _ in range(t["attempts"]):state,a=native.draw(state);state,b=native.draw(state)
            if t["state_after"]!=state or (t["src"],t["dst"])!=(active[a%len(active)],active[b%len(active)]):raise ValueError("continued keyed RNG/active-inventory proposal differs")
            if t["src"]==t["dst"] or not t["src"] or not t["dst"] or t["old_parent"] not in active or not t["old_parent"] or t["old_destination_parent"] not in active:raise ValueError("resolved move endpoints/parents are not live")
            suppress=t["suppressed"]
            if suppress not in (0,1) or t["new_parent"]!=node_slots or t["new_count"]!=(4 if suppress else 3) or t["removed_count"]!=(4 if suppress else 2):raise ValueError("stable graft/suppression cardinality differs")
            removed=[t["removed_edge"+str(k)] for k in range(t["removed_count"])];new=[t["new_edge"+str(k)] for k in range(t["new_count"])]
            if len(set(removed))!=len(removed) or not set(removed)<=edges or new!=list(range(edge_slots,edge_slots+t["new_count"])) or any(t["removed_edge"+str(k)] for k in range(t["removed_count"],4)) or any(t["new_edge"+str(k)] for k in range(t["new_count"],4)):raise ValueError("actual edge tombstone/append journal differs")
            if (t["bridge_child"] not in active if suppress else t["bridge_child"]!=native.MASK):raise ValueError("suppression bridge identity differs")
            candidate=len(active)+1-suppress;node_slots+=1;edge_slots+=t["new_count"]
            for k,v in dict(node_slots=node_slots,edge_slots=edge_slots,candidate_nodes=candidate,candidate_edges=candidate-1,query_score=t["candidate_score"],query_ua_score=t["candidate_ua_score"]).items():required(trow,k,v)
            if not 0<=t["candidate_ua_score"]<=t["candidate_score"]:raise ValueError("candidate UA exceeds actual query score")
            take=int(t["candidate_score"]<score);required(trow,"accepted",take)
            if take:
                accepted+=1;score=t["candidate_score"];ua=t["candidate_ua_score"]
                if suppress:position=active.index(t["old_parent"]);active[position]=active[-1];active.pop()
                active.append(t["new_parent"]);edges.difference_update(removed);edges.update(new)
            elif t["candidate_score"]==score:ties+=1
            else:worse+=1
            required(trow,"retained_nodes",len(active));required(trow,"retained_edges",len(edges))
            native.direct_work(t,"query_",candidate,candidate-1,l,s,node_slots,edge_slots)
            attempts+=t["attempts"];invalid+=t["invalid_proposals"];elapsed+=t["proposal_ns"]+t["query_ns"]+t["decision_ns"];journal.append(native.science_signature(trow))
        expected=dict(final_rng_state=state,final_score=score,final_ua_score=ua,accepted=accepted,ties=ties,worse=worse,working_attempted=attempts,working_applied=8,working_rejected=invalid,
            working_trial_committed=accepted,working_trial_rolled_back=8-accepted,working_node_slots=node_slots,working_edge_slots=edge_slots,working_live_nodes=len(active),working_live_edges=len(edges))
        for k,v in expected.items():required(row,k,v)
        for p in ("assigned_","validation_"):
            for k,v in dict(nodes=len(active),edges=len(edges),leaves=l,active_sites=s,score=score,ua_score=ua,node_site_cells=len(active)*s,edge_site_cells=len(edges)*s,tiles=(s+15)//16).items():required(row,p+k,v)
        for k,v in dict(assigned_dp_passes=1,assigned_leaf_lookups=l*s,assigned_mutations=score,assigned_alleles=score,compact_nodes=len(active),compact_edges=len(edges),compact_count_edges=len(edges),compact_write_edges=len(edges),compact_mutations=j["publication_source_score"]).items():required(row,k,v)
        if j["publication_source_score"]<score or not 0<=j["publication_source_ua_score"]<=j["publication_source_score"] or j["compact_samples"]!=l or j["compact_strings"]<29903 or not j["compact_remap_bytes"]:raise ValueError("final unassigned projection/assigned endpoint observations differ")
        for prefix in ("working","output"):previous.flow.extraction.budget(row,prefix,128*MIB,prefix=="working")
        if j["assigned_workspace_bytes"]>j["output_peak_bytes"] or not 0<j["assigned_payload_copied_bytes"]<=j["output_tracked_copy_bytes"] or j["compact_payload_copied_bytes"]>j["working_tracked_copy_bytes"]:raise ValueError("publication/projection payload histories differ")
        if elapsed>j["search_ns"] or j["compact_ns"]+j["assigned_ns"]+j["validation_ns"]>j["publication_ns"] or j["search_ns"]>required(summary,"search_ns") or j["publication_ns"]>required(summary,"publication_ns"):raise ValueError("nested query/publication timings exceed joined phases")
        normalized.append(native.science_signature(row))
    if sum(required(j,"prepare_ns") for j in jobs)>required(summary,"prepare_ns"):raise ValueError("serial working preparations exceed wrapper preparation")
    return dict(jobs=normalized,trials=journal)


def inventory(take,names,expected):
    row=take("objects");schema(row,OBJECT_FIELDS)
    for k,v in dict(graphs=len(names),has_run=0,loads=1,inspections=0,main_reserved_bytes=512*MIB,private_reserved_bytes=128*MIB*len(names),run_owned_bytes=0,run_reserved_bytes=0,reserved_bytes=(512+128*len(names))*MIB,aggregate_limit_bytes=2048*MIB).items():required(row,k,v)
    graphs=[]
    for name in names:
        g=take("object",name);schema(g,("handle","kind","nodes","edges","mutations","load","budget","private_owned_bytes","private_reserved_bytes"),("handle","kind","budget"));target=expected[name]
        if g["handle"]!=target["handle"] or g["kind"]!=target["kind"] or g["budget"]!="private":raise ValueError("per-input kind/generation/independent owner differs")
        for k in ("nodes","edges","mutations","private_owned_bytes","private_reserved_bytes"):required(g,k,int(target[k]))
        required(g,"load",0)
        if not 0<required(g,"private_owned_bytes")<=required(g,"private_reserved_bytes",128*MIB):raise ValueError("private owner exceeds LIMIT")
        graphs.append(g)
    private=sum(int(g["private_owned_bytes"]) for g in graphs);required(row,"private_owned_bytes",private);required(row,"owned_bytes",required(row,"main_owned_bytes")+private)
    if not 0<required(row,"main_owned_bytes")<=512*MIB or required(row,"owned_bytes")>required(row,"reserved_bytes"):raise ValueError("unique owner accounting exceeds workspace limits")
    return row,graphs


def validation(take,config,names,graphs,expected,reservation):
    s=take("validated");schema(s,VALIDATION_SUMMARY_FIELDS);count=len(names)
    for k,v in dict(count=count,workers_requested=config["workers"],workers_used=min(count,config["workers"]),submitted=count,succeeded=count,failed=0,cancelled=0,reserved_bytes=reservation*MIB,controller_limit_bytes=32*MIB,controller_current_bytes=0).items():required(s,k,v)
    previous.flow.extraction.budget(s,"controller",32*MIB,True)
    if not 1<=required(s,"peak_active_job_lifetimes")<=min(count,config["workers"]) or not 0<required(s,"control_bytes")<=required(s,"controller_peak_bytes") or required(s,"prepare_ns")+required(s,"batch_ns")>required(s,"total_ns"):raise ValueError("validator worker/controller/nested phases differ")
    owners={g["handle"]:g for g in graphs};rows=[]
    for i,name in enumerate(names):
        g=expected[name];slot,generation=handle(g["handle"]);j=take("validation_job",name);schema(j,VALIDATION_JOB_FIELDS)
        for k,v in dict(input=i,source_slot=slot,source_generation=generation,status=2,problem=0,problem_offset=0,scratch_limit_bytes=32*MIB,scratch_current_bytes=0,nodes_checked=int(g["nodes"]),edges_checked=int(g["edges"])).items():required(j,k,v)
        if g["kind"]!="merged_result":
            required(j,"tree_fast_path",1)
            for k in VALIDATION_FIELDS[3:11]:required(j,k,0)
        elif required(j,"tree_fast_path") not in (0,1):raise ValueError("native tree-fast-path observation is not boolean")
        previous.flow.extraction.budget(j,"scratch",32*MIB,True,"tagged_peak_bytes")
        if required(j,"validation_ns")>required(s,"batch_ns"):raise ValueError("one validator exceeds joined batch")
        rows.append(j)
    required(s,"native_aggregate_reserved_bytes",sum(int(owners[expected[n]["handle"]]["private_owned_bytes"]) for n in names)+count*32*MIB+required(s,"control_bytes"))
    return s,rows


def audit_merge(row,config,binding,fragment):
    schema(row,MERGE_FIELDS);clade=CLADES[0];pn,pe=binding["nodes"],binding["edges"];fn,fe=int(fragment["nodes"]),int(fragment["edges"]);k=clade["end"]-clade["begin"]
    logical_n=pn-k+fn-1;logical_e=pe-k+fe
    expected=dict(handle_slot=4,handle_generation=2,parent_slot=1,parent_generation=1,fragment_slot=0,fragment_generation=2,source_node=12,source_parent=5,source_edge=11,
        preorder_begin=clade["begin"],preorder_end=clade["end"],subtree_nodes=k,subtree_leaves=clade["leaves"],boundary_entries=31,reserved_bytes=1440*MIB,
        workers_requested=config["workers"],workers_used=1,cancelled=0,atlas_nodes=pn,atlas_edges=pe,atlas_leaves=binding["leaves"],atlas_index_bytes=32*pn,
        graphs_added=2,add_calls=1,add_successes=1,add_failures=0,anchored_calls=1,anchored_successes=1,anchored_failures=0,snapshot_calls=1,snapshot_failures=0,
        anchored_local_nodes=fn-1,anchored_local_edges=fe,anchored_clade_edges=fe-1,anchored_outside_node_scans=pn,anchored_outside_edge_scans=pe,anchored_outside_nodes=pn-k,
        anchored_outside_edges=pe-k,anchored_logical_nodes=logical_n,anchored_logical_edges=logical_e,source_nodes=pn+logical_n,source_edges=pe+logical_e,add_rank_sort_calls=1)
    expected.update({key:1 for key in ("atlas_prepared","merger_initialized","source_bound","anchor_prepared","added","snapshot_attempted","snapshot_complete","validated","published")})
    for key,value in expected.items():required(row,key,value)
    n,e=required(row,"output_nodes"),required(row,"output_edges")
    if not binding["leaves"]<n<=pn+logical_n or not n-1<=e<=pe+logical_e or required(row,"tree_fast_path") not in (0,1):raise ValueError("complete merged snapshot geometry/semantic flag outside native input union")
    required(row,"nodes_checked",n);required(row,"edges_checked",e)
    if required(row,"duplicate_nodes")>required(row,"source_nodes") or required(row,"duplicate_edges")>required(row,"source_edges"):raise ValueError("native duplicate occurrence work exceeds logical ingestion")
    for prefix,limit,empty in (("controller",32,True),("merger",256,True),("output",128,False)):previous.flow.extraction.budget(row,prefix,limit*MIB,empty)
    if required(row,"atlas_index_bytes")>required(row,"controller_peak_bytes") or not 0<required(row,"anchored_map_bytes")<=required(row,"merger_peak_bytes") or not 0<required(row,"merge_index_bytes")<=required(row,"merger_peak_bytes") or not 0<required(row,"add_rank_sort_workspace_bytes")<=required(row,"merger_peak_bytes") or not required(row,"add_rank_sort_comparisons"):raise ValueError("actual global atlas/rank/map/index charges omitted")
    for fields,enclosing in ((("atlas_validation_ns","atlas_plan_ns"),"atlas_total_ns"),(("atlas_total_ns",),"atlas_prepare_ns"),
            # Mapping accumulates allocation BEFORE add AND map fill INSIDE
            # add (merge.cpp). Each is within bind; their sum double-counts.
            (("merge_anchored_mapping_ns",),"merge_anchored_bind_ns"),(("merge_add_attempt_ns",),"merge_anchored_bind_ns"),
            (("merge_anchored_bind_ns",),"bind_ns"),(("merge_add_ranks_ns",),"merge_add_attempt_ns"),
            (("merge_anchored_local_ns","merge_anchored_count_ns"),"merge_anchored_attempt_ns"),(("merge_anchored_attempt_ns",),"add_ns"),
            (("atlas_prepare_ns","initialize_ns","bind_ns","anchor_prepare_ns","add_ns","merge_snapshot_ns","validation_ns"),"total_ns")):
        if sum(required(row,key) for key in fields)>required(row,enclosing):raise ValueError(f"clade-merge timing {fields} exceeds {enclosing}")
    return {key:row[key] for key in MERGE_FIELDS if key!="workers_requested" and not key.endswith("_ns") and not any(term in key for term in ("bytes","allocations","workspace"))}


def audit_stdout(packet,config,binding):
    if packet["returncode"] or packet["timed_out"]:raise RuntimeError("original clade-merge CLI failed: "+packet["stderr"])
    if packet["stderr"]:raise ValueError("successful actual CLI emitted diagnostics")
    for key in ("process_wall_seconds","peak_rss_kib","user_seconds","system_seconds"):
        value=float(packet["native_measurements"].get(key,"nan"))
        if not math.isfinite(value) or value<0:raise ValueError("actual wait4 measurement absent/nonfinite")
    rows=[parse_response(line) for line in packet["stdout"].splitlines()];at=0
    def take(kind,name=None):
        nonlocal at
        if at==len(rows) or rows[at][:2]!=(kind,name):raise ValueError(f"unexpected/missing actual response {kind} {name}")
        result=rows[at][2];at+=1;return result
    loaded=take("loaded","source");schema(loaded,("handle","loads"),("handle",));required(loaded,"loads",1)
    if handle(loaded["handle"])!=(0,1):raise ValueError("loaded source handle differs")
    sample=take("sample_batch","parent");parent=take("sample_job","parent_0");science=previous.flow.extraction.audit_sample(sample,parent,config,binding)
    extraction=take("extract_many","frag");extracted=[take("extract_job",f"frag_{i}") for i in range(3)];previous.audit_extract_batch(extraction,extracted,binding)
    fitch=take("fitch","assigned");assigned=[take("fitch_job",n) for n in OUTPUT_NAMES];fitch_science=previous.flow.audit_fitch(fitch,assigned,config)
    for raw,job,(score,ua) in zip(extracted,assigned,previous.CANONICAL_FRAGMENT_ENDPOINTS):required(raw,"output_mutations",score);required(job,"source_score",score);required(job,"source_ua_score",ua)
    first=previous.flow.inventory(take,INPUT_NAMES+OUTPUT_NAMES,binding,assigned)
    for job,g in zip([parent]+extracted+assigned,first[1][1:]):required(job,"output_current_bytes",int(g["private_owned_bytes"]))
    expected={n:g for n,g in zip(INPUT_NAMES+OUTPUT_NAMES,first[1])};validations=[validation(take,config,OUTPUT_NAMES,first[1],expected,1536)]
    second=previous.flow.inventory(take,INPUT_NAMES+OUTPUT_NAMES,binding,assigned)
    if first!=second:raise ValueError("read-only source validation changes input owners")
    def drop(name,count,old):
        row=take("dropped",name);schema(row,("handle","retained_graphs","loads","workspace_owned_bytes","reserved_bytes"),("handle",));target=expected[name]
        if row["handle"]!=target["handle"]:raise ValueError("drop checked generation/name differs")
        for key,value in dict(retained_graphs=count,loads=1,reserved_bytes=(512+128*count)*MIB).items():required(row,key,value)
        current=required(row,"workspace_owned_bytes");minimum=int(target.get("private_owned_bytes",0))
        if not current<old or old-current<minimum:raise ValueError("drop did not release actual checked owner")
        return current
    current=int(first[0]["owned_bytes"])
    for i,name in enumerate(("source","frag_0","frag_1","frag_2")):current=drop(name,7-i,current)
    validations.append(validation(take,config,OUTPUT_NAMES,first[1],expected,1152));before=inventory(take,("parent_0",)+OUTPUT_NAMES,expected)
    if current!=int(before[0]["owned_bytes"]) or before[1]!=[expected[n] for n in ("parent_0",)+OUTPUT_NAMES]:raise ValueError("retained parent/assigned input rows changed across earlier drops")
    spr=take("spr","improved");jobs=[take("spr_job",n) for n in IMPROVED];trials=[take("spr_trial",n) for n in IMPROVED for _ in range(8)];spr_science=audit_spr(spr,jobs,trials,config,assigned)
    for name,job in zip(IMPROVED,jobs):expected[name]=dict(handle=job["handle"],kind="anchored_fragment",nodes=job["assigned_nodes"],edges=job["assigned_edges"],mutations=job["assigned_mutations"],private_owned_bytes=job["output_current_bytes"],private_reserved_bytes=job["output_limit_bytes"])
    ordered=(IMPROVED[0],"parent_0")+IMPROVED[1:];after=inventory(take,ordered+OUTPUT_NAMES,expected);validations.append(validation(take,config,IMPROVED,after[1],expected,1536));readonly=inventory(take,ordered+OUTPUT_NAMES,expected)
    if after!=readonly:raise ValueError("SPR result validation changes copied owner rows")
    current=int(after[0]["owned_bytes"])
    for i,name in enumerate(OUTPUT_NAMES):current=drop(name,6-i,current)
    validations.append(validation(take,config,IMPROVED,after[1],expected,1152));premerge=inventory(take,ordered,expected)
    if current!=int(premerge[0]["owned_bytes"]) or premerge[1]!=after[1][:4]:raise ValueError("parent/SPR rows changed after assigned-source destruction")
    merged=take("merge_clade","joined");merge_science=audit_merge(merged,config,binding,expected[IMPROVED[0]])
    expected["joined"]=dict(handle="4:2",kind="merged_result",nodes=merged["output_nodes"],edges=merged["output_edges"],mutations=merged["output_mutations"],private_owned_bytes=merged["output_current_bytes"],private_reserved_bytes=merged["output_limit_bytes"])
    joined=inventory(take,ordered+("joined",),expected);validations.append(validation(take,config,("joined",),joined[1],expected,1216));joined_readonly=inventory(take,ordered+("joined",),expected)
    if joined!=joined_readonly or joined[1][:4]!=premerge[1]:raise ValueError("merge/read-only validation altered either input or independent output")
    current=int(joined[0]["owned_bytes"])
    for i,name in enumerate(("parent_0",)+IMPROVED):current=drop(name,4-i,current)
    validations.append(validation(take,config,("joined",),joined[1],expected,704));survivor=inventory(take,("joined",),expected)
    if current!=int(survivor[0]["owned_bytes"]) or survivor[1]!=joined[1][-1:]:raise ValueError("whole merged result changed after parent/all-fragment destruction")
    current=drop("joined",0,current);cleared=inventory(take,(),expected)
    if current!=int(cleared[0]["owned_bytes"]) or at!=len(rows) or len(rows)!=131:raise ValueError("extra/missing accepted effect/response or final ownership")
    work=[[{key:j[key] for key in VALIDATION_FIELDS} for j in v[1]] for v in validations]
    if any(work[i]!=work[i+1] for i in (0,2,4)) or work[4][0]!={key:merged[key] for key in VALIDATION_FIELDS}:raise ValueError("same semantic role differs after source drops/from actual final merge validation")
    disjoint=required(sample,"total_ns")+required(extraction,"total_ns")+required(fitch,"initialization_ns")+required(fitch,"batch_ns")+required(spr,"total_ns")+required(merged,"total_ns")+sum(required(v[0],"total_ns") for v in validations)
    if disjoint/1e9>float(packet["native_measurements"]["process_wall_seconds"])+1e-6:raise ValueError("disjoint workspace intervals exceed whole CLI wall")
    return dict(science=science,sample=sample,extraction_batch=extraction,extraction_jobs=extracted,fitch=fitch,fitch_jobs=assigned,fitch_science=fitch_science,spr=spr,spr_jobs=jobs,spr_trials=trials,spr_science=spr_science,
        merge=merged,merge_science=merge_science,validations=validations,validation_work=work,inventories=[p[0] for p in (first,second,before,after,readonly,premerge,joined,joined_readonly,survivor,cleared)],graphs=[p[1] for p in (first,second,before,after,readonly,premerge,joined,joined_readonly,survivor,cleared)])


def measurement_row(config,packet,p):
    return config|packet["native_measurements"]|dict(sample_batch_ns=p["sample"]["batch_ns"],extract_batch_ns=p["extraction_batch"]["total_ns"],fitch_batch_ns=p["fitch"]["batch_ns"],spr_total_ns=p["spr"]["total_ns"],
        **{"merge_"+key:p["merge"][key] for key in ("atlas_prepare_ns","bind_ns","add_ns","validation_ns","total_ns")},merge_snapshot_ns=p["merge"]["merge_snapshot_ns"],
        **{key:p["merge"][key] for key in ("output_nodes","output_edges","output_mutations","output_alleles")},joined_validation_before_ns=p["validations"][4][0]["batch_ns"],joined_validation_survivor_ns=p["validations"][5][0]["batch_ns"],
        joined_current_bytes=p["merge"]["output_current_bytes"],merger_peak_bytes=p["merge"]["merger_peak_bytes"],merge_controller_peak_bytes=p["merge"]["controller_peak_bytes"],final_main_bytes=p["inventories"][-1]["main_owned_bytes"])


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    for k in ("workload","runner","output"):parser.add_argument("--"+k,type=Path,required=True)
    parser.add_argument("--input",type=Path,default=INPUT)
    for k,d in (("source",Path(__file__).resolve().parents[1]),("libogi-source",Path("/home/ogi-agent/github/libogi")),("ckit-source",Path("/home/ogi-agent/github/ckit"))):parser.add_argument("--"+k,type=Path,default=d)
    args=parser.parse_args();manifest=raw=None;owned=False
    try:
        output=archived(args.output);manifest_path,raw_path,failure_path=(Path(str(output)+s) for s in (".manifest.json",".runs.jsonl.gz",".failure.json"))
        if any(p.exists() for p in (output,manifest_path,raw_path,failure_path)):raise ValueError("epoch exists; preserve original attempts and choose fresh paths")
        programs={"workload":args.workload.resolve(),"runner":args.runner.resolve()};executables={k:identity(p)|{"build":build_identity(p)} for k,p in programs.items()}
        repositories={"ogi_phylo":args.source.resolve(),"libogi":args.libogi_source.resolve(),"ckit":args.ckit_source.resolve()};sources={k:source_identity(p) for k,p in repositories.items()}
        binding=input_binding(args.input);recipe=fixed_recipe();source=stdin_source(binding["source"]["path"]);output.parent.mkdir(parents=True,exist_ok=True)
        manifest=dict(schema=SCHEMA,status="prepared",started_utc=datetime.now(timezone.utc).isoformat(),recipe=recipe,configurations=CONFIGURATIONS,executables=executables,sources=sources,input_binding=binding,observations=[],raw_records=0,platform=platform.platform(),cpu_affinity=sorted(os.sched_getaffinity(0)),
            proof_policy="ZERO exports: copied anchor/source score, actual strict RNG/move/work/UA, checked ordered original+substituted native ingestion and final semantic work, both input rows preserved and whole output independently survives drops. NOT full graph/genome, independent optimum/biology or archival multiplicity proof (tiny independent controls)",
            measurement_policy="one whole CLI/config. Merge body SERIAL workers_used1; eager FULL-parent atlas/name sorting, source binding/maps/rank sort, outside scans, local replacement, snapshot and validation are nested costs, NOT fragment-total/parallel/novelty claims. Mapping accumulates allocation BEFORE add plus map fill INSIDE add: mapping and ordinary-add attempt PARTLY OVERLAP, never sum them as disjoint. SPR/job/native timers also nest; do not sum parallel job durations or owner peaks as wall/simultaneous RSS. All current/LIMIT/VA/RSS scopes differ; no timing/allocator/improvement/idempotence gate",
            failure_policy="original argv/stdin/stdout/stderr/wait4 flushed BEFORE checking; stop first failure, no retry/redraw/overwrite/history/preparation/20B/PB/state/script exports")
        with manifest_path.open("x") as stream:stream.write(json.dumps(manifest,indent=2,sort_keys=True)+"\n")
        owned=True;raw=gzip.open(raw_path,"xt",encoding="utf-8")
        def save():manifest_path.write_text(json.dumps(manifest,indent=2,sort_keys=True)+"\n")
        def recheck():
            if input_binding(args.input)!=binding:raise ValueError("frozen input changed")
            for k,p in programs.items():
                if identity(p)|{"build":build_identity(p)}!=executables[k]:raise ValueError("frozen executable/build changed")
            for k,p in repositories.items():
                now=source_identity(p)
                if any(now[f]!=sources[k][f] for f in ("commit","source_sha256")):raise ValueError("frozen source changed")
        reference=None;measurements=[];manifest["status"]="running";save()
        for config in CONFIGURATIONS:
            command=cli_command(programs["workload"],config);packet=run_with_input(command,programs["runner"],source,recipe["timeout_seconds"],recipe["address_space_bytes"])
            manifest["raw_records"]+=1;raw.write(json.dumps(dict(raw_sequence=manifest["raw_records"],configuration=config,**packet),sort_keys=True)+"\n");raw.flush();save()
            audit_invocation(packet,command,source);proof=audit_stdout(packet,config,binding);comparable={k:proof[k] for k in ("science","fitch_science","spr_science","merge_science","validation_work")}
            if reference is not None and comparable!=reference:raise ValueError("role-specific scientific work differs across configurations")
            if reference is None:reference=comparable
            manifest["observations"].append(dict(configuration=config,raw_sequence=manifest["raw_records"],**proof));measurements.append(measurement_row(config,packet,proof));save();recheck();print(f"verified {config['storage']}-P{config['workers']}",flush=True)
        raw.close();raw=None
        with output.open("x",newline="") as stream:
            writer=csv.DictWriter(stream,fieldnames=MEASUREMENT_FIELDS,delimiter="\t");writer.writeheader();writer.writerows({k:r[k] for k in MEASUREMENT_FIELDS} for r in measurements)
        manifest.update(status="complete",completed_utc=datetime.now(timezone.utc).isoformat(),raw_identity=identity(raw_path),output_identity=identity(output));save();print(f"complete: {output}");return 0
    except Exception as failure:
        if raw is not None:raw.close()
        if owned:
            manifest.update(status="failed",failure=str(failure));manifest_path.write_text(json.dumps(manifest,indent=2,sort_keys=True)+"\n")
            failure_path.write_text(json.dumps(dict(error=str(failure),traceback=traceback.format_exc()),indent=2)+"\n")
        print(f"Campaign56 failed: {failure}",file=sys.stderr);return 1


if __name__=="__main__":raise SystemExit(main())




