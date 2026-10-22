#!/usr/bin/env python3
"""Opt-in equal-score collection: independent enriched DAG and three optima."""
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
from test_larch3_merger_collect_cli import SUMMARY_FIELDS as STRICT_SUMMARY,PHASE_FIELDS,VIEW_FIELDS,JOB_FIELDS,RANK_FIELDS,MOVE_FIELDS,OWNER_FIELDS,STATUS

SUMMARY_FIELDS=STRICT_SUMMARY|{"selection_mode"}
NEW_LINKS=((0,19,0),(19,20,0),(19,7,1),(20,2,0),(20,15,1),
    (0,21,0),(21,22,0),(21,15,1),(22,2,0),(22,7,1))
NEW_STATES=UNION_STATES+((0,0),)*4


def expected(neutral_k=2,nonuniform=False,choice=None):
    # These are TWO new optimal topologies, not strict K4's 25-record union.
    links=UNION_LINKS+NEW_LINKS[:5 if neutral_k==1 else 10]
    edgeweights=list(weights(nonuniform))+([1.,1.,7.,1.,1.,1.,1.,6.,1.,1.] if nonuniform else [1.]*10)[:len(links)-31]
    if neutral_k>=3:
        edgeweights[31]=-0.;edgeweights[33]=1.
    if neutral_k>=4:
        edgeweights[36]=-0.;edgeweights[38]=1.
    if choice is not None:
        indices=((0,1)+tuple(range(19,26)),tuple(range(31,36))+tuple(range(22,26)),tuple(range(36,41))+tuple(range(22,26)))[choice]
        links=tuple(links[i] for i in indices);edgeweights=[edgeweights[i] for i in indices]
    active={p for p,c,cl in links}|{c for p,c,cl in links};out={n:[] for n in active};leafsets={}
    for p,c,cl in links:out[p].append(c)
    def leaves(n):
        if n not in leafsets:leafsets[n]=frozenset((NAMES[n],)) if not out[n] else frozenset().union(*(leaves(c) for c in out[n]))
        return leafsets[n]
    keys={n:(n==0,tuple(sorted(leaves(n))),NEW_STATES[n],tuple(sorted(set(tuple(sorted(leaves(c))) for c in out[n])))) for n in active}
    arcs=set()
    for (p,c,cl),weight in zip(links,edgeweights):
        changes=tuple((site,a,b) for site,(a,b) in enumerate(zip(NEW_STATES[p],NEW_STATES[c]),1) if a!=b)
        arcs.add((keys[p],keys[c],tuple(sorted(leaves(c))),struct.pack("<f",weight),changes))
    return set(keys.values()),arcs


class NeutralCollectCli(unittest.TestCase):
    processes=0

    @classmethod
    def tearDownClass(cls):print(f"merger_collect_neutral_cli actual_subprocesses={cls.processes}")

    def invoke(self,source="",flags=()):
        type(self).processes+=1
        return subprocess.run([str(OPTIONS.larch3),*LIMITS,*flags],input=source,text=True,capture_output=True,timeout=45)

    @staticmethod
    def rows(actual,tag):return [dict(w.split("=",1) for w in line.split() if "=" in w) for line in actual.stdout.splitlines() if line.split() and line.split()[0]==tag]

    def success(self,actual):self.assertEqual((actual.returncode,actual.stderr),(0,""),actual.stderr)

    def check_neutral(self,actual,workers,count=3,k=2):
        tag="merger_collect_neutral";groups={s:self.rows(actual,tag+s) for s in ("","_before","_after","_phase","_view","_job","_rank","_move","_owner")}
        for suffix,fields,n in (("",SUMMARY_FIELDS,1),("_before",set(STATUS),1),("_after",set(STATUS),1),("_phase",PHASE_FIELDS,1),
            ("_view",VIEW_FIELDS,count),("_job",JOB_FIELDS,count),("_rank",RANK_FIELDS,k),("_move",MOVE_FIELDS,k*count),("_owner",OWNER_FIELDS,count)):
            self.assertEqual(len(groups[suffix]),n)
            for row in groups[suffix]:self.assertEqual(set(row),fields)
        s=groups[""][0];r=groups["_phase"][0]
        numbers(self,s,selection_mode=1,attempted=1,completed=1,count=count,max_moves=k,baseline_added=count,alternatives_added=count*k,temporary_source_current_bytes=0,controller_current_bytes=0)
        numbers(self,r,minimum_source_nodes=19,minimum_source_edges=31,minimum_mutations=2,minimum_dp_clades=27,minimum_payload_bytes=152,
            sampling_workers_used=workers,search_workers_used=min(count,workers))
        for beforeafter in ("_before","_after"):self.assertEqual(groups[beforeafter][0]["phase"],"ready")
        for i,j in enumerate(groups["_job"]):
            numbers(self,j,id=3+i,complete=1,scan_baseline_score=2,scan_baseline_ua_score=0,pairs=28,scored_pairs=20,invalid_pairs=8,profitable_pairs=0,ties=4,worse=16,
                query_count=21,ranked_moves=k,working_trial_committed=0,working_trial_rolled_back=20+k,working_node_slots=30+k,working_edge_slots=89+4*k,
                working_planned_additional_node_slots=28+k,baseline_score=2,baseline_ua_score=0,baseline_compact_mutations=2,baseline_mutations=2)
        witnesses=((1,2,4,1),(4,2,5,1),(7,4,2,1),(13,5,2,1))
        for rank in range(k):
            numbers(self,groups["_rank"][rank],rank=rank,eligible=count,added=count,assignment_workers_used=min(count,workers))
            for i,m in enumerate(groups["_move"][rank*count:(rank+1)*count]):
                w=witnesses[rank];numbers(self,m,id=3+i,rank=rank,eligible=1,begun=1,rolled_back=1,candidate_index=w[0],src=w[1],dst=w[2],lca=w[3],score=2,ua_score=0,
                    assigned_attempted=1,assigned_verified=1,assigned_added=1,assigned_score=2,assigned_ua_score=0,assigned_compact_mutations=2,assigned_mutations=2)
        for o in groups["_owner"]:numbers(self,o,working_current_bytes=0,assigned_current_bytes=0)
        self.assertFalse(self.rows(actual,"merger_collect_neutral_candidate"));self.assertFalse(self.rows(actual,"merger_collect_neutral_epoch"))

    def test_two_new_optima_sourcefree_current_generation_and_exact_choices(self):
        with tempfile.TemporaryDirectory(prefix="ogi-neutral-science-") as tmp:
            for storage,workers,nonuniform in (("chain",1,False),("cdra",4,True)):
                case=Path(tmp)/storage;case.mkdir();source=case/"source.pb";source.write_bytes(fixture_bytes(nonuniform));final=case/"final.pb";samples=[case/f"best{i}.pb" for i in range(3)]
                script=f'load(source,"{source}"); merger_begin(grow,source); drop(source); merger_collect(grow,1979,0,3,3,28,2);\nmerger_collect_neutral(grow,1979,3,\n3,3,28,2); objects; merger_publish_prepared(joined,grow); merger_retire(grow); validate(joined); save(joined,"{final}"); sample_min_many(best,joined,1979,0,3); drop(joined); validate(best_0,best_1,best_2);\n'
                for i,path in enumerate(samples):script+=f'save(best_{i},"{path}"); drop(best_{i});\n'
                actual=self.invoke(script+"objects; quit;\n",("--workers",str(workers),"--storage",storage));self.success(actual);self.check_neutral(actual,workers)
                graph=parse_native(final);self.assertEqual(actual_signature(graph),expected(2,nonuniform));self.assertEqual(world_costs(graph),[2,2,2,3,4,5,8])
                for i,choice in enumerate((1,0,2)):self.assertEqual(actual_signature(parse_native(samples[i])),expected(2,nonuniform,choice))
                jobs=self.rows(actual,"sample_min_job")
                for i,j in enumerate(jobs):numbers(self,j,choice_groups=1,rng_draws=1,source_edges_examined=(11,14,11)[i],selected_nodes=10,selected_edges=9,selected_mutations=2)
                strict=self.rows(actual,"merger_collect")[0];self.assertEqual(set(strict),STRICT_SUMMARY);numbers(self,strict,cumulative_graphs_added=10,cumulative_snapshot_calls=1)
                numbers(self,self.rows(actual,"merger_collect_neutral")[0],cumulative_graphs_added=19,cumulative_source_nodes=191,cumulative_source_edges=174,cumulative_duplicate_nodes=150,cumulative_duplicate_edges=133,
                    cumulative_projection_edges=172,cumulative_projection_mutations=52,cumulative_snapshot_calls=2,reserved_bytes=280*MIB)
                numbers(self,self.rows(actual,"merger_publish_prepared")[0],plan_built=1,plan_hit=0,output_nodes=23,output_edges=41,output_mutations=22)
                numbers(self,self.rows(actual,"objects")[-1],main_owned_bytes=192,graphs=0)

    def test_k_counts_records_weight_updates_prior_immutable_and_strict_isolation(self):
        with tempfile.TemporaryDirectory(prefix="ogi-neutral-ranks-") as tmp:
            for k in (1,4):
                case=Path(tmp)/str(k);case.mkdir();source=case/"source.pb";source.write_bytes(fixture_bytes(True));before=case/"before.pb";after=case/"after.pb";final=case/"final.pb"
                script=f'load(source,"{source}"); merger_begin(grow,source); drop(source); merger_collect(grow,1979,0,1,3,28,2); merger_publish_prepared(prior,grow); save(prior,"{before}"); merger_collect_neutral(grow,1979,3,1,3,28,{k}); save(prior,"{after}"); merger_publish_prepared(joined,grow); save(joined,"{final}"); drop(prior); drop(joined); merger_collect(grow,1979,9,1,3,64,2); merger_retire(grow); objects; quit;\n'
                actual=self.invoke(script);self.success(actual);self.check_neutral(actual,1,1,k);self.assertEqual(before.read_bytes(),after.read_bytes())
                self.assertEqual(actual_signature(parse_native(final)),expected(k,True));self.assertEqual(world_costs(parse_native(final)),[2,2,3,4,5,8] if k==1 else [2,2,2,3,4,5,8])
                last=self.rows(actual,"merger_collect_job")[-1];numbers(self,last,complete=1,profitable_pairs=0,ranked_moves=0,working_trial_committed=0)
                self.assertEqual(set(self.rows(actual,"merger_collect")[-1]),STRICT_SUMMARY);numbers(self,self.rows(actual,"objects")[-1],main_owned_bytes=192)

    def test_new_literal_grammar_and_check_only(self):
        with tempfile.TemporaryDirectory(prefix="ogi-neutral-grammar-") as tmp:
            path=Path(tmp)/"program.l3";path.write_text("merger_collect_neutral(grow,1979,3,4,3,28,4);")
            actual=self.invoke(flags=("--script",str(path),"--script-mode","submission","--check"));self.success(actual);self.assertEqual(actual.stdout,"")
            for body in ("1979,0,1,3,28","1979,0,1,3,28,2,1","1970+9,0,1,3,28,2","seed,0,1,3,28,2","-1,0,1,3,28,2","1979,0,0,3,28,2","1979,0,5,3,28,2", "1979,0,1,0,28,2","1979,0,1,3,0,2","1979,0,1,3,28,0","1979,0,1,3,28,5","1979,18446744073709551615,2,3,28,2","1979,0,1,3,18446744073709551615,2"):
                path.write_text("const seed=1979; merger_collect_neutral(grow,"+body+");")
                actual=self.invoke(flags=("--script",str(path),"--script-mode","submission","--check"));self.assertEqual((actual.returncode,actual.stdout),(1,""),body)

    def test_cap_budget_namespace_failures_and_fresh_retry(self):
        with tempfile.TemporaryDirectory(prefix="ogi-neutral-failure-") as tmp:
            source=Path(tmp)/"source.pb";source.write_bytes(fixture_bytes());never=Path(tmp)/"never.pb"
            for name,cap,flags in (("grow",27,()),("grow",28,("--controller-bytes","1")),("grow",28,("--working-bytes","1")),("grow",28,("--output-bytes","1")),("missing",28,()),("source",28,())):
                actual=self.invoke(f'load(source,"{source}"); merger_begin(grow,source); merger_collect_neutral({name},1979,0,1,3,{cap},2); save(source,"{never}");\n',flags)
                self.assertEqual(actual.returncode,1);self.assertIn("committed_commands=2;",actual.stderr);self.assertFalse(self.rows(actual,"merger_collect_neutral"));self.assertFalse(never.exists());self.assertNotIn("ownership imbalance",actual.stderr)
            actual=self.invoke(f'load(source,"{source}"); merger_begin(grow,source); drop(source); merger_collect_neutral(grow,1979,0,1,3,28,2); merger_publish_prepared(out,grow); merger_retire(grow); validate(out); drop(out); objects; quit;\n');self.success(actual);numbers(self,self.rows(actual,"objects")[-1],main_owned_bytes=192)

    def test_epipe_once_only_after_load_and_builder_handshake(self):
        with tempfile.TemporaryDirectory(prefix="ogi-neutral-epipe-") as tmp:
            source=Path(tmp)/"source.pb";source.write_bytes(fixture_bytes());never=Path(tmp)/"never.pb";type(self).processes+=1
            process=subprocess.Popen([str(OPTIONS.larch3),*LIMITS],stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True,restore_signals=False)
            try:
                process.stdin.write(f'load(source,"{source}");\n');process.stdin.flush();self.assertTrue(process.stdout.readline().startswith("loaded source "))
                process.stdin.write("merger_begin(grow,source);\n");process.stdin.flush();self.assertTrue(process.stdout.readline().startswith("merger_begin grow "))
                process.stdin.write("merger_collect_neutral(grow,1979,0,\n");process.stdin.flush();process.stdout.close();process.stdout=None
                _,error=process.communicate(f'1,3,28,2); save(source,"{never}");\n',timeout=45)
                self.assertEqual(process.returncode,1);self.assertIn("committed_commands=3;",error);self.assertIn("command output failed",error);self.assertFalse(never.exists())
            finally:
                if process.poll() is None:process.kill();process.communicate()


if __name__=="__main__":
    parser=argparse.ArgumentParser();parser.add_argument("--larch3",type=Path,required=True);OPTIONS,rest=parser.parse_known_args();unittest.main(argv=[sys.argv[0],*rest])
