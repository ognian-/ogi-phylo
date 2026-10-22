#!/usr/bin/env python3
"""Tiny evolving uniform walk: real revisits, final-only endpoint merge-back."""
import benchmark_larch3_merger_collect as prior

CONFIGURATIONS=prior.CONFIGURATIONS
SCHEMA="ogi-phylo-larch3-retained-uniform-walk-measurement-v1"
MIB=prior.MIB
fixture_bytes=prior.fixture_bytes
TAG="merger_walk_neutral"
# Concrete copied wire groups, not an old-rank/descent protocol translation.
SUMMARY_FIELDS=tuple(v for k in prior.SUMMARY_FIELDS for v in ((k,"move_seed") if k=="sample_seed" else ("max_steps",) if k=="max_moves" else ("endpoint_eligible","endpoint_added") if k=="alternatives_added" else (k,)))
PHASE_FIELDS=tuple(v for k in prior.PHASE_FIELDS for v in (("publication_source_current_bytes","publication_controller_current_bytes",k) if k=="runtime_workers_requested" else (k,)))+tuple("endpoint_"+k for k in prior.collect.BATCH_FIELDS)
VIEW_FIELDS=prior.VIEW_FIELDS;OWNER_FIELDS=prior.OWNER_FIELDS
JOB_FIELDS=tuple("index id initialized status search_status publication_status problem problem_offset walk_attempted no_eligible step_limit_reached cancelled score_known attempted_steps completed_steps accepted_steps profitable_commits neutral_commits initial_score initial_ua_score final_score final_ua_score pairs invalid_pairs scored_pairs improving ties worse query_count initial_nodes initial_edges initial_node_slots initial_edge_slots live_nodes live_edges node_slots edge_slots initial_rng_state final_rng_state rng_draws baseline_ns scan_ns selection_ns replay_ns topology_validation_ns query_ns walk_total_ns walk_allocations walk_tracked_copy_bytes".split())+tuple(k for k in prior.JOB_FIELDS if k.startswith("working_"))+("prepare_ns","search_ns","publication_ns")+tuple(p+"_"+k for p in ("baseline","endpoint") for k in prior.collect.ASSIGNMENT_FIELDS)
LAST_FIELDS=tuple("index id attempted completed selected committed cancelled problem problem_offset eligible chosen_ordinal chosen_index chosen_src chosen_dst chosen_lca chosen_score chosen_ua_score initial_rng_state final_rng_state rng_draws selection_ns replay_ns topology_validation_ns total_ns scan_attempted scan_baseline_scored scan_complete scan_incomplete scan_selected scan_committed scan_cancelled scan_baseline_score scan_baseline_ua_score scan_score scan_ua_score scan_best_score scan_best_ua_score scan_best_index scan_src scan_dst scan_lca scan_pairs scan_invalid_pairs scan_scored_pairs scan_improving scan_ties scan_worse scan_query_count scan_initial_nodes scan_initial_edges scan_initial_node_slots scan_initial_edge_slots scan_live_nodes scan_live_edges scan_node_slots scan_edge_slots scan_baseline_ns scan_ns scan_replay_ns scan_validation_ns scan_query_ns scan_total_ns scan_allocations scan_tracked_copy_bytes chosen_old_parent chosen_old_destination_parent chosen_new_parent chosen_bridge_child chosen_removed_count chosen_new_count chosen_suppressed chosen_removed_edge0 chosen_removed_edge1 chosen_removed_edge2 chosen_removed_edge3 chosen_new_edge0 chosen_new_edge1 chosen_new_edge2 chosen_new_edge3".split())
check=prior.check;required=prior.required


def streams():
    # Independent two seed contracts: move state is scored_spr_seed, NOT the
    # sampling stream's XOR key. Every arithmetic operation wraps modulo2^64.
    mask=(1<<64)-1;inc=0x9e3779b97f4a7c15
    def mix(v):
        v=((v^(v>>30))*0xbf58476d1ce4e5b9)&mask;v=((v^(v>>27))*0x94d049bb133111eb)&mask
        return v^(v>>31)
    moves=[]
    for logical in range(3,6):
        initial=mix((2718+inc*(logical+1))&mask);middle=(initial+inc)&mask;final=(middle+inc)&mask
        raw=[mix(middle),mix(final)]
        moves.append(dict(id=logical,initial=initial,middle=middle,final=final,raw=raw,ordinals=[v%4 for v in raw]))
    raw=[mix(((1979^mix((i+inc)&mask))+inc)&mask) for i in range(3)]
    return dict(moves=moves,survivor_raw=raw,survivor_choices=[v%2 for v in raw],survivor_probes=[13 if v%2==0 else 10 for v in raw])


def input_binding(path):
    return prior.input_binding(path)|dict(rank_ingestions=[6],endpoint_ingestions=3,final_nodes=21,final_edges=36,final_mutations=21,
        world_costs=[2,2,3,4,5,8],independent_streams=streams(),
        proof_scope="Uniform among ALL eligible directed records, not topK/unique topologies. Two accepted neutral steps each; legitimate old-topology revisits for IDs3/5, NEW endpoint only for ID4. Intermediate c-root is NOT ingested. Finite copied aggregate+LAST evidence is not the full step/candidate journal or exported genome/weight bytes.")


def stdin_source(path):
    return "\n".join(["load(source,"+prior.quoted(path)+");","merger_begin(grow,source);","drop(source);","objects;",
        "merger_collect(grow,1979,0,3,3,28,2);","objects;","merger_walk_neutral(grow,1979,2718,3,3,3,32,2);","objects;",
        "merger_publish_prepared(joined,grow);","merger_retire(grow);","validate(joined);","sample_min_many(best,joined,1979,0,3);","objects;",
        "drop(joined);","validate(best_0,best_1,best_2);","objects;","drop(best_0);","drop(best_1);","drop(best_2);","objects;","quit;"])+"\n"


def fixed_recipe():
    recipe=prior.fixed_recipe()
    # No fictional second collector/ranked-record metrics in this walk recipe.
    recipe.pop("max_moves");recipe.pop("seed")
    return recipe|dict(sample_seed=1979,move_seed=2718,max_steps=2,strict_pair_cap=28,strict_max_moves=2,pair_cap=32,
        responses_per_child=72,final_nodes=21,final_edges=36,final_mutations=21,total_ingestions=16,
        baseline_ingestions=6,strict_rank_ingestions=6,endpoint_ingestions=3,accepted_steps=6,profitable_commits=0,neutral_commits=6,
        scan_pairs=252,scan_queries=189,final_node_slots=[52,52,52],final_edge_slots=[177,177,177],
        world_costs=[2,2,3,4,5,8],snapshots=3,snapshot_builds=3,snapshot_hits=0,
        proof_scope="One strict CURRENT preparation then three two-step evolving uniform walks. Both scans actually28pairs each under explicit32cap. No actual32pairscan claim here; independent native/CLI three-step controls own that. Two legitimate revisits and one new final endpoint; no improvement gate.",
        cost_scope="Tiny functional chainP1/P4 only, no timing/scaling/allocator/biology rank. Frozen source throughout walk, final Fitch REQUIRED. Per-call histories separately plus cumulative retained MERGE ONCE at retire and final output ONCE; no per-step graphowners or extra merge/snapshot/publicslot.")


def read_samples(take,config,pub,live):
    return prior.minimum_survivors(take,config,pub,live,geometry=(21,36,21),choices=1,draws=(1,1,1),probes=tuple(streams()["survivor_probes"]))


def read_call(take,index,workers,previous):
    if index==0:return prior.call(take,index,workers,previous)
    s=take(TAG,"grow");prior.schema(s,SUMMARY_FIELDS)
    check(s,builder_generation=1,sample_seed=1979,move_seed=2718,start=3,count=3,radius=3,pair_cap=32,max_steps=2,reserved_bytes=1696*MIB,
        attempted=1,completed=1,cancelled=0,problem=0,problem_offset=0,baseline_added=3,endpoint_eligible=3,endpoint_added=3,
        cumulative_graphs_added=16,cumulative_source_nodes=161,cumulative_source_edges=147,cumulative_duplicate_nodes=125,cumulative_duplicate_edges=111,cumulative_add_calls=16,cumulative_add_successes=16,cumulative_add_failures=0,
        cumulative_snapshot_calls=2,cumulative_snapshot_failures=0,cumulative_projection_edges=145,cumulative_projection_mutations=46,cumulative_projection_alleles=46,cumulative_projection_shared_updates=46)
    before=take(TAG+"_before","grow");after=take(TAG+"_after","grow")
    for row in (before,after):prior.schema(row,prior.retained.STATUS_FIELDS,("phase",))
    prior.status(before,19,31);prior.status(after,21,36)
    for k in prior.retained.STATUS_FIELDS:
        if k.startswith("merger_") and not k.endswith("current_bytes") and required(before,k)<required(previous["after"],k):raise ValueError("retained MERGE history reset before walk")
    for p,limit in (("temporary_source",128),("controller",32)):prior.budget(s,p,limit*MIB,True)
    prior.collect.common.audit_snapshot(s,"initial_",19,31,20,0,1,1,required(after,"merger_peak_bytes"))
    delta=required(s,"cumulative_snapshot_ns")-required(previous["summary"],"cumulative_snapshot_ns")
    if not 0<=delta<=required(s,"initial_plan_total_ns")<=required(s,"initial_snapshot_ns"):raise ValueError("native/plan/wrapper initial snapshot nesting differs")
    r=take(TAG+"_phase","grow");prior.schema(r,PHASE_FIELDS)
    check(r,start=3,count=3,phase_cancelled=0,minimum_attempted=1,minimum_prepared=1,minimum_cancelled=0,minimum_source_nodes=19,minimum_source_edges=31,minimum_mutations=2,
        minimum_dp_nodes=19,minimum_dp_edges=31,minimum_dp_clades=27,minimum_payload_bytes=152,minimum_problem=0,minimum_problem_offset=0,
        runtime_workers_requested=workers,runtime_workers_prepared=workers,sampling_workers_requested=workers,sampling_workers_used=workers,sampling_submitted=3,sampling_succeeded=3,sampling_failed=0,sampling_cancelled=0)
    source=required(r,"native_source_current_bytes");control=required(r,"search_controller_current_bytes")
    if not 0<source<=required(s,"temporary_source_peak_bytes") or not 0<control<required(r,"native_controller_current_bytes")<=required(s,"controller_peak_bytes"):raise ValueError("walk CURRENT source/controller differs")
    check(r,baseline_source_current_bytes=source,search_source_current_bytes=source,publication_source_current_bytes=source,
        baseline_controller_current_bytes=control,publication_controller_current_bytes=control,sampling_prepare_ns=required(r,"runtime_prepare_ns"),sampling_reserved_bytes=source+required(r,"native_controller_current_bytes")+3*128*MIB)
    for p in ("baseline","search","endpoint"):prior.collect.batch(r,p,workers,source,control)
    views=[];jobs=[];last=[];owners=[]
    for i in range(3):
        v=take(TAG+"_view","grow");prior.schema(v,VIEW_FIELDS)
        check(v,index=i,id=3+i,status=2,problem=0,problem_offset=0,selected_nodes=10,selected_edges=9,selected_mutations=2,selected_alleles=2,clades=9,choice_groups=0,rng_draws=0,source_edges_examined=12,
            workspace_bytes=608,payload_copied_bytes=0,emit_ns=0,genome_ns=0,finalize_ns=0,validation_nodes=10,validation_edges=9,validation_clades=9,validation_leaves=5)
        if not 608<=required(v,"retained_bytes")<=128*MIB or required(v,"sampling_ns")+required(v,"validation_ns")>required(r,"sampling_batch_ns"):raise ValueError("view owner/timer differs")
        views.append(v)
    required(r,"sampling_owned_live_bytes",source+required(r,"native_controller_current_bytes")+sum(required(v,"retained_bytes") for v in views))
    for i,stream in enumerate(streams()["moves"]):
        j=take(TAG+"_job","grow");prior.schema(j,JOB_FIELDS)
        check(j,index=i,id=3+i,initialized=1,status=2,search_status=2,publication_status=2,problem=0,problem_offset=0,walk_attempted=1,no_eligible=0,step_limit_reached=1,cancelled=0,score_known=1,
            attempted_steps=2,completed_steps=2,accepted_steps=2,profitable_commits=0,neutral_commits=2,initial_score=2,initial_ua_score=0,final_score=2,final_ua_score=0,
            pairs=56,invalid_pairs=16,scored_pairs=40,improving=0,ties=8,worse=32,query_count=42,initial_nodes=10,initial_edges=9,initial_node_slots=10,initial_edge_slots=9,live_nodes=10,live_edges=9,node_slots=52,edge_slots=177,
            initial_rng_state=stream["initial"],final_rng_state=stream["final"],rng_draws=2,working_attempted=58,working_applied=42,working_rejected=16,working_budget_failures=0,working_live_nodes=10,working_live_edges=9,
            working_node_slots=52,working_edge_slots=177,working_planned_additional_node_slots=66,working_inventory_growths=0,working_inventory_copied_bytes=0,working_trial_started=42,working_trial_committed=2,working_trial_rolled_back=40)
        for p in ("baseline","endpoint"):prior.collect.assignment(j,p,2,2,required(r,p+"_ns"))
        required(j,"publication_ns",required(j,"endpoint_assignment_ns"))
        if required(j,"walk_total_ns")!=required(j,"search_ns") or required(j,"search_ns")>required(r,"search_ns") or sum(required(j,k) for k in ("baseline_ns","scan_ns","selection_ns","replay_ns"))>required(j,"walk_total_ns") or required(j,"topology_validation_ns")>required(j,"replay_ns"):raise ValueError("walk disjoint/nested timer scope differs")
        jobs.append(j)
    for i,stream in enumerate(streams()["moves"]):
        v=take(TAG+"_last","grow");prior.schema(v,LAST_FIELDS)
        check(v,index=i,id=3+i,attempted=1,completed=1,selected=1,committed=1,cancelled=0,problem=0,problem_offset=0,eligible=4,
            chosen_ordinal=(1,0,2)[i],chosen_index=(7,5,9)[i],chosen_src=(4,2,5)[i],chosen_dst=(5,5,4)[i],chosen_lca=3,chosen_score=2,chosen_ua_score=0,
            initial_rng_state=stream["middle"],final_rng_state=stream["final"],rng_draws=1,scan_attempted=1,scan_baseline_scored=1,scan_complete=1,scan_incomplete=0,scan_selected=0,scan_committed=0,scan_cancelled=0,
            scan_baseline_score=2,scan_baseline_ua_score=0,scan_score=2,scan_ua_score=0,scan_best_score=2,scan_best_ua_score=0,scan_best_index=(1<<64)-1,scan_src=(1<<64)-1,scan_dst=(1<<64)-1,scan_lca=(1<<64)-1,
            scan_pairs=28,scan_invalid_pairs=8,scan_scored_pairs=20,scan_improving=0,scan_ties=4,scan_worse=16,scan_query_count=21,scan_initial_nodes=10,scan_initial_edges=9,scan_initial_node_slots=31,scan_initial_edge_slots=93,
            scan_live_nodes=10,scan_live_edges=9,scan_node_slots=51,scan_edge_slots=173,chosen_new_parent=51)
        if required(v,"scan_total_ns")+required(v,"selection_ns")+required(v,"replay_ns")>required(v,"total_ns") or required(v,"total_ns")>required(jobs[i],"walk_total_ns") or required(v,"topology_validation_ns")>required(v,"replay_ns"):raise ValueError("LAST actual scan/choice/replay timers differ")
        last.append(v)
    for i in range(3):
        owner=take(TAG+"_owner","grow");prior.schema(owner,OWNER_FIELDS);required(owner,"index",i)
        for p in ("working","assigned"):prior.budget(owner,p,128*MIB,True)
        if required(views[i],"retained_bytes")>required(owner,"working_peak_bytes"):raise ValueError("view exceeds working owner")
        owners.append(owner)
    if required(r,"minimum_validation_ns")+required(r,"minimum_dp_ns")>required(r,"minimum_total_ns") or required(r,"minimum_total_ns")>required(r,"source_prepare_ns") or required(r,"source_prepare_ns")+required(r,"sampling_ns")>required(r,"phase_prepare_ns"):raise ValueError("walk preparation timers differ")
    disjoint=sum(required(r,k) for k in ("phase_prepare_ns","baseline_ns","search_ns","endpoint_ns"))+sum(required(j,p+"_add_ns") for j in jobs for p in ("baseline","endpoint"))
    if disjoint>required(r,"phase_total_ns") or required(s,"initial_snapshot_ns")+required(s,"initial_validation_ns")+required(r,"runtime_prepare_ns")+required(r,"phase_total_ns")>required(s,"total_ns"):raise ValueError("whole walk wrapper timer scope differs")
    return dict(summary=s,before=before,after=after,phase=r,views=views,jobs=jobs,last=last,owners=owners)


def read_plan(row):
    check(row,plan_attempted=1,plan_hit=0,plan_built=1,plan_invalidated=1,plan_valid=1,plan_source_nodes=21,plan_source_edges=36,plan_active_edges=36,plan_mutations=21,plan_clade_assignments=36,
        plan_sort_calls=1,plan_mutation_count_edges=36,plan_mutation_write_edges=36,plan_transfer_calls=1,plan_transfer_roots=21,plan_problem=0,plan_problem_offset=0)
    if not 1320<=required(row,"plan_bytes")<required(row,"merger_current_bytes"):raise ValueError("plan payload/whole owner differs")
    if sum(required(row,"plan_"+p+"_ns") for p in ("key","order","clade","edge_sort","mutation_count"))>required(row,"plan_prepare_ns") or required(row,"plan_prepare_ns")+sum(required(row,"plan_"+p+"_ns") for p in ("emit","mutation_write","transfer","finalize"))>required(row,"plan_total_ns") or required(row,"plan_total_ns")>required(row,"snapshot_ns"):raise ValueError("new plan timer containment differs")
    if required(row,"plan_transfer_plan_ns")>required(row,"plan_transfer_ns") or required(row,"plan_seed_check_ns")>required(row,"plan_finalize_ns"):raise ValueError("nested transfer/seed timing differs")


def audit_stdout(packet,config,binding):
    return prior.audit_stdout(packet,config,binding,read_call=read_call,read_samples=read_samples,geometry=(21,36,21),read_plan=read_plan,response_count=72)


MEASUREMENT_FIELDS=tuple("storage workers process_wall_seconds peak_rss_kib walk_ns cumulative_inputs scan_pairs scan_queries accepted_steps profitable_commits neutral_commits final_nodes final_edges final_mutations private_allocations private_copied_bytes".split())


def measurement_row(config,packet,proof):
    first,walk=proof["calls"]
    def whole(suffix):
        return required(proof["retired"],"released_"+suffix)+required(proof["published"],"output_"+suffix)+sum(sum(required(c["summary"],p+"_"+suffix) for p in ("temporary_source","controller"))+sum(required(o,p+"_"+suffix) for o in c["owners"] for p in ("working","assigned")) for c in proof["calls"])
    return config|packet["native_measurements"]|dict(strict_collect_ns=required(first["summary"],"total_ns"),walk_ns=required(walk["summary"],"total_ns"),baseline_ingestions=6,strict_rank_ingestions=6,endpoint_ingestions=required(walk["summary"],"endpoint_added"),
        cumulative_inputs=required(walk["summary"],"cumulative_graphs_added"),scan_pairs=sum(required(j,"pairs") for c in proof["calls"] for j in c["jobs"]),scan_queries=sum(required(j,"query_count") for c in proof["calls"] for j in c["jobs"]),
        accepted_steps=sum(required(j,"accepted_steps") for j in walk["jobs"]),profitable_commits=sum(required(j,"profitable_commits") for j in walk["jobs"]),neutral_commits=sum(required(j,"neutral_commits") for j in walk["jobs"]),
        final_nodes=required(proof["published"],"output_nodes"),final_edges=required(proof["published"],"output_edges"),final_mutations=required(proof["published"],"output_mutations"),private_allocations=whole("allocations"),private_copied_bytes=whole("tracked_copy_bytes"))


def comparison(proof):
    def clean(value):
        if isinstance(value,list):return [clean(v) for v in value]
        if isinstance(value,dict):return {k:clean(v) for k,v in value.items() if not k.endswith("_ns") and not any(s in k for s in ("bytes","allocations","workers")) and k not in ("peak_active_job_lifetimes","handle","source")}
        return value
    return dict(calls=[clean({k:v for k,v in c.items() if k not in ("before","after","owners")}) for c in proof["calls"]],samples=clean(proof["samples"]),validations=[[{k:j[k] for k in prior.collect.common.VALIDATION_FIELDS} for j in v[1]] for v in proof["validations"]])


def main():
    return prior.main(schema_name=SCHEMA,input_name="campaign77-walk-fixture.native.pb",bind_input=input_binding,make_recipe=fixed_recipe,make_script=stdin_source,audit_packet=audit_stdout,
        measure_packet=measurement_row,compare_packet=comparison,measurement_fields=MEASUREMENT_FIELDS,label="Campaign77")


if __name__=="__main__":raise SystemExit(main())
