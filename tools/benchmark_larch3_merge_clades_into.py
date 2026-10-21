#!/usr/bin/env python3
"""Eight fresh real10k CLI children: materialized control versus fused merge.

Original wait4/argv/stdin/stdout/stderr packets are archived before checking.
Copied science, native work and owner survival are not full graph-byte,
biological-optimum, archival-multiplicity or pure-kernel speed proofs.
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

import benchmark_larch3_merge_clades as previous
import benchmark_larch3_merge_clade as single
from benchmark_larch3_merge_clade import MIB, INPUT, CLADES, INPUT_NAMES, OUTPUT_NAMES, IMPROVED, native
from benchmark_larch3_merge_clade import required, quoted, run_with_input, parse_response, schema, handle, audit_invocation, identity, build_identity, source_identity, archived
from benchmark_larch3_fragment_fitch import OBJECT_FIELDS, VALIDATION_FIELDS, VALIDATION_SUMMARY_FIELDS, VALIDATION_JOB_FIELDS

SCHEMA = "ogi-phylo-larch3-merge-clades-into-measurement-v1"
CONFIGURATIONS = [dict(storage=pool, workers=workers, arm=arm)
    for pool in ("chain", "cdra") for workers in (1, 4) for arm in ("control", "fused")]
SPR_SLOTS = (2, 3, 4)
MERGE_FIELDS = previous.MERGE_FIELDS
REQUEST_FIELDS = previous.REQUEST_FIELDS
BASE_FIELDS = ("base_slot", "base_generation", "base_attempted", "base_added", "base_problem", "base_problem_offset", "base_add_ns")
ORDINARY_FIELDS = tuple("""handle count added published output_nodes output_edges output_mutations output_alleles reserved_bytes workers_requested workers_used snapshot_attempted snapshot_complete validated cancelled graphs_added source_nodes source_edges duplicate_nodes duplicate_edges add_calls add_successes add_failures projection_edges projection_mutations projection_alleles projection_shared_updates alternative_scanned_edges alternative_checks snapshot_clade_assignments validated_nodes validated_edges initialize_ns add_attempt_ns snapshot_ns validation_ns total_ns merger_limit_bytes merger_current_bytes merger_peak_bytes merger_scratch_peak_bytes merger_allocations merger_tracked_copy_bytes output_limit_bytes output_current_bytes output_peak_bytes output_scratch_peak_bytes output_allocations output_tracked_copy_bytes""".split())
ORDINARY_INPUT_FIELDS = ("index", "source", "attempted", "added", "problem", "problem_offset", "add_ns")
OUTPUT_FIELDS = ("output_nodes", "output_edges", "output_mutations", "output_alleles")
MEASUREMENT_FIELDS = ("storage", "workers", "arm", "process_wall_seconds", "peak_rss_kib", "user_seconds", "system_seconds",
    "sample_batch_ns", "extract_batch_ns", "fitch_batch_ns", "spr_total_ns", "merge_pipeline_ns", "clade_merge_ns", "ordinary_merge_ns",
    "snapshot_count", "snapshot_ns", "clade_base_add_ns", "clade_anchor_add_total_ns", *OUTPUT_FIELDS,
    "joined_validation_before_ns", "joined_validation_survivor_ns", "joined_current_bytes", "temporary_current_bytes",
    "merger_peak_max_bytes", "merge_output_peak_max_bytes", "merge_allocations_sum", "merge_tracked_copy_sum_bytes", "final_main_bytes")


def fixed_recipe():
    return dict(children=8, arms=["control", "fused"], resident_loads=1, parent_seed=1979, parent_id=12, parent_count=1,
        clades=list(CLADES), boundary_entries=31, extraction_calls=1, extraction_jobs=3, fitch_calls=1, fitch_jobs=3,
        spr_seed=2718, spr_start=12, spr_ids=[12,13,14], spr_trials=8, spr_attempts=1000,
        spr_jobs=3, valid_trials=24, search_queries=27, spr_publications=3, used_improved=[0,1], unchanged_context_improved=2,
        base_name="source", base_owner="main", base_handle="0:1", merge_parent="parent_0", parent_handle="1:1",
        merge_nodes=[12,13], merge_fragments=["improved_0","improved_1"], merge_count=2,
        anchored_scans_per_arm=2, source_input_order=["parent", "variant0", "variant1", "base"],
        control_occurrence_policy="snapshot(parent+variant0+variant1), then snapshot(tmp+base); do not preserve original occurrence multiplicity",
        fused_occurrence_policy="parent+variant0+variant1+base as four complete native input occurrences; one snapshot",
        workspace_effects={"control":39,"fused":35}, stdout_lines={"control":158,"fused":139},
        inventory_graph_counts={"control":[8,8,5,8,8,5,6,7,6,6,1,0],"fused":[8,8,5,8,8,5,6,6,1,0]},
        validation_counts=[3,3,3,3,1,1], validation_jobs=14, main_bytes=512*MIB, parser_bytes=16*MIB,
        controller_bytes=32*MIB, score_bytes=32*MIB, working_bytes=128*MIB, merge_bytes=256*MIB,
        output_bytes=128*MIB, aggregate_bytes=2048*MIB, max_search_nodes=4096, max_search_leaves=2048,
        genome_access="stream-bulk", emission="journal", tile_sites=16, max_active_sites=1000000,
        max_node_site_work=1000000000, max_journal_entries=1000000,
        fitch_admission_bytes=1440*MIB, spr_admission_bytes=1824*MIB, clade_merge_admission_bytes=1440*MIB,
        control_ordinary_merge_admission_bytes=1536*MIB, joined_retained_reservation_bytes=1152*MIB,
        validation_admission_bytes=[n*MIB for n in (1536,1152,1536,1152,1216,704)],
        pb_exports=0, state_exports=0, script_exports=0, warmups=0, preparation_children=0, retries=0,
        history_walks=0, runs_20B=0, timeout_seconds=300, address_space_bytes=256<<30)


def input_binding(path):
    base = single.previous.flow.input_binding(path)
    return base | dict(base_name="source",base_owner="main",merge_parent="parent_0",merge_nodes=[12,13],
        merge_fragments=["improved_0","improved_1"],spr_seed=2718,spr_start=12,spr_ids=[12,13,14],spr_trials=8)


def cli_command(workload, config):
    return single.cli_command(workload, config)


def stdin_source(path, arm):
    if arm not in ("control", "fused"):
        raise ValueError("unknown frozen merge arm")
    lines = ["load(source,"+quoted(path)+");", "sample_batch(parent,source,1979,12,1);",
        "extract_many(frag,parent_0,12,13,15);", "fitch(assigned,frag_0,frag_1,frag_2);",
        "objects;", "validate(assigned_0,assigned_1,assigned_2);", "objects;"]
    lines += [f"drop(frag_{i});" for i in range(3)]
    lines += ["validate(assigned_0,assigned_1,assigned_2);", "objects;",
        "spr(improved,2718,12,8,assigned_0,assigned_1,assigned_2);", "objects;",
        "validate(improved_0,improved_1,improved_2);", "objects;"]
    lines += [f"drop({name});" for name in OUTPUT_NAMES]
    lines += ["validate(improved_0,improved_1,improved_2);", "objects;"]
    if arm == "control":
        lines += ["merge_clades(tmp,parent_0,12,improved_0,13,improved_1);", "objects;",
            "merge(joined,tmp,source);", "objects;", "drop(tmp);"]
    else:
        lines += ["merge_clades_into(joined,source,parent_0,12,improved_0,13,improved_1);"]
    lines += ["objects;", "validate(joined);", "objects;"]
    lines += [f"drop({name});" for name in ("source","parent_0",*IMPROVED)]
    return "\n".join(lines+["validate(joined);","objects;","drop(joined);","objects;","quit;"])+"\n"


def audit_spr(summary,jobs,trials,config,sources):
    schema(summary,native.SUMMARY_FIELDS)
    for k,n in dict(seed=2718,start=12,trials=8,count=3,published=3,reserved_bytes=1824*MIB,cancelled=0,
            runtime_workers_requested=config["workers"],runtime_workers_prepared=config["workers"],controller_limit_bytes=32*MIB,controller_current_bytes=0).items():required(summary,k,n)
    single.previous.flow.extraction.budget(summary,"controller",32*MIB,True)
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
        if handle(row["source"])!=(5+i,1) or handle(row["handle"])!=(SPR_SLOTS[i],2):raise ValueError("SPR source or fresh ABA publication identity differs")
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
        for prefix in ("working","output"):single.previous.flow.extraction.budget(row,prefix,128*MIB,prefix=="working")
        if j["assigned_workspace_bytes"]>j["output_peak_bytes"] or not 0<j["assigned_payload_copied_bytes"]<=j["output_tracked_copy_bytes"] or j["compact_payload_copied_bytes"]>j["working_tracked_copy_bytes"]:raise ValueError("publication/projection payload histories differ")
        if elapsed>j["search_ns"] or j["compact_ns"]+j["assigned_ns"]+j["validation_ns"]>j["publication_ns"] or j["search_ns"]>required(summary,"search_ns") or j["publication_ns"]>required(summary,"publication_ns"):raise ValueError("nested query/publication timings exceed joined phases")
        normalized.append(native.science_signature(row))
    if sum(required(j,"prepare_ns") for j in jobs)>required(summary,"prepare_ns"):raise ValueError("serial working preparations exceed wrapper preparation")
    return dict(jobs=normalized,trials=journal)


def inventory(take, names, expected):
    row = take("objects"); schema(row,OBJECT_FIELDS)
    private_count = sum(name != "source" for name in names)
    for key,value in dict(graphs=len(names),has_run=0,loads=1,inspections=0,main_reserved_bytes=512*MIB,
            private_reserved_bytes=private_count*128*MIB,run_owned_bytes=0,run_reserved_bytes=0,
            reserved_bytes=(512+128*private_count)*MIB,aggregate_limit_bytes=2048*MIB).items():required(row,key,value)
    graphs=[]
    for name in names:
        graph=take("object",name);target=expected[name];private=name!="source"
        fields=("handle","kind","nodes","edges","mutations","load","budget")+(("private_owned_bytes","private_reserved_bytes") if private else ())
        schema(graph,fields,("handle","kind","budget"))
        for field in ("handle","kind"):
            if graph[field]!=target[field]:raise ValueError("checked graph kind/name/ABA identity changed")
        if graph["budget"]!=("private" if private else "main"):raise ValueError("loaded BASE is MAIN-owned; other results own distinct private quotas")
        for field in ("nodes","edges","mutations"):required(graph,field,int(target[field]))
        required(graph,"load",int(not private))
        if private:
            for field in ("private_owned_bytes","private_reserved_bytes"):required(graph,field,int(target[field]))
            if not 0<required(graph,"private_owned_bytes")<=required(graph,"private_reserved_bytes",128*MIB):raise ValueError("private graph exceeds output quota")
        graphs.append(graph)
    current=sum(int(graph["private_owned_bytes"]) for graph in graphs if graph["budget"]=="private")
    required(row,"private_owned_bytes",current);required(row,"owned_bytes",required(row,"main_owned_bytes")+current)
    if not 0<required(row,"main_owned_bytes")<=512*MIB or required(row,"owned_bytes")>required(row,"reserved_bytes"):raise ValueError("complete workspace owner accounting exceeds reservations")
    return row,graphs


def validation(take, config, names, graphs, expected, residents):
    private_count=sum(name!="source" for name in residents)
    reservation=512+128*private_count+32+32*len(names)
    return single.validation(take,config,names,graphs,expected,reservation)


def _output_owner(row, target):
    return dict(handle=target,kind="merged_result",nodes=row["output_nodes"],edges=row["output_edges"],
        mutations=row["output_mutations"],alleles=row["output_alleles"],private_owned_bytes=row["output_current_bytes"],private_reserved_bytes=row["output_limit_bytes"])


def audit_clades(row, requests, base, config, binding, fragments):
    fused=config["arm"]=="fused"
    schema(row,MERGE_FIELDS+(BASE_FIELDS if fused else ()))
    if len(requests)!=2 or len(fragments)!=2:raise ValueError("fixed paired merge requires exactly two ordered original-parent variants")
    pn,pe=binding["nodes"],binding["edges"]
    exact=dict(handle_slot=5,handle_generation=2,parent_slot=1,parent_generation=1,count=2,added=2,reserved_bytes=1440*MIB,
        workers_requested=config["workers"],workers_used=1,cancelled=0,atlas_nodes=pn,atlas_edges=pe,atlas_leaves=binding["leaves"],atlas_index_bytes=32*pn,
        graphs_added=4 if fused else 3,add_calls=2 if fused else 1,add_successes=2 if fused else 1,add_failures=0,
        anchored_calls=2,anchored_successes=2,anchored_failures=0,snapshot_calls=1,snapshot_failures=0,add_rank_sort_calls=1,
        anchored_outside_node_scans=2*pn,anchored_outside_edge_scans=2*pe)
    exact.update({key:1 for key in ("atlas_prepared","merger_initialized","source_bound","snapshot_attempted","snapshot_complete","validated","published")})
    local_n=local_e=clade_e=outside_n=outside_e=logical_n=logical_e=0;anchors=adds=0
    for index,(request,clade,fragment) in enumerate(zip(requests,CLADES[:2],fragments)):
        schema(request,REQUEST_FIELDS);k=clade["end"]-clade["begin"];fn,fe=int(fragment["nodes"]),int(fragment["edges"])
        for key,value in dict(input=index,fragment_slot=SPR_SLOTS[index],fragment_generation=2,source_node=clade["node"],source_parent=clade["parent"],
                source_edge=clade["edge"],preorder_begin=clade["begin"],preorder_end=clade["end"],subtree_nodes=k,subtree_leaves=clade["leaves"],
                boundary_entries=31,anchor_prepared=1,attempted=1,added=1,problem=0,problem_offset=0).items():required(request,key,value)
        local_n+=fn-1;local_e+=fe;clade_e+=fe-1;outside_n+=pn-k;outside_e+=pe-k
        logical_n+=pn-k+fn-1;logical_e+=pe-k+fe;anchors+=required(request,"anchor_prepare_ns");adds+=required(request,"add_ns")
    exact.update(anchored_local_nodes=local_n,anchored_local_edges=local_e,anchored_clade_edges=clade_e,anchored_outside_nodes=outside_n,
        anchored_outside_edges=outside_e,anchored_logical_nodes=logical_n,anchored_logical_edges=logical_e,
        source_nodes=pn+logical_n+(pn if fused else 0),source_edges=pe+logical_e+(pe if fused else 0))
    base_time=0
    if fused:
        schema(base,BASE_FIELDS)
        for key,value in dict(base_slot=0,base_generation=1,base_attempted=1,base_added=1,base_problem=0,base_problem_offset=0).items():required(base,key,value)
        base_time=required(base,"base_add_ns")
    elif base is not None:raise ValueError("materialized control unexpectedly reports fused BASE ingestion")
    for key,value in exact.items():required(row,key,value)
    n,e=required(row,"output_nodes"),required(row,"output_edges")
    if not binding["leaves"]<n<=exact["source_nodes"] or not n-1<=e<=exact["source_edges"] or required(row,"tree_fast_path") not in (0,1):raise ValueError("clade merge output exceeds complete input union bounds")
    required(row,"nodes_checked",n);required(row,"edges_checked",e)
    if required(row,"duplicate_nodes")>exact["source_nodes"] or required(row,"duplicate_edges")>exact["source_edges"]:raise ValueError("duplicate work exceeds actual full-input occurrence totals")
    for prefix,limit,empty in (("controller",32,True),("merger",256,True),("output",128,False)):single.previous.flow.extraction.budget(row,prefix,limit*MIB,empty)
    if required(row,"atlas_index_bytes")>required(row,"controller_peak_bytes") or any(not 0<required(row,key)<=required(row,"merger_peak_bytes") for key in
            ("anchored_map_bytes","merge_index_bytes","add_rank_sort_workspace_bytes")) or not required(row,"add_rank_sort_comparisons"):raise ValueError("atlas/map/index/rank work omitted from complete owner histories")
    for fields,enclosing in ((("atlas_validation_ns","atlas_plan_ns"),"atlas_total_ns"),(("atlas_total_ns",),"atlas_prepare_ns"),
            (("merge_anchored_mapping_ns",),"merge_anchored_bind_ns"),(("merge_anchored_bind_ns",),"bind_ns"),
            (("merge_add_ranks_ns",),"merge_add_attempt_ns"),(("merge_anchored_local_ns","merge_anchored_count_ns"),"merge_anchored_attempt_ns")):
        if sum(required(row,key) for key in fields)>required(row,enclosing):raise ValueError("nested native clade merge phase exceeds enclosing timer")
    if required(row,"merge_add_attempt_ns")>required(row,"bind_ns")+base_time or required(row,"merge_anchored_attempt_ns")>adds:raise ValueError("native ordinary/anchored attempts exceed their actual wrapper intervals")
    if anchors+adds+base_time+sum(required(row,key) for key in ("atlas_prepare_ns","initialize_ns","bind_ns","merge_snapshot_ns","validation_ns"))>required(row,"total_ns"):raise ValueError("disjoint clade preparation/add/snapshot/validation phases exceed total")
    return dict(common={key:row[key] for key in MERGE_FIELDS if key!="workers_requested" and not key.endswith("_ns") and not any(term in key for term in ("bytes","allocations","workspace"))},
        requests=[{key:value for key,value in request.items() if not key.endswith("_ns")} for request in requests],
        base={key:value for key,value in base.items() if not key.endswith("_ns")} if base is not None else None)


def audit_ordinary(row, inputs, config, binding, temporary):
    schema(row,ORDINARY_FIELDS,("handle",))
    if row["handle"]!="6:2" or len(inputs)!=2:raise ValueError("materialized control has wrong independent destination/input count")
    for key,value in dict(count=2,added=2,published=1,reserved_bytes=1536*MIB,workers_requested=config["workers"],workers_used=1,
            snapshot_attempted=1,snapshot_complete=1,validated=1,cancelled=0,graphs_added=2,add_calls=2,add_successes=2,add_failures=0,
            source_nodes=int(temporary["nodes"])+binding["nodes"],source_edges=int(temporary["edges"])+binding["edges"],
            projection_edges=int(temporary["edges"])+binding["edges"],projection_mutations=int(temporary["mutations"])+binding["mutations"],
            projection_alleles=int(temporary["alleles"])+binding["source_alleles"]).items():required(row,key,value)
    for index,(item,target) in enumerate(zip(inputs,("5:2","0:1"))):
        schema(item,ORDINARY_INPUT_FIELDS,("source",))
        if item["source"]!=target:raise ValueError("ordinary control must add materialized tmp then original MAIN-owned BASE")
        for key,value in dict(index=index,attempted=1,added=1,problem=0,problem_offset=0).items():required(item,key,value)
    for prefix,limit,empty in (("merger",256,True),("output",128,False)):single.previous.flow.extraction.budget(row,prefix,limit*MIB,empty)
    for field,checked in (("output_nodes","validated_nodes"),("output_edges","validated_edges")):required(row,checked,required(row,field))
    required(row,"snapshot_clade_assignments",required(row,"output_edges"))
    if not binding["leaves"]<required(row,"output_nodes")<=required(row,"source_nodes") or not required(row,"output_nodes")-1<=required(row,"output_edges")<=required(row,"source_edges"):raise ValueError("ordinary control output outside actual materialized input geometry")
    if required(row,"duplicate_nodes")>required(row,"source_nodes") or required(row,"duplicate_edges")>required(row,"source_edges"):raise ValueError("ordinary duplicate counts exceed materialized input occurrences")
    if required(row,"add_attempt_ns")>sum(required(item,"add_ns") for item in inputs) or sum(required(item,"add_ns") for item in inputs)+sum(required(row,key) for key in ("initialize_ns","snapshot_ns","validation_ns"))>required(row,"total_ns"):raise ValueError("ordinary merge nested/disjoint timers exceed wrapper total")
    return {key:row[key] for key in ORDINARY_FIELDS if key not in ("handle","workers_requested") and not key.endswith("_ns") and not any(term in key for term in ("bytes","allocations"))}


def audit_stdout(packet,config,binding):
    if packet["returncode"] or packet["timed_out"]:raise RuntimeError("original paired CLI failed: "+packet["stderr"])
    if packet["stderr"]:raise ValueError("successful actual CLI emitted diagnostics")
    for key in ("process_wall_seconds","peak_rss_kib","user_seconds","system_seconds"):
        value=float(packet["native_measurements"].get(key,"nan"))
        if not math.isfinite(value) or value<0:raise ValueError("actual wait4 observation absent/nonfinite")
    rows=[parse_response(line) for line in packet["stdout"].splitlines()];at=0
    def take(kind,name=None):
        nonlocal at
        if at==len(rows) or rows[at][:2]!=(kind,name):raise ValueError(f"unexpected/missing actual response {kind} {name}")
        result=rows[at][2];at+=1;return result
    loaded=take("loaded","source");schema(loaded,("handle","loads"),("handle",));required(loaded,"loads",1)
    if loaded["handle"]!="0:1":raise ValueError("original MAIN-owned BASE handle differs")
    sample=take("sample_batch","parent");parent=take("sample_job","parent_0");science=single.previous.flow.extraction.audit_sample(sample,parent,config,binding)
    extraction=take("extract_many","frag");extracted=[take("extract_job",f"frag_{i}") for i in range(3)];single.previous.audit_extract_batch(extraction,extracted,binding)
    fitch=take("fitch","assigned");assigned=[take("fitch_job",name) for name in OUTPUT_NAMES];fitch_science=single.previous.flow.audit_fitch(fitch,assigned,config)
    for raw,job,(score,ua) in zip(extracted,assigned,single.previous.CANONICAL_FRAGMENT_ENDPOINTS):required(raw,"output_mutations",score);required(job,"source_score",score);required(job,"source_ua_score",ua)
    first=single.previous.flow.inventory(take,INPUT_NAMES+OUTPUT_NAMES,binding,assigned)
    for job,graph in zip([parent]+extracted+assigned,first[1][1:]):required(job,"output_current_bytes",int(graph["private_owned_bytes"]))
    expected={name:graph for name,graph in zip(INPUT_NAMES+OUTPUT_NAMES,first[1])};live=list(INPUT_NAMES+OUTPUT_NAMES)
    inventories=[first];validations=[validation(take,config,OUTPUT_NAMES,first[1],expected,live)]
    second=inventory(take,live,expected);inventories.append(second)
    if first!=second:raise ValueError("initial read-only validation changes loaded BASE or private inputs")
    current=int(first[0]["owned_bytes"])
    def drop(name):
        nonlocal current
        item=take("dropped",name);schema(item,("handle","retained_graphs","loads","workspace_owned_bytes","reserved_bytes"),("handle",));target=expected[name]
        if item["handle"]!=target["handle"] or name not in live:raise ValueError("drop checked generation/name differs or duplicated")
        live.remove(name)
        for key,value in dict(retained_graphs=len(live),loads=1,reserved_bytes=(512+128*sum(n!="source" for n in live))*MIB).items():required(item,key,value)
        after=required(item,"workspace_owned_bytes")
        if not after<current or current-after<int(target.get("private_owned_bytes",0)):raise ValueError("drop releases no actual checked main/private owner")
        current=after
    for name in ("frag_0","frag_1","frag_2"):drop(name)
    validations.append(validation(take,config,OUTPUT_NAMES,second[1],expected,live))
    before=inventory(take,live,expected);inventories.append(before)
    if current!=int(before[0]["owned_bytes"]):raise ValueError("post-extraction drop inventory differs from actual owner releases")
    spr=take("spr","improved");jobs=[take("spr_job",name) for name in IMPROVED];trials=[take("spr_trial",name) for name in IMPROVED for _ in range(8)];spr_science=audit_spr(spr,jobs,trials,config,assigned)
    for name,job in zip(IMPROVED,jobs):expected[name]=dict(handle=job["handle"],kind="anchored_fragment",nodes=job["assigned_nodes"],edges=job["assigned_edges"],mutations=job["assigned_mutations"],private_owned_bytes=job["output_current_bytes"],private_reserved_bytes=job["output_limit_bytes"])
    live=["source","parent_0",*IMPROVED,*OUTPUT_NAMES]
    after=inventory(take,live,expected);inventories.append(after);validations.append(validation(take,config,IMPROVED,after[1],expected,live))
    readonly=inventory(take,live,expected);inventories.append(readonly)
    if after!=readonly:raise ValueError("SPR output validation changes source/input/result ownership")
    current=int(after[0]["owned_bytes"])
    for name in OUTPUT_NAMES:drop(name)
    validations.append(validation(take,config,IMPROVED,readonly[1],expected,live))
    premerge=inventory(take,live,expected);inventories.append(premerge)
    if current!=int(premerge[0]["owned_bytes"]):raise ValueError("assigned-source destruction changes retained BASE/parent/SPR rows")
    fused=config["arm"]=="fused";destination="joined" if fused else "tmp";tag="merge_clades_into" if fused else "merge_clades"
    clades=take(tag,destination);requests=[take(tag+"_request",destination) for _ in range(2)]
    base={key:clades[key] for key in BASE_FIELDS} if fused else None
    clade_science=audit_clades(clades,requests,base,config,binding,[expected[name] for name in IMPROVED[:2]])
    expected[destination]=_output_owner(clades,"5:2");live.append(destination)
    ordinary=ordinary_inputs=ordinary_science=None
    if not fused:
        intermediate=inventory(take,live,expected);inventories.append(intermediate)
        ordinary=take("merged","joined");ordinary_inputs=[take("merge_input","joined") for _ in range(2)]
        ordinary_science=audit_ordinary(ordinary,ordinary_inputs,config,binding,expected["tmp"])
        expected["joined"]=_output_owner(ordinary,"6:2");live.append("joined")
        materialized=inventory(take,live,expected);inventories.append(materialized);current=int(materialized[0]["owned_bytes"]);drop("tmp")
    final=clades if fused else ordinary
    joined=inventory(take,live,expected);inventories.append(joined)
    if not fused and current!=int(joined[0]["owned_bytes"]):raise ValueError("control intermediate drop changes final owner accounting")
    validations.append(validation(take,config,("joined",),joined[1],expected,live))
    joined_readonly=inventory(take,live,expected);inventories.append(joined_readonly)
    if joined!=joined_readonly or joined[1][:5]!=premerge[1]:raise ValueError("merge/result validation alters either BASE/parent/fragment or retained result")
    current=int(joined[0]["owned_bytes"])
    for name in ("source","parent_0",*IMPROVED):drop(name)
    validations.append(validation(take,config,("joined",),joined_readonly[1],expected,live))
    survivor=inventory(take,live,expected);inventories.append(survivor)
    if current!=int(survivor[0]["owned_bytes"]) or survivor[1]!=joined[1][-1:]:raise ValueError("result changes after MAIN BASE and every private input die")
    drop("joined");cleared=inventory(take,live,expected);inventories.append(cleared)
    if current!=int(cleared[0]["owned_bytes"]) or at!=len(rows) or len(rows)!=fixed_recipe()["stdout_lines"][config["arm"]]:raise ValueError("extra/missing effect/response or final owner")
    work=[[{key:job[key] for key in VALIDATION_FIELDS} for job in item[1]] for item in validations]
    if any(work[index]!=work[index+1] for index in (0,2,4)):raise ValueError("same validation role changes after source/owner drops")
    if fused and work[4][0]!={key:clades[key] for key in VALIDATION_FIELDS}:raise ValueError("fused final validation differs from copied complete publication validation")
    for field,checked in (("output_nodes","nodes_checked"),("output_edges","edges_checked")):required(final,field,int(work[4][0][checked]))
    disjoint=required(sample,"total_ns")+required(extraction,"total_ns")+required(fitch,"initialization_ns")+required(fitch,"batch_ns")+required(spr,"total_ns")+required(clades,"total_ns")+(required(ordinary,"total_ns") if ordinary else 0)+sum(required(item[0],"total_ns") for item in validations)
    if disjoint/1e9>float(packet["native_measurements"]["process_wall_seconds"])+1e-6:raise ValueError("disjoint actual wrapper intervals exceed whole CLI process wall")
    return dict(science=science,sample=sample,extraction_batch=extraction,extraction_jobs=extracted,fitch=fitch,fitch_jobs=assigned,fitch_science=fitch_science,
        spr=spr,spr_jobs=jobs,spr_trials=trials,spr_science=spr_science,clades=clades,clade_requests=requests,base=base,clade_science=clade_science,
        ordinary=ordinary,ordinary_inputs=ordinary_inputs,ordinary_science=ordinary_science,final=final,validations=validations,validation_work=work,
        inventories=[item[0] for item in inventories],graphs=[item[1] for item in inventories])


def comparison(proof):
    # Intentionally do NOT compare occurrence/work/physical genome counters
    # between materialized and direct ingestion histories.
    return {key:proof[key] for key in ("science","fitch_science","spr_science")} | dict(
        final_structure={key:proof["final"][key] for key in OUTPUT_FIELDS},
        final_validation={key:proof["validation_work"][4][0][key] for key in ("tree_fast_path","nodes_checked","edges_checked")})


def measurement_row(config,packet,proof):
    clades,ordinary=proof["clades"],proof["ordinary"]
    mergers=[clades]+([ordinary] if ordinary else [])
    return config|packet["native_measurements"]|dict(sample_batch_ns=proof["sample"]["batch_ns"],extract_batch_ns=proof["extraction_batch"]["total_ns"],
        fitch_batch_ns=proof["fitch"]["batch_ns"],spr_total_ns=proof["spr"]["total_ns"],merge_pipeline_ns=sum(required(item,"total_ns") for item in mergers),
        clade_merge_ns=clades["total_ns"],ordinary_merge_ns=ordinary["total_ns"] if ordinary else 0,snapshot_count=len(mergers),
        snapshot_ns=required(clades,"merge_snapshot_ns")+(required(ordinary,"snapshot_ns") if ordinary else 0),clade_base_add_ns=proof["base"]["base_add_ns"] if proof["base"] else 0,
        clade_anchor_add_total_ns=sum(required(item,"add_ns") for item in proof["clade_requests"]),**{key:proof["final"][key] for key in OUTPUT_FIELDS},
        joined_validation_before_ns=proof["validations"][4][0]["batch_ns"],joined_validation_survivor_ns=proof["validations"][5][0]["batch_ns"],
        joined_current_bytes=proof["final"]["output_current_bytes"],temporary_current_bytes=clades["output_current_bytes"] if ordinary else 0,
        merger_peak_max_bytes=max(required(item,"merger_peak_bytes") for item in mergers),merge_output_peak_max_bytes=max(required(item,"output_peak_bytes") for item in mergers),
        merge_allocations_sum=sum(required(item,prefix+"_allocations") for item in mergers for prefix in (("controller","merger","output") if item is clades else ("merger","output"))),
        merge_tracked_copy_sum_bytes=sum(required(item,prefix+"_tracked_copy_bytes") for item in mergers for prefix in (("controller","merger","output") if item is clades else ("merger","output"))),
        final_main_bytes=proof["inventories"][-1]["main_owned_bytes"])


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
        binding=input_binding(args.input);recipe=fixed_recipe();scripts={arm:stdin_source(binding["source"]["path"],arm) for arm in ("control","fused")}
        output.parent.mkdir(parents=True,exist_ok=True)
        manifest=dict(schema=SCHEMA,status="prepared",started_utc=datetime.now(timezone.utc).isoformat(),recipe=recipe,configurations=CONFIGURATIONS,
            executables=executables,sources=sources,input_binding=binding,observations=[],raw_records=0,platform=platform.platform(),cpu_affinity=sorted(os.sched_getaffinity(0)),
            proof_policy="ZERO exports: same actual parent/Fitch/SPR reports and ordered independent variants. Check all owners/ABA/drop-surviving final validation; compare copied final geometry/science, NOT archival occurrence equality or full graph bytes/biology (tiny native controls own stronger proof)",
            measurement_policy="ONE fresh whole CLI per arm/backing/P1/P4, eight children; control alone owns tmp and second complete merge/snapshot; fused adds MAIN-owned BASE in same temporary merger. Serial merge workers_used1 at P4. Timers nested, owner peak MAX not sum/simultaneousRSS, LIMIT/current/VA/RSS differ. No speed/quality/allocator gate",
            failure_policy="original argv/stdin/stdout/stderr/wait4 flushed externally BEFORE checking; first failure stops, no retry/redraw/overwrite/warmup/preparation/history/20B/PB/state/script exports")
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
            manifest["raw_records"]+=1;raw.write(json.dumps(dict(raw_sequence=manifest["raw_records"],configuration=config,**packet),sort_keys=True)+"\n");raw.flush();save()
            audit_invocation(packet,command,source);proof=audit_stdout(packet,config,binding);common=comparison(proof)
            if reference is not None and common!=reference:raise ValueError("paired canonical copied science/structure/counts differ")
            if reference is None:reference=common
            same_arm=dict(clades=proof["clade_science"],ordinary=proof["ordinary_science"],validation=proof["validation_work"])
            if config["arm"] in per_arm and per_arm[config["arm"]]!=same_arm:raise ValueError("same-arm copied native work differs across backing/workers")
            per_arm[config["arm"]]=same_arm
            manifest["observations"].append(dict(configuration=config,raw_sequence=manifest["raw_records"],**proof));measurements.append(measurement_row(config,packet,proof));save();recheck()
            print(f"verified {config['storage']}-P{config['workers']}-{config['arm']}",flush=True)
        raw.close();raw=None
        with output.open("x",newline="") as stream:
            writer=csv.DictWriter(stream,fieldnames=MEASUREMENT_FIELDS,delimiter="\t");writer.writeheader();writer.writerows({key:row[key] for key in MEASUREMENT_FIELDS} for row in measurements)
        manifest.update(status="complete",completed_utc=datetime.now(timezone.utc).isoformat(),raw_identity=identity(raw_path),output_identity=identity(output));save();print(f"complete: {output}");return 0
    except Exception as failure:
        if raw is not None:raw.close()
        if owned:
            manifest.update(status="failed",failure=str(failure));manifest_path.write_text(json.dumps(manifest,indent=2,sort_keys=True)+"\n")
            failure_path.write_text(json.dumps(dict(error=str(failure),traceback=traceback.format_exc()),indent=2)+"\n")
        print(f"Campaign58 failed: {failure}",file=sys.stderr);return 1


if __name__=="__main__":raise SystemExit(main())
