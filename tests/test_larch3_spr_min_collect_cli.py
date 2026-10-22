#!/usr/bin/env python3
"""Actual collect CLI, with independent literal graph and ranked-union oracle."""
import argparse
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

from test_larch3_extract_cli import LIMITS,MIB
from test_sampling_campaign import integer,message,varint,parse_native
from test_larch3_spr_min_feedback_cli import actual_signature,world_costs

STATES=((0,0),(0,0),(0,0),(0,0),(0,0),(1,1),(0,0),(0,0),(0,1),(1,1),(2,2))
NAMES={2:b"a",5:b"b",7:b"c",8:b"d",9:b"e"}
BASE=((0,1,0),(1,2,0),(1,3,1),(3,4,0),(3,5,1),(4,6,0),(4,7,1),(6,8,0),(6,9,1),(4,10,0),(10,8,0),(10,9,1))
# Independent FOUR contributions, not sequential descent: original DAG,
# assigned baseline4, direct rank0 score2, then distinct rank1 score3.
UNION_STATES=STATES+((0,1),(0,1),(0,1),(0,0),(0,1),(1,1),(1,1),(1,1))
UNION_LINKS=BASE+((1,11,1),(11,12,0),(11,5,1),(12,13,0),(12,7,1),(13,8,0),(13,9,1),
    (1,14,1),(14,7,0),(14,15,1),(15,8,0),(15,16,1),(16,9,0),(16,5,1),
    (14,18,1),(18,17,0),(18,5,1),(17,8,0),(17,9,1))


def weights(nonuniform=False):
    return ((-0.0,)+tuple(float(i+1) for i in range(1,12))+(3.,4.,5.,6.,7.,8.,9.)+(1.,7.,6.,8.,1.,1.,1.)+(1.,1.,1.,8.,9.)) if nonuniform else (-0.0,)+(1.0,)*30


def fixture_bytes(nonuniform=False,neutral=False,noops=False):
    states=((0,0),)*11 if neutral else STATES
    result=message(3,b"independent-ranked-collect")+message(4,b"AA")
    for i,(p,c,clade) in enumerate(BASE):
        edge=integer(1,151000+19*i)+integer(2,121000+13*p)+integer(3,clade)+integer(4,121000+13*c)
        for site,(before,after) in enumerate(zip(states[p],states[c]),1):
            if before!=after:edge+=message(5,integer(1,site)+integer(2,before)+message(3,varint(after)))
        if noops and not i:edge+=message(5,integer(1,1)+integer(2,0)+message(3,varint(0)))
        result+=message(1,edge+varint(6<<3|5)+struct.pack("<f",weights(nonuniform)[i]))
    for n in range(11):result+=message(2,integer(1,121000+13*n)+(message(2,NAMES[n]) if n in NAMES else b""))
    return result


def expected_signature(nonuniform=False,minimum=False):
    links=UNION_LINKS if not minimum else (UNION_LINKS[0],UNION_LINKS[1])+UNION_LINKS[19:26]
    edgeweights=weights(nonuniform) if not minimum else (weights(nonuniform)[0],weights(nonuniform)[1])+weights(nonuniform)[19:26]
    active={p for p,c,cl in links}|{c for p,c,cl in links};out={n:[] for n in active}
    for p,c,cl in links:out[p].append(c)
    leafsets={}
    def leaves(n):
        if n not in leafsets:leafsets[n]=frozenset((NAMES[n],)) if not out[n] else frozenset().union(*(leaves(c) for c in out[n]))
        return leafsets[n]
    keys={n:(n==0,tuple(sorted(leaves(n))),UNION_STATES[n],tuple(sorted(set(tuple(sorted(leaves(c))) for c in out[n])))) for n in active}
    edges=set()
    for (p,c,cl),weight in zip(links,edgeweights):
        changes=tuple((s,a,b) for s,(a,b) in enumerate(zip(UNION_STATES[p],UNION_STATES[c]),1) if a!=b)
        edges.add((keys[p],keys[c],tuple(sorted(leaves(c))),struct.pack("<f",weight),changes))
    return set(keys.values()),edges


class CollectCli(unittest.TestCase):
    processes=0

    @classmethod
    def tearDownClass(cls):print(f"spr_min_collect_cli actual_subprocesses={cls.processes}")

    def invoke(self,source="",flags=()):
        type(self).processes+=1
        return subprocess.run([str(OPTIONS.larch3),*LIMITS,*flags],input=source,text=True,capture_output=True,timeout=45)

    @staticmethod
    def rows(actual,tag):return [dict(w.split("=",1) for w in line.split() if "=" in w) for line in actual.stdout.splitlines() if line.split() and line.split()[0]==tag]

# Literal wire contracts reused only for unchanged concrete groups, never from
# the new production renderer/checker. New collection groups are independent.
from test_larch3_spr_min_feedback_cli import SUMMARY_FIELDS as OLD_SUMMARY,ROUND_FIELDS as OLD_ROUND,VIEW_FIELDS,OWNER_FIELDS
SUMMARY_FIELDS=(OLD_SUMMARY-{"max_epochs"})|{"max_moves"}
ROUND_FIELDS=(OLD_ROUND-{"endpoint_eligible","endpoint_added","publication_source_current_bytes","publication_controller_current_bytes"}-{k for k in OLD_ROUND if k.startswith("endpoint_")})|{"alternatives_added"}
ASSIGNMENT=("status attempted verified add_attempted added problem problem_offset score ua_score compact_mutations nodes edges mutations alleles assignment_ns add_ns").split()
BATCH=("started workers_requested workers_used submitted succeeded failed cancelled reserved_bytes ns").split()
JOB_FIELDS=set("round generation index id initialized status search_status publication_status problem problem_offset scan_attempted baseline_scored complete incomplete cancelled scan_baseline_score scan_baseline_ua_score pairs invalid_pairs scored_pairs profitable_pairs ties worse query_count ranked_moves initial_nodes initial_edges initial_node_slots initial_edge_slots live_nodes live_edges node_slots edge_slots baseline_ns scan_ns rank_ns query_ns scan_total_ns scan_allocations scan_tracked_copy_bytes working_attempted working_applied working_rejected working_budget_failures working_local_checks working_ancestor_steps working_live_nodes working_live_edges working_node_slots working_edge_slots working_planned_additional_node_slots working_inventory_growths working_inventory_copied_bytes working_trial_started working_trial_committed working_trial_rolled_back working_planned_bytes working_reserved_bytes working_metadata_bytes working_virtual_bytes working_index_bytes prepare_ns search_ns last_publication_ns".split())|{"baseline_"+k for k in ASSIGNMENT}
RANK_FIELDS=set("round generation rank eligible added source_current_bytes controller_current_bytes".split())|{"assignment_"+k for k in BATCH}
MOVE_FIELDS=set("round generation index id rank eligible begun rolled_back problem problem_offset candidate_index src dst lca score ua_score begin_ns rollback_ns".split())|{"assigned_"+k for k in ASSIGNMENT}


def numbers(test,row,**values):
    for key,value in values.items():test.assertEqual(int(row[key]),value,key)


def check_collect(test,actual,workers,count=3,noops=False):
    tags=("spr_min_collect","spr_collect_round","spr_collect_view","spr_collect_job","spr_collect_rank","spr_collect_move","spr_collect_owner")
    groups=[test.rows(actual,tag) for tag in tags]
    test.assertEqual(list(map(len,groups)),[1,1,count,count,2,2*count,count])
    for rows,keys in zip(groups,(SUMMARY_FIELDS,ROUND_FIELDS,VIEW_FIELDS,JOB_FIELDS,RANK_FIELDS,MOVE_FIELDS,OWNER_FIELDS)):
        for row in rows:test.assertEqual(set(row),keys)
    s=groups[0][0];r=groups[1][0]
    numbers(test,s,sample_seed=1979,count=count,radius=3,pair_cap=28,max_moves=2,rounds=1,completed_rounds=1,published=1,initial_nodes=11,initial_edges=12,initial_mutations=11,
        graphs_added=1+3*count,source_nodes=11+30*count,source_edges=12+27*count,duplicate_nodes=27*count-8,duplicate_edges=27*count-19,
        snapshot_calls=2,snapshot_failures=0,projection_edges=10+27*count,projection_mutations=7+9*count+int(noops),controller_current_bytes=0,merger_current_bytes=0)
    numbers(test,s,reserved_bytes=(64+32+32+32+count*40)*MIB)
    numbers(test,r,round=0,generation=0,start=0,count=count,baseline_added=count,alternatives_added=2*count,minimum_mutations=5,minimum_source_nodes=11,minimum_source_edges=12,
        runtime_workers_requested=workers,runtime_workers_prepared=workers,sampling_workers_used=workers,baseline_workers_used=min(count,workers),search_workers_used=min(count,workers),
        snapshot_nodes=19,snapshot_edges=31,snapshot_mutations=20,snapshot_plan_built=1,snapshot_plan_invalidated=1)
    source=int(r["native_source_current_bytes"]);controller=int(r["search_controller_current_bytes"])
    numbers(test,r,sampling_reserved_bytes=source+int(r["native_controller_current_bytes"])+count*8*MIB,baseline_source_current_bytes=source,search_source_current_bytes=source,
        baseline_reserved_bytes=source+controller+count*40*MIB,search_reserved_bytes=source+controller+count*40*MIB)
    for i,(v,j) in enumerate(zip(groups[2],groups[3])):
        for row in (v,j):numbers(test,row,round=0,generation=0,index=i,id=i)
        numbers(test,v,selected_nodes=10,selected_edges=9,selected_mutations=5,selected_alleles=5,choice_groups=0,rng_draws=0,payload_copied_bytes=0,validation_leaves=5)
        numbers(test,j,scan_attempted=1,baseline_scored=1,complete=1,incomplete=0,scan_baseline_score=4,scan_baseline_ua_score=0,pairs=28,invalid_pairs=8,scored_pairs=20,
            profitable_pairs=6,ties=14,worse=0,query_count=21,ranked_moves=2,node_slots=30,edge_slots=89,working_node_slots=32,working_edge_slots=97,
            working_planned_additional_node_slots=30,working_trial_started=22,working_trial_rolled_back=22,working_trial_committed=0,baseline_score=4,baseline_compact_mutations=5,baseline_mutations=4)
    for k,w in enumerate(((10,4,9,3,2),(8,4,7,3,3))):
        rank=groups[4][k];numbers(test,rank,rank=k,eligible=count,added=count,source_current_bytes=source,controller_current_bytes=controller,
            assignment_workers_used=min(count,workers),assignment_reserved_bytes=source+controller+count*40*MIB)
        for i,m in enumerate(groups[5][k*count:(k+1)*count]):
            numbers(test,m,round=0,generation=0,index=i,id=i,rank=k,eligible=1,begun=1,rolled_back=1,candidate_index=w[0],src=w[1],dst=w[2],lca=w[3],score=w[4],ua_score=0,
                assigned_attempted=1,assigned_verified=1,assigned_added=1,assigned_score=w[4],assigned_mutations=w[4],assigned_compact_mutations=5)
            if k==1:test.assertEqual(m["assigned_assignment_ns"],groups[3][i]["last_publication_ns"])
    for i,o in enumerate(groups[6]):numbers(test,o,index=i,working_current_bytes=0,assigned_current_bytes=0)
    for forbidden in ("spr_collect_epoch","spr_collect_candidate","spr_min_feedback","spr_min_descent_many"):test.assertFalse(test.rows(actual,forbidden))


def success(test,actual):test.assertEqual((actual.returncode,actual.stderr),(0,""),actual.stderr)


def test_full_union(self):
    with tempfile.TemporaryDirectory(prefix="ogi-collect-science-") as temporary:
        root=Path(temporary)
        for storage,workers,nonuniform in (("chain",1,False),("cdra",4,True)):
            case=root/storage;case.mkdir()
            source=case/"source.pb";source.write_bytes(fixture_bytes(nonuniform));original=source.read_bytes()
            before=case/"before.pb";after=case/"after.pb";final=case/"final.pb";samples=[case/("best"+str(i)+".pb") for i in range(3)];name="d"*63
            script=f'load(source,"{source}"); save(source,"{before}"); objects;\nspr_min_collect({name},source,1979,\n3,3,28,2,1); objects; save(source,"{after}");\ndrop(source); validate({name}); save({name},"{final}"); sample_min_many(best,{name},1979,0,3); drop({name}); validate(best_0,best_1,best_2); objects;\n'
            for i,path in enumerate(samples):script+=f'save(best_{i},"{path}"); drop(best_{i});\n'
            actual=self.invoke(script+"objects; quit;\n",("--storage",storage,"--workers",str(workers),"--max-search-nodes","10","--max-search-leaves","5"));success(self,actual)
            self.assertEqual(source.read_bytes(),original);self.assertEqual(before.read_bytes(),after.read_bytes());graph=parse_native(final)
            self.assertEqual(actual_signature(graph),expected_signature(nonuniform));self.assertEqual(world_costs(graph),[2,3,4,5,8])
            self.assertEqual((len(graph["nodes"]),len(graph["edges"]),sum(len(e["mutations"]) for e in graph["edges"])),(19,31,20))
            for sample in samples:self.assertEqual(actual_signature(parse_native(sample)),expected_signature(nonuniform,True))
            self.assertEqual([r["graphs"] for r in self.rows(actual,"objects")],["1","2","3","0"]);self.assertEqual(self.rows(actual,"objects")[-1]["main_owned_bytes"],"192");check_collect(self,actual,workers)


def test_rank_availability_not_topology_dedup_and_one_slot(self):
    with tempfile.TemporaryDirectory(prefix="ogi-collect-ranks-") as temporary:
        root=Path(temporary);source=root/"source.pb";source.write_bytes(fixture_bytes())
        for radius,cap,k,geometry,costs,available in ((3,28,1,(17,26,17),[2,4,5,8],1),(2,20,4,(17,26,18),[3,4,5,8],2)):
            final=root/(f"out-r{radius}-k{k}.pb");actual=self.invoke(f'load(source,"{source}"); spr_min_collect(out,source,1979,1,{radius},{cap},{k},1); drop(source); validate(out); save(out,"{final}"); drop(out); objects; quit;\n');success(self,actual)
            graph=parse_native(final);self.assertEqual((len(graph["nodes"]),len(graph["edges"]),sum(len(e["mutations"]) for e in graph["edges"])),geometry);self.assertEqual(world_costs(graph),costs)
            job=self.rows(actual,"spr_collect_job")[0];numbers(self,job,ranked_moves=available,working_trial_committed=0)
            ranks=self.rows(actual,"spr_collect_rank");self.assertEqual([int(r["eligible"]) for r in ranks],[int(i<available) for i in range(k)])
            for row in ranks[available:]:numbers(self,row,assignment_started=0,assignment_ns=0,source_current_bytes=0,controller_current_bytes=0)
        source.write_bytes(fixture_bytes(noops=True));script=f'load(source,"{source}");\n'
        for i in range(14):script+=f'sample(held{i},source,1979,{i});\n'
        actual=self.invoke(script+'objects; spr_min_collect(out,source,1979,3,3,28,2,1); objects; drop(source); validate(out);\n'+''.join(f'drop(held{i});\n' for i in range(14))+'drop(out); objects; quit;\n');success(self,actual)
        self.assertEqual([r["graphs"] for r in self.rows(actual,"objects")],["15","16","0"]);check_collect(self,actual,1,noops=True)


def test_literal_grammar(self):
    with tempfile.TemporaryDirectory(prefix="ogi-collect-grammar-") as temporary:
        path=Path(temporary)/"script.l3";valid='spr_min_collect('+("d"*63)+',source,1979,4,3,28,4,2);'
        path.write_text('load(source,"must-not-open.pb");\n'+valid);actual=self.invoke(flags=("--script",str(path),"--script-mode","submission","--check"));success(self,actual);self.assertEqual(actual.stdout,"")
        for body in ("1979,1,3,28,2","1979,1,3,28,2,1,1","-1,1,3,28,2,1","1970+9,1,3,28,2,1","seed,1,3,28,2,1","18446744073709551616,1,3,28,2,1","1979,0,3,28,2,1","1979,5,3,28,2,1","1979,1,0,28,2,1","1979,1,3,0,2,1","1979,1,3,28,0,1","1979,1,3,28,5,1","1979,1,3,28,2,0","1979,1,3,28,2,3"):
            path.write_text('load(source,"must-not-open.pb"); const seed=1979;\nspr_min_collect(out,source,'+body+');');actual=self.invoke(flags=("--script",str(path),"--script-mode","submission","--check"))
            self.assertEqual((actual.returncode,actual.stdout),(1,""),body);self.assertNotIn("cannot open",actual.stderr)


def test_failed_private_prefix_and_fresh_retry(self):
    with tempfile.TemporaryDirectory(prefix="ogi-collect-failure-") as temporary:
        root=Path(temporary);source=root/"source.pb";never=root/"never.pb";source.write_bytes(fixture_bytes());original=source.read_bytes()
        for prefix,command,flags,committed in (("","spr_min_collect(out,source,1979,1,3,27,2,1);",(),1),
            ("","spr_min_collect(out,source,1979,1,3,28,2,1);",("--controller-bytes","1"),1),
            ("","spr_min_collect(out,source,1979,1,3,28,2,1);",("--working-bytes","1"),1),
            ("","spr_min_collect(out,source,1979,1,3,28,2,1);",("--output-bytes","1"),1),
            ("","spr_min_collect(out,missing,1979,1,3,28,2,1);",(),1),
            ("sample(out,source,1979,0);","spr_min_collect(out,source,1979,1,3,28,2,1);",(),2),
            ("sample(parent,source,1979,0); extract(fragment,parent,1);","spr_min_collect(out,fragment,1979,1,3,28,2,1);",(),3)):
            actual=self.invoke(f'load(source,"{source}");\n'+prefix+command+f' save(source,"{never}");\n',flags)
            self.assertEqual(actual.returncode,1);self.assertIn(f"committed_commands={committed};",actual.stderr);self.assertFalse(self.rows(actual,"spr_min_collect"));self.assertFalse(never.exists());self.assertEqual(source.read_bytes(),original);self.assertNotIn("ownership imbalance",actual.stderr)
        actual=self.invoke(f'load(source,"{source}"); spr_min_collect(out,source,1979,1,3,28,2,1); drop(source); validate(out); drop(out); objects; quit;\n');success(self,actual);self.assertEqual(self.rows(actual,"objects")[-1]["main_owned_bytes"],"192")


def test_zero_and_epipe_once_only(self):
    with tempfile.TemporaryDirectory(prefix="ogi-collect-output-") as temporary:
        source=Path(temporary)/"source.pb";source.write_bytes(fixture_bytes(neutral=True))
        actual=self.invoke(f'load(source,"{source}"); spr_min_collect(out,source,1979,1,3,28,2,1); drop(source); validate(out); drop(out); objects; quit;\n');success(self,actual)
        numbers(self,self.rows(actual,"spr_min_collect")[0],initial_nodes=10,initial_edges=9,initial_mutations=0,graphs_added=2)
        numbers(self,self.rows(actual,"spr_collect_job")[0],scan_baseline_score=0,complete=1,ranked_moves=0,baseline_added=1)
        for rank in self.rows(actual,"spr_collect_rank"):numbers(self,rank,eligible=0,added=0,assignment_started=0)
        source.write_bytes(fixture_bytes());type(self).processes+=1
        process=subprocess.Popen([str(OPTIONS.larch3),*LIMITS],stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True,restore_signals=False)
        never=Path(temporary)/"never.pb"
        try:
            process.stdin.write(f'load(source,"{source}");\n');process.stdin.flush();self.assertTrue(process.stdout.readline().startswith("loaded source "))
            process.stdin.write("spr_min_collect(out,source,1979,\n");process.stdin.flush();process.stdout.close();process.stdout=None
            _,error=process.communicate(f'1,3,28,2,1); save(out,"{never}");\n',timeout=45)
            self.assertEqual(process.returncode,1,error);self.assertIn("committed_commands=2;",error);self.assertIn("command output failed",error);self.assertFalse(never.exists());self.assertNotIn("ownership imbalance",error)
        finally:
            if process.poll() is None:process.kill();process.communicate()


CollectCli.test_independent_full_union=test_full_union
CollectCli.test_rank_availability_and_single_free_slot=test_rank_availability_not_topology_dedup_and_one_slot
CollectCli.test_check_only_six_literal_fields=test_literal_grammar
CollectCli.test_private_prefix_failure_and_retry=test_failed_private_prefix_and_fresh_retry
CollectCli.test_known_zero_and_output_failure=test_zero_and_epipe_once_only

if __name__=="__main__":
    parser=argparse.ArgumentParser();parser.add_argument("--larch3",type=Path,required=True);OPTIONS,rest=parser.parse_known_args();unittest.main(argv=[sys.argv[0],*rest])
