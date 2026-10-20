#!/usr/bin/env python3
"""Campaign43: direct resident API point/stream final-Fitch comparison.

Eight fixed children, point serial science controls, actual policy work kept
separate. Typed feedback/replay is tiny-test scope; no native large replay.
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
from benchmark_loaders import build_identity, source_identity
from benchmark_spr import identity, run_command

ARCHIVE = Path("/home/ogi-agent/github/ogi-phylo-results")
INPUT = Path("/home/ogi-agent/github/ogi-phylo/build/workloads/campaign4/real-10k.native.pb")
INPUT_BYTES = 956827
INPUT_SHA256 = "6a6dcf1723af523d406a11b048ecb144993e88938c1bc9d28861351483fef9a8"
SCHEMA = "ogi-phylo-larch3-fitch-stream-measurement-v1"
MIB = 1 << 20
MASK = (1 << 64)-1
NO_SLOT = (1 << 32)-1
CONFIGURATIONS = [dict(dataset="real10k",storage=storage,workers=workers,fitch_genome_access=policy)
    for storage in ("chain","cdra") for workers in (1,4) for policy in ("point","stream")]
ARTIFACTS = ("jobs.tsv","trials.tsv","lifecycle.tsv")
PHASES = ("before-spr","after-spr","inputs-dropped","cleared")
NAMES = ("source","tree","out_0","out_1","out_2","out_3")
GRAPH_FIELDS = ("slot","generation","kind","nodes","edges","mutations","load","private_current","private_limit","private_allocations","private_copies")
COUNTERS = ("objects","loads","inspections","main_current","main_limit","main_peak","main_allocations","main_copies",
    "private_current","private_reserved","private_peak_sum","private_allocations","private_copies","owned","reserved","aggregate","has_run")
SUMMARY_FIELDS = ("seed","start","trials","count","published","reserved_bytes","cancelled","runtime_workers_requested","runtime_workers_prepared","runtime_queue_bytes","runtime_stack_bytes","runtime_frame_bytes","runtime_scope_bytes","runtime_control_bytes","runtime_aggregate_reserved_bytes","runtime_owned_live_bytes","runtime_owned_peak_upper_bound_bytes","runtime_allocations","runtime_tracked_copy_bytes","runtime_planned_bytes","runtime_reserved_bytes","runtime_metadata_bytes","runtime_index_bytes","runtime_virtual_bytes","runtime_prepare_ns","search_started","search_workers_requested","search_workers_used","search_submitted","search_succeeded","search_failed","search_cancelled","search_reserved_bytes","search_ns","publication_started","publication_workers_requested","publication_workers_used","publication_submitted","publication_succeeded","publication_failed","publication_cancelled","publication_reserved_bytes","publication_ns","prepare_ns","total_ns","controller_limit_bytes","controller_current_bytes","controller_peak_bytes","controller_scratch_peak_bytes","controller_allocations","controller_tracked_copy_bytes",)
JOB_FIELDS = ("initialized","status","search_status","publication_status","problem","problem_offset","initial_score","initial_ua_score","final_score","final_ua_score","initial_rng_state","final_rng_state","initial_node_slots","initial_edge_slots","completed_trials","accepted","ties","worse","query_count","exhausted","initial_nodes","initial_edges","initial_leaves","initial_active_sites","initial_tiles","initial_dp_passes","initial_node_site_cells","initial_edge_site_cells","initial_leaf_lookups","initial_leaf_point_lookups","initial_leaf_cursor_initializations","initial_leaf_cursor_advances","initial_leaf_cursor_entries","initial_workspace_bytes","initial_query_node_slots","initial_query_edge_slots","initial_leaf_cursor_record_bytes","initial_leaf_cursor_capacity","initial_leaf_cursor_workspace_bytes","initial_genome_branch_visits","initial_genome_leaf_visits","initial_genome_shared_subtrees_skipped","initial_genome_shared_entries_skipped","initial_leaf_projection_branch_visits","initial_leaf_projection_leaf_visits","initial_leaf_projection_shared_subtrees_skipped","initial_leaf_projection_shared_entries_skipped","working_attempted","working_applied","working_rejected","working_budget_failures","working_local_checks","working_ancestor_steps","working_live_nodes","working_live_edges","working_node_slots","working_edge_slots","working_planned_additional_node_slots","working_inventory_growths","working_inventory_copied_bytes","working_trial_started","working_trial_committed","working_trial_rolled_back","working_planned_bytes","working_reserved_bytes","working_metadata_bytes","working_virtual_bytes","working_index_bytes","compact_nodes","compact_edges","compact_mutations","compact_remap_bytes","compact_payload_copied_bytes","compact_count_edges","compact_write_edges","compact_ns","compact_strings","compact_samples","compact_annotations","compact_count_branch_visits","compact_count_leaf_visits","compact_count_shared_subtrees_skipped","compact_count_shared_entries_skipped","compact_write_branch_visits","compact_write_leaf_visits","compact_write_shared_subtrees_skipped","compact_write_shared_entries_skipped","assigned_nodes","assigned_edges","assigned_leaves","assigned_active_sites","publication_source_score","publication_source_ua_score","assigned_score","assigned_ua_score","assigned_mutations","assigned_alleles","assigned_tiles","assigned_dp_passes","assigned_node_site_cells","assigned_edge_site_cells","assigned_leaf_lookups","assigned_workspace_bytes","assigned_payload_copied_bytes","assigned_ns","assigned_genome_branch_visits","assigned_genome_leaf_visits","assigned_genome_shared_subtrees_skipped","assigned_genome_shared_entries_skipped","validation_nodes","validation_edges","validation_leaves","validation_active_sites","validation_score","validation_ua_score","validation_node_site_cells","validation_edge_site_cells","validation_ns","validation_tiles","validation_workspace_bytes","validation_genome_branch_visits","validation_genome_leaf_visits","validation_genome_shared_subtrees_skipped","validation_genome_shared_entries_skipped","working_limit_bytes","working_current_bytes","working_peak_bytes","working_scratch_peak_bytes","working_allocations","working_tracked_copy_bytes","output_limit_bytes","output_current_bytes","output_peak_bytes","output_scratch_peak_bytes","output_allocations","output_tracked_copy_bytes","prepare_ns","search_ns","publication_ns","assigned_leaf_projection_cells","assigned_leaf_projection_point_lookups","assigned_leaf_projection_cursor_initializations","assigned_leaf_projection_cursor_advances","assigned_leaf_projection_cursor_entries","assigned_leaf_projection_cursor_record_bytes","assigned_leaf_projection_cursor_capacity","assigned_leaf_projection_cursor_workspace_bytes","assigned_leaf_projection_genome_branch_visits","assigned_leaf_projection_genome_leaf_visits","assigned_leaf_projection_genome_shared_subtrees_skipped","assigned_leaf_projection_genome_shared_entries_skipped","validation_leaf_projection_cells","validation_leaf_projection_point_lookups","validation_leaf_projection_cursor_initializations","validation_leaf_projection_cursor_advances","validation_leaf_projection_cursor_entries","validation_leaf_projection_cursor_record_bytes","validation_leaf_projection_cursor_capacity","validation_leaf_projection_cursor_workspace_bytes","validation_leaf_projection_genome_branch_visits","validation_leaf_projection_genome_leaf_visits","validation_leaf_projection_genome_shared_subtrees_skipped","validation_leaf_projection_genome_shared_entries_skipped","validation_candidate_projection_cells","validation_candidate_projection_point_lookups","validation_candidate_projection_cursor_initializations","validation_candidate_projection_cursor_advances","validation_candidate_projection_cursor_entries","validation_candidate_projection_cursor_record_bytes","validation_candidate_projection_cursor_capacity","validation_candidate_projection_cursor_workspace_bytes","validation_candidate_projection_genome_branch_visits","validation_candidate_projection_genome_leaf_visits","validation_candidate_projection_genome_shared_subtrees_skipped","validation_candidate_projection_genome_shared_entries_skipped","output_genome_entries",)
TRIAL_FIELDS = ("state_before","state_after","attempts","invalid_proposals","incumbent_score","incumbent_ua_score","candidate_score","candidate_ua_score","accepted","src","dst","old_parent","old_destination_parent","new_parent","bridge_child","removed_count","new_count","suppressed","removed_edge0","removed_edge1","removed_edge2","removed_edge3","new_edge0","new_edge1","new_edge2","new_edge3","node_slots","edge_slots","candidate_nodes","candidate_edges","retained_nodes","retained_edges","query_score","query_ua_score","query_nodes","query_edges","query_leaves","query_active_sites","query_tiles","query_dp_passes","query_node_site_cells","query_edge_site_cells","query_leaf_lookups","query_leaf_point_lookups","query_leaf_cursor_initializations","query_leaf_cursor_advances","query_leaf_cursor_entries","query_workspace_bytes","query_node_slots","query_edge_slots","query_leaf_cursor_record_bytes","query_leaf_cursor_capacity","query_leaf_cursor_workspace_bytes","query_genome_branch_visits","query_genome_leaf_visits","query_genome_shared_subtrees_skipped","query_genome_shared_entries_skipped","query_leaf_projection_branch_visits","query_leaf_projection_leaf_visits","query_leaf_projection_shared_subtrees_skipped","query_leaf_projection_shared_entries_skipped","proposal_ns","decision_ns","query_ns","query_allocations","query_tracked_copy_bytes",)
JOB_COLUMNS = ("id","source_slot","source_generation","slot","generation") + JOB_FIELDS
TRIAL_COLUMNS = ("id","trial") + TRIAL_FIELDS
LIFECYCLE_COLUMNS = ("phase",) + COUNTERS + tuple(name+"_"+field for name in NAMES for field in GRAPH_FIELDS)
API_PHASES = ("resident_api_load","resident_api_sample","resident_api_spr","resident_api_drop_inputs")
EXACT = ("four_independent_outputs","exact_post_input_drop_direct_trajectories","exact_trial_rng_score_work","source_genomes_preserved",
    "serial_point_controls","stale_input_handles","unique_workspace_accounting","one_direct_working_output_at_a_time","zero_owned_after_cleanup")


def fixed_recipe():
    return {"children":8,"resident_loads":1,"resident_samples":1,"sample_seed":1979,"sample_id":12,
        "spr_seed":2718,"start":12,"trials":1,"attempts":1000,"logical_ids":[12,13,14,15],"batch_jobs":4,
        "distinct_source_handles":1,"repeated_source_jobs":4,"direct_reference_imports":1,"direct_samples":1,
        "direct_serial_trajectories":4,"maximum_live_direct_working_projection_assigned":1,"search_queries":8,"published_outputs":4,
        "typed_dispatches":0,"large_replays":0,"dropped_input_graphs":2,"job_rows":4,"trial_rows":4,"lifecycle_rows":4,"artifacts_per_child":3,
        "new_pb_exports":0,"new_state_exports":0,"warmups":0,"preparation_children":0,"timeout_seconds":300,"address_space_bytes":256 << 30,
        "main_bytes":512*MIB,"controller_bytes":32*MIB,"working_bytes":128*MIB,"output_bytes":128*MIB,"aggregate_bytes":2048*MIB,
        "reference_bytes":128*MIB,"direct_sample_bytes":128*MIB,"direct_prepare_bytes":32*MIB,
        "one_direct_working_bytes":128*MIB,"one_direct_output_bytes":128*MIB,
        "max_search_nodes":16384,"max_search_leaves":10000,"max_active_sites":1000000,"max_node_site_work":1000000000,"tile_sites":16,
        "transient_admission_bytes":1568*MIB,"retained_reservation_bytes":1024*MIB,
        "resident_api":"load/source;sample1979/12;spr_trees(out,tree*4,2718,12,1);drop inputs",
        "fitch_policies":["point","stream"],"direct_fitch_policy":"point"}

def numeric_rows(rows, text=()):
    for row in rows:
        for key, value in row.items():
            if key not in text and (not isinstance(value, str) or not value.isascii() or not value.isdigit() or int(value) > MASK):
                raise ValueError("invalid normalized unsigned record value")



def columns(rows, expected):
    if any(set(row) != set(expected) for row in rows):
        raise ValueError("actual transcript fields differ from the fixed schema")



def input_binding(path):
    """One direct input identity only; no compact/historical manifest traversal."""
    path = Path(path).resolve()
    actual = identity(path)
    if path != INPUT.resolve() or actual["bytes"] != INPUT_BYTES or actual["sha256"] != INPUT_SHA256:
        raise ValueError("frozen canonical real10k input path/bytes/hash changed")
    return {"source": actual, "nodes":13299,"edges":13298,"leaves":9984,"mutations":17054,"source_alleles":17054,
        "reference_bytes":29903,"active_sites":7150,"choice_groups":0,"source_is_tree":True,
        "root_outdegree":1,"unary_internals":0,"finite_weights":True,"unique_explicit_leaf_names":True,
        "sample_seed":1979,"sample_id":12,"spr_seed":2718,"logical_ids":[12,13,14,15],"distinct_source_handles":1}



def required(values, key, expected=None):
    value = values.get(key, "")
    if not isinstance(value, str) or not value.isascii() or not value.isdigit() or int(value) > MASK or (expected is not None and int(value) != expected):
        raise ValueError(f"native integer absent/different: {key}={value}, expected {expected}")
    return int(value)



def phase(values, key):
    value = float(values.get(key+"_seconds", "nan"))
    if not math.isfinite(value) or value < 0:
        raise ValueError(f"native phase wall absent/invalid: {key}")
    return value



def graph_identity(row, name):
    return tuple(int(row[name+"_"+field]) for field in GRAPH_FIELDS)



def archived(path):
    path = Path(path).resolve()
    if path == ARCHIVE.resolve() or not path.is_relative_to(ARCHIVE.resolve()):
        raise ValueError("all new bulk observations must be outside Git in ogi-phylo-results")
    return path



def read_table(path):
    with Path(path).open(newline="") as stream:
        return list(csv.DictReader(stream,delimiter="\t"))



def audit_lifecycle(rows,binding):
    """Four actual API-boundary snapshots and unique owners, not graph hashes."""
    columns(rows,LIFECYCLE_COLUMNS); numeric_rows(rows,("phase",))
    if len(rows)!=4 or [r["phase"] for r in rows]!=list(PHASES):
        raise ValueError("SPR lifecycle omits/adds/reorders finite phases")
    before,after,dropped,cleared=rows
    for index,row in enumerate(rows):
        outputs=index in (1,2); inputs=index<2; empty=index==3
        expected={"objects":0 if empty else 4 if index==2 else 6 if outputs else 2,
            "loads":1,"inspections":0,"main_limit":512*MIB,"private_reserved":512*MIB if outputs else 0,
            "reserved":(1024 if outputs else 512)*MIB,"aggregate":2048*MIB,"has_run":0}
        if any(int(row[k])!=v for k,v in expected.items()):
            raise ValueError("actual SPR counts/reservations differ")
        if int(row["owned"])!=int(row["main_current"])+int(row["private_current"]) or int(row["owned"])>int(row["reserved"]):
            raise ValueError("unique main/private ownership does not sum once")
        if not 0<=int(row["main_current"])<=int(row["main_peak"])<=512*MIB or not 0<=int(row["private_current"])<=int(row["private_peak_sum"])<=int(row["private_reserved"]):
            raise ValueError("actual owner current/peak/LIMIT differs")
        if empty:
            if any(int(row[k]) for k in ("owned","main_current","private_current","private_peak_sum","private_allocations","private_copies")):
                raise ValueError("cleared SPR retains charged graph ownership")
        elif int(row["main_current"])<=0:
            raise ValueError("live graph descriptors lack main charges")
        totals=[0,0,0,0]
        for i,name in enumerate(NAMES):
            actual=graph_identity(row,name); present=inputs if i<2 else outputs
            if not present:
                if actual!=(NO_SLOT,0,255,0,0,0,0,0,0,0,0):
                    raise ValueError("absent graph retains invented metadata")
                continue
            if i<2:
                if actual!=(i,1,i,binding["nodes"],binding["edges"],binding["mutations"],int(i==0),0,0,0,0):
                    raise ValueError("original source/sample metadata changed")
            else:
                if actual[:3]!=(i,1,3) or not binding["nodes"]<=actual[3]<=binding["nodes"]+1 or actual[4]!=actual[3]-1 or actual[6]!=0:
                    raise ValueError("assigned result identity/kind/geometry differs")
                if actual!=graph_identity(after,name) or not 0<actual[7]<=actual[8]==128*MIB or actual[9]<1 or actual[10]<1:
                    raise ValueError("independent assigned owner altered by input drops")
                totals=[a+b for a,b in zip(totals,actual[7:])]
        if tuple(totals)!=tuple(int(row[k]) for k in ("private_current","private_reserved","private_allocations","private_copies")):
            raise ValueError("four private owners do not sum once")
    if int(after["main_current"])<=int(before["main_current"]) or int(after["main_allocations"])<=int(before["main_allocations"]) or after["main_copies"]!=before["main_copies"] or int(after["main_peak"])<int(before["main_peak"]):
        raise ValueError("publication lacks output descriptors or alters shared input data")
    if not 0<int(dropped["main_current"])<int(before["main_current"]) or not int(dropped["owned"])<int(after["owned"]):
        raise ValueError("actual source/sample storage was not dropped")
    for row in (dropped,cleared):
        if any(row[k]!=after[k] for k in ("main_allocations","main_copies","main_peak")):
            raise ValueError("input drop/clear allocates/copies or erases history")
    if any(dropped[k]!=after[k] for k in ("private_current","private_reserved","private_peak_sum","private_allocations","private_copies")):
        raise ValueError("input drop changes independent assigned owners")
    return {"workspace_owned_before_input_drop_bytes":int(after["owned"]),"workspace_owned_after_input_drop_bytes":int(dropped["owned"]),
        "workspace_reserved_bytes":int(after["reserved"]),"main_budget_peak_bytes":int(after["main_peak"]),
        "cumulative_graph_allocations":int(after["main_allocations"])+int(after["private_allocations"]),
        "cumulative_graph_tracked_copy_bytes":int(after["main_copies"])+int(after["private_copies"])}


def keyed(seed,logical):
    x=(seed+0x9e3779b97f4a7c15*(logical+1))&MASK
    x=((x^(x>>30))*0xbf58476d1ce4e5b9)&MASK
    x=((x^(x>>27))*0x94d049bb133111eb)&MASK
    return x^(x>>31)


def draw(state):
    state=state or 0x9e3779b97f4a7c15
    state^=state>>12; state^=(state<<25)&MASK; state^=state>>27
    return state, (state*2685821657736338717)&MASK


def direct_work(row,prefix,nodes,edges,leaves,sites,node_slots,edge_slots):
    """One direct/stream pass; validate actual logical and cursor work."""
    expected={"nodes":nodes,"edges":edges,"leaves":leaves,"active_sites":sites,"tiles":(sites+15)//16,
        "dp_passes":1,"node_site_cells":nodes*sites,"edge_site_cells":edges*sites,"leaf_lookups":leaves*sites,
        "leaf_point_lookups":0,"leaf_cursor_initializations":leaves,"node_slots":node_slots,"edge_slots":edge_slots}
    if any(row[prefix+k]!=v for k,v in expected.items()):
        raise ValueError("direct stream query actual topology/site/DP/leaf work differs")
    if row[prefix+"leaf_cursor_advances"]!=row[prefix+"leaf_cursor_entries"]+leaves:
        raise ValueError("stream cursor does not consume one EOF per leaf")
    capacity=row[prefix+"leaf_cursor_capacity"]; record=row[prefix+"leaf_cursor_record_bytes"]; workspace=row[prefix+"leaf_cursor_workspace_bytes"]
    if capacity<leaves or record<1 or workspace!=capacity*record or workspace>row[prefix+"workspace_bytes"]:
        raise ValueError("stream cursor explicit payload/accounting differs")
    if nodes*sites>1000000000:
        raise ValueError("query exceeds explicit per-pass work bound")


def science_signature(row):
    """Scientific records/logical DP only; policy/physical work isn't equality."""
    return {k:v for k,v in row.items() if k=="output_genome_entries" or
        (not k.endswith("_ns") and not any(word in k for word in
        ("bytes","allocations","workspace","capacity","cursor","projection","genome","branch_visits","leaf_visits","shared_subtrees","shared_entries")))}


def audit_transcripts(job_rows,trial_rows,binding):
    """Pure bounded checker regression seam; not an independent biology oracle."""
    columns(job_rows,JOB_COLUMNS);columns(trial_rows,TRIAL_COLUMNS);numeric_rows(job_rows);numeric_rows(trial_rows)
    if len(job_rows)!=4 or len(trial_rows)!=4 or [int(r["id"]) for r in job_rows]!=[12,13,14,15] or [int(r["id"]) for r in trial_rows]!=[12,13,14,15]:
        raise ValueError("actual SPR transcripts omit/duplicate/reorder IDs")
    jobs=[{k:int(v) for k,v in r.items()} for r in job_rows]; trials=[{k:int(v) for k,v in r.items()} for r in trial_rows]
    nodes,edges,leaves,sites=(binding[k] for k in ("nodes","edges","leaves","active_sites"))
    for i,(j,t) in enumerate(zip(jobs,trials)):
        expected={"source_slot":1,"source_generation":1,"slot":i+2,"generation":1,"initialized":1,
            "status":2,"search_status":2,"publication_status":2,"problem":0,"problem_offset":0,
            "initial_node_slots":nodes,"initial_edge_slots":edges,"completed_trials":1,"query_count":2,"exhausted":0,
            "working_planned_additional_node_slots":1,"working_inventory_growths":0,"working_inventory_copied_bytes":0,"working_budget_failures":0,
            "working_trial_started":1,"working_trial_committed":j["accepted"],"working_trial_rolled_back":1-j["accepted"]}
        if any(j[k]!=v for k,v in expected.items()) or t["trial"]!=0 or j["accepted"] not in (0,1):
            raise ValueError("SPR IDs/phase/status/stable capacity/resolution counts differ")
        if not 0<=j["initial_ua_score"]<=j["initial_score"]<=binding["mutations"]:
            raise ValueError("initial fixed-UA optimum is not a valid source assignment bound")
        if j["initial_rng_state"]!=keyed(2718,12+i) or t["state_before"]!=j["initial_rng_state"] or t["state_after"]!=j["final_rng_state"]:
            raise ValueError("fresh keyed trajectory RNG chain is broken")
        if not 1<=t["attempts"]<=1000 or t["invalid_proposals"]+1!=t["attempts"]:
            raise ValueError("one valid trial does not follow bounded invalid proposals")
        state=t["state_before"]
        for _ in range(t["attempts"]):
            state,a=draw(state); state,b=draw(state)
        if state!=t["state_after"] or (t["src"],t["dst"])!=(a%nodes,b%nodes):
            raise ValueError("actual RNG draws/proposal endpoints differ")
        if (t["incumbent_score"],t["incumbent_ua_score"])!=(j["initial_score"],j["initial_ua_score"]) or (t["query_score"],t["query_ua_score"])!=(t["candidate_score"],t["candidate_ua_score"]):
            raise ValueError("initial/candidate query score/UA chain is broken")
        accepted=int(t["candidate_score"]<t["incumbent_score"])
        if t["accepted"]!=accepted or j["accepted"]!=accepted or j["ties"]!=int(t["candidate_score"]==t["incumbent_score"]) or j["worse"]!=int(t["candidate_score"]>t["incumbent_score"]):
            raise ValueError("strict accept/tie/worse decision differs")
        final=(t["candidate_score"],t["candidate_ua_score"]) if accepted else (j["initial_score"],j["initial_ua_score"])
        if (j["final_score"],j["final_ua_score"])!=final or not 0<=t["candidate_ua_score"]<=t["candidate_score"]:
            raise ValueError("retained final score/UA differs from strict decision")
        if t["suppressed"] not in (0,1) or t["new_parent"]!=nodes or t["node_slots"]!=nodes+1 or t["new_count"]!=(4 if t["suppressed"] else 3) or t["removed_count"]!=(4 if t["suppressed"] else 2) or t["edge_slots"]!=edges+t["new_count"]:
            raise ValueError("actual appended slots/full move cardinality differs")
        if not 0<t["src"]<nodes or not 0<t["dst"]<nodes or t["src"]==t["dst"] or not 0<t["old_parent"]<nodes or not 0<=t["old_destination_parent"]<nodes:
            raise ValueError("actual move endpoints/parents are outside initial topology")
        for n in range(4):
            if t["new_edge"+str(n)]!=(edges+n if n<t["new_count"] else 0):
                raise ValueError("new stable edge IDs are not the appended journal")
        removed=[t["removed_edge"+str(n)] for n in range(t["removed_count"])]
        if len(set(removed))!=len(removed) or any(x>=edges for x in removed) or any(t["removed_edge"+str(n)] for n in range(t["removed_count"],4)):
            raise ValueError("removed edge identities/cardinality differ")
        if (t["bridge_child"]>=nodes if t["suppressed"] else t["bridge_child"]!=MASK):
            raise ValueError("suppression bridge identity differs")
        candidate_nodes=nodes+1-t["suppressed"]; retained_nodes=candidate_nodes if accepted else nodes
        if (t["candidate_nodes"],t["candidate_edges"],t["retained_nodes"],t["retained_edges"])!=(candidate_nodes,candidate_nodes-1,retained_nodes,retained_nodes-1):
            raise ValueError("candidate/retained topology does not follow suppression/rollback")
        if (j["working_live_nodes"],j["working_live_edges"],j["working_node_slots"],j["working_edge_slots"])!=(retained_nodes,retained_nodes-1,t["node_slots"],t["edge_slots"]):
            raise ValueError("final working inventory differs from resolved trial")
        if (j["working_attempted"],j["working_applied"],j["working_rejected"],j["working_local_checks"])!=(t["attempts"],1,t["invalid_proposals"],1):
            raise ValueError("working native proposal counters differ")
        initial=dict(j,initial_node_slots=j["initial_query_node_slots"],initial_edge_slots=j["initial_query_edge_slots"])
        direct_work(initial,"initial_",nodes,edges,leaves,sites,nodes,edges)
        direct_work(t,"query_",candidate_nodes,candidate_nodes-1,leaves,sites,t["node_slots"],t["edge_slots"])
        for prefix in ("assigned_","validation_"):
            expected={"nodes":retained_nodes,"edges":retained_nodes-1,"leaves":leaves,"active_sites":sites,
                "score":j["final_score"],"ua_score":j["final_ua_score"],"node_site_cells":retained_nodes*sites*(2 if prefix=="assigned_" else 1),
                "edge_site_cells":(retained_nodes-1)*sites*(2 if prefix=="assigned_" else 1),"tiles":((sites+15)//16)*(2 if prefix=="assigned_" else 1)}
            if any(j[prefix+k]!=v for k,v in expected.items()):
                raise ValueError("final assignment/verification actual score/UA/DP work differs")
        if j["assigned_dp_passes"]!=2 or j["assigned_leaf_lookups"]!=2*leaves*sites or j["assigned_mutations"]!=j["final_score"] or j["assigned_alleles"]!=j["final_score"]:
            raise ValueError("final concrete canonical endpoint assignment/work differs")
        # This is FINAL unassigned projection cost, not the original input's
        # endpoint score. No upper/equality relation to original17054 is imposed.
        if j["publication_source_score"]<j["assigned_score"] or j["publication_source_ua_score"]>j["publication_source_score"]:
            raise ValueError("final unassigned projection cannot beat its assigned optimum")
        if (j["compact_nodes"],j["compact_edges"],j["compact_count_edges"],j["compact_write_edges"])!=(retained_nodes,retained_nodes-1,retained_nodes-1,retained_nodes-1) or j["compact_mutations"]!=j["publication_source_score"]:
            raise ValueError("compact final projection work differs")
        if j["compact_samples"]!=leaves or j["compact_strings"]<binding["reference_bytes"] or j["compact_remap_bytes"]<1:
            raise ValueError("compact final payload/remap observations absent")
        if t["query_ns"]+t["proposal_ns"]+t["decision_ns"]>j["search_ns"] or j["compact_ns"]+j["assigned_ns"]+j["validation_ns"]>j["publication_ns"]:
            raise ValueError("disjoint per-job phases exceed their native phase intervals")
    return jobs,trials



PROJECTION_ROLES=("assigned_leaf_projection","validation_leaf_projection","validation_candidate_projection")
GENOME_FIELDS=("branch_visits","leaf_visits","shared_subtrees_skipped","shared_entries_skipped")
PROJECTION_COUNTERS=("cells","point_lookups","cursor_initializations","cursor_advances","cursor_entries",
    "cursor_record_bytes","cursor_capacity","cursor_workspace_bytes")


def audit_projection_roles(jobs,policy):
    """Actual nested native observations, not science equality across policies."""
    if policy not in ("point","stream"):
        raise ValueError("unknown explicit final-Fitch policy")
    for j in jobs:
        leaves,nodes,sites=j["assigned_leaves"],j["assigned_nodes"],j["assigned_active_sites"]
        entries=j["initial_leaf_cursor_entries"]
        if j["output_genome_entries"]<entries or entries<1:
            raise ValueError("owned candidate genome-entry observation omits preserved leaves")
        roles=(("assigned_leaf_projection",2*leaves*sites,leaves,2,2*entries),
            ("validation_leaf_projection",leaves*sites,leaves,1,entries),
            ("validation_candidate_projection",nodes*sites,nodes,1,j["output_genome_entries"]))
        for prefix,cells,records,passes,total_entries in roles:
            get=lambda key:j[prefix+"_"+key]
            if get("cells")!=cells:
                raise ValueError("actual projection role logical cells differ")
            if policy=="point":
                if get("point_lookups")!=cells or any(get(k) for k in PROJECTION_COUNTERS[2:]):
                    raise ValueError("point role did not use actual point lookups exclusively")
            elif get("point_lookups") or get("cursor_initializations")!=records*passes or get("cursor_entries")!=total_entries or get("cursor_advances")!=total_entries+records*passes:
                raise ValueError("stream role cursor reset/entry/EOF work differs")
            elif get("cursor_record_bytes")<1 or get("cursor_capacity")<records or get("cursor_workspace_bytes")!=get("cursor_record_bytes")*get("cursor_capacity"):
                raise ValueError("stream role explicit record/capacity/payload differs")
        assigned_payload=j["assigned_leaf_projection_cursor_workspace_bytes"]
        verify_payload=j["validation_leaf_projection_cursor_workspace_bytes"]+j["validation_candidate_projection_cursor_workspace_bytes"]
        if not 0<j["assigned_workspace_bytes"]<=j["output_scratch_peak_bytes"] or not 0<j["validation_workspace_bytes"]<=j["output_scratch_peak_bytes"] or assigned_payload>j["assigned_workspace_bytes"] or verify_payload>j["validation_workspace_bytes"]:
            raise ValueError("actual role payload omits whole-query scratch/owner charges")
        for key in GENOME_FIELDS:
            if j["assigned_genome_"+key]<j["assigned_leaf_projection_genome_"+key] or j["validation_genome_"+key]<j["validation_leaf_projection_genome_"+key]+j["validation_candidate_projection_genome_"+key]:
                raise ValueError("inclusive legacy genome work omits nested private projection work")


def projection_summary(jobs):
    totals={"projection_"+key:sum(j[role+"_"+key] for j in jobs for role in PROJECTION_ROLES)
        for key in PROJECTION_COUNTERS[:5]}
    totals["projection_role_payload_sum_bytes"]=sum(j[role+"_cursor_workspace_bytes"] for j in jobs for role in PROJECTION_ROLES)
    return totals


def audit_jobs(job_rows,trial_rows,lifecycle,values,binding,policy):
    jobs,trials=audit_transcripts(job_rows,trial_rows,binding)
    for i,j in enumerate(jobs):
        for prefix in ("working","output"):
            if j[prefix+"_limit_bytes"]!=128*MIB or not 0<j[prefix+"_peak_bytes"]<=128*MIB or not 0<j[prefix+"_scratch_peak_bytes"]<=j[prefix+"_peak_bytes"] or j[prefix+"_allocations"]<1:
                raise ValueError("actual private working/output peak/scratch/allocations differs")
        if j["working_current_bytes"] or not 0<j["output_current_bytes"]<=j["output_peak_bytes"] or j["output_tracked_copy_bytes"]<1:
            raise ValueError("temporary working cleanup/final independent output charges differ")
        row=lifecycle[1];name=f"out_{i}"
        expected={"slot":j["slot"],"generation":j["generation"],"nodes":j["assigned_nodes"],"edges":j["assigned_edges"],"mutations":j["assigned_mutations"],
            "private_current":j["output_current_bytes"],"private_limit":j["output_limit_bytes"],"private_allocations":j["output_allocations"],"private_copies":j["output_tracked_copy_bytes"]}
        if any(int(row[name+"_"+k])!=v for k,v in expected.items()):
            raise ValueError("final actual graph/private budget differs from copied attempt report")
        if j["search_ns"]>required(values,"spr_search_ns") or j["publication_ns"]>required(values,"spr_publication_ns"):
            raise ValueError("one native job exceeds actual joined phase time")
    for key in ("completed_trials","query_count","accepted","ties","worse","exhausted"):
        required(values,key,sum(j[key] for j in jobs))
    for output_key,field in (("temporary_working_peak_sum_bytes","working_peak_bytes"),("temporary_working_allocations","working_allocations"),
            ("temporary_working_tracked_copy_bytes","working_tracked_copy_bytes")):
        required(values,output_key,sum(j[field] for j in jobs))
    if sum(j["output_peak_bytes"] for j in jobs)!=int(lifecycle[1]["private_peak_sum"]):
        raise ValueError("actual reported output peaks differ from owner envelope")
    envelope=int(lifecycle[1]["main_peak"])+int(lifecycle[1]["private_peak_sum"])+sum(j["working_peak_bytes"] for j in jobs)+required(values,"spr_controller_peak_bytes")
    required(values,"workspace_peak_upper_bound_bytes",envelope)
    audit_projection_roles(jobs,policy)
    required(values,"direct_publication_point_lookups",sum((3*j["assigned_leaves"]+j["assigned_nodes"])*j["assigned_active_sites"] for j in jobs))
    return {"jobs":[science_signature(j) for j in jobs],"trials":[science_signature(t) for t in trials]}


def audit_disjoint_attribution(values):
    command=phase(values,"resident_api_attribution")
    if abs(sum(phase(values,k) for k in API_PHASES)-command)>1e-7:
        raise ValueError("resident load/sample/SPR/drop API attribution does not sum")
    if sum(phase(values,k) for k in ("resident_api_attribution","direct_controls","proof_tsv","cleanup"))>phase(values,"paired_total")+1e-6:
        raise ValueError("disjoint API/control/proof/cleanup exceeds paired wall")


def check_packet(packet,config,binding):
    if packet["returncode"] or packet["timed_out"]:
        raise RuntimeError(f"original SPR-batch child failed: {packet['command']}: {packet['stderr']}")
    native=packet["native_measurements"]
    for key in ("process_wall_seconds","peak_rss_kib","user_seconds","system_seconds"):
        v=float(native.get(key,"nan"))
        if not math.isfinite(v) or v<0:
            raise ValueError("native wait4 observation absent/invalid")
    values=packet["metrics"]
    if values.get("schema")!="ogi-phylo-larch3-fitch-stream-v1" or values.get("storage")!=config["storage"] or values.get("fitch_genome_access")!=config["fitch_genome_access"] or any(values.get(k)!="pass" for k in EXACT):
        raise ValueError("native SPR schema/storage/exact controls incomplete")
    expected={"workers":config["workers"],"load_count":1,"source_nodes":binding["nodes"],"source_edges":binding["edges"],
        "source_mutations":binding["mutations"],"source_alleles":binding["source_alleles"],"source_leaves":binding["leaves"],"reference_bytes":binding["reference_bytes"],
        "spr_seed":2718,"spr_start":12,"spr_trials":1,"spr_count":4,"spr_published":4,"spr_reserved_bytes":1568*MIB,"spr_cancelled":0,
        "spr_runtime_workers_requested":config["workers"],"spr_runtime_workers_prepared":config["workers"],
        "spr_controller_limit_bytes":32*MIB,"spr_controller_current_bytes":0,"workspace_reserved_bytes":1024*MIB,
        "completed_trials":4,"query_count":8,"exhausted":0}
    for prefix in ("search","publication"):
        expected.update({"spr_"+prefix+"_"+k:v for k,v in {"started":1,"workers_requested":config["workers"],"workers_used":config["workers"],
            "submitted":4,"succeeded":4,"failed":0,"cancelled":0}.items()})
    for k,v in expected.items(): required(values,k,v)
    for k in SUMMARY_FIELDS: required(values,"spr_"+k)
    for k in ("aggregate_reserved_bytes","owned_live_bytes","owned_peak_upper_bound_bytes","allocations","tracked_copy_bytes","index_bytes"):
        required(values,"spr_runtime_"+k,0) # Acquired executor geometry, NOT an owner census.
    peak=required(values,"spr_controller_peak_bytes")
    if not 0<peak<=32*MIB or not 0<required(values,"spr_controller_scratch_peak_bytes")<=peak or required(values,"spr_controller_allocations")<1:
        raise ValueError("actual reused journal/runtime controller differs")
    for key in ("queue_bytes","stack_bytes","frame_bytes","scope_bytes","control_bytes","planned_bytes","reserved_bytes","metadata_bytes"):
        if required(values,"spr_runtime_"+key)<1:
            raise ValueError("actual prepared runtime geometry absent")
    if required(values,"spr_runtime_reserved_bytes")>peak or required(values,"spr_runtime_control_bytes")>peak:
        raise ValueError("prepared runtime roots exceed actual controller peak")
    for prefix in ("search","publication"):
        if not 1024*MIB<required(values,"spr_"+prefix+"_reserved_bytes")<=1568*MIB:
            raise ValueError("native current-source/private-LIMIT phase reservation differs")
    if sum(required(values,"spr_"+k) for k in ("prepare_ns","runtime_prepare_ns","search_ns","publication_ns"))>required(values,"spr_total_ns") or required(values,"spr_total_ns")/1e9>phase(values,"resident_api_spr")+1e-9:
        raise ValueError("disjoint serial-prepare/runtime/search/publication exceeds wrapper interval")
    if required(values,"accepted")+required(values,"ties")+required(values,"worse")!=4:
        raise ValueError("actual strict decisions do not cover four valid trials")
    audit_disjoint_attribution(values)
    if phase(values,"paired_total")>float(native["process_wall_seconds"])+1e-6:
        raise ValueError("paired attribution exceeds actual process wall")
    for key,cap in (("reference_budget_peak_bytes",128*MIB),
            ("sample_budget_peak_bytes",128*MIB),("direct_prepare_budget_peak_bytes",32*MIB),
            ("one_direct_working_budget_peak_bytes",128*MIB),("one_direct_output_budget_peak_bytes",128*MIB)):
        if not 0<required(values,key)<=cap:
            raise ValueError("separate proof owner peak absent/exceeds cap")
    for key in ("workspace_owned_before_input_drop_bytes","workspace_owned_after_input_drop_bytes","workspace_peak_upper_bound_bytes",
            "main_budget_peak_bytes","cumulative_graph_allocations","cumulative_graph_tracked_copy_bytes","temporary_working_peak_sum_bytes",
            "temporary_working_allocations","retained_output_graph_planned_bytes","retained_output_graph_reserved_bytes",
            "retained_output_graph_metadata_bytes","retained_output_graph_genome_index_bytes"):
        if required(values,key)<1:
            raise ValueError("positive distinct owner/work/backing observation absent")
    required(values,"temporary_working_tracked_copy_bytes");required(values,"retained_output_graph_virtual_bytes")


def audit_artifacts(prefix,binding,values):
    artifacts={suffix:identity(Path(str(prefix)+"."+suffix)) for suffix in ARTIFACTS}
    jobs,trials,lifecycle=(read_table(artifacts[suffix]["path"]) for suffix in ARTIFACTS)
    for key,value in audit_lifecycle(lifecycle,binding).items(): required(values,key,value)
    science=audit_jobs(jobs,trials,lifecycle,values,binding,values["fitch_genome_access"])
    return artifacts,science,projection_summary([{k:int(v) for k,v in j.items()} for j in jobs])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("workload","runner","output","evidence-directory"):
        parser.add_argument("--"+key,type=Path,required=True)
    parser.add_argument("--input",type=Path,default=INPUT)
    parser.add_argument("--source",type=Path,default=Path(__file__).resolve().parents[1])
    parser.add_argument("--libogi-source",type=Path,default=Path("/home/ogi-agent/github/libogi"))
    parser.add_argument("--ckit-source",type=Path,default=Path("/home/ogi-agent/github/ckit"))
    args = parser.parse_args(); manifest = raw = None; owned = False
    try:
        output,directory = archived(args.output),archived(args.evidence_directory)
        manifest_path,raw_path,failure_path = (Path(str(output)+suffix) for suffix in (".manifest.json",".runs.jsonl.gz",".failure.json"))
        if any(path.exists() for path in (output,directory,manifest_path,raw_path,failure_path)):
            raise ValueError("epoch exists; retain original attempts and choose fresh paths")
        if directory == output or output.is_relative_to(directory) or directory.is_relative_to(output):
            raise ValueError("distinct output and evidence-directory paths required")
        recipe = fixed_recipe(); source = args.source.resolve()
        programs = {"workload":args.workload.resolve(),"runner":args.runner.resolve()}
        repositories = {"ogi_phylo":source,"libogi":args.libogi_source.resolve(),"ckit":args.ckit_source.resolve()}
        executables = {key:identity(path)|{"build":build_identity(path)} for key,path in programs.items()}
        sources = {key:source_identity(path) for key,path in repositories.items()}
        binding = input_binding(args.input)
        output.parent.mkdir(parents=True,exist_ok=True); directory.mkdir()
        manifest = {"schema":SCHEMA,"status":"prepared","started_utc":datetime.now(timezone.utc).isoformat(),
            "recipe":recipe,"configurations":CONFIGURATIONS,"executables":executables,"sources":sources,"input_binding":binding,
            "observations":[],"raw_records":0,"platform":platform.platform(),"cpu_affinity":sorted(os.sched_getaffinity(0)),
            "proof_policy":"direct workspace APIs load/sample/ONE spr_trees/drop capture the ACTUAL owned report; full source/sample scientific records/genomes preserved then actual inputs dropped; ONE serial POINT working/projection/assigned control at a time compares full journals/RNG/strict decisions/logical DP/final graphs, NOT policy-specific projection work or private peaks/copies; retained direct-stream query metrics remain exact. Typed dispatch/replay/two-round feedback is tiny-test scope, not a fabricated large API replay",
            "measurement_policy":"prepared runtime/per-phase workers not observed CPU/lifetime overlap; actual prepare/search/publication scopes remain separate; resident_api_attribution sums only load/sample/SPR/drop calls, interleaved with proof; paired wall/RSS include separate reference/sample/one-at-a-time POINT controls/proof/TSV/cleanup. Native projection role metrics are actual reports; candidate entries also corroborated with sum of actual output-node genome counts. Conservative independent-owner peak sums are not simultaneous RSS; LIMIT/VA are not allocations",
            "scope_limits":"same canonical no-choice real10k tree/repeated input; exact point-vs-stream scientific outputs, not independent large biology (shared kernels, tiny dense/replay oracle independent). Initial fixed-UA optimum is not original endpoint cost; final publication source_score is FINAL unassigned projection. No required acceptance/topology diversity/speed/allocator win, no PB/state export or retained output decode. Explicit16384node/10000leaf caps,7150sites and1Bwork cap PER query; no widened defaults",
            "failure_policy":"original raw child retained/flushed before validation, stop and preserve original failure/partial TSVs, never overwrite/retry/redraw; explicitly fresh paths for authorized later attempts"}
        with manifest_path.open("x") as stream:
            stream.write(json.dumps(manifest,indent=2,sort_keys=True)+"\n")
        owned = True; raw = gzip.open(raw_path,"xt",encoding="utf-8")

        def save():
            manifest_path.write_text(json.dumps(manifest,indent=2,sort_keys=True)+"\n")

        def recheck():
            for key,path in programs.items():
                if identity(path)|{"build":build_identity(path)} != executables[key]:
                    raise ValueError("frozen executable/build changed")
            for key,path in repositories.items():
                now = source_identity(path)
                if any(now[field] != sources[key][field] for field in ("commit","source_sha256")):
                    raise ValueError("frozen source code changed")
            if input_binding(args.input) != binding:
                raise ValueError("frozen direct input bytes/identity changed")

        reference = None; rows = []; manifest["status"] = "running"; save()
        for config in CONFIGURATIONS:
            prefix = directory/f"real10k-{config['storage']}-workers-{config['workers']}-{config['fitch_genome_access']}"
            command = [str(programs["workload"]),"--input",binding["source"]["path"],"--storage",config["storage"],
                "--workers",str(config["workers"]),"--fitch-genome-access",config["fitch_genome_access"],"--export-prefix",str(prefix)]
            packet = run_command(command,programs["runner"],recipe["timeout_seconds"],recipe["address_space_bytes"])
            manifest["raw_records"] += 1
            raw.write(json.dumps({"raw_sequence":manifest["raw_records"],"configuration":config,**packet},sort_keys=True)+"\n"); raw.flush(); save()
            check_packet(packet,config,binding)
            artifacts,science,projection_work = audit_artifacts(prefix,binding,packet["metrics"])
            if reference is not None and science != reference:
                raise ValueError("actual reported scientific records/work differ across backings/worker counts")
            reference = science
            manifest["observations"].append({"configuration":config,"raw_sequence":manifest["raw_records"],"science":science,"projection_work":projection_work,"artifacts":artifacts})
            rows.append(config|packet["metrics"]|packet["native_measurements"]|projection_work); save()
            print(f"verified real10k-{config['storage']}-poolP{config['workers']}-{config['fitch_genome_access']} search={int(packet['metrics']['spr_search_ns'])/1e9:.9f}s publication={int(packet['metrics']['spr_publication_ns'])/1e9:.9f}s paired={packet['native_measurements']['process_wall_seconds']}s",flush=True)
            recheck()
        raw.close(); raw = None
        fields = ("dataset","storage","workers","fitch_genome_access","spr_count","spr_published","completed_trials","query_count","accepted","ties","worse","exhausted",
            "spr_runtime_workers_prepared","spr_search_workers_used","spr_publication_workers_used","spr_prepare_ns","spr_runtime_prepare_ns","spr_search_ns","spr_publication_ns","spr_total_ns",
            "resident_api_load_seconds","resident_api_sample_seconds","resident_api_spr_seconds","resident_api_drop_inputs_seconds",
            "resident_api_attribution_seconds","direct_controls_seconds","proof_tsv_seconds","cleanup_seconds","paired_total_seconds","process_wall_seconds","peak_rss_kib",
            "workspace_owned_before_input_drop_bytes","workspace_owned_after_input_drop_bytes","workspace_reserved_bytes","spr_reserved_bytes","workspace_peak_upper_bound_bytes",
            "spr_controller_peak_bytes","temporary_working_peak_sum_bytes","cumulative_graph_allocations","cumulative_graph_tracked_copy_bytes",
            "temporary_working_allocations","temporary_working_tracked_copy_bytes","retained_output_graph_virtual_bytes","one_direct_working_budget_peak_bytes","one_direct_output_budget_peak_bytes",
            "projection_cells","projection_point_lookups","projection_cursor_initializations","projection_cursor_advances","projection_cursor_entries","projection_role_payload_sum_bytes","direct_publication_point_lookups")
        with output.open("x",newline="") as stream:
            writer = csv.DictWriter(stream,fieldnames=fields,delimiter="\t"); writer.writeheader()
            for row in rows:
                writer.writerow({key:row[key] for key in fields})
        manifest.update(status="complete",completed_utc=datetime.now(timezone.utc).isoformat(),raw_identity=identity(raw_path),output_identity=identity(output)); save()
        print(f"complete: {output}"); return 0
    except Exception as failure:
        if raw is not None:
            raw.close()
        if owned:
            manifest.update(status="failed",failure=str(failure),failed_utc=datetime.now(timezone.utc).isoformat())
            manifest_path.write_text(json.dumps(manifest,indent=2,sort_keys=True)+"\n")
            failure_path.write_text(json.dumps({"error":str(failure),"traceback":traceback.format_exc()},indent=2)+"\n")
        print(f"Campaign43 failed: {failure}",file=sys.stderr); return 1


if __name__ == "__main__":
    raise SystemExit(main())
