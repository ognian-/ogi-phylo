#!/usr/bin/env python3
"""Actual descent command: independent wire source, topology and assignment oracle."""
import argparse
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

from test_larch3_extract_cli import LIMITS,MIB
from test_sampling_campaign import integer,message,varint,parse_native
from test_larch3_spr_min_many_cli import OLD_SUMMARY,MINIMUM,VIEW
SUMMARY=(OLD_SUMMARY-{"seed","trials"})|{"radius","pair_cap","max_epochs"}|MINIMUM
JOB_SCHEMA=set("id source handle initialized status search_status publication_status problem problem_offset descent_attempted converged epoch_limit_reached cancelled score_known attempted_epochs completed_epochs committed_epochs initial_score initial_ua_score final_score final_ua_score pairs invalid_pairs scored_pairs improving ties worse query_count initial_nodes initial_edges initial_node_slots initial_edge_slots live_nodes live_edges node_slots edge_slots baseline_ns scan_ns replay_ns topology_validation_ns query_ns descent_total_ns descent_allocations descent_tracked_copy_bytes last_attempted last_baseline_scored last_complete last_incomplete last_selected last_committed last_cancelled last_baseline_score last_baseline_ua_score last_score last_ua_score last_best_score last_best_ua_score last_best_index last_src last_dst last_lca last_pairs last_invalid_pairs last_scored_pairs last_improving last_ties last_worse last_query_count last_initial_nodes last_initial_edges last_initial_node_slots last_initial_edge_slots last_live_nodes last_live_edges last_node_slots last_edge_slots last_baseline_ns last_scan_ns last_replay_ns last_topology_validation_ns last_query_ns last_total_ns last_allocations last_tracked_copy_bytes last_winner_old_parent last_winner_old_destination_parent last_winner_new_parent last_winner_bridge_child last_winner_removed_count last_winner_new_count last_winner_suppressed last_winner_removed_edge0 last_winner_removed_edge1 last_winner_removed_edge2 last_winner_removed_edge3 last_winner_new_edge0 last_winner_new_edge1 last_winner_new_edge2 last_winner_new_edge3 working_attempted working_applied working_rejected working_budget_failures working_local_checks working_ancestor_steps working_live_nodes working_live_edges working_node_slots working_edge_slots working_planned_additional_node_slots working_inventory_growths working_inventory_copied_bytes working_trial_started working_trial_committed working_trial_rolled_back working_planned_bytes working_reserved_bytes working_metadata_bytes working_virtual_bytes working_index_bytes compact_nodes compact_edges compact_mutations compact_remap_bytes compact_payload_copied_bytes compact_count_edges compact_write_edges compact_ns compact_strings compact_samples compact_annotations assigned_nodes assigned_edges assigned_leaves assigned_active_sites publication_source_score publication_source_ua_score assigned_score assigned_ua_score assigned_mutations assigned_alleles assigned_tiles assigned_dp_passes assigned_node_site_cells assigned_edge_site_cells assigned_leaf_lookups assigned_workspace_bytes assigned_payload_copied_bytes assigned_ns validation_nodes validation_edges validation_leaves validation_active_sites validation_score validation_ua_score validation_node_site_cells validation_edge_site_cells validation_ns validation_tiles validation_workspace_bytes working_limit_bytes working_current_bytes working_peak_bytes working_scratch_peak_bytes working_allocations working_tracked_copy_bytes output_limit_bytes output_current_bytes output_peak_bytes output_scratch_peak_bytes output_allocations output_tracked_copy_bytes prepare_ns search_ns publication_ns".split())


STATES=((0,0),(0,0),(0,0),(0,0),(0,0),(1,1),(0,0),(0,0),(0,1),(1,1),(2,2))
LINKS=((0,1,0),(1,2,0),(1,3,1),(3,4,0),(3,5,1),(4,6,0),(4,7,1),(6,8,0),(6,9,1),(4,10,0),(10,8,0),(10,9,1))
NAMES={2:b"a",5:b"b",7:b"c",8:b"d",9:b"e"}
NONE=(1<<64)-1


def fixture_bytes(neutral=False):
    # Different literal IDs/weights from native C++ fixtures and hostcampaign.
    # Only TWO reference sites, no third invariant column or production builder.
    result=message(3,b"independent-descent")+message(4,b"AA")
    states=((0,0),)*11 if neutral else STATES
    for i,(parent,child,clade) in enumerate(LINKS):
        edge=integer(1,91000+17*i)+integer(2,82000+11*parent)+integer(3,clade)+integer(4,82000+11*child)
        for position,(before,after) in enumerate(zip(states[parent],states[child]),1):
            if before!=after:edge+=message(5,integer(1,position)+integer(2,before)+message(3,varint(after)))
        result+=message(1,edge+varint(6<<3|5)+struct.pack("<f",-0.0 if i==0 else float(i+2)))
    for node in range(11):result+=message(2,integer(1,82000+11*node)+(message(2,NAMES[node]) if node in NAMES else b""))
    return result


def endpoint(steps):
    # Prescribed moves only, not the production radius iterator/scorer. All
    # intermediate query tombstones are irrelevant to this independent shape.
    tree={0:[1],1:[2,3],2:[],3:[4,5],4:[6,7],5:[],6:[8,9],7:[],8:[],9:[]}
    for src,dst,new in ((5,6,22),(5,9,35))[:steps]:
        parent={child:node for node,children in tree.items() for child in children};old=parent[src];sibling=next(child for child in tree[old] if child!=src);grand=parent[old]
        tree[grand][tree[grand].index(old)]=sibling;tree[old]=[]
        destination_parent=next(node for node,children in tree.items() if dst in children)
        tree[destination_parent][tree[destination_parent].index(dst)]=new;tree[new]=[dst,src]
    return tree


def assigned_roles(tree,neutral=False):
    leafstates={node:((0,0) if neutral else STATES[node]) for node in NAMES};mask={};cost=[0,0]
    def post(node):
        if not tree[node]:mask[node]=[1<<state for state in leafstates[node]];return
        for child in tree[node]:post(child)
        mask[node]=list(mask[tree[node][0]])
        for child in tree[node][1:]:
            for site in range(2):
                overlap=mask[node][site]&mask[child][site]
                if overlap:mask[node][site]=overlap
                else:mask[node][site]|=mask[child][site];cost[site]+=1
    post(tree[0][0]);assigned={0:(0,0)}
    def down(node,parent):
        assigned[node]=tuple(parent[site] if mask[node][site]&(1<<parent[site]) else (mask[node][site]&-mask[node][site]).bit_length()-1 for site in range(2))
        for child in tree[node]:down(child,assigned[node])
    down(tree[0][0],(0,0));roles={};clades=set()
    def walk(node):
        leaves=frozenset((NAMES[node],)) if not tree[node] else frozenset().union(*(walk(child) for child in tree[node]))
        roles[(node==0,leaves)]=assigned[node]
        if 1<len(leaves)<5:clades.add(leaves)
        return leaves
    walk(0)
    score=sum(cost)+sum(a!=b for a,b in zip(assigned[tree[0][0]],(0,0)))
    return roles,clades,score


def actual_roles(graph):
    tree={node:[] for node in graph["nodes"]}
    for edge in graph["edges"]:tree[edge[2]].append(edge[4])
    roles={};clades=set()
    def walk(node):
        leaves=frozenset((graph["nodes"][node],)) if not tree[node] else frozenset().union(*(walk(child) for child in tree[node]))
        roles[(node==graph["root"],leaves)]=graph["states"][node]
        if 1<len(leaves)<5:clades.add(leaves)
        return leaves
    walk(graph["root"]);return roles,clades


class RadiusDescentCli(unittest.TestCase):
    processes=0

    @classmethod
    def tearDownClass(cls):print(f"spr_min_descent_many_cli actual_subprocesses={cls.processes}")

    def invoke(self,source="",flags=()):
        type(self).processes+=1
        return subprocess.run([str(OPTIONS.larch3),*LIMITS,*flags],input=source,text=True,capture_output=True,timeout=45)

    @staticmethod
    def rows(actual,tag):
        return [dict(word.split("=",1) for word in line.split() if "=" in word) for line in actual.stdout.splitlines() if line.split() and line.split()[0]==tag]

    def test_bounded_one_two_and_converged_three_epochs_with_independent_assigned_genomes_P1_P4(self):
        with tempfile.TemporaryDirectory(prefix="ogi-descent-cli-science-") as temporary:
            root=Path(temporary);path=root/"source.pb";path.write_bytes(fixture_bytes());original=path.read_bytes();source=parse_native(path)
            self.assertEqual((len(source["nodes"]),len(source["edges"]),sum(len(edge["mutations"]) for edge in source["edges"])),(11,12,11))
            for storage,workers in (("chain",1),("cdra",4)):
                outputs={prefix+"_"+str(i):root/(storage+"-"+prefix+"-"+str(i)+".pb") for prefix,count in (("one",1),("two",1),("full",3)) for i in range(count)}
                script=(f'load(source,"{path}");\n'
                    'spr_min_descent_many(one,source,1979,12,1,2,20,1);\n'
                    'spr_min_descent_many(two,source,1979,12,1,2,20,2);\n'
                    'spr_min_descent_many(/* split */full,source,1979,\n12,3,2,20,3);\n'
                    'objects; drop(source); validate(one_0,two_0); validate(full_0,full_1,full_2); objects;\n')
                for name,out in outputs.items():script+=f'save({name},"{out}"); drop({name});\n'
                actual=self.invoke(script+"objects; quit;\n",("--storage",storage,"--workers",str(workers),"--max-search-nodes","10","--max-search-leaves","5"))
                self.assertEqual((actual.returncode,actual.stderr),(0,""),actual.stderr);self.assertEqual(path.read_bytes(),original)
                summaries=self.rows(actual,"spr_min_descent_many");views=self.rows(actual,"spr_min_descent_view");jobs=self.rows(actual,"spr_min_descent_job")
                self.assertEqual((len(summaries),len(views),len(jobs)),(3,5,5))
                self.assertEqual([r["graphs"] for r in self.rows(actual,"objects")],["6","5","0"])
                for forbidden in ("spr_min_descent_epoch","spr_min_descent_candidate","spr_min_descent_trial"):self.assertFalse(self.rows(actual,forbidden))
                for index,summary in enumerate(summaries):
                    self.assertEqual(set(summary),SUMMARY)
                    count=3 if index==2 else 1
                    for key,value in dict(start=12,count=count,radius=2,pair_cap=20,max_epochs=index+1,published=count,minimum_source_nodes=11,minimum_source_edges=12,minimum_mutations=5,minimum_dp_nodes=11,minimum_dp_edges=12,minimum_dp_clades=11,minimum_payload_bytes=88,sampling_workers_requested=workers,sampling_workers_used=workers,controller_current_bytes=0).items():self.assertEqual(int(summary[key]),value,key)
                    for phase in ("search","publication"):self.assertEqual(int(summary[phase+"_workers_used"]),min(count,workers))
                    selected=views[index:index+1] if index<2 else views[2:]
                    for view in selected:
                        self.assertEqual(set(view),VIEW)
                        for key,value in dict(selected_nodes=10,selected_edges=9,selected_mutations=5,selected_alleles=5,clades=9,choice_groups=0,rng_draws=0,source_edges_examined=10,workspace_bytes=352,payload_copied_bytes=0,validation_leaves=5).items():self.assertEqual(int(view[key]),value,key)
                    self.assertEqual(int(summary["sampling_owned_live_bytes"]),int(summary["native_source_current_bytes"])+int(summary["native_controller_current_bytes"])+sum(int(view["retained_bytes"]) for view in selected))
                for index,(name,out) in enumerate(outputs.items()):
                    steps=min(index+1,2);graph=parse_native(out);roles,clades,score=assigned_roles(endpoint(steps))
                    self.assertEqual(score,3 if index==0 else 2);self.assertEqual(actual_roles(graph),(roles,clades))
                    self.assertEqual((len(graph["nodes"]),len(graph["edges"]),sum(len(edge["mutations"]) for edge in graph["edges"])),(10,9,score))
                    self.assertEqual({name:graph["states"][node] for node,name in graph["nodes"].items() if name is not None},{name:STATES[node] for node,name in NAMES.items()})
                self.check_jobs(jobs)

    def check_jobs(self,jobs):
        self.assertEqual((len(SUMMARY),len(VIEW),len(JOB_SCHEMA)),(99,29,175))
        for i,job in enumerate(jobs):
            epochs=1 if i==0 else 2 if i==1 else 3;commits=min(epochs,2);converged=int(epochs==3);score=3 if epochs==1 else 2
            self.assertEqual(set(job),JOB_SCHEMA)
            for forbidden in ("seed","trials","accepted","initial_rng_state","final_rng_state"):self.assertNotIn(forbidden,job)
            for key,value in dict(descent_attempted=1,status=2,search_status=2,publication_status=2,problem=0,score_known=1,converged=converged,epoch_limit_reached=1-converged,attempted_epochs=epochs,completed_epochs=epochs,committed_epochs=commits,initial_score=4,initial_ua_score=0,final_score=score,final_ua_score=0,
                    pairs=20*epochs,invalid_pairs=8*epochs,scored_pairs=12*epochs,query_count=13*epochs,improving=2*min(epochs,2),ties=(10,16,20)[epochs-1],worse=(0,4,12)[epochs-1],
                    initial_nodes=10,initial_edges=9,initial_node_slots=10,initial_edge_slots=9,live_nodes=10,live_edges=9,node_slots=(23,36,48)[epochs-1],edge_slots=(61,113,161)[epochs-1],
                    last_attempted=1,last_baseline_scored=1,last_complete=1,last_incomplete=0,last_selected=1-converged,last_committed=1-converged,last_cancelled=0,last_baseline_score=(4,3,2)[epochs-1],last_baseline_ua_score=0,last_score=score,last_ua_score=0,last_best_score=score,last_best_ua_score=0,last_pairs=20,last_invalid_pairs=8,last_scored_pairs=12,last_query_count=13,last_improving=(2,2,0)[epochs-1],last_ties=(10,6,4)[epochs-1],last_worse=(0,4,8)[epochs-1],
                    last_initial_node_slots=(10,23,36)[epochs-1],last_initial_edge_slots=(9,61,113)[epochs-1],last_node_slots=(23,36,48)[epochs-1],last_edge_slots=(61,113,161)[epochs-1],
                    working_attempted=20*epochs+commits,working_applied=12*epochs+commits,working_rejected=8*epochs,working_trial_started=12*epochs+commits,working_trial_committed=commits,working_trial_rolled_back=12*epochs,working_planned_additional_node_slots=21*epochs,working_current_bytes=0,
                    compact_mutations=5,assigned_score=score,assigned_mutations=score,assigned_alleles=score,validation_score=score,validation_ua_score=0).items():self.assertEqual(int(job[key]),value,key)
            for key,values in dict(last_best_index=(7,6,NONE),last_src=(5,5,NONE),last_dst=(6,9,NONE),last_lca=(3,22,NONE)).items():self.assertEqual(int(job[key]),values[epochs-1],key)


    def test_check_only_literal_six_numbers_overflow_and_no_file_effects(self):
        with tempfile.TemporaryDirectory(prefix="ogi-descent-cli-check-") as temporary:
            path=Path(temporary)/"program.l3";path.write_text('load(source,"must-not-open.pb"); spr_min_descent_many(out,source,1979,12,4,2,20,3);\n')
            actual=self.invoke(flags=("--script",str(path),"--script-mode","submission","--check"));self.assertEqual((actual.returncode,actual.stderr),(0,""),actual.stderr)
            for command in ("spr_min_descent_many(out,source,1979,12,4,2,20);","spr_min_descent_many(out,source,1979,12,4,2,20,3,4);",
                "spr_min_descent_many(out,source,-1,12,4,2,20,3);","spr_min_descent_many(out,source,1970+9,12,4,2,20,3);","spr_min_descent_many(out,source,seed,12,4,2,20,3);",
                "spr_min_descent_many(out,source,1979,12,0,2,20,3);","spr_min_descent_many(out,source,1979,12,1,0,20,3);","spr_min_descent_many(out,source,1979,12,1,2,0,3);","spr_min_descent_many(out,source,1979,12,1,2,20,0);",
                "spr_min_descent_many(out,source,1979,18446744073709551615,2,2,20,3);","spr_min_descent_many(out,source,1979,12,1,2,20,18446744073709551615);"):
                path.write_text('load(source,"must-not-open.pb"); const seed=1979;\n'+command+"\n");actual=self.invoke(flags=("--script",str(path),"--script-mode","submission","--check"))
                self.assertEqual(actual.returncode,1,command);self.assertEqual(actual.stdout,"");self.assertNotIn("cannot open",actual.stderr)

    def test_incomplete_cap19_quota_namespace_and_fresh_retry(self):
        with tempfile.TemporaryDirectory(prefix="ogi-descent-cli-failure-") as temporary:
            root=Path(temporary);path=root/"source.pb";never=root/"never.pb";path.write_bytes(fixture_bytes())
            cases=(("","spr_min_descent_many(out,source,1979,12,2,2,19,3);",(),1),
                ("","spr_min_descent_many(out,source,1979,12,1,2,20,3);",("--aggregate-bytes",str(136*MIB-1)),1),
                ("","spr_min_descent_many(out,source,1979,12,1,2,20,3);",("--working-bytes","1"),1),
                ("","spr_min_descent_many(out,source,1979,12,1,2,20,3);",("--output-bytes","1"),1),
                ("","spr_min_descent_many(out,missing,1979,12,1,2,20,3);",(),1),
                ('spr_min_descent_many(out,source,1979,12,1,2,20,1);\n',"spr_min_descent_many(out,source,1979,12,1,2,20,3);",(),2))
            for prefix,command,flags,committed in cases:
                actual=self.invoke(f'load(source,"{path}");\n'+prefix+command+f' save(source,"{never}");\n',flags)
                self.assertEqual(actual.returncode,1,actual.stderr);self.assertIn(f"committed_commands={committed};",actual.stderr);self.assertEqual(len(self.rows(actual,"spr_min_descent_many")),int(bool(prefix)));self.assertFalse(never.exists());self.assertNotIn("ownership imbalance",actual.stderr)
            actual=self.invoke(f'load(source,"{path}"); spr_min_descent_many(fresh,source,1979,12,1,2,20,3); drop(source); validate(fresh_0); drop(fresh_0); objects; quit;\n')
            self.assertEqual((actual.returncode,actual.stderr),(0,""),actual.stderr);self.assertEqual(self.rows(actual,"objects")[-1]["graphs"],"0")

    def test_zero_score_known_terminal_and_NeedInput_EPIPE_once_only(self):
        with tempfile.TemporaryDirectory(prefix="ogi-descent-cli-output-") as temporary:
            root=Path(temporary);path=root/"source.pb";neutral=root/"neutral.pb";never=root/"never.pb";path.write_bytes(fixture_bytes());neutral.write_bytes(fixture_bytes(True))
            actual=self.invoke(f'load(source,"{neutral}"); spr_min_descent_many(zero,source,1979,12,1,2,20,3); drop(source); validate(zero_0); drop(zero_0); quit;\n')
            self.assertEqual((actual.returncode,actual.stderr),(0,""),actual.stderr);zero=self.rows(actual,"spr_min_descent_job")[0]
            for key,value in dict(score_known=1,converged=1,epoch_limit_reached=0,initial_score=0,final_score=0,attempted_epochs=1,completed_epochs=1,committed_epochs=0).items():self.assertEqual(int(zero[key]),value,key)
            type(self).processes+=1
            process=subprocess.Popen([str(OPTIONS.larch3),*LIMITS],stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True,restore_signals=False)
            try:
                process.stdin.write(f'load(source,"{path}");\n');process.stdin.flush();self.assertTrue(process.stdout.readline().startswith("loaded source "))
                process.stdin.write("spr_min_descent_many(out,source,1979,\n");process.stdin.flush();process.stdout.close();process.stdout=None
                process.stdin.write(f'12,2,2,20,3); save(source,"{never}");\n');process.stdin.close();process.stdin=None
                _,errors=process.communicate(timeout=45);self.assertEqual(process.returncode,1,errors);self.assertIn("committed_commands=2;",errors);self.assertIn("command output failed",errors);self.assertFalse(never.exists());self.assertNotIn("ownership imbalance",errors)
            finally:
                if process.poll() is None:process.kill();process.communicate()


if __name__=="__main__":
    parser=argparse.ArgumentParser();parser.add_argument("--larch3",type=Path,required=True);OPTIONS,remaining=parser.parse_known_args();unittest.main(argv=[sys.argv[0],*remaining])

