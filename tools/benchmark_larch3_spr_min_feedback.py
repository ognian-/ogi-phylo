#!/usr/bin/env python3
"""Two frozen functional observations of private baseline-first DAG feedback."""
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

import benchmark_larch3_spr_min_descent as prior
import benchmark_larch3_sample_min as sampling
import benchmark_larch3_merger_prepared as owners
from benchmark_larch3_merger_prepared import MIB,VALIDATION_FIELDS,required,quoted,run_with_input,parse_response,schema,handle,budget
from benchmark_larch3_merger_prepared import audit_invocation,identity,build_identity,source_identity,archived

SCHEMA="ogi-phylo-larch3-private-minimum-feedback-measurement-v1"
CONFIGURATIONS=[dict(storage="chain",workers=w) for w in (1,4)]
fixture_bytes=prior.fixture_bytes

SNAPSHOT_FIELDS=tuple("attempted complete validated nodes edges mutations alleles snapshot_ns validation_ns plan_attempted plan_hit plan_built plan_invalidated plan_valid plan_source_nodes plan_source_edges plan_active_edges plan_mutations plan_bytes plan_prepare_ns plan_total_ns plan_key_ns plan_order_ns plan_clade_ns plan_edge_sort_ns plan_mutation_count_ns plan_emit_ns plan_mutation_write_ns plan_transfer_ns plan_transfer_plan_ns plan_seed_check_ns plan_finalize_ns plan_clade_assignments plan_sort_calls plan_mutation_count_edges plan_mutation_write_edges plan_transfer_calls plan_transfer_roots plan_problem plan_problem_offset validation_tree_fast_path validated_nodes validated_edges validation_leaf_set_nodes validation_leaf_set_index_bytes validation_leaf_union_visits validation_leaf_multiway_calls validation_leaf_multiway_operands validation_leaf_multiway_node_visits validation_leaf_multiway_new_branches validation_leaf_multiway_workspace_bytes validation_genome_branch_visits validation_genome_leaf_visits validation_genome_shared_subtrees_skipped validation_genome_shared_entries_skipped".split())
BUDGET_FIELDS=tuple("limit_bytes current_bytes peak_bytes scratch_peak_bytes allocations tracked_copy_bytes".split())
BATCH_FIELDS=tuple("started workers_requested workers_used submitted succeeded failed cancelled reserved_bytes ns".split())
ASSIGNMENT_FIELDS=tuple("status attempted verified add_attempted added problem problem_offset score ua_score compact_mutations nodes edges mutations alleles assignment_ns add_ns".split())
SUMMARY_FIELDS=tuple("source_slot source_generation result_slot result_generation sample_seed count radius pair_cap max_epochs rounds attempted_rounds completed_rounds reserved_bytes initialized base_attempted base_added published cancelled problem problem_offset initialize_ns base_add_ns total_ns graphs_added source_nodes source_edges duplicate_nodes duplicate_edges add_calls add_successes add_failures add_attempt_ns snapshot_calls snapshot_failures snapshot_clade_assignments snapshot_ns snapshot_transfer_calls snapshot_transfer_roots projection_edges projection_mutations projection_alleles projection_shared_updates initial_attempted initial_complete initial_validated initial_nodes initial_edges initial_mutations initial_alleles initial_snapshot_ns initial_validation_ns initial_plan_attempted initial_plan_hit initial_plan_built initial_plan_invalidated initial_plan_valid initial_plan_source_nodes initial_plan_source_edges initial_plan_active_edges initial_plan_mutations initial_plan_bytes initial_plan_prepare_ns initial_plan_total_ns initial_plan_key_ns initial_plan_order_ns initial_plan_clade_ns initial_plan_edge_sort_ns initial_plan_mutation_count_ns initial_plan_emit_ns initial_plan_mutation_write_ns initial_plan_transfer_ns initial_plan_transfer_plan_ns initial_plan_seed_check_ns initial_plan_finalize_ns initial_plan_clade_assignments initial_plan_sort_calls initial_plan_mutation_count_edges initial_plan_mutation_write_edges initial_plan_transfer_calls initial_plan_transfer_roots initial_plan_problem initial_plan_problem_offset initial_validation_tree_fast_path initial_validated_nodes initial_validated_edges initial_validation_leaf_set_nodes initial_validation_leaf_set_index_bytes initial_validation_leaf_union_visits initial_validation_leaf_multiway_calls initial_validation_leaf_multiway_operands initial_validation_leaf_multiway_node_visits initial_validation_leaf_multiway_new_branches initial_validation_leaf_multiway_workspace_bytes initial_validation_genome_branch_visits initial_validation_genome_leaf_visits initial_validation_genome_shared_subtrees_skipped initial_validation_genome_shared_entries_skipped controller_limit_bytes controller_current_bytes controller_peak_bytes controller_scratch_peak_bytes controller_allocations controller_tracked_copy_bytes merger_limit_bytes merger_current_bytes merger_peak_bytes merger_scratch_peak_bytes merger_allocations merger_tracked_copy_bytes output_limit_bytes output_current_bytes output_peak_bytes output_scratch_peak_bytes output_allocations output_tracked_copy_bytes".split())
ROUND_FIELDS=tuple("round generation start count attempted completed phase_published baseline_added endpoint_eligible endpoint_added round_total_ns phase_cancelled phase_prepare_ns phase_total_ns minimum_attempted minimum_prepared minimum_cancelled minimum_source_nodes minimum_source_edges minimum_mutations minimum_dp_nodes minimum_dp_edges minimum_dp_clades minimum_payload_bytes minimum_validation_ns minimum_dp_ns minimum_total_ns minimum_budget_current_bytes minimum_budget_peak_bytes minimum_problem minimum_problem_offset source_prepare_ns sampling_ns native_source_current_bytes native_controller_current_bytes baseline_source_current_bytes baseline_controller_current_bytes search_source_current_bytes search_controller_current_bytes publication_source_current_bytes publication_controller_current_bytes runtime_workers_requested runtime_workers_prepared runtime_queue_bytes runtime_stack_bytes runtime_frame_bytes runtime_scope_bytes runtime_control_bytes runtime_aggregate_reserved_bytes runtime_owned_live_bytes runtime_owned_peak_upper_bound_bytes runtime_allocations runtime_tracked_copy_bytes runtime_planned_bytes runtime_reserved_bytes runtime_metadata_bytes runtime_index_bytes runtime_virtual_bytes runtime_prepare_ns sampling_workers_requested sampling_workers_used sampling_submitted sampling_succeeded sampling_failed sampling_cancelled sampling_reserved_bytes sampling_owned_live_bytes sampling_owned_peak_upper_bound_bytes sampling_scratch_peak_upper_bound_bytes sampling_allocations sampling_tracked_copy_bytes sampling_planned_bytes sampling_runtime_reserved_bytes sampling_metadata_bytes sampling_index_bytes sampling_virtual_bytes sampling_prepare_ns sampling_batch_ns baseline_started baseline_workers_requested baseline_workers_used baseline_submitted baseline_succeeded baseline_failed baseline_cancelled baseline_reserved_bytes baseline_ns search_started search_workers_requested search_workers_used search_submitted search_succeeded search_failed search_cancelled search_reserved_bytes search_ns endpoint_started endpoint_workers_requested endpoint_workers_used endpoint_submitted endpoint_succeeded endpoint_failed endpoint_cancelled endpoint_reserved_bytes endpoint_ns snapshot_attempted snapshot_complete snapshot_validated snapshot_nodes snapshot_edges snapshot_mutations snapshot_alleles snapshot_snapshot_ns snapshot_validation_ns snapshot_plan_attempted snapshot_plan_hit snapshot_plan_built snapshot_plan_invalidated snapshot_plan_valid snapshot_plan_source_nodes snapshot_plan_source_edges snapshot_plan_active_edges snapshot_plan_mutations snapshot_plan_bytes snapshot_plan_prepare_ns snapshot_plan_total_ns snapshot_plan_key_ns snapshot_plan_order_ns snapshot_plan_clade_ns snapshot_plan_edge_sort_ns snapshot_plan_mutation_count_ns snapshot_plan_emit_ns snapshot_plan_mutation_write_ns snapshot_plan_transfer_ns snapshot_plan_transfer_plan_ns snapshot_plan_seed_check_ns snapshot_plan_finalize_ns snapshot_plan_clade_assignments snapshot_plan_sort_calls snapshot_plan_mutation_count_edges snapshot_plan_mutation_write_edges snapshot_plan_transfer_calls snapshot_plan_transfer_roots snapshot_plan_problem snapshot_plan_problem_offset snapshot_validation_tree_fast_path snapshot_validated_nodes snapshot_validated_edges snapshot_validation_leaf_set_nodes snapshot_validation_leaf_set_index_bytes snapshot_validation_leaf_union_visits snapshot_validation_leaf_multiway_calls snapshot_validation_leaf_multiway_operands snapshot_validation_leaf_multiway_node_visits snapshot_validation_leaf_multiway_new_branches snapshot_validation_leaf_multiway_workspace_bytes snapshot_validation_genome_branch_visits snapshot_validation_genome_leaf_visits snapshot_validation_genome_shared_subtrees_skipped snapshot_validation_genome_shared_entries_skipped".split())
VIEW_FIELDS=tuple("round generation index id status problem problem_offset selected_nodes selected_edges selected_mutations selected_alleles clades choice_groups rng_draws source_edges_examined selection_signature workspace_bytes payload_copied_bytes plan_ns emit_ns genome_ns finalize_ns sampling_ns validation_nodes validation_edges validation_clades validation_leaves semantics_ns embedding_ns validation_ns retained_bytes".split())
JOB_FIELDS=tuple("round generation index id initialized status search_status publication_status problem problem_offset descent_attempted converged epoch_limit_reached cancelled score_known attempted_epochs completed_epochs committed_epochs initial_score initial_ua_score final_score final_ua_score pairs invalid_pairs scored_pairs improving ties worse query_count initial_nodes initial_edges initial_node_slots initial_edge_slots live_nodes live_edges node_slots edge_slots baseline_ns scan_ns replay_ns topology_validation_ns query_ns descent_total_ns descent_allocations descent_tracked_copy_bytes last_attempted last_baseline_scored last_complete last_incomplete last_selected last_committed last_cancelled last_baseline_score last_baseline_ua_score last_score last_ua_score last_best_score last_best_ua_score last_best_index last_src last_dst last_lca last_pairs last_invalid_pairs last_scored_pairs last_improving last_ties last_worse last_query_count working_attempted working_applied working_rejected working_budget_failures working_local_checks working_ancestor_steps working_live_nodes working_live_edges working_node_slots working_edge_slots working_planned_additional_node_slots working_inventory_growths working_inventory_copied_bytes working_trial_started working_trial_committed working_trial_rolled_back working_planned_bytes working_reserved_bytes working_metadata_bytes working_virtual_bytes working_index_bytes prepare_ns search_ns publication_ns baseline_status baseline_attempted baseline_verified baseline_add_attempted baseline_added baseline_problem baseline_problem_offset baseline_score baseline_ua_score baseline_compact_mutations baseline_nodes baseline_edges baseline_mutations baseline_alleles baseline_assignment_ns baseline_add_ns endpoint_status endpoint_attempted endpoint_verified endpoint_add_attempted endpoint_added endpoint_problem endpoint_problem_offset endpoint_score endpoint_ua_score endpoint_compact_mutations endpoint_nodes endpoint_edges endpoint_mutations endpoint_alleles endpoint_assignment_ns endpoint_add_ns".split())
OWNER_FIELDS=tuple("index working_limit_bytes working_current_bytes working_peak_bytes working_scratch_peak_bytes working_allocations working_tracked_copy_bytes assigned_limit_bytes assigned_current_bytes assigned_peak_bytes assigned_scratch_peak_bytes assigned_allocations assigned_tracked_copy_bytes".split())


def input_binding(path):
    path=archived(path)
    if path.read_bytes()!=fixture_bytes():raise ValueError("frozen literal private-feedback input differs")
    return dict(source=identity(path),reference="AA",reference_bytes=2,nodes=11,edges=12,leaves=5,mutations=11,source_alleles=11,
        states=[list(s) for s in prior.STATES],names={str(k):v.decode("ascii") for k,v in prior.NAMES.items()},edges_literal=[list(e)+[1.0] for e in prior.EDGES],
        canonical_initial_nodes=11,canonical_initial_edges=12,canonical_initial_mutations=11,round_minima=[5,2],round_baseline_scores=[4,2],round_endpoint_scores=[2,2],
        final_nodes=17,final_edges=26,final_mutations=17,represented_stored_costs=[2,4,5,8],
        proof_scope="Independent literal units/actual CLI own full canonical graph/genome/weight/occurrence and trajectory proof. Finite wire proves copied private baseline-first chronology, real aggregate+LAST, evolving canonical minimum5→2, source-free ownership and cross-worker logical equality; no dynamic candidate/epoch rows or independent exported graph bytes.")


def cli_command(workload,config):return prior.cli_command(workload,config)


def stdin_source(path):
    return "\n".join(["load(source,"+quoted(path)+");","objects;","spr_min_feedback(joined,source,1979,3,2,20,3,2);","objects;","drop(source);","validate(joined);",
        "sample_min_many(best,joined,1979,0,3);","objects;","drop(joined);","validate(best_0,best_1,best_2);","objects;",
        "drop(best_0);","drop(best_1);","drop(best_2);","objects;","quit;"])+"\n"


def audit_snapshot(row,prefix,nodes,edges,mutations,hit,built,invalidated,merger_peak):
    for key,value in dict(attempted=1,complete=1,validated=1,nodes=nodes,edges=edges,mutations=mutations,alleles=mutations,
            plan_attempted=1,plan_hit=hit,plan_built=built,plan_invalidated=invalidated,plan_valid=1,plan_source_nodes=nodes,plan_source_edges=edges,
            plan_active_edges=edges,plan_mutations=mutations,plan_clade_assignments=edges*built,plan_sort_calls=built,plan_mutation_count_edges=edges*built,
            plan_mutation_write_edges=edges,plan_transfer_calls=1,plan_transfer_roots=nodes,plan_problem=0,plan_problem_offset=0,
            validation_tree_fast_path=0,validated_nodes=nodes,validated_edges=edges).items():required(row,prefix+key,value)
    if not 8*nodes+32*edges<=required(row,prefix+"plan_bytes")<=merger_peak:raise ValueError("snapshot plan payload/whole MERGE charge differs")
    for field in ("validation_leaf_set_nodes","validation_leaf_set_index_bytes"):
        if required(row,prefix+field)<=0:raise ValueError("full canonical DAG validator did not run")
    if not built:
        for field in ("key","order","clade","edge_sort","mutation_count"):required(row,prefix+"plan_"+field+"_ns",0)
    if sum(required(row,prefix+"plan_"+field+"_ns") for field in ("key","order","clade","edge_sort","mutation_count"))>required(row,prefix+"plan_prepare_ns"):raise ValueError("plan build phase containment differs")
    if required(row,prefix+"plan_prepare_ns")+sum(required(row,prefix+"plan_"+field+"_ns") for field in ("emit","mutation_write","transfer","finalize"))>required(row,prefix+"plan_total_ns") or required(row,prefix+"plan_total_ns")>required(row,prefix+"snapshot_ns"):raise ValueError("snapshot execution phases exceed current wrapper")
    if required(row,prefix+"plan_transfer_plan_ns")>required(row,prefix+"plan_transfer_ns") or required(row,prefix+"plan_seed_check_ns")>required(row,prefix+"plan_finalize_ns"):raise ValueError("nested transfer/finalize scope differs")


def audit_feedback(take,config):
    summary=take("spr_min_feedback","joined");schema(summary,SUMMARY_FIELDS)
    # Wire projection_* copies ONLY first-incoming add_projection_work.
    # BASE projects10 edges/7 records; its2 alternate incoming edges/4 records
    # are separately checked in add_alternative_work, which this wire omits.
    # Nine assigned TREE inputs contribute81 edges/24 records:91/31 reported,
    # not all93 physical input edges/35 records across BOTH work buckets.
    for key,value in dict(source_slot=0,source_generation=1,result_slot=1,result_generation=1,sample_seed=1979,count=3,radius=2,pair_cap=20,max_epochs=3,rounds=2,
            attempted_rounds=2,completed_rounds=2,reserved_bytes=1696*MIB,initialized=1,base_attempted=1,base_added=1,published=1,cancelled=0,problem=0,problem_offset=0,
            graphs_added=10,source_nodes=101,source_edges=93,duplicate_nodes=75,duplicate_edges=67,add_calls=10,add_successes=10,add_failures=0,snapshot_calls=3,snapshot_failures=0,
            snapshot_clade_assignments=38,snapshot_transfer_calls=3,snapshot_transfer_roots=45,projection_edges=91,projection_mutations=31,projection_alleles=31,projection_shared_updates=31).items():required(summary,key,value)
    for prefix,limit,released in (("controller",32,True),("merger",256,True),("output",128,False)):budget(summary,prefix,limit*MIB,released)
    audit_snapshot(summary,"initial_",11,12,11,0,1,0,required(summary,"merger_peak_bytes"))
    rounds=[];allviews=[];alljobs=[]
    for r in range(2):
        row=take("spr_feedback_round","joined");schema(row,ROUND_FIELDS);rounds.append(row)
        for key,value in dict(round=r,generation=r,start=r*3,count=3,attempted=1,completed=1,phase_published=0,baseline_added=3,endpoint_eligible=3*(r==0),endpoint_added=3*(r==0),phase_cancelled=0,
                minimum_attempted=1,minimum_prepared=1,minimum_cancelled=0,minimum_source_nodes=(11,17)[r],minimum_source_edges=(12,26)[r],minimum_mutations=(5,2)[r],
                minimum_dp_nodes=(11,17)[r],minimum_dp_edges=(12,26)[r],minimum_dp_clades=(11,23)[r],minimum_payload_bytes=(88,136)[r],minimum_problem=0,minimum_problem_offset=0,
                runtime_workers_requested=config["workers"],runtime_workers_prepared=config["workers"],sampling_workers_requested=config["workers"],sampling_workers_used=config["workers"],sampling_submitted=3,sampling_succeeded=3,sampling_failed=0,sampling_cancelled=0).items():required(row,key,value)
        if not required(row,"minimum_payload_bytes")<=required(row,"minimum_budget_current_bytes")<=required(row,"minimum_budget_peak_bytes")<=required(summary,"controller_peak_bytes"):raise ValueError("actual minimum preparation payload/owner envelope differs")
        for key in ("aggregate_reserved_bytes","owned_live_bytes","owned_peak_upper_bound_bytes","allocations","tracked_copy_bytes","index_bytes"):required(row,"runtime_"+key,0)
        for key in ("queue_bytes","stack_bytes","frame_bytes","scope_bytes","control_bytes","planned_bytes","reserved_bytes","metadata_bytes"):
            if not 0<required(row,"runtime_"+key)<=required(summary,"controller_peak_bytes"):raise ValueError("actual reused executor charge absent")
        required(row,"sampling_prepare_ns",required(row,"runtime_prepare_ns"))
        source=required(row,"native_source_current_bytes")
        if not 0<source<=required(summary,"output_peak_bytes"):raise ValueError("private generation source CURRENT outside its one lifetime budget")
        for phase in ("baseline","search"):
            required(row,phase+"_source_current_bytes",source)
        if not 0<required(row,"baseline_controller_current_bytes")==required(row,"search_controller_current_bytes")<required(row,"native_controller_current_bytes")<=required(summary,"controller_peak_bytes"):raise ValueError("source DP/view retirement or shared controller CURRENT differs")
        required(row,"sampling_reserved_bytes",source+required(row,"native_controller_current_bytes")+3*128*MIB)
        for phase in ("baseline","search","endpoint"):
            active=phase!="endpoint" or r==0
            if not active:
                for field in BATCH_FIELDS:required(row,phase+"_"+field,0)
                for field in ("publication_source_current_bytes","publication_controller_current_bytes"):required(row,field,0)
                continue
            for key,value in dict(started=1,workers_requested=config["workers"],workers_used=min(3,config["workers"]),submitted=3,succeeded=3,failed=0,cancelled=0).items():required(row,phase+"_"+key,value)
            sourcekey="publication" if phase=="endpoint" else phase
            required(row,sourcekey+"_source_current_bytes",source);required(row,sourcekey+"_controller_current_bytes",required(row,"search_controller_current_bytes"))
            required(row,phase+"_reserved_bytes",source+required(row,sourcekey+"_controller_current_bytes")+3*256*MIB)
        views=[];jobs=[]
        for i in range(3):
            view=take("spr_feedback_view","joined");schema(view,VIEW_FIELDS)
            for key,value in dict(round=r,generation=r,index=i,id=r*3+i,status=2,problem=0,problem_offset=0,selected_nodes=10,selected_edges=9,selected_mutations=(5,2)[r],selected_alleles=(5,2)[r],
                    clades=9,choice_groups=0,rng_draws=0,source_edges_examined=(10,11)[r],workspace_bytes=(352,544)[r],payload_copied_bytes=0,emit_ns=0,genome_ns=0,finalize_ns=0,
                    validation_nodes=10,validation_edges=9,validation_clades=9,validation_leaves=5).items():required(view,key,value)
            if not required(view,"workspace_bytes")<=required(view,"retained_bytes")<=128*MIB or required(view,"plan_ns")>required(view,"sampling_ns") or required(view,"sampling_ns")+required(view,"validation_ns")>required(row,"sampling_batch_ns") or required(view,"semantics_ns")+required(view,"embedding_ns")>required(view,"validation_ns"):raise ValueError("private minimum view work/timing differs")
            views.append(view)
        required(row,"sampling_owned_live_bytes",source+required(row,"native_controller_current_bytes")+sum(required(view,"retained_bytes") for view in views))
        for i in range(3):
            job=take("spr_feedback_job","joined");schema(job,JOB_FIELDS)
            for key,value in dict(round=r,generation=r,index=i,id=r*3+i,initialized=1,status=2,search_status=2,publication_status=2*(r==0),problem=0,problem_offset=0,descent_attempted=1,converged=1,epoch_limit_reached=0,cancelled=0,score_known=1,
                    attempted_epochs=(3,1)[r],completed_epochs=(3,1)[r],committed_epochs=(2,0)[r],initial_score=(4,2)[r],initial_ua_score=0,final_score=2,final_ua_score=0,pairs=(60,20)[r],invalid_pairs=(24,8)[r],scored_pairs=(36,12)[r],
                    improving=(4,0)[r],ties=(20,4)[r],worse=(12,8)[r],query_count=(39,13)[r],initial_nodes=10,initial_edges=9,initial_node_slots=10,initial_edge_slots=9,live_nodes=10,live_edges=9,node_slots=(48,22)[r],edge_slots=(161,57)[r],
                    last_attempted=1,last_baseline_scored=1,last_complete=1,last_incomplete=0,last_selected=0,last_committed=0,last_cancelled=0,last_baseline_score=2,last_baseline_ua_score=0,last_score=2,last_ua_score=0,last_best_score=2,last_best_ua_score=0,
                    last_best_index=(1<<64)-1,last_src=(1<<64)-1,last_dst=(1<<64)-1,last_lca=(1<<64)-1,last_pairs=20,last_invalid_pairs=8,last_scored_pairs=12,last_improving=0,last_ties=4,last_worse=8,last_query_count=13,
                    working_attempted=(62,20)[r],working_applied=(38,12)[r],working_rejected=(24,8)[r],working_budget_failures=0,working_local_checks=(38,12)[r],working_live_nodes=10,working_live_edges=9,working_node_slots=(48,22)[r],working_edge_slots=(161,57)[r],
                    working_planned_additional_node_slots=63,working_inventory_growths=0,working_inventory_copied_bytes=0,working_trial_started=(38,12)[r],working_trial_committed=(2,0)[r],working_trial_rolled_back=(36,12)[r]).items():required(job,key,value)
            for assignment in ("baseline","endpoint"):
                active=assignment=="baseline" or r==0
                if not active:
                    for key in ASSIGNMENT_FIELDS:required(job,assignment+"_"+key,0)
                    required(job,"publication_ns",0)
                    continue
                score=(4,2)[r] if assignment=="baseline" else 2
                for key,value in dict(status=2,attempted=1,verified=1,add_attempted=1,added=1,problem=0,problem_offset=0,score=score,ua_score=0,compact_mutations=(5,2)[r],nodes=10,edges=9,mutations=score,alleles=score).items():required(job,assignment+"_"+key,value)
                if required(job,assignment+"_assignment_ns")>required(row,assignment+"_ns"):raise ValueError("one assignment exceeds joined phase")
            if required(job,"prepare_ns")>required(row,"phase_prepare_ns") or required(job,"search_ns")!=required(job,"descent_total_ns") or required(job,"search_ns")>required(row,"search_ns") or required(job,"publication_ns")>required(row,"endpoint_ns"):raise ValueError("job phases exceed actual joined scopes")
            if sum(required(job,key) for key in ("baseline_ns","scan_ns","replay_ns"))>required(job,"descent_total_ns") or required(job,"topology_validation_ns")>required(job,"replay_ns") or required(job,"query_ns")>required(job,"baseline_ns")+required(job,"scan_ns"):raise ValueError("nested descent timing differs")
            jobs.append(job)
        if required(row,"minimum_validation_ns")+required(row,"minimum_dp_ns")>required(row,"minimum_total_ns") or required(row,"minimum_total_ns")>required(row,"source_prepare_ns") or required(row,"sampling_batch_ns")>required(row,"sampling_ns") or required(row,"source_prepare_ns")+required(row,"sampling_ns")>required(row,"phase_prepare_ns"):raise ValueError("real per-round preparation containment differs")
        # runtime_prepare_ns is copied from ONE executor initialized OUTSIDE the
        # round; it is deliberately not summed/contained in phase_prepare_ns.
        active=sum(required(row,key) for key in ("phase_prepare_ns","baseline_ns","search_ns","endpoint_ns"))+sum(required(j,key) for j in jobs for key in ("baseline_add_ns","endpoint_add_ns"))
        if active>required(row,"phase_total_ns") or required(row,"phase_total_ns")+required(row,"snapshot_snapshot_ns")+required(row,"snapshot_validation_ns")>required(row,"round_total_ns"):raise ValueError("disjoint private-round work exceeds wrapper")
        audit_snapshot(row,"snapshot_",17,26,17,r==1,r==0,r==0,required(summary,"merger_peak_bytes"))
        allviews.append(views);alljobs.append(jobs)
    for key in (field for field in ROUND_FIELDS if field.startswith("runtime_")):
        if rounds[0][key]!=rounds[1][key]:raise ValueError("one reused runtime was reported as different owners")
    ownerrows=[]
    for i in range(3):
        owner=take("spr_feedback_owner","joined");schema(owner,OWNER_FIELDS);required(owner,"index",i)
        for prefix in ("working","assigned"):budget(owner,prefix,128*MIB,True)
        for r in range(2):
            if required(allviews[r][i],"retained_bytes")>required(owner,"working_peak_bytes") or required(alljobs[r][i],"descent_allocations")>required(owner,"working_allocations")+required(owner,"assigned_allocations") or required(alljobs[r][i],"descent_tracked_copy_bytes")>required(owner,"working_tracked_copy_bytes")+required(owner,"assigned_tracked_copy_bytes"):raise ValueError("nested observations exceed lifetime owner")
        ownerrows.append(owner)
    snapshot_rows=[(summary,"initial_")]+[(r,"snapshot_") for r in rounds]
    # snapshot_plan_account starts BEFORE preflight and is destroyed AFTER
    # snapshot_account. Its copied total encloses the legacy successful native
    # aggregate; BOTH nest in the outer resident snapshot call (not vice versa).
    plan_total=sum(required(row,prefix+"plan_total_ns") for row,prefix in snapshot_rows)
    wrapper_total=sum(required(row,prefix+"snapshot_ns") for row,prefix in snapshot_rows)
    if not required(summary,"snapshot_ns")<=plan_total<=wrapper_total:raise ValueError("native snapshot scopes differ")
    disjoint=required(summary,"initialize_ns")+required(summary,"base_add_ns")+required(summary,"initial_snapshot_ns")+required(summary,"initial_validation_ns")+required(rounds[0],"runtime_prepare_ns")+sum(required(r,"round_total_ns") for r in rounds)
    if disjoint>required(summary,"total_ns"):raise ValueError("whole feedback interval excludes real disjoint work")
    return dict(summary=summary,rounds=rounds,views=allviews,jobs=alljobs,owners=ownerrows)


def audit_stdout(packet,config,binding):
    if config not in CONFIGURATIONS:raise ValueError("configuration outside frozen feedback pair")
    if packet["returncode"] or packet["timed_out"]:raise RuntimeError("original private feedback CLI failed: "+packet["stderr"])
    if packet["stderr"]:raise ValueError("successful private feedback emitted diagnostics")
    for key in ("process_wall_seconds","peak_rss_kib","user_seconds","system_seconds"):
        value=float(packet["native_measurements"].get(key,"nan"))
        if not math.isfinite(value) or value<0:raise ValueError("actual wait4 observation missing/nonfinite")
    rows=[parse_response(line) for line in packet["stdout"].splitlines()];at=0;live={};inventories=[];graphs=[];current=0
    def take(tag,name=None):
        nonlocal at
        if at==len(rows) or rows[at][:2]!=(tag,name):raise ValueError("unexpected/missing feedback response "+tag+" "+str(name))
        row=rows[at][2];at+=1;return row
    def inventory(released=False):
        nonlocal current
        row=take("objects");schema(row,owners.OBJECT_FIELDS);private_count=sum(name!="source" for name in live)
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
    feedback=audit_feedback(take,config);s=feedback["summary"]
    live["joined"]=dict(handle="1:1",kind="merged_result",nodes=17,edges=26,mutations=17,private_owned_bytes=s["output_current_bytes"],private_reserved_bytes=s["output_limit_bytes"])
    inventory();drop("source")
    validations=[sampling.validation(take,config,("joined",),graphs[-1],live,640)];required(validations[0][1][0],"tree_fast_path",0)
    minimum=take("sample_min_many","best");schema(minimum,sampling.MINIMUM_FIELDS,("source",))
    if minimum["source"]!="1:1":raise ValueError("survivor sampler source differs")
    for key,value in dict(seed=1979,start=0,count=3,published=3,reserved_bytes=1056*MIB,source_prepared=1,cancelled=0,workers_requested=config["workers"],workers_used=config["workers"],submitted=3,succeeded=3,failed=0,cancelled_jobs=0,
            minimum_attempted=1,minimum_prepared=1,minimum_cancelled=0,minimum_source_nodes=17,minimum_source_edges=26,minimum_mutations=2,minimum_dp_nodes=17,minimum_dp_edges=26,minimum_dp_clades=23,minimum_payload_bytes=136,
            minimum_problem=0,minimum_problem_offset=0,native_source_current_bytes=required(s,"output_current_bytes")).items():required(minimum,key,value)
    budget(minimum,"controller",32*MIB,True)
    required(minimum,"native_controller_current_bytes",required(minimum,"minimum_budget_current_bytes"))
    if not 136<=required(minimum,"minimum_budget_current_bytes")<=required(minimum,"minimum_budget_peak_bytes")<=required(minimum,"controller_peak_bytes"):raise ValueError("survivor DP owner/payload bound differs")
    if required(minimum,"minimum_validation_ns")+required(minimum,"minimum_dp_ns")>required(minimum,"minimum_total_ns") or required(minimum,"minimum_total_ns")>required(minimum,"source_prepare_ns") or sum(required(minimum,k) for k in ("source_prepare_ns","batch_prepare_ns","batch_ns"))>required(minimum,"total_ns"):raise ValueError("survivor sampler timers differ")
    samples=[]
    for i,destination in enumerate(("0:2","2:1","3:1")):
        name="best_"+str(i);job=take("sample_min_job",name);schema(job,("id","handle")+sampling.sampling.JOB_FIELDS,("handle",))
        if job["handle"]!=destination:raise ValueError("survivor output ABA differs")
        for key,value in dict(id=i,status=2,problem=0,problem_offset=0,selected_nodes=10,selected_edges=9,selected_mutations=2,selected_alleles=2,clades=9,choice_groups=0,rng_draws=0,source_edges_examined=11,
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
    if at!=len(rows) or len(rows)!=49 or [int(r["graphs"]) for r in inventories]!=[1,2,4,3,0]:raise ValueError("frozen private-feedback lifecycle count differs")
    required(inventories[-1],"main_owned_bytes",192)
    disjoint=required(s,"total_ns")+required(minimum,"total_ns")+sum(required(v[0],"total_ns") for v in validations)
    if disjoint/1e9>float(packet["native_measurements"]["process_wall_seconds"]):raise ValueError("disjoint workflow intervals exceed actual CLI wall")
    return dict(feedback=feedback,minimum=minimum,samples=samples,validations=validations,inventories=inventories,graphs=graphs,inferred_survivor_runtime_bytes=residual)


def comparison(proof):
    def logical(row):
        return {k:v for k,v in row.items() if not k.endswith("_ns") and not any(part in k for part in ("bytes","allocations","workers")) and k not in ("peak_active_job_lifetimes","source","handle")}
    fb=proof["feedback"]
    return dict(summary=logical(fb["summary"]),rounds=[logical(r) for r in fb["rounds"]],views=[[logical(v) for v in vs] for vs in fb["views"]],jobs=[[logical(j) for j in js] for js in fb["jobs"]],
        samples=[logical(j) for j in proof["samples"]],validation=[[{k:j[k] for k in VALIDATION_FIELDS} for j in v[1]] for v in proof["validations"]])


MEASUREMENT_FIELDS=tuple("storage workers process_wall_seconds peak_rss_kib user_seconds system_seconds feedback_ns initialize_ns base_add_ns round_prepare_ns source_prepare_ns baseline_batch_ns baseline_add_ns search_ns endpoint_batch_ns endpoint_add_ns snapshot_ns snapshot_validation_ns sampling_ns minimum_dp_ns runtime_prepare_once_ns baseline_ingestions endpoint_ingestions graphs_added attempted_epochs completed_epochs committed_epochs pairs invalid_pairs scored_pairs query_count source_nodes source_edges output_nodes output_edges output_mutations controller_peak_bytes merger_peak_bytes generation_current_bytes generation_peak_bytes working_peak_sum_bytes assigned_peak_sum_bytes allocations tracked_copy_bytes snapshot_builds snapshot_hits workspace_feedback_admission_bytes survivor_sample_ns survivor_validation_ns final_main_bytes".split())


def measurement_row(config,packet,proof):
    fb=proof["feedback"];s=fb["summary"];rs=fb["rounds"];js=[j for group in fb["jobs"] for j in group];own=fb["owners"]
    total=lambda key:sum(required(j,key) for j in js)
    owner_total=lambda key:sum(required(o,key) for o in own)
    snapshots=[(s,"initial_")]+[(r,"snapshot_") for r in rs]
    return config|packet["native_measurements"]|dict(feedback_ns=s["total_ns"],initialize_ns=s["initialize_ns"],base_add_ns=s["base_add_ns"],round_prepare_ns=sum(required(r,"phase_prepare_ns") for r in rs),source_prepare_ns=sum(required(r,"source_prepare_ns") for r in rs),
        baseline_batch_ns=sum(required(r,"baseline_ns") for r in rs),baseline_add_ns=total("baseline_add_ns"),search_ns=sum(required(r,"search_ns") for r in rs),endpoint_batch_ns=sum(required(r,"endpoint_ns") for r in rs),endpoint_add_ns=total("endpoint_add_ns"),
        snapshot_ns=sum(required(r,p+"snapshot_ns") for r,p in snapshots),snapshot_validation_ns=sum(required(r,p+"validation_ns") for r,p in snapshots),sampling_ns=sum(required(r,"sampling_ns") for r in rs),minimum_dp_ns=sum(required(r,"minimum_dp_ns") for r in rs),runtime_prepare_once_ns=rs[0]["runtime_prepare_ns"],
        baseline_ingestions=sum(required(r,"baseline_added") for r in rs),endpoint_ingestions=sum(required(r,"endpoint_added") for r in rs),graphs_added=s["graphs_added"],**{k:total(k) for k in ("attempted_epochs","completed_epochs","committed_epochs","pairs","invalid_pairs","scored_pairs","query_count")},
        source_nodes=s["source_nodes"],source_edges=s["source_edges"],output_nodes=rs[-1]["snapshot_nodes"],output_edges=rs[-1]["snapshot_edges"],output_mutations=rs[-1]["snapshot_mutations"],
        controller_peak_bytes=s["controller_peak_bytes"],merger_peak_bytes=s["merger_peak_bytes"],generation_current_bytes=s["output_current_bytes"],generation_peak_bytes=s["output_peak_bytes"],working_peak_sum_bytes=owner_total("working_peak_bytes"),assigned_peak_sum_bytes=owner_total("assigned_peak_bytes"),
        allocations=sum(required(s,p+"_allocations") for p in ("controller","merger","output"))+owner_total("working_allocations")+owner_total("assigned_allocations"),
        tracked_copy_bytes=sum(required(s,p+"_tracked_copy_bytes") for p in ("controller","merger","output"))+owner_total("working_tracked_copy_bytes")+owner_total("assigned_tracked_copy_bytes"),
        snapshot_builds=sum(required(r,p+"plan_built") for r,p in snapshots),snapshot_hits=sum(required(r,p+"plan_hit") for r,p in snapshots),workspace_feedback_admission_bytes=s["reserved_bytes"],
        survivor_sample_ns=proof["minimum"]["total_ns"],survivor_validation_ns=sum(required(v[0],"total_ns") for v in proof["validations"]),final_main_bytes=proof["inventories"][-1]["main_owned_bytes"])


def fixed_recipe():
    return dict(children=2,storage="chain",workers=[1,4],sample_seed=1979,count=3,radius=2,pair_cap=20,max_epochs=3,rounds=2,logical_ids=[[0,1,2],[3,4,5]],
        commands_per_child=16,responses_per_child=49,validation_jobs_per_child=4,inventory_graph_counts=[1,2,4,3,0],source_handle="0:1",result_handle="1:1",sample_handles=["0:2","2:1","3:1"],
        seeded_inputs=1,baseline_assignments=6,baseline_ingestions=6,endpoint_assignments=3,endpoint_ingestions=3,ordinary_ingestions=10,canonical_snapshots=3,
        round_minima=[5,2],round_baseline_scores=[4,2],round_endpoint_scores=[2,2],round_committed_epochs_per_job=[2,0],canonical_round0=True,baseline_first=True,
        source_nodes=11,source_edges=12,source_mutations=11,output_nodes=17,output_edges=26,output_mutations=17,world_costs=[2,4,5,8],
        main_bytes=512*MIB,parser_bytes=16*MIB,controller_bytes=32*MIB,merge_bytes=256*MIB,working_bytes=128*MIB,output_bytes=128*MIB,score_bytes=128*MIB,aggregate_bytes=2048*MIB,
        feedback_admission_bytes=1696*MIB,minimum_admission_bytes=1056*MIB,validation_admission_bytes=[800*MIB,1312*MIB],validation_scratch_bytes=128*MIB,
        sampling_pool_workers=[1,4],effective_joined_workers=[1,3],tile_sites=16,max_search_nodes=32768,max_search_leaves=16384,max_active_sites=1000000,max_node_site_work=1000000000,max_fitch_journal_entries=1000000,
        pb_exports=0,state_exports=0,script_exports=0,warmups=0,preparation_children=0,retries=0,history_walks=0,runs_20B=0,timeout_seconds=300,address_space_bytes=256<<30,
        proof_scope="Small genuine evolving DAG: private canonical source before round0 and after both rounds, no stale raw BASE. Baseline-first six complete verified ingestions, three improved endpoints, no duplicate round2 endpoint. Final17N26E17M/worldcosts2,4,5,8; min-owned survivors10N9E2M. Aggregate+LAST wire is not full dynamic trajectory or independent full output genome proof.",
        cost_scope="One fresh chain/P1/P4 functional pair, not scaling/timing/allocator ranking. Nine actual assigned-tree contributions plus BASE once; only final DAG public, one free destination. Native CURRENT and private LIMIT admissions differ from full held-workspace quotas. Count WHOLE controller/merge/generation/working/assigned owner histories ONCE, not cumulative per-round prefix/phase/query observations. Sampling pool4 serves3jobs; joined work/validators clamp3. No timing/biology win gate.")


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    for key in ("workload","runner","output"):parser.add_argument("--"+key,type=Path,required=True)
    parser.add_argument("--input",type=Path)
    for key,default in (("source",Path(__file__).resolve().parents[1]),("libogi-source",Path("/home/ogi-agent/github/libogi")),("ckit-source",Path("/home/ogi-agent/github/ckit"))):parser.add_argument("--"+key,type=Path,default=default)
    args=parser.parse_args();manifest=raw=None;owned=False
    try:
        output=archived(args.output);manifest_path,raw_path,failure_path=(Path(str(output)+suffix) for suffix in (".manifest.json",".runs.jsonl.gz",".failure.json"))
        if any(path.exists() for path in (output,manifest_path,raw_path,failure_path)):raise ValueError("epoch exists; retain original attempts and choose fresh paths")
        input_path=archived(args.input or output.parent/"campaign73-feedback-fixture.native.pb")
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
            if common is not None and science!=common:raise ValueError("private feedback copied logical science differs")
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
        print(f"Campaign73 failed: {failure}",file=sys.stderr);return 1


if __name__=="__main__":raise SystemExit(main())
