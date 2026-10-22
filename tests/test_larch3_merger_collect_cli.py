#!/usr/bin/env python3
"""Actual retained collection: independent wire fixture/science, no new owner."""
import argparse
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

from test_larch3_extract_cli import LIMITS,MIB
from test_sampling_campaign import parse_native
from test_larch3_spr_min_collect_cli import fixture_bytes,expected_signature,actual_signature,world_costs
from test_larch3_spr_min_collect_cli import SUMMARY_FIELDS as PRIVATE_SUMMARY,ROUND_FIELDS as PRIVATE_PHASE,VIEW_FIELDS as PRIVATE_VIEW,JOB_FIELDS as PRIVATE_JOB,RANK_FIELDS as PRIVATE_RANK,MOVE_FIELDS as PRIVATE_MOVE,OWNER_FIELDS,numbers
from test_larch3_merger_cli import STATUS,BUDGET

SUMMARY_FIELDS=set("builder_generation sample_seed start count radius pair_cap max_moves reserved_bytes attempted completed cancelled problem problem_offset total_ns baseline_added alternatives_added cumulative_graphs_added cumulative_source_nodes cumulative_source_edges cumulative_duplicate_nodes cumulative_duplicate_edges cumulative_add_calls cumulative_add_successes cumulative_add_failures cumulative_add_attempt_ns cumulative_snapshot_calls cumulative_snapshot_failures cumulative_snapshot_ns cumulative_projection_edges cumulative_projection_mutations cumulative_projection_alleles cumulative_projection_shared_updates".split())|{k for k in PRIVATE_SUMMARY if k.startswith("initial_")}|{p+"_"+k for p in ("temporary_source","controller") for k in BUDGET}
PHASE_FIELDS=PRIVATE_PHASE-{"round","generation","attempted","completed","phase_published","baseline_added","alternatives_added","round_total_ns"}-{k for k in PRIVATE_PHASE if k.startswith("snapshot_")}
VIEW_FIELDS=PRIVATE_VIEW-{"round","generation"};JOB_FIELDS=PRIVATE_JOB-{"round","generation"};RANK_FIELDS=PRIVATE_RANK-{"round","generation"};MOVE_FIELDS=PRIVATE_MOVE-{"round","generation"}


class MergerCollectCli(unittest.TestCase):
    processes=0

    @classmethod
    def tearDownClass(cls):print(f"merger_collect_cli actual_subprocesses={cls.processes}")

    def invoke(self,source="",flags=()):
        type(self).processes+=1
        return subprocess.run([str(OPTIONS.larch3),*LIMITS,*flags],input=source,text=True,capture_output=True,timeout=45)

    @staticmethod
    def rows(actual,tag):return [dict(w.split("=",1) for w in line.split() if "=" in w) for line in actual.stdout.splitlines() if line.split() and line.split()[0]==tag]

    def success(self,actual):self.assertEqual((actual.returncode,actual.stderr),(0,""),actual.stderr)

    def check_collection(self,actual,workers):
        groups={tag:self.rows(actual,"merger_collect"+tag) for tag in ("","_before","_after","_phase","_view","_job","_rank","_move","_owner")}
        for tag,fields,count in (("",SUMMARY_FIELDS,2),("_before",set(STATUS),2),("_after",set(STATUS),2),("_phase",PHASE_FIELDS,2),("_view",VIEW_FIELDS,6),("_job",JOB_FIELDS,6),("_rank",RANK_FIELDS,4),("_move",MOVE_FIELDS,12),("_owner",OWNER_FIELDS,6)):
            self.assertEqual(len(groups[tag]),count)
            for row in groups[tag]:self.assertEqual(set(row),fields)
        for call in range(2):
            active=call==0;s=groups[""][call];r=groups["_phase"][call]
            numbers(self,s,builder_generation=1,start=call*3,count=3,attempted=1,completed=1,baseline_added=3,alternatives_added=6*active,
                cumulative_graphs_added=(10,13)[call],cumulative_source_nodes=(101,131)[call],cumulative_source_edges=(93,120)[call],cumulative_duplicate_nodes=(73,100)[call],cumulative_duplicate_edges=(62,89)[call],
                cumulative_snapshot_calls=(1,3)[call],cumulative_projection_edges=(91,118)[call],cumulative_projection_mutations=(34,40)[call],temporary_source_current_bytes=0,controller_current_bytes=0,
                reserved_bytes=(64+32+32+32+3*40+call*32)*MIB)
            self.assertEqual(groups["_before"][call]["phase"],"ready");self.assertEqual(groups["_after"][call]["phase"],"ready")
            numbers(self,r,start=call*3,count=3,minimum_mutations=(5,2)[call],minimum_source_nodes=(11,19)[call],minimum_source_edges=(12,31)[call],sampling_workers_used=workers,search_workers_used=min(3,workers))
            for i,j in enumerate(groups["_job"][call*3:(call+1)*3]):
                numbers(self,j,id=call*3+i,complete=1,scan_baseline_score=(4,2)[call],scan_baseline_ua_score=0,pairs=28,invalid_pairs=8,scored_pairs=20,profitable_pairs=6*active,ties=(14,4)[call],worse=16*call,query_count=21,ranked_moves=2*active,
                    node_slots=30,edge_slots=89,working_node_slots=(32,30)[call],working_edge_slots=(97,89)[call],working_trial_committed=0,working_trial_rolled_back=(22,20)[call],baseline_score=(4,2)[call],baseline_mutations=(4,2)[call])
            for rank in groups["_rank"][call*2:(call+1)*2]:numbers(self,rank,eligible=3*active,added=3*active,assignment_started=int(active))
            for i,m in enumerate(groups["_move"][call*6:(call+1)*6]):
                numbers(self,m,eligible=int(active),begun=int(active),rolled_back=int(active),assigned_verified=int(active),assigned_added=int(active))
                if active:numbers(self,m,src=4,dst=(9,7)[i//3],score=(2,3)[i//3],candidate_index=(10,8)[i//3],assigned_score=(2,3)[i//3])
                else:numbers(self,m,candidate_index=(1<<64)-1,src=(1<<64)-1,dst=(1<<64)-1,assigned_attempted=0)
        for row in groups["_owner"]:numbers(self,row,working_current_bytes=0,assigned_current_bytes=0)

    def test_current_builder_sourcefree_two_calls_and_immutable_prior_output(self):
        with tempfile.TemporaryDirectory(prefix="ogi-retained-collect-science-") as temporary:
            for storage,workers in (("chain",1),("cdra",4)):
                case=Path(temporary)/storage;case.mkdir();source=case/"source.pb";source.write_bytes(fixture_bytes(nonuniform=True))
                first=case/"first.pb";first_after=case/"first-after.pb";last=case/"last.pb";samples=[case/("sample"+str(i)+".pb") for i in range(3)]
                script=f'load(source,"{source}"); merger_begin(grow,source); drop(source); objects;\nmerger_collect(grow,1979,0,\n3,3,28,2); objects; merger_publish_prepared(prior,grow); save(prior,"{first}");\nmerger_collect(grow,1979,3,3,3,28,2); objects; save(prior,"{first_after}"); merger_publish_prepared(joined,grow); merger_retire(grow); drop(prior); validate(joined); save(joined,"{last}"); sample_min_many(best,joined,1979,0,3); drop(joined); validate(best_0,best_1,best_2);\n'
                for i,path in enumerate(samples):script+=f'save(best_{i},"{path}"); drop(best_{i});\n'
                actual=self.invoke(script+"objects; quit;\n",("--storage",storage,"--workers",str(workers)));self.success(actual)
                self.assertEqual(first.read_bytes(),first_after.read_bytes())
                for path in (first,last):
                    graph=parse_native(path);self.assertEqual(actual_signature(graph),expected_signature(True));self.assertEqual(world_costs(graph),[2,3,4,5,8])
                for path in samples:self.assertEqual(actual_signature(parse_native(path)),expected_signature(True,True))
                self.assertEqual(self.rows(actual,"objects")[-1]["main_owned_bytes"],"192")
                self.assertEqual(len(self.rows(actual,"merger_begin")),1);self.assertEqual(len(self.rows(actual,"merger_collect")),2);self.assertEqual(len(self.rows(actual,"merger_retire")),1)
                self.check_collection(actual,workers)

    def test_no_public_graph_slot_needed_and_explicit_publication(self):
        with tempfile.TemporaryDirectory(prefix="ogi-retained-collect-slots-") as temporary:
            source=Path(temporary)/"source.pb";source.write_bytes(fixture_bytes())
            script=f'load(source,"{source}"); merger_begin(grow,source);\n'
            for i in range(15):script+=f'load(held{i},"{source}");\n'
            script+='objects; merger_collect(grow,1979,0,1,3,28,2); objects; drop(held0); merger_publish_prepared(out,grow); merger_retire(grow); validate(out);\n'
            script+='drop(source);'+''.join(f'drop(held{i});' for i in range(1,15))+'drop(out); objects; quit;\n'
            actual=self.invoke(script,("--aggregate-bytes",str(1024*MIB)));self.success(actual)
            self.assertEqual([row["graphs"] for row in self.rows(actual,"objects")],["16","16","0"])
            self.assertEqual(len(self.rows(actual,"merger_publish_prepared")),1)
            self.assertEqual(self.rows(actual,"objects")[-1]["main_owned_bytes"],"192")

    def test_check_only_single_builder_six_literals(self):
        with tempfile.TemporaryDirectory(prefix="ogi-retained-collect-grammar-") as temporary:
            path=Path(temporary)/"program.l3"
            path.write_text('merger_collect(grow,1979,3,4,3,28,4);')
            actual=self.invoke(flags=("--script",str(path),"--script-mode","submission","--check"));self.success(actual);self.assertEqual(actual.stdout,"")
            for body in ("1979,0,1,3,28","1979,0,1,3,28,2,1","1970+9,0,1,3,28,2","seed,0,1,3,28,2","-1,0,1,3,28,2",
                "1979,0,0,3,28,2","1979,0,5,3,28,2","1979,0,1,0,28,2","1979,0,1,3,0,2","1979,0,1,3,28,0","1979,0,1,3,28,5",
                "1979,18446744073709551615,2,3,28,2","1979,0,1,3,18446744073709551615,2"):
                path.write_text('const seed=1979; merger_collect(grow,'+body+');')
                actual=self.invoke(flags=("--script",str(path),"--script-mode","submission","--check"));self.assertEqual((actual.returncode,actual.stdout),(1,""),body)

    def test_cap_budget_namespace_failures_stop_suffix_and_fresh_retry(self):
        with tempfile.TemporaryDirectory(prefix="ogi-retained-collect-failure-") as temporary:
            source=Path(temporary)/"source.pb";source.write_bytes(fixture_bytes());never=Path(temporary)/"never.pb"
            for command,flags in (("merger_collect(grow,1979,0,1,3,27,2);",()),("merger_collect(grow,1979,0,1,3,28,2);",("--controller-bytes","1")),
                ("merger_collect(grow,1979,0,1,3,28,2);",("--working-bytes","1")),("merger_collect(grow,1979,0,1,3,28,2);",("--output-bytes","1")),
                ("merger_collect(missing,1979,0,1,3,28,2);",()),("merger_collect(source,1979,0,1,3,28,2);",())):
                actual=self.invoke(f'load(source,"{source}"); merger_begin(grow,source);\n'+command+f' save(source,"{never}");\n',flags)
                self.assertEqual(actual.returncode,1);self.assertIn("committed_commands=2;",actual.stderr);self.assertFalse(self.rows(actual,"merger_collect"));self.assertFalse(never.exists());self.assertNotIn("ownership imbalance",actual.stderr)
            actual=self.invoke(f'load(source,"{source}"); merger_begin(grow,source); drop(source); merger_collect(grow,1979,0,1,3,28,2); merger_publish_prepared(out,grow); merger_retire(grow); validate(out); drop(out); objects; quit;\n');self.success(actual)
            self.assertEqual(self.rows(actual,"objects")[-1]["main_owned_bytes"],"192")

    def test_output_failure_executes_collection_once_after_load_handshake(self):
        with tempfile.TemporaryDirectory(prefix="ogi-retained-collect-epipe-") as temporary:
            source=Path(temporary)/"source.pb";never=Path(temporary)/"never.pb";source.write_bytes(fixture_bytes())
            type(self).processes+=1
            process=subprocess.Popen([str(OPTIONS.larch3),*LIMITS],stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True,restore_signals=False)
            try:
                process.stdin.write(f'load(source,"{source}");\n');process.stdin.flush();self.assertTrue(process.stdout.readline().startswith("loaded source "))
                process.stdin.write('merger_begin(grow,source);\n');process.stdin.flush();self.assertTrue(process.stdout.readline().startswith("merger_begin grow "))
                process.stdin.write('merger_collect(grow,1979,0,\n');process.stdin.flush();process.stdout.close();process.stdout=None
                _,error=process.communicate(f'1,3,28,2); save(source,"{never}");\n',timeout=45)
                self.assertEqual(process.returncode,1);self.assertIn("committed_commands=3;",error);self.assertIn("command output failed",error);self.assertFalse(never.exists())
            finally:
                if process.poll() is None:process.kill();process.communicate()


if __name__=="__main__":
    parser=argparse.ArgumentParser();parser.add_argument("--larch3",type=Path,required=True);OPTIONS,rest=parser.parse_known_args();unittest.main(argv=[sys.argv[0],*rest])
