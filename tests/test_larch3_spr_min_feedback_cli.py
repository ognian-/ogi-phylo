#!/usr/bin/env python3
"""Actual private feedback command: independent literal wire and union oracle."""
import argparse
from itertools import product
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

from test_larch3_extract_cli import LIMITS,MIB
from test_sampling_campaign import integer,message,varint,parse_native

STATES=((0,0),(0,0),(0,0),(0,0),(0,0),(1,1),(0,0),(0,0),(0,1),(1,1),(2,2))
NAMES={2:b"a",5:b"b",7:b"c",8:b"d",9:b"e"}
LINKS=((0,1,0),(1,2,0),(1,3,1),(3,4,0),(3,5,1),(4,6,0),(4,7,1),(6,8,0),(6,9,1),(4,10,0),(10,8,0),(10,9,1))
NONE=(1<<64)-1

SUMMARY_FIELDS=set("source_slot source_generation result_slot result_generation sample_seed count radius pair_cap max_epochs rounds attempted_rounds completed_rounds reserved_bytes initialized base_attempted base_added published cancelled problem problem_offset initialize_ns base_add_ns total_ns graphs_added source_nodes source_edges duplicate_nodes duplicate_edges add_calls add_successes add_failures add_attempt_ns snapshot_calls snapshot_failures snapshot_clade_assignments snapshot_ns snapshot_transfer_calls snapshot_transfer_roots projection_edges projection_mutations projection_alleles projection_shared_updates initial_attempted initial_complete initial_validated initial_nodes initial_edges initial_mutations initial_alleles initial_snapshot_ns initial_validation_ns initial_plan_attempted initial_plan_hit initial_plan_built initial_plan_invalidated initial_plan_valid initial_plan_source_nodes initial_plan_source_edges initial_plan_active_edges initial_plan_mutations initial_plan_bytes initial_plan_prepare_ns initial_plan_total_ns initial_plan_key_ns initial_plan_order_ns initial_plan_clade_ns initial_plan_edge_sort_ns initial_plan_mutation_count_ns initial_plan_emit_ns initial_plan_mutation_write_ns initial_plan_transfer_ns initial_plan_transfer_plan_ns initial_plan_seed_check_ns initial_plan_finalize_ns initial_plan_clade_assignments initial_plan_sort_calls initial_plan_mutation_count_edges initial_plan_mutation_write_edges initial_plan_transfer_calls initial_plan_transfer_roots initial_plan_problem initial_plan_problem_offset initial_validation_tree_fast_path initial_validated_nodes initial_validated_edges initial_validation_leaf_set_nodes initial_validation_leaf_set_index_bytes initial_validation_leaf_union_visits initial_validation_leaf_multiway_calls initial_validation_leaf_multiway_operands initial_validation_leaf_multiway_node_visits initial_validation_leaf_multiway_new_branches initial_validation_leaf_multiway_workspace_bytes initial_validation_genome_branch_visits initial_validation_genome_leaf_visits initial_validation_genome_shared_subtrees_skipped initial_validation_genome_shared_entries_skipped controller_limit_bytes controller_current_bytes controller_peak_bytes controller_scratch_peak_bytes controller_allocations controller_tracked_copy_bytes merger_limit_bytes merger_current_bytes merger_peak_bytes merger_scratch_peak_bytes merger_allocations merger_tracked_copy_bytes output_limit_bytes output_current_bytes output_peak_bytes output_scratch_peak_bytes output_allocations output_tracked_copy_bytes".split())
ROUND_FIELDS=set("round generation start count attempted completed phase_published baseline_added endpoint_eligible endpoint_added round_total_ns phase_cancelled phase_prepare_ns phase_total_ns minimum_attempted minimum_prepared minimum_cancelled minimum_source_nodes minimum_source_edges minimum_mutations minimum_dp_nodes minimum_dp_edges minimum_dp_clades minimum_payload_bytes minimum_validation_ns minimum_dp_ns minimum_total_ns minimum_budget_current_bytes minimum_budget_peak_bytes minimum_problem minimum_problem_offset source_prepare_ns sampling_ns native_source_current_bytes native_controller_current_bytes baseline_source_current_bytes baseline_controller_current_bytes search_source_current_bytes search_controller_current_bytes publication_source_current_bytes publication_controller_current_bytes runtime_workers_requested runtime_workers_prepared runtime_queue_bytes runtime_stack_bytes runtime_frame_bytes runtime_scope_bytes runtime_control_bytes runtime_aggregate_reserved_bytes runtime_owned_live_bytes runtime_owned_peak_upper_bound_bytes runtime_allocations runtime_tracked_copy_bytes runtime_planned_bytes runtime_reserved_bytes runtime_metadata_bytes runtime_index_bytes runtime_virtual_bytes runtime_prepare_ns sampling_workers_requested sampling_workers_used sampling_submitted sampling_succeeded sampling_failed sampling_cancelled sampling_reserved_bytes sampling_owned_live_bytes sampling_owned_peak_upper_bound_bytes sampling_scratch_peak_upper_bound_bytes sampling_allocations sampling_tracked_copy_bytes sampling_planned_bytes sampling_runtime_reserved_bytes sampling_metadata_bytes sampling_index_bytes sampling_virtual_bytes sampling_prepare_ns sampling_batch_ns baseline_started baseline_workers_requested baseline_workers_used baseline_submitted baseline_succeeded baseline_failed baseline_cancelled baseline_reserved_bytes baseline_ns search_started search_workers_requested search_workers_used search_submitted search_succeeded search_failed search_cancelled search_reserved_bytes search_ns endpoint_started endpoint_workers_requested endpoint_workers_used endpoint_submitted endpoint_succeeded endpoint_failed endpoint_cancelled endpoint_reserved_bytes endpoint_ns snapshot_attempted snapshot_complete snapshot_validated snapshot_nodes snapshot_edges snapshot_mutations snapshot_alleles snapshot_snapshot_ns snapshot_validation_ns snapshot_plan_attempted snapshot_plan_hit snapshot_plan_built snapshot_plan_invalidated snapshot_plan_valid snapshot_plan_source_nodes snapshot_plan_source_edges snapshot_plan_active_edges snapshot_plan_mutations snapshot_plan_bytes snapshot_plan_prepare_ns snapshot_plan_total_ns snapshot_plan_key_ns snapshot_plan_order_ns snapshot_plan_clade_ns snapshot_plan_edge_sort_ns snapshot_plan_mutation_count_ns snapshot_plan_emit_ns snapshot_plan_mutation_write_ns snapshot_plan_transfer_ns snapshot_plan_transfer_plan_ns snapshot_plan_seed_check_ns snapshot_plan_finalize_ns snapshot_plan_clade_assignments snapshot_plan_sort_calls snapshot_plan_mutation_count_edges snapshot_plan_mutation_write_edges snapshot_plan_transfer_calls snapshot_plan_transfer_roots snapshot_plan_problem snapshot_plan_problem_offset snapshot_validation_tree_fast_path snapshot_validated_nodes snapshot_validated_edges snapshot_validation_leaf_set_nodes snapshot_validation_leaf_set_index_bytes snapshot_validation_leaf_union_visits snapshot_validation_leaf_multiway_calls snapshot_validation_leaf_multiway_operands snapshot_validation_leaf_multiway_node_visits snapshot_validation_leaf_multiway_new_branches snapshot_validation_leaf_multiway_workspace_bytes snapshot_validation_genome_branch_visits snapshot_validation_genome_leaf_visits snapshot_validation_genome_shared_subtrees_skipped snapshot_validation_genome_shared_entries_skipped".split())
VIEW_FIELDS=set("round generation index id status problem problem_offset selected_nodes selected_edges selected_mutations selected_alleles clades choice_groups rng_draws source_edges_examined selection_signature workspace_bytes payload_copied_bytes plan_ns emit_ns genome_ns finalize_ns sampling_ns validation_nodes validation_edges validation_clades validation_leaves semantics_ns embedding_ns validation_ns retained_bytes".split())
JOB_FIELDS=set("round generation index id initialized status search_status publication_status problem problem_offset descent_attempted converged epoch_limit_reached cancelled score_known attempted_epochs completed_epochs committed_epochs initial_score initial_ua_score final_score final_ua_score pairs invalid_pairs scored_pairs improving ties worse query_count initial_nodes initial_edges initial_node_slots initial_edge_slots live_nodes live_edges node_slots edge_slots baseline_ns scan_ns replay_ns topology_validation_ns query_ns descent_total_ns descent_allocations descent_tracked_copy_bytes last_attempted last_baseline_scored last_complete last_incomplete last_selected last_committed last_cancelled last_baseline_score last_baseline_ua_score last_score last_ua_score last_best_score last_best_ua_score last_best_index last_src last_dst last_lca last_pairs last_invalid_pairs last_scored_pairs last_improving last_ties last_worse last_query_count working_attempted working_applied working_rejected working_budget_failures working_local_checks working_ancestor_steps working_live_nodes working_live_edges working_node_slots working_edge_slots working_planned_additional_node_slots working_inventory_growths working_inventory_copied_bytes working_trial_started working_trial_committed working_trial_rolled_back working_planned_bytes working_reserved_bytes working_metadata_bytes working_virtual_bytes working_index_bytes prepare_ns search_ns publication_ns baseline_status baseline_attempted baseline_verified baseline_add_attempted baseline_added baseline_problem baseline_problem_offset baseline_score baseline_ua_score baseline_compact_mutations baseline_nodes baseline_edges baseline_mutations baseline_alleles baseline_assignment_ns baseline_add_ns endpoint_status endpoint_attempted endpoint_verified endpoint_add_attempted endpoint_added endpoint_problem endpoint_problem_offset endpoint_score endpoint_ua_score endpoint_compact_mutations endpoint_nodes endpoint_edges endpoint_mutations endpoint_alleles endpoint_assignment_ns endpoint_add_ns".split())
OWNER_FIELDS=set("index working_limit_bytes working_current_bytes working_peak_bytes working_scratch_peak_bytes working_allocations working_tracked_copy_bytes assigned_limit_bytes assigned_current_bytes assigned_peak_bytes assigned_scratch_peak_bytes assigned_allocations assigned_tracked_copy_bytes".split())


def fixture_bytes(neutral=False,noops=False):
    # Own IDs/reference-ID/weights, not a production/native fixture builder.
    states=((0,0),)*11 if neutral else STATES
    result=message(3,b"independent-private-feedback")+message(4,b"AA")
    for i,(parent,child,clade) in enumerate(LINKS):
        edge=integer(1,111000+19*i)+integer(2,91000+13*parent)+integer(3,clade)+integer(4,91000+13*child)
        for site,(before,after) in enumerate(zip(states[parent],states[child]),1):
            if before!=after:edge+=message(5,integer(1,site)+integer(2,before)+message(3,varint(after)))
        if noops and i==0:edge+=message(5,integer(1,1)+integer(2,0)+message(3,varint(0)))
        result+=message(1,edge+varint(6<<3|5)+struct.pack("<f",-0.0 if i==0 else 1.0))
    for n in range(11):result+=message(2,integer(1,91000+13*n)+(message(2,NAMES[n]) if n in NAMES else b""))
    return result


def expected_union():
    # Three literal, independently assigned graph contributions. The original
    # two-world DAG remains; baseline adds its full assignment (4), endpoint its
    # changed full topology/assignment (2). No production merger is called.
    states=list(STATES)+[(0,1),(0,1),(0,1),(0,0),(0,1),(1,1)]
    # 11/12/13 are baseline copies of source3/4/6. 14/15/16 are
    # endpoint parents with clades bcde/bde/be, not source/genome-only keys.
    links=list(LINKS)+[(1,11,1),(11,12,0),(11,5,1),(12,13,0),(12,7,1),(13,8,0),(13,9,1),
        (1,14,1),(14,7,0),(14,15,1),(15,8,0),(15,16,1),(16,9,0),(16,5,1)]
    return states,dict(NAMES),links


def graph_signature(states,names,links,root=0):
    outgoing={n:[] for n in range(len(states))}
    for p,c,clade in links:outgoing[p].append((clade,c))
    leafsets={}
    def leaves(n):
        if n not in leafsets:leafsets[n]=frozenset((names[n],)) if not outgoing[n] else frozenset().union(*(leaves(c) for _,c in outgoing[n]))
        return leafsets[n]
    leaves(root)
    keys={}
    for n in outgoing:
        parts=tuple(sorted(set(tuple(sorted(leaves(c))) for _,c in outgoing[n])))
        keys[n]=(n==root,tuple(sorted(leaves(n))),states[n],parts)
    nodes=set(keys.values());edges=set()
    for p,c,clade in links:
        changes=tuple((s,a,b) for s,(a,b) in enumerate(zip(states[p],states[c]),1) if a!=b)
        edges.add((keys[p],keys[c],tuple(sorted(leaves(c))),struct.pack("<f",-0.0 if p==root else 1.0),changes))
    return nodes,edges


def actual_signature(graph):
    ids=list(graph["nodes"]);dense={n:i for i,n in enumerate(ids)}
    states=[graph["states"][n] for n in ids];names={dense[n]:v for n,v in graph["nodes"].items() if v is not None}
    links=[(dense[e[2]],dense[e[4]],e[3]) for e in graph["edges"]]
    nodes,expected=graph_signature(states,names,links,dense[graph["root"]])
    # Do not normalize actual mutations or float signs through cached states.
    edge_by_role={}
    outgoing={n:[] for n in ids}
    for e in graph["edges"]:outgoing[e[2]].append(e[4])
    def leaves(n):return frozenset((graph["nodes"][n],)) if not outgoing[n] else frozenset().union(*(leaves(c) for c in outgoing[n]))
    def key(n):
        return (n==graph["root"],tuple(sorted(leaves(n))),graph["states"][n],
            tuple(sorted(set(tuple(sorted(leaves(c))) for c in outgoing[n]))))
    partitions={}
    for e in graph["edges"]:
        group=(e[2],e[3]);childset=leaves(e[4])
        if group in partitions and partitions[group]!=childset:raise AssertionError("alternative clade changes taxa")
        partitions[group]=childset
        mutations=tuple((s,b,a[0]) for s,b,a,annotation in e["mutations"])
        if any(len(a)!=1 or annotation for s,b,a,annotation in e["mutations"]):raise AssertionError("unexpected allele/annotation")
        record=(key(e[2]),key(e[4]),tuple(sorted(leaves(e[4]))),e.get(6,struct.pack("<f",0.0)),mutations)
        if record in edge_by_role:raise AssertionError("duplicate canonical edge")
        edge_by_role[record]=True
    for parent in outgoing:
        groups=[s for (p,c),s in partitions.items() if p==parent]
        if sum(map(len,groups))!=len(frozenset().union(*groups)):raise AssertionError("child clades overlap")
    return nodes,set(edge_by_role)


def world_costs(graph):
    # Enumerate tiny represented worlds directly from clade alternatives.
    def visit(node):
        groups={}
        for edgeid in graph["outgoing"][node]:
            e=graph["edges"][edgeid];groups.setdefault(e[3],[]).append(e)
        if not groups:return [0]
        alternatives=[]
        for clade in sorted(groups):
            alternatives.append([len(edge["mutations"])+cost for edge in groups[clade] for cost in visit(edge[4])])
        return [sum(selected) for selected in product(*alternatives)]
    return sorted(visit(graph["root"]))


def endpoint_signature():
    states,names,links=expected_union();keep=(0,1,2,5,7,8,9,14,15,16)
    dense={old:i for i,old in enumerate(keep)}
    links=[(0,1,0),(1,2,0)]+links[-7:]
    return graph_signature([states[n] for n in keep],{dense[n]:v for n,v in names.items()},
        [(dense[p],dense[c],clade) for p,c,clade in links])


class FeedbackCli(unittest.TestCase):
    processes=0

    @classmethod
    def tearDownClass(cls):print(f"spr_min_feedback_cli actual_subprocesses={cls.processes}")

    def invoke(self,source="",flags=()):
        type(self).processes+=1
        return subprocess.run([str(OPTIONS.larch3),*LIMITS,*flags],input=source,text=True,capture_output=True,timeout=45)

    @staticmethod
    def rows(actual,tag):return [dict(word.split("=",1) for word in line.split() if "=" in word) for line in actual.stdout.splitlines() if line.split() and line.split()[0]==tag]

    def check_feedback(self,actual,workers,count,rounds,noops=False):
        summaries=self.rows(actual,"spr_min_feedback");rs=self.rows(actual,"spr_feedback_round");vs=self.rows(actual,"spr_feedback_view");js=self.rows(actual,"spr_feedback_job");owners=self.rows(actual,"spr_feedback_owner")
        self.assertEqual((len(summaries),len(rs),len(vs),len(js),len(owners)),(1,rounds,rounds*count,rounds*count,count))
        s=summaries[0];self.assertEqual(set(s),SUMMARY_FIELDS)
        for key,value in dict(source_slot=0,source_generation=1,result_generation=1,sample_seed=1979,count=count,radius=2,pair_cap=20,max_epochs=3,rounds=rounds,attempted_rounds=rounds,completed_rounds=rounds,
                initialized=1,base_attempted=1,base_added=1,published=1,cancelled=0,problem=0,graphs_added=1+3*count,source_nodes=11+30*count,source_edges=12+27*count,duplicate_nodes=27*count-6,duplicate_edges=27*count-14,
                snapshot_calls=3,snapshot_failures=0,initial_nodes=11,initial_edges=12,initial_mutations=11,initial_validated=1,controller_current_bytes=0,merger_current_bytes=0).items():self.assertEqual(int(s[key]),value,key)
        self.assertNotEqual(s["result_slot"],s["source_slot"])
        # First-incoming genome work only: BASE10edges/7records. The2/4
        # alternative-incoming work is real but belongs to an unrendered bucket.
        self.assertEqual(int(s["projection_edges"]),10+27*count)
        for key in ("projection_mutations","projection_alleles","projection_shared_updates"):self.assertEqual(int(s[key]),7+8*count+int(noops))
        self.assertEqual(int(s["reserved_bytes"]),(64+32+32+32+count*(8+32))*MIB)
        for r,row in enumerate(rs):
            self.assertEqual(set(row),ROUND_FIELDS)
            for key,value in dict(round=r,generation=r,start=r*count,count=count,attempted=1,completed=1,phase_published=0,baseline_added=count,endpoint_eligible=count*(r==0),endpoint_added=count*(r==0),minimum_source_nodes=(11,17)[r],minimum_source_edges=(12,26)[r],minimum_mutations=(5,2)[r],minimum_payload_bytes=(88,136)[r],
                    runtime_workers_requested=workers,runtime_workers_prepared=workers,sampling_workers_requested=workers,sampling_workers_used=workers,baseline_workers_used=min(count,workers),search_workers_used=min(count,workers),snapshot_nodes=17,snapshot_edges=26,snapshot_mutations=17,
                    snapshot_plan_built=int(r==0),snapshot_plan_hit=int(r==1),snapshot_plan_invalidated=int(r==0)).items():self.assertEqual(int(row[key]),value,key)
            source=int(row["native_source_current_bytes"])
            self.assertEqual(int(row["sampling_reserved_bytes"]),source+int(row["native_controller_current_bytes"])+count*8*MIB)
            for phase in ("baseline","search"):
                self.assertEqual(int(row[phase+"_source_current_bytes"]),source)
                self.assertEqual(int(row[phase+"_reserved_bytes"]),source+int(row[phase+"_controller_current_bytes"])+count*40*MIB)
            if r:
                for key in ("endpoint_started","endpoint_submitted","endpoint_workers_used","endpoint_reserved_bytes","endpoint_ns","publication_source_current_bytes","publication_controller_current_bytes"):self.assertEqual(int(row[key]),0,key)
            else:
                self.assertEqual(int(row["endpoint_workers_used"]),min(count,workers));self.assertEqual(int(row["endpoint_reserved_bytes"]),source+int(row["publication_controller_current_bytes"])+count*40*MIB)
        for key in ("runtime_prepare_ns","runtime_control_bytes","runtime_reserved_bytes"):self.assertEqual(rs[0][key],rs[1][key])
        for r in range(rounds):
            for i in range(count):
                view=vs[r*count+i];job=js[r*count+i];self.assertEqual(set(view),VIEW_FIELDS);self.assertEqual(set(job),JOB_FIELDS)
                for row in (view,job):
                    for key,value in dict(round=r,generation=r,index=i,id=r*count+i).items():self.assertEqual(int(row[key]),value,key)
                    self.assertNotIn("handle",row);self.assertNotIn("source",row)
                for key,value in dict(selected_nodes=10,selected_edges=9,selected_mutations=(5,2)[r],selected_alleles=(5,2)[r],validation_leaves=5,choice_groups=0,rng_draws=0,payload_copied_bytes=0).items():self.assertEqual(int(view[key]),value,key)
                for key,value in dict(status=2,search_status=2,publication_status=2*(r==0),descent_attempted=1,score_known=1,converged=1,epoch_limit_reached=0,initial_score=(4,2)[r],initial_ua_score=0,final_score=2,final_ua_score=0,attempted_epochs=(3,1)[r],completed_epochs=(3,1)[r],committed_epochs=(2,0)[r],pairs=(60,20)[r],invalid_pairs=(24,8)[r],scored_pairs=(36,12)[r],query_count=(39,13)[r],node_slots=(48,22)[r],edge_slots=(161,57)[r],
                        last_complete=1,last_baseline_scored=1,last_selected=0,last_committed=0,last_baseline_score=2,last_score=2,last_src=NONE,last_dst=NONE,last_pairs=20,last_scored_pairs=12,last_query_count=13,
                        baseline_attempted=1,baseline_verified=1,baseline_added=1,baseline_score=(4,2)[r],baseline_compact_mutations=(5,2)[r],baseline_nodes=10,baseline_edges=9,baseline_mutations=(4,2)[r],
                        endpoint_attempted=int(r==0),endpoint_verified=int(r==0),endpoint_added=int(r==0),endpoint_score=2*(r==0),endpoint_mutations=2*(r==0),working_planned_additional_node_slots=63,working_inventory_growths=0,working_trial_rolled_back=(36,12)[r],working_trial_committed=(2,0)[r]).items():self.assertEqual(int(job[key]),value,key)
                if r:self.assertEqual(int(job["publication_ns"]),0)
        for i,row in enumerate(owners):
            self.assertEqual(set(row),OWNER_FIELDS);self.assertEqual(int(row["index"]),i)
            self.assertEqual((int(row["working_current_bytes"]),int(row["assigned_current_bytes"])),(0,0))
        for forbidden in ("spr_min_descent_many","spr_feedback_epoch","spr_feedback_candidate","spr_feedback_trial","spr_feedback_assignment"):self.assertFalse(self.rows(actual,forbidden))

    def check_zero(self,actual):
        s=self.rows(actual,"spr_min_feedback")[0];self.assertEqual(set(s),SUMMARY_FIELDS)
        for key,value in dict(graphs_added=3,initial_nodes=10,initial_edges=9,initial_mutations=0,completed_rounds=2).items():self.assertEqual(int(s[key]),value,key)
        for row in self.rows(actual,"spr_feedback_round"):
            for key,value in dict(minimum_mutations=0,minimum_source_nodes=10,minimum_source_edges=9,baseline_added=1,endpoint_eligible=0,endpoint_added=0,snapshot_nodes=10,snapshot_edges=9,snapshot_mutations=0).items():self.assertEqual(int(row[key]),value,key)
        for row in self.rows(actual,"spr_feedback_job"):
            for key,value in dict(score_known=1,initial_score=0,final_score=0,converged=1,attempted_epochs=1,completed_epochs=1,committed_epochs=0,baseline_attempted=1,baseline_verified=1,baseline_added=1,baseline_score=0,endpoint_attempted=0,endpoint_added=0).items():self.assertEqual(int(row[key]),value,key)

    def test_independent_full_union_genomes_mutations_weights_and_sourcefree_minima(self):
        with tempfile.TemporaryDirectory(prefix="ogi-feedback-cli-science-") as temporary:
            root=Path(temporary);source=root/"source.pb";source.write_bytes(fixture_bytes());original=source.read_bytes()
            expected=graph_signature(*expected_union())
            for storage,workers in (("chain",1),("cdra",4)):
                final=root/(storage+"-final.pb");before=root/(storage+"-before.pb");after=root/(storage+"-after.pb")
                samples=[root/(storage+"-sample"+str(i)+".pb") for i in range(3)];name="f"*63
                script=(f'load(source,"{source}"); save(source,"{before}"); objects;\n'
                    f'spr_min_feedback({name},source,1979,\n3,2,20,3,2); objects; save(source,"{after}");\n'
                    f'drop(source); validate({name}); save({name},"{final}"); sample_min_many(best,{name},1979,0,3);\n'
                    f'drop({name}); validate(best_0,best_1,best_2); objects;\n')
                for i,path in enumerate(samples):script+=f'save(best_{i},"{path}"); drop(best_{i});\n'
                actual=self.invoke(script+"objects; quit;\n",("--storage",storage,"--workers",str(workers),"--max-search-nodes","10","--max-search-leaves","5"))
                self.assertEqual((actual.returncode,actual.stderr),(0,""),actual.stderr);self.assertEqual(source.read_bytes(),original);self.assertEqual(before.read_bytes(),after.read_bytes())
                graph=parse_native(final);self.assertEqual(actual_signature(graph),expected);self.assertEqual(world_costs(graph),[2,4,5,8])
                self.assertEqual((len(graph["nodes"]),len(graph["edges"]),sum(len(e["mutations"]) for e in graph["edges"])),(17,26,17))
                for path in samples:
                    sampled=parse_native(path);self.assertEqual(actual_signature(sampled),endpoint_signature());self.assertEqual(world_costs(sampled),[2])
                self.assertEqual([r["graphs"] for r in self.rows(actual,"objects")],["1","2","3","0"])
                self.assertEqual([r["count"] for r in self.rows(actual,"validated")],["1","3"])
                self.assertEqual(self.rows(actual,"objects")[-1]["main_owned_bytes"],"192")
                self.check_feedback(actual,workers,3,2)

    def test_single_free_slot_no_private_candidates_and_canonical_initial_projection(self):
        with tempfile.TemporaryDirectory(prefix="ogi-feedback-cli-slots-") as temporary:
            root=Path(temporary);source=root/"source.pb";source.write_bytes(fixture_bytes(noops=True))
            script=f'load(source,"{source}");\n'
            for i in range(14):script+=f'sample(held{i},source,1979,{i});\n'
            script+='objects; spr_min_feedback(final,source,1979,3,2,20,3,2); objects; drop(source); validate(final);\n'
            for i in range(14):script+=f'drop(held{i});\n'
            actual=self.invoke(script+'drop(final); objects; quit;\n')
            self.assertEqual((actual.returncode,actual.stderr),(0,""),actual.stderr)
            inventories=self.rows(actual,"objects");self.assertEqual([r["graphs"] for r in inventories],["15","16","0"]);self.assertEqual(inventories[-1]["main_owned_bytes"],"192")
            objects=self.rows(actual,"object");self.assertEqual([r["mutations"] for r in objects if r["handle"]=="0:1"],["12","12"])
            self.check_feedback(actual,1,3,2,noops=True)

    def test_check_only_literal_six_fields_and_namespace_bounds(self):
        with tempfile.TemporaryDirectory(prefix="ogi-feedback-cli-check-") as temporary:
            path=Path(temporary)/"program.l3"
            path.write_text('load(source,"must-not-open.pb"); spr_min_feedback('+"d"*63+',source,1979,4,2,20,3,2);\n')
            actual=self.invoke(flags=("--script",str(path),"--script-mode","submission","--check"));self.assertEqual((actual.returncode,actual.stdout,actual.stderr),(0,"",""),actual.stderr)
            for command in ("spr_min_feedback(out,source,1979,1,2,20,3);","spr_min_feedback(out,source,1979,0,1,2,20,3,2);",
                "spr_min_feedback(out,source,-1,1,2,20,3,2);","spr_min_feedback(out,source,1970+9,1,2,20,3,2);","spr_min_feedback(out,source,seed,1,2,20,3,2);",
                "spr_min_feedback(out,source,18446744073709551616,1,2,20,3,2);","spr_min_feedback(out,source,1979,0,2,20,3,2);","spr_min_feedback(out,source,1979,5,2,20,3,2);",
                "spr_min_feedback(out,source,1979,1,0,20,3,2);","spr_min_feedback(out,source,1979,1,2,0,3,2);","spr_min_feedback(out,source,1979,1,2,20,0,2);",
                "spr_min_feedback(out,source,1979,1,2,20,3,0);","spr_min_feedback(out,source,1979,1,2,20,3,3);","spr_min_feedback(out,source,1979,1,2,20,18446744073709551615,2);",
                "spr_min_feedback("+"d"*64+",source,1979,1,2,20,3,2);"):
                path.write_text('load(source,"must-not-open.pb"); const seed=1979;\n'+command+'\n');actual=self.invoke(flags=("--script",str(path),"--script-mode","submission","--check"))
                self.assertEqual(actual.returncode,1,command);self.assertEqual(actual.stdout,"");self.assertNotIn("cannot open",actual.stderr)

    def test_private_prefix_failures_do_not_publish_and_fresh_same_input_retry(self):
        with tempfile.TemporaryDirectory(prefix="ogi-feedback-cli-failure-") as temporary:
            root=Path(temporary);path=root/"source.pb";never=root/"never.pb";path.write_bytes(fixture_bytes());original=path.read_bytes()
            cases=(("","spr_min_feedback(out,source,1979,1,2,19,3,2);",(),1),
                ("","spr_min_feedback(out,source,1979,1,2,20,3,2);",("--aggregate-bytes",str(200*MIB-1)),1),
                ("","spr_min_feedback(out,source,1979,1,2,20,3,2);",("--working-bytes","1"),1),
                ("","spr_min_feedback(out,source,1979,1,2,20,3,2);",("--output-bytes","1"),1),
                ("","spr_min_feedback(out,source,1979,1,2,20,3,2);",("--controller-bytes","1"),1),
                ("","spr_min_feedback(out,missing,1979,1,2,20,3,2);",(),1),
                ("sample(out,source,1979,0);\n","spr_min_feedback(out,source,1979,1,2,20,3,2);",(),2),
                ("sample(parent,source,1979,0); extract(fragment,parent,1);\n","spr_min_feedback(out,fragment,1979,1,2,20,3,2);",(),3))
            for prefix,command,flags,committed in cases:
                actual=self.invoke(f'load(source,"{path}");\n'+prefix+command+f' save(source,"{never}");\n',flags)
                self.assertEqual(actual.returncode,1,actual.stderr);self.assertIn(f"committed_commands={committed};",actual.stderr);self.assertFalse(self.rows(actual,"spr_min_feedback"));self.assertFalse(never.exists());self.assertNotIn("ownership imbalance",actual.stderr);self.assertEqual(path.read_bytes(),original)
            actual=self.invoke(f'load(source,"{path}"); spr_min_feedback(out,source,1979,1,2,20,3,2); drop(source); validate(out); drop(out); objects; quit;\n')
            self.assertEqual((actual.returncode,actual.stderr),(0,""),actual.stderr);self.assertEqual(self.rows(actual,"objects")[-1]["main_owned_bytes"],"192")

    def test_known_zero_baseline_once_and_split_input_EPIPE_once_only(self):
        with tempfile.TemporaryDirectory(prefix="ogi-feedback-cli-output-") as temporary:
            root=Path(temporary);source=root/"source.pb";neutral=root/"zero.pb";never=root/"never.pb";source.write_bytes(fixture_bytes());neutral.write_bytes(fixture_bytes(True))
            actual=self.invoke(f'load(source,"{neutral}"); spr_min_feedback(zero,source,1979,1,2,20,3,2); drop(source); validate(zero); drop(zero); objects; quit;\n')
            self.assertEqual((actual.returncode,actual.stderr),(0,""),actual.stderr);self.check_zero(actual)
            type(self).processes+=1;process=subprocess.Popen([str(OPTIONS.larch3),*LIMITS],stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True,restore_signals=False)
            try:
                process.stdin.write(f'load(source,"{source}");\n');process.stdin.flush();self.assertTrue(process.stdout.readline().startswith("loaded source "))
                process.stdin.write("spr_min_feedback(out,source,1979,\n");process.stdin.flush();process.stdout.close();process.stdout=None
                process.stdin.write(f'1,2,20,3,2); save(source,"{never}");\n');process.stdin.close();process.stdin=None
                _,errors=process.communicate(timeout=45);self.assertEqual(process.returncode,1,errors);self.assertIn("committed_commands=2;",errors);self.assertIn("command output failed",errors);self.assertFalse(never.exists());self.assertNotIn("ownership imbalance",errors)
            finally:
                if process.poll() is None:process.kill();process.communicate()


if __name__=="__main__":
    parser=argparse.ArgumentParser();parser.add_argument("--larch3",type=Path,required=True);OPTIONS,remaining=parser.parse_known_args();unittest.main(argv=[sys.argv[0],*remaining])
