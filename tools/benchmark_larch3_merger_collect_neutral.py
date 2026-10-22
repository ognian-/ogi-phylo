#!/usr/bin/env python3
"""Tiny strict→nonworsening retained enrichment, with source-free minimum trees."""
from pathlib import Path
import benchmark_larch3_merger_collect as prior

CONFIGURATIONS=prior.CONFIGURATIONS
SCHEMA="ogi-phylo-larch3-retained-neutral-collection-measurement-v1"
SUMMARY_FIELDS=prior.SUMMARY_FIELDS[:32]+("selection_mode",)+prior.SUMMARY_FIELDS[32:]
NEUTRAL_TAG="merger_collect_neutral"
fixture_bytes=prior.fixture_bytes
MEASUREMENT_FIELDS=prior.MEASUREMENT_FIELDS
measurement_row=prior.measurement_row
comparison=prior.comparison
MIB=prior.MIB


def survivor_draws():
    # Independent bounded-SplitMix contract: exactly ONE three-way UA clade.
    # Canonical alternatives are old a|bcde, new abde|c, new ac|bde.
    mask=(1<<64)-1;increment=0x9e3779b97f4a7c15
    def mix(value):
        value=((value^(value>>30))*0xbf58476d1ce4e5b9)&mask
        value=((value^(value>>27))*0x94d049bb133111eb)&mask
        return value^(value>>31)
    raw=[mix(((1979^mix((i+increment)&mask))+increment)&mask) for i in range(3)]
    if any(value<1 for value in raw):raise ValueError("frozen independent stream requires an unplanned rejection")
    return dict(raw=raw,choices=[value%3 for value in raw],draws=[1,1,1],probes=[14 if value%3==0 else 11 for value in raw])


def input_binding(path):
    result=prior.input_binding(path)
    return result|dict(rank_ingestions=[6,6],final_nodes=23,final_edges=41,final_mutations=22,world_costs=[2,2,2,3,4,5,8],
        neutral_witnesses=[dict(index=1,src=2,dst=4,lca=1,score=2),dict(index=4,src=2,dst=5,lca=1,score=2)],
        independent_survivor_draws=survivor_draws(),
        proof_scope="Current-min2 nonworsening records retain TWO NEW optimal topologies; no score improvement/commit or global-uniform/novelty claim. Finite copied counts/choices/ownership, not exported graph bytes or full candidate journal.")


def stdin_source(path):
    return "\n".join(["load(source,"+prior.quoted(path)+");","merger_begin(grow,source);","drop(source);","objects;",
        "merger_collect(grow,1979,0,3,3,28,2);","objects;","merger_collect_neutral(grow,1979,3,3,3,28,2);","objects;",
        "merger_publish_prepared(joined,grow);","merger_retire(grow);","validate(joined);","sample_min_many(best,joined,1979,0,3);","objects;",
        "drop(joined);","validate(best_0,best_1,best_2);","objects;","drop(best_0);","drop(best_1);","drop(best_2);","objects;","quit;"])+"\n"


def fixed_recipe():
    return prior.fixed_recipe()|dict(call_modes=["strict_profitable","nonworsening"],selection_mode=1,total_ingestions=19,final_nodes=23,final_edges=41,final_mutations=22,
        cumulative_source_nodes=191,cumulative_source_edges=174,duplicate_nodes=150,duplicate_edges=133,primary_projection_edges=172,primary_projection_mutations=52,
        rank_ingestions=[6,6],snapshot_builds=3,snapshot_hits=0,world_costs=[2,2,2,3,4,5,8],survivor_choices=survivor_draws(),
        proof_scope="Strict first batch plus explicit nonworsening CURRENT-min2 batch. Equal records stay ties, not profitable/committed/converged; two new optimal trees, three final optimum choices. No native/dataset calibration.",
        cost_scope="Tiny functional chain/P1/P4, not scaling/allocator/timing/biology rank. Same retained MERGE lifetime counted ONCE; per-call temporary owners separately. Three independent snapshot materializations, three plan builds, no hidden end snapshot or graph slot.")


def read_call(take,index,workers,previous):
    if index==0:return prior.call(take,index,workers,previous)
    return prior.call(take,index,workers,previous,tag=NEUTRAL_TAG,summary_fields=SUMMARY_FIELDS,
        witnesses=((1,2,4,1,2),(4,2,5,1,2)),after_geometry=(23,41),extra_summary=dict(selection_mode=1))


def read_samples(take,config,published,live):
    draws=survivor_draws()
    return prior.minimum_survivors(take,config,published,live,geometry=(23,41,22),choices=1,draws=draws["draws"],probes=draws["probes"])


def read_plan(row):
    expected=dict(plan_attempted=1,plan_hit=0,plan_built=1,plan_invalidated=1,plan_valid=1,plan_source_nodes=23,plan_source_edges=41,plan_active_edges=41,plan_mutations=22,
        plan_clade_assignments=41,plan_sort_calls=1,plan_mutation_count_edges=41,plan_mutation_write_edges=41,plan_transfer_calls=1,plan_transfer_roots=23,plan_problem=0,plan_problem_offset=0)
    prior.check(row,**expected)
    if not 1496<=prior.required(row,"plan_bytes")<prior.required(row,"merger_current_bytes"):raise ValueError("new plan payload/whole MERGE charge differs")
    if sum(prior.required(row,"plan_"+k+"_ns") for k in ("key","order","clade","edge_sort","mutation_count"))>prior.required(row,"plan_prepare_ns"):raise ValueError("plan preparation containment differs")
    if prior.required(row,"plan_prepare_ns")+sum(prior.required(row,"plan_"+k+"_ns") for k in ("emit","mutation_write","transfer","finalize"))>prior.required(row,"plan_total_ns") or prior.required(row,"plan_total_ns")>prior.required(row,"snapshot_ns"):raise ValueError("prepared snapshot timer containment differs")
    if prior.required(row,"plan_transfer_plan_ns")>prior.required(row,"plan_transfer_ns") or prior.required(row,"plan_seed_check_ns")>prior.required(row,"plan_finalize_ns"):raise ValueError("nested snapshot work differs")


def audit_stdout(packet,config,binding):
    return prior.audit_stdout(packet,config,binding,read_call=read_call,read_samples=read_samples,geometry=(23,41,22),read_plan=read_plan)


def main():
    return prior.main(schema_name=SCHEMA,input_name="campaign76-neutral-collect-fixture.native.pb",
        bind_input=input_binding,make_recipe=fixed_recipe,make_script=stdin_source,audit_packet=audit_stdout,label="Campaign76")


if __name__=="__main__":raise SystemExit(main())
