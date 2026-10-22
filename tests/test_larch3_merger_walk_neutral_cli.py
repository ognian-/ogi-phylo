#!/usr/bin/env python3
"""Actual evolving uniform walk: independent weighted final-only union oracle."""
import argparse
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

from test_larch3_extract_cli import LIMITS,MIB
from test_sampling_campaign import parse_native
from test_larch3_spr_min_collect_cli import fixture_bytes,actual_signature,world_costs,numbers,NAMES,UNION_STATES,UNION_LINKS,weights
from test_larch3_merger_collect_cli import SUMMARY_FIELDS as STRICT_SUMMARY,PHASE_FIELDS as STRICT_PHASE,JOB_FIELDS as STRICT_JOB,VIEW_FIELDS,OWNER_FIELDS,STATUS

SUMMARY_FIELDS=(STRICT_SUMMARY-{"max_moves","alternatives_added"})|{"move_seed","max_steps","endpoint_eligible","endpoint_added"}
PHASE_FIELDS=STRICT_PHASE|{"publication_source_current_bytes","publication_controller_current_bytes"}|{"endpoint_"+k for k in "started workers_requested workers_used submitted succeeded failed cancelled reserved_bytes ns".split()}
JOB_FIELDS=set("index id initialized status search_status publication_status problem problem_offset walk_attempted no_eligible step_limit_reached cancelled score_known attempted_steps completed_steps accepted_steps profitable_commits neutral_commits initial_score initial_ua_score final_score final_ua_score pairs invalid_pairs scored_pairs improving ties worse query_count initial_nodes initial_edges initial_node_slots initial_edge_slots live_nodes live_edges node_slots edge_slots initial_rng_state final_rng_state rng_draws baseline_ns scan_ns selection_ns replay_ns topology_validation_ns query_ns walk_total_ns walk_allocations walk_tracked_copy_bytes prepare_ns search_ns publication_ns".split())|{k for k in STRICT_JOB if k.startswith("working_")}|{p+"_"+k for p in ("baseline","endpoint") for k in "status attempted verified add_attempted added problem problem_offset score ua_score compact_mutations nodes edges mutations alleles assignment_ns add_ns".split()}
LAST_FIELDS=set("index id attempted completed selected committed cancelled problem problem_offset eligible chosen_ordinal chosen_index chosen_src chosen_dst chosen_lca chosen_score chosen_ua_score initial_rng_state final_rng_state rng_draws selection_ns replay_ns topology_validation_ns total_ns scan_attempted scan_baseline_scored scan_complete scan_incomplete scan_selected scan_committed scan_cancelled scan_baseline_score scan_baseline_ua_score scan_score scan_ua_score scan_best_score scan_best_ua_score scan_best_index scan_src scan_dst scan_lca scan_pairs scan_invalid_pairs scan_scored_pairs scan_improving scan_ties scan_worse scan_query_count scan_initial_nodes scan_initial_edges scan_initial_node_slots scan_initial_edge_slots scan_live_nodes scan_live_edges scan_node_slots scan_edge_slots scan_baseline_ns scan_ns scan_replay_ns scan_validation_ns scan_query_ns scan_total_ns scan_allocations scan_tracked_copy_bytes chosen_old_parent chosen_old_destination_parent chosen_new_parent chosen_bridge_child chosen_removed_count chosen_new_count chosen_suppressed chosen_removed_edge0 chosen_removed_edge1 chosen_removed_edge2 chosen_removed_edge3 chosen_new_edge0 chosen_new_edge1 chosen_new_edge2 chosen_new_edge3".split())


def expected(nonuniform=False,choice=None):
    # Only FINAL endpoints enter the merger: IDs3/5 revisit the old optimum,
    # ID4 contributes AC|BDE. The intermediate c|ABDE tree is NOT added.
    states=UNION_STATES+((0,0),(0,0))
    links=UNION_LINKS+((0,19,0),(19,20,0),(19,15,1),(20,2,0),(20,7,1))
    edgeweights=list(weights(nonuniform))+[1.]*5
    for i in (1,20,21):edgeweights[i]=1. # Actual returning-endpoint minima.
    if choice is not None:
        keep=((0,1)+tuple(range(19,26)),tuple(range(31,36))+tuple(range(22,26)))[choice]
        links=tuple(links[i] for i in keep);edgeweights=[edgeweights[i] for i in keep]
    active={p for p,c,cl in links}|{c for p,c,cl in links};out={n:[] for n in active};leafsets={}
    for p,c,cl in links:out[p].append(c)
    def leaves(n):
        if n not in leafsets:leafsets[n]=frozenset((NAMES[n],)) if not out[n] else frozenset().union(*(leaves(c) for c in out[n]))
        return leafsets[n]
    keys={n:(n==0,tuple(sorted(leaves(n))),states[n],tuple(sorted(set(tuple(sorted(leaves(c))) for c in out[n])))) for n in active}
    arcs=set()
    for (p,c,cl),weight in zip(links,edgeweights):
        changes=tuple((site,a,b) for site,(a,b) in enumerate(zip(states[p],states[c]),1) if a!=b)
        arcs.add((keys[p],keys[c],tuple(sorted(leaves(c))),struct.pack("<f",weight),changes))
    return set(keys.values()),arcs


class WalkCli(unittest.TestCase):
    processes=0

    @classmethod
    def tearDownClass(cls):print(f"merger_walk_neutral_cli actual_subprocesses={cls.processes}")

    def invoke(self,source="",flags=()):
        type(self).processes+=1
        return subprocess.run([str(OPTIONS.larch3),*LIMITS,*flags],input=source,text=True,capture_output=True,timeout=45)

    @staticmethod
    def rows(actual,tag):return [dict(w.split("=",1) for w in line.split() if "=" in w) for line in actual.stdout.splitlines() if line.split() and line.split()[0]==tag]

    def success(self,actual):self.assertEqual((actual.returncode,actual.stderr),(0,""),actual.stderr)

    def check_walk(self,actual,workers):
        tag="merger_walk_neutral";groups={s:self.rows(actual,tag+s) for s in ("","_before","_after","_phase","_view","_job","_last","_owner")}
        for suffix,keys,n in (("",SUMMARY_FIELDS,1),("_before",set(STATUS),1),("_after",set(STATUS),1),("_phase",PHASE_FIELDS,1),("_view",VIEW_FIELDS,3),("_job",JOB_FIELDS,3),("_last",LAST_FIELDS,3),("_owner",OWNER_FIELDS,3)):
            self.assertEqual(len(groups[suffix]),n)
            for row in groups[suffix]:self.assertEqual(set(row),keys)
        s=groups[""][0];r=groups["_phase"][0]
        numbers(self,s,sample_seed=1979,move_seed=2718,start=3,count=3,radius=3,pair_cap=32,max_steps=2,baseline_added=3,endpoint_eligible=3,endpoint_added=3,
            cumulative_graphs_added=16,cumulative_source_nodes=161,cumulative_source_edges=147,cumulative_duplicate_nodes=125,cumulative_duplicate_edges=111,cumulative_projection_edges=145,cumulative_projection_mutations=46,
            cumulative_snapshot_calls=3,reserved_bytes=312*MIB,temporary_source_current_bytes=0,controller_current_bytes=0)
        source=int(r["native_source_current_bytes"]);control=int(r["search_controller_current_bytes"])
        numbers(self,r,minimum_mutations=2,minimum_dp_clades=27,minimum_payload_bytes=152,sampling_workers_used=workers,baseline_workers_used=min(3,workers),search_workers_used=min(3,workers),endpoint_workers_used=min(3,workers),
            sampling_reserved_bytes=source+int(r["native_controller_current_bytes"])+3*8*MIB,baseline_source_current_bytes=source,search_source_current_bytes=source,publication_source_current_bytes=source,
            baseline_controller_current_bytes=control,publication_controller_current_bytes=control,baseline_reserved_bytes=source+control+3*40*MIB,search_reserved_bytes=source+control+3*40*MIB,endpoint_reserved_bytes=source+control+3*40*MIB)
        initial=(1262366148647285805,7416426623646233049,10804284288654754602);final=(5617051713584131159,11771112188583078403,15158969853591599956)
        for i,(j,last) in enumerate(zip(groups["_job"],groups["_last"])):
            numbers(self,j,id=3+i,walk_attempted=1,score_known=1,no_eligible=0,step_limit_reached=1,attempted_steps=2,completed_steps=2,accepted_steps=2,profitable_commits=0,neutral_commits=2,
                initial_score=2,initial_ua_score=0,final_score=2,final_ua_score=0,pairs=56,invalid_pairs=16,scored_pairs=40,ties=8,worse=32,query_count=42,
                node_slots=52,edge_slots=177,initial_rng_state=initial[i],final_rng_state=final[i],rng_draws=2,working_trial_started=42,working_trial_rolled_back=40,working_trial_committed=2,working_planned_additional_node_slots=66,
                baseline_score=2,baseline_ua_score=0,baseline_compact_mutations=2,endpoint_verified=1,endpoint_added=1,endpoint_score=2,endpoint_ua_score=0,endpoint_compact_mutations=2,endpoint_mutations=2)
            numbers(self,last,completed=1,selected=1,committed=1,eligible=4,chosen_ordinal=(1,0,2)[i],chosen_index=(7,5,9)[i],chosen_src=(4,2,5)[i],chosen_dst=(5,5,4)[i],chosen_lca=3,chosen_score=2,chosen_ua_score=0,
                scan_complete=1,scan_selected=0,scan_committed=0,scan_best_index=(1<<64)-1,scan_src=(1<<64)-1,scan_dst=(1<<64)-1,scan_pairs=28,scan_scored_pairs=20,scan_query_count=21,scan_node_slots=51,scan_edge_slots=173,chosen_new_parent=51)
        for row in groups["_owner"]:numbers(self,row,working_current_bytes=0,assigned_current_bytes=0)
        self.assertFalse(self.rows(actual,"merger_walk_neutral_step"));self.assertFalse(self.rows(actual,"merger_walk_neutral_rank"))

    def test_final_only_endpoints_revisits_weights_and_sourcefree_sampling(self):
        with tempfile.TemporaryDirectory(prefix="ogi-walk-science-") as tmp:
            for storage,workers,nonuniform in (("chain",1,False),("cdra",4,True)):
                case=Path(tmp)/storage;case.mkdir();source=case/"source.pb";source.write_bytes(fixture_bytes(nonuniform));prior=case/"prior.pb";after=case/"prior-after.pb";final=case/"final.pb";samples=[case/f"best{i}.pb" for i in range(3)]
                script=f'load(source,"{source}"); merger_begin(grow,source); drop(source); merger_collect(grow,1979,0,3,3,28,2); merger_publish_prepared(prior,grow); save(prior,"{prior}");\nmerger_walk_neutral(grow,1979,2718,3,\n3,3,32,2); objects; save(prior,"{after}"); merger_publish_prepared(joined,grow); merger_retire(grow); drop(prior); validate(joined); save(joined,"{final}"); sample_min_many(best,joined,1979,0,3); drop(joined); validate(best_0,best_1,best_2);\n'
                for i,path in enumerate(samples):script+=f'save(best_{i},"{path}"); drop(best_{i});\n'
                actual=self.invoke(script+"objects; quit;\n",("--workers",str(workers),"--storage",storage));self.success(actual);self.check_walk(actual,workers)
                self.assertEqual(prior.read_bytes(),after.read_bytes());graph=parse_native(final);self.assertEqual(actual_signature(graph),expected(nonuniform));self.assertEqual(world_costs(graph),[2,2,3,4,5,8])
                for i,choice in enumerate((1,0,0)):self.assertEqual(actual_signature(parse_native(samples[i])),expected(nonuniform,choice))
                for i,j in enumerate(self.rows(actual,"sample_min_job")):numbers(self,j,choice_groups=1,rng_draws=1,source_edges_examined=(10,13,13)[i],selected_mutations=2)
                numbers(self,self.rows(actual,"objects")[-1],graphs=0,main_owned_bytes=192)

    def test_current_32_pair_scan_and_late_incomplete_prefix(self):
        with tempfile.TemporaryDirectory(prefix="ogi-walk-current-") as tmp:
            source=Path(tmp)/"source.pb";source.write_bytes(fixture_bytes());prefix=f'load(source,"{source}"); merger_begin(grow,source); drop(source); merger_collect(grow,1979,0,3,3,28,2);\n'
            actual=self.invoke(prefix+'merger_walk_neutral(grow,1979,2718,4,1,3,32,3); merger_publish_prepared(out,grow); merger_retire(grow); validate(out); drop(out); objects; quit;\n');self.success(actual)
            numbers(self,self.rows(actual,"merger_walk_neutral_job")[0],attempted_steps=3,completed_steps=3,accepted_steps=3,profitable_commits=0,neutral_commits=3,pairs=88,invalid_pairs=24,scored_pairs=64,query_count=67,
                node_slots=77,edge_slots=277,working_trial_rolled_back=64,working_trial_committed=3,final_score=2,final_ua_score=0,final_rng_state=4725082934196725272)
            numbers(self,self.rows(actual,"merger_walk_neutral_last")[0],scan_pairs=32,scan_scored_pairs=24,scan_query_count=25,chosen_index=1,chosen_src=2,chosen_dst=4,chosen_lca=3,chosen_ordinal=0,chosen_new_parent=76)
            failed=self.invoke(prefix+'merger_walk_neutral(grow,1979,2718,4,1,3,28,3); merger_publish_prepared(never,grow);\n')
            self.assertEqual(failed.returncode,1);self.assertIn("committed_commands=4;",failed.stderr);self.assertFalse(self.rows(failed,"merger_walk_neutral"));self.assertFalse(self.rows(failed,"merger_publish_prepared"));self.assertNotIn("ownership imbalance",failed.stderr)
            # A separate fixed raw-min5 case proves FINAL Fitch is real work:
            # uniform ordinal17 chooses a tie4, NOT strict best2; cached compact5
            # must become freshly assigned4, even though the commit is neutral.
            stale=self.invoke(f'load(source,"{source}"); merger_begin(grow,source); drop(source); merger_walk_neutral(grow,1979,2718,12,1,3,28,1); merger_publish_prepared(out,grow); merger_retire(grow); validate(out); drop(out); objects; quit;\n');self.success(stale)
            numbers(self,self.rows(stale,"merger_walk_neutral_job")[0],initial_score=4,final_score=4,accepted_steps=1,profitable_commits=0,neutral_commits=1,endpoint_compact_mutations=5,endpoint_score=4,endpoint_mutations=4,endpoint_verified=1)
            numbers(self,self.rows(stale,"merger_walk_neutral_last")[0],eligible=20,chosen_ordinal=17,chosen_index=24,chosen_src=8,chosen_dst=4,chosen_lca=3,chosen_score=4,scan_best_score=2,scan_improving=6,scan_ties=14)

    def test_no_eligible_is_known_success_without_endpoint_dispatch(self):
        with tempfile.TemporaryDirectory(prefix="ogi-walk-exhaustion-") as tmp:
            for zero in (False,True):
                source=Path(tmp)/f"source-{zero}.pb";source.write_bytes(fixture_bytes(neutral=zero));prepare='' if zero else 'merger_collect(grow,1979,0,3,3,28,2);'
                actual=self.invoke(f'load(source,"{source}"); merger_begin(grow,source); drop(source); {prepare} merger_walk_neutral(grow,1979,2718,3,1,1,8,2); merger_publish_prepared(out,grow); merger_retire(grow); validate(out); drop(out); objects; quit;\n');self.success(actual)
                numbers(self,self.rows(actual,"merger_walk_neutral")[0],baseline_added=1,endpoint_eligible=0,endpoint_added=0)
                numbers(self,self.rows(actual,"merger_walk_neutral_job")[0],score_known=1,no_eligible=1,step_limit_reached=0,attempted_steps=1,completed_steps=1,accepted_steps=0,final_score=0 if zero else 2,final_ua_score=0,pairs=8,invalid_pairs=8,scored_pairs=0,query_count=1,rng_draws=0,working_trial_committed=0,endpoint_attempted=0,endpoint_verified=0,endpoint_added=0)
                numbers(self,self.rows(actual,"merger_walk_neutral_phase")[0],endpoint_started=0,endpoint_submitted=0,endpoint_ns=0,publication_source_current_bytes=0,publication_controller_current_bytes=0)
                numbers(self,self.rows(actual,"objects")[-1],main_owned_bytes=192)

    def test_eight_captures_literal_staging_and_failure_cleanup(self):
        with tempfile.TemporaryDirectory(prefix="ogi-walk-grammar-") as tmp:
            path=Path(tmp)/"program.l3";path.write_text("merger_walk_neutral(grow,1979,2718,3,4,3,32,4);")
            actual=self.invoke(flags=("--script",str(path),"--script-mode","submission","--check"));self.success(actual);self.assertEqual(actual.stdout,"")
            for body in ("1979,2718,0,1,3,32","1979,2718,0,1,3,32,2,1","1970+9,2718,0,1,3,32,2","1979,seed,0,1,3,32,2","1979,-1,0,1,3,32,2", "1979,2718,0,0,3,32,2","1979,2718,0,5,3,32,2","1979,2718,0,1,0,32,2","1979,2718,0,1,3,0,2","1979,2718,0,1,3,32,0","1979,2718,0,1,3,32,5","1979,2718,18446744073709551615,2,3,32,2","1979,2718,0,1,3,18446744073709551615,2"):
                path.write_text("const seed=2718; merger_walk_neutral(grow,"+body+");")
                invalid=self.invoke(flags=("--script",str(path),"--script-mode","submission","--check"));self.assertEqual((invalid.returncode,invalid.stdout),(1,""),body)
            source=Path(tmp)/"source.pb";source.write_bytes(fixture_bytes());never=Path(tmp)/"never.pb"
            for name,flags in (("grow",("--controller-bytes","1")),("grow",("--working-bytes","1")),("grow",("--output-bytes","1")),("missing",()),("source",())):
                failure=self.invoke(f'load(source,"{source}"); merger_begin(grow,source); merger_walk_neutral({name},1979,2718,0,1,3,32,2); save(source,"{never}");\n',flags)
                self.assertEqual(failure.returncode,1);self.assertIn("committed_commands=2;",failure.stderr);self.assertFalse(never.exists());self.assertFalse(self.rows(failure,"merger_walk_neutral"))

    def test_epipe_once_only_after_load_and_builder_handshake(self):
        with tempfile.TemporaryDirectory(prefix="ogi-walk-epipe-") as tmp:
            source=Path(tmp)/"source.pb";source.write_bytes(fixture_bytes());never=Path(tmp)/"never.pb";type(self).processes+=1
            process=subprocess.Popen([str(OPTIONS.larch3),*LIMITS],stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True,restore_signals=False)
            try:
                process.stdin.write(f'load(source,"{source}");\n');process.stdin.flush();self.assertTrue(process.stdout.readline().startswith("loaded source "))
                process.stdin.write("merger_begin(grow,source);\n");process.stdin.flush();self.assertTrue(process.stdout.readline().startswith("merger_begin grow "))
                process.stdin.write("merger_walk_neutral(grow,1979,2718,0,\n");process.stdin.flush();process.stdout.close();process.stdout=None
                _,error=process.communicate(f'1,3,32,2); save(source,"{never}");\n',timeout=45)
                self.assertEqual(process.returncode,1);self.assertIn("committed_commands=3;",error);self.assertIn("command output failed",error);self.assertFalse(never.exists())
            finally:
                if process.poll() is None:process.kill();process.communicate()


if __name__=="__main__":
    parser=argparse.ArgumentParser();parser.add_argument("--larch3",type=Path,required=True);OPTIONS,rest=parser.parse_known_args();unittest.main(argv=[sys.argv[0],*rest])
