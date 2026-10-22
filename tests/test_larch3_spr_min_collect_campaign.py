"""Pure synthetic ranked-collection controls; mocked children only."""
import copy
import gzip
import hashlib
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools"))
import benchmark_larch3_spr_min_collect as campaign
from test_larch3_spr_min_feedback_campaign import packet as lifecycle_packet,line,mutate
from test_larch3_spr_min_descent_campaign import wire_fields


def packet(config=None):
    # Reuse ONLY a synthetic loaded/inventory/drop/validation/sample lifecycle,
    # replacing its old operation entirely. No actual or archived raw is read.
    config=config or campaign.CONFIGURATIONS[0];workers=config["workers"];M=campaign.MIB
    old=lifecycle_packet(config);lines=old["stdout"].splitlines();begin=next(i for i,l in enumerate(lines) if l.startswith("spr_min_feedback "))
    end=next(i for i in range(begin,len(lines)) if lines[i].startswith("objects "))
    rows=lines[:begin]
    def emit(tag,fields):rows.append(line(tag,"joined",**fields))
    def charge(prefix,limit,current=0,peak=500000,allocations=5):
        return {prefix+"_"+k:v for k,v in dict(limit_bytes=limit*M,current_bytes=current,peak_bytes=peak,scratch_peak_bytes=peak//2,allocations=allocations,tracked_copy_bytes=1000).items()}
    def snapshot(prefix,n,e,m,invalidated=0):
        result={prefix+k:0 for k in campaign.SNAPSHOT_FIELDS}
        result.update({prefix+k:v for k,v in dict(attempted=1,complete=1,validated=1,nodes=n,edges=e,mutations=m,alleles=m,snapshot_ns=600,validation_ns=200,
            plan_attempted=1,plan_built=1,plan_invalidated=invalidated,plan_valid=1,plan_source_nodes=n,plan_source_edges=e,plan_active_edges=e,plan_mutations=m,
            plan_bytes=8*n+32*e,plan_prepare_ns=100,plan_total_ns=500,plan_key_ns=20,plan_order_ns=20,plan_clade_ns=20,plan_edge_sort_ns=20,plan_mutation_count_ns=20,
            plan_emit_ns=100,plan_mutation_write_ns=100,plan_transfer_ns=100,plan_transfer_plan_ns=50,plan_seed_check_ns=50,plan_finalize_ns=100,
            plan_clade_assignments=e,plan_sort_calls=1,plan_mutation_count_edges=e,plan_mutation_write_edges=e,plan_transfer_calls=1,plan_transfer_roots=n,
            validated_nodes=n,validated_edges=e,validation_leaf_set_nodes=n,validation_leaf_set_index_bytes=64).items()})
        return result
    s={k:0 for k in campaign.SUMMARY_FIELDS}
    s.update(source_slot=0,source_generation=1,result_slot=1,result_generation=1,sample_seed=1979,count=3,radius=3,pair_cap=28,max_moves=2,rounds=1,attempted_rounds=1,completed_rounds=1,
        reserved_bytes=1696*M,initialized=1,base_attempted=1,base_added=1,published=1,initialize_ns=100,base_add_ns=100,total_ns=100000,
        graphs_added=10,source_nodes=101,source_edges=93,duplicate_nodes=73,duplicate_edges=62,add_calls=10,add_successes=10,
        snapshot_calls=2,snapshot_clade_assignments=43,snapshot_ns=800,snapshot_transfer_calls=2,snapshot_transfer_roots=30,
        projection_edges=91,projection_mutations=34,projection_alleles=34,projection_shared_updates=34)
    s.update(snapshot("initial_",11,12,11));s.update(charge("controller",32,peak=500000 if workers==1 else 900000));s.update(charge("merger",256));s.update(charge("output",128,100000));emit("spr_min_collect",s)
    control=100000 if workers==1 else 300000;source=50000
    r={k:0 for k in campaign.ROUND_FIELDS}
    r.update(round=0,generation=0,start=0,count=3,attempted=1,completed=1,baseline_added=3,alternatives_added=6,round_total_ns=31000,phase_prepare_ns=5000,phase_total_ns=30000,
        minimum_attempted=1,minimum_prepared=1,minimum_source_nodes=11,minimum_source_edges=12,minimum_mutations=5,minimum_dp_nodes=11,minimum_dp_edges=12,minimum_dp_clades=11,minimum_payload_bytes=88,
        minimum_validation_ns=100,minimum_dp_ns=100,minimum_total_ns=300,minimum_budget_current_bytes=control+104,minimum_budget_peak_bytes=400000 if workers==1 else 800000,
        source_prepare_ns=1000,sampling_ns=2000,native_source_current_bytes=source,native_controller_current_bytes=control+104,
        baseline_source_current_bytes=source,baseline_controller_current_bytes=control,search_source_current_bytes=source,search_controller_current_bytes=control,
        runtime_workers_requested=workers,runtime_workers_prepared=workers,runtime_prepare_ns=10000,sampling_workers_requested=workers,sampling_workers_used=workers,
        sampling_submitted=3,sampling_succeeded=3,sampling_reserved_bytes=source+control+104+3*128*M,sampling_owned_live_bytes=source+control+104+3000,
        sampling_owned_peak_upper_bound_bytes=2000000,sampling_scratch_peak_upper_bound_bytes=2000000,sampling_allocations=30,sampling_planned_bytes=1000,
        sampling_runtime_reserved_bytes=1000,sampling_metadata_bytes=1000,sampling_index_bytes=512,sampling_virtual_bytes=1000,sampling_prepare_ns=10000,sampling_batch_ns=1500)
    for k in ("queue_bytes","stack_bytes","frame_bytes","scope_bytes","control_bytes","planned_bytes","reserved_bytes","metadata_bytes"):r["runtime_"+k]=1000
    def batch(prefix):
        return {prefix+"_"+k:v for k,v in dict(started=1,workers_requested=workers,workers_used=min(3,workers),submitted=3,succeeded=3,failed=0,cancelled=0,reserved_bytes=source+control+3*256*M,ns=3000).items()}
    def assignment(prefix,score):
        return {prefix+"_"+k:v for k,v in dict(status=2,attempted=1,verified=1,add_attempted=1,added=1,problem=0,problem_offset=0,
            score=score,ua_score=0,compact_mutations=5,nodes=10,edges=9,mutations=score,alleles=score,assignment_ns=1000,add_ns=100).items()}
    r.update(batch("baseline"));r.update(batch("search"));r.update(snapshot("snapshot_",19,31,20,1));emit("spr_collect_round",r)
    for i in range(3):
        v={k:0 for k in campaign.VIEW_FIELDS};v.update(round=0,generation=0,index=i,id=i,status=2,selected_nodes=10,selected_edges=9,selected_mutations=5,selected_alleles=5,
            clades=9,source_edges_examined=10,selection_signature=101,workspace_bytes=352,plan_ns=100,sampling_ns=200,validation_nodes=10,validation_edges=9,validation_clades=9,validation_leaves=5,embedding_ns=100,validation_ns=200,retained_bytes=1000)
        emit("spr_collect_view",v)
    for i in range(3):
        j={k:0 for k in campaign.JOB_FIELDS};j.update(round=0,generation=0,index=i,id=i,initialized=1,status=2,search_status=2,publication_status=2,
            scan_attempted=1,baseline_scored=1,complete=1,scan_baseline_score=4,pairs=28,invalid_pairs=8,scored_pairs=20,profitable_pairs=6,ties=14,query_count=21,ranked_moves=2,
            initial_nodes=10,initial_edges=9,initial_node_slots=10,initial_edge_slots=9,live_nodes=10,live_edges=9,node_slots=30,edge_slots=89,
            baseline_ns=100,scan_ns=500,rank_ns=100,query_ns=500,scan_total_ns=1000,scan_allocations=250,scan_tracked_copy_bytes=100,
            working_attempted=30,working_applied=22,working_rejected=8,working_local_checks=22,working_live_nodes=10,working_live_edges=9,working_node_slots=32,working_edge_slots=97,
            working_planned_additional_node_slots=30,working_trial_started=22,working_trial_rolled_back=22,prepare_ns=500,search_ns=1000,last_publication_ns=1000)
        j.update(assignment("baseline",4));emit("spr_collect_job",j)
    for k,w in enumerate(((10,4,9,3,2),(8,4,7,3,3))):
        rank=dict(round=0,generation=0,rank=k,eligible=3,added=3,source_current_bytes=source,controller_current_bytes=control);rank.update(batch("assignment"));emit("spr_collect_rank",rank)
        for i in range(3):
            m=dict(round=0,generation=0,index=i,id=i,rank=k,eligible=1,begun=1,rolled_back=1,problem=0,problem_offset=0,candidate_index=w[0],src=w[1],dst=w[2],lca=w[3],score=w[4],ua_score=0,begin_ns=100,rollback_ns=100)
            m.update(assignment("assigned",w[4]));emit("spr_collect_move",m)
    for i in range(3):emit("spr_collect_owner",dict(index=i,**charge("working",128,allocations=100),**charge("assigned",128,allocations=200)))
    for original in lines[end:]:
        words=original.split();tag=words[0];name=words[1] if "=" not in words[1] else None
        fields=dict(word.split("=",1) for word in words if "=" in word)
        if tag=="object" and name=="joined":fields.update(nodes=19,edges=31,mutations=20)
        if tag=="validation_job" and name=="joined":fields.update(nodes_checked=19,edges_checked=31,leaf_set_nodes=19)
        if tag=="sample_min_many":fields.update(minimum_source_nodes=19,minimum_source_edges=31,minimum_dp_nodes=19,minimum_dp_edges=31,minimum_dp_clades=27,minimum_payload_bytes=152)
        if tag=="sample_min_job":fields["source_edges_examined"]=12
        rows.append(line(tag,name,**fields))
    script=campaign.stdin_source("/mock/source.pb")
    return old|dict(command=campaign.cli_command(Path("/mock/larch3"),config),stdin=script,stdin_sha256=hashlib.sha256(script.encode()).hexdigest(),stdout="\n".join(rows)+"\n")


class CollectCampaign(unittest.TestCase):
    def proof(self,p=None,config=None):return campaign.audit_stdout(p or packet(config),config or campaign.CONFIGURATIONS[0],{})

    def test_literal_and_exact_recipe_schema_scope(self):
        top=wire_fields(campaign.fixture_bytes());edges=[wire_fields(v) for f,k,v in top if f==1]
        self.assertEqual((sum(f==2 for f,k,v in top),len(edges),sum(sum(f==5 for f,k,v in e) for e in edges)),(11,12,11))
        self.assertEqual(hashlib.sha256(campaign.fixture_bytes()).hexdigest(),"82155a6af93ea8dc7e59e6321a291cd0b79f6318fc9b9136f2805fefa40e7647")
        r=campaign.fixed_recipe();self.assertEqual((r["radius"],r["pair_cap"],r["max_moves"],r["rounds"]),(3,28,2,1))
        self.assertEqual((r["commands_per_child"],r["responses_per_child"],r["validation_jobs_per_child"]),(16,50,4));self.assertEqual(len(campaign.stdin_source("/source").splitlines()),16)
        self.assertEqual([len(getattr(campaign,n+"_FIELDS")) for n in ("SUMMARY","ROUND","VIEW","JOB","RANK","MOVE","OWNER","MEASUREMENT")],[115,148,31,80,16,34,13,25])
        with tempfile.TemporaryDirectory() as temp,patch.object(campaign,"archived",side_effect=lambda p:Path(p).resolve()):
            path=Path(temp)/"input.pb";path.write_bytes(campaign.fixture_bytes());binding=campaign.input_binding(path)
            self.assertEqual(binding["world_costs"],[2,3,4,5,8]);self.assertNotIn("round_minima",binding)
            path.write_bytes(path.read_bytes()+b"x")
            with self.assertRaises(ValueError):campaign.input_binding(path)

    def test_positive_pair_actual_rollback_not_descent_owner_once(self):
        a=self.proof();config=campaign.CONFIGURATIONS[1];b=self.proof(packet(config),config);self.assertEqual(campaign.comparison(a),campaign.comparison(b))
        r=campaign.measurement_row(campaign.CONFIGURATIONS[0],packet(),a)
        self.assertEqual((r["pairs"],r["scored_pairs"],r["query_count"],r["ranked_moves"]),(84,60,63,6))
        self.assertEqual((r["allocations"],r["tracked_copy_bytes"]),(915,9000))
        self.assertGreater(int(a["collect"]["round"]["runtime_prepare_ns"]),int(a["collect"]["round"]["phase_prepare_ns"]))
        self.assertEqual(len(packet()["stdout"].splitlines()),50)

    def test_every_new_field_required_without_fake_handles_epochs(self):
        p=packet()
        for tag,group in (("spr_min_collect","SUMMARY"),("spr_collect_round","ROUND"),("spr_collect_view","VIEW"),("spr_collect_job","JOB"),("spr_collect_rank","RANK"),("spr_collect_move","MOVE"),("spr_collect_owner","OWNER")):
            for key in getattr(campaign,group+"_FIELDS"):
                with self.subTest(tag=tag,key=key),self.assertRaises((ValueError,RuntimeError)):self.proof(mutate(p,tag,0,key,remove=True))
        for key in ("committed_epochs","last_committed","handle","source"):
            with self.assertRaises(ValueError):self.proof(mutate(p,"spr_collect_job",0,key,1))

    def test_exact_rank_order_distinct_alternatives_and_primary_bucket(self):
        p=packet()
        for tag,index,key,value in (("spr_min_collect",0,"projection_edges",93),("spr_min_collect",0,"projection_mutations",38),("spr_min_collect",0,"duplicate_edges",67),
            ("spr_collect_job",0,"pairs",20),("spr_collect_job",0,"profitable_pairs",2),("spr_collect_job",0,"scan_baseline_ua_score",1),
            ("spr_collect_move",0,"candidate_index",8),("spr_collect_move",3,"src",7),("spr_collect_move",3,"assigned_score",2),("spr_collect_move",3,"score",2),
            ("spr_collect_rank",1,"eligible",2),("spr_collect_move",1,"rolled_back",0),("spr_collect_job",0,"working_trial_committed",1),
            ("spr_collect_job",0,"node_slots",32),("spr_collect_job",0,"working_node_slots",30),("spr_collect_job",0,"working_planned_additional_node_slots",29)):
            with self.subTest(tag=tag,key=key),self.assertRaises(ValueError):self.proof(mutate(p,tag,index,key,value))

    def test_current_limit_and_worker_roles_are_exact(self):
        c=campaign.CONFIGURATIONS[1];p=packet(c)
        for tag,index,key,value in (("spr_collect_round",0,"sampling_workers_used",3),("spr_collect_round",0,"search_workers_used",4),("spr_collect_rank",1,"assignment_workers_used",4),
            ("spr_collect_rank",1,"controller_current_bytes",900000),("spr_collect_round",0,"sampling_reserved_bytes",1696*campaign.MIB),
            ("spr_collect_rank",0,"source_current_bytes",0),("validated",0,"workers_used",4),("validated",1,"workers_used",4),("sample_min_many",0,"workers_used",3)):
            with self.subTest(tag=tag,key=key),self.assertRaises(ValueError):self.proof(mutate(p,tag,index,key,value),c)
        for i,limit in ((0,800),(1,1312)):
            for delta in (-1,1):
                with self.assertRaises(ValueError):self.proof(mutate(p,"validated",i,"reserved_bytes",limit*campaign.MIB+delta),c)
        for scratch in (32,127,129):
            with self.assertRaises(ValueError):self.proof(mutate(p,"validation_job",0,"scratch_limit_bytes",scratch*campaign.MIB),c)

    def test_nested_timers_plan_scope_and_last_assignment_not_rank_sum(self):
        p=packet()
        for tag,index,key,value in (("spr_min_collect",0,"snapshot_ns",1001),("spr_min_collect",0,"initial_plan_total_ns",601),
            ("spr_collect_round",0,"snapshot_plan_total_ns",601),("spr_collect_round",0,"phase_total_ns",1000),
            ("spr_collect_job",0,"query_ns",1000),("spr_collect_job",0,"rank_ns",1000),("spr_collect_job",0,"last_publication_ns",2000),
            ("spr_collect_move",0,"begin_ns",100000),("spr_collect_move",0,"assigned_assignment_ns",3001)):
            with self.subTest(tag=tag,key=key),self.assertRaises(ValueError):self.proof(mutate(p,tag,index,key,value))

    def test_sourcefree_inventory_survivor_science_and_cleanup(self):
        p=packet()
        for tag,index,key,value in (("object",2,"private_owned_bytes",100001),("sample_min_job",0,"handle","0:1"),("object",3,"kind","anchored_fragment"),
            ("sample_min_job",0,"source_edges_examined",11),("sample_min_many",0,"minimum_dp_clades",23),("objects",4,"main_owned_bytes",193),
            ("spr_collect_owner",0,"assigned_current_bytes",1),("sample_min_many",0,"native_source_current_bytes",100001)):
            with self.subTest(tag=tag,key=key),self.assertRaises(ValueError):self.proof(mutate(p,tag,index,key,value))
        b=self.proof();b["collect"]["moves"][1][0]["src"]="9";self.assertNotEqual(campaign.comparison(self.proof()),campaign.comparison(b))

    def test_raw_before_checker_stopfirst_and_exclusive_epoch(self):
        for failed_child in (0,1,2):
            with tempfile.TemporaryDirectory() as temporary:
                root=Path(temporary);workload=root/"larch3";runner=root/"runner";workload.write_bytes(b"mockelf");runner.write_bytes(b"mockrunner");output=root/"epoch.tsv";calls=[]
                def run(command,runner,script,*limits):
                    config=campaign.CONFIGURATIONS[len(calls)];p=packet(config);calls.append(config)
                    p.update(command=command,stdin=script,stdin_sha256=hashlib.sha256(script.encode()).hexdigest())
                    if len(calls)==failed_child:p.update(returncode=1,stderr="synthetic child failure")
                    return p
                actual_audit=campaign.audit_stdout
                def audit(p,c,binding):
                    with gzip.open(str(output)+".runs.jsonl.gz","rt") as stream:records=[json.loads(stream.readline()) for _ in calls]
                    self.assertEqual(records[-1]["stdout"],p["stdout"]);return actual_audit(p,c,binding)
                args=["campaign","--workload",str(workload),"--runner",str(runner),"--source",str(root),"--libogi-source",str(root),"--ckit-source",str(root),"--output",str(output)]
                with patch.object(sys,"argv",args),patch.object(campaign,"archived",side_effect=lambda p:Path(p).resolve()),patch.object(campaign,"build_identity",return_value={}),patch.object(campaign,"source_identity",return_value=dict(commit="frozen",source_sha256={})),patch.object(campaign,"run_with_input",side_effect=run),patch.object(campaign,"audit_stdout",side_effect=audit):
                    self.assertEqual(campaign.main(),int(failed_child>0));self.assertEqual(len(calls),1 if failed_child==1 else 2)
                    original={p.name:p.read_bytes() for p in root.iterdir() if p.is_file()};self.assertEqual(campaign.main(),1);self.assertEqual(original,{p.name:p.read_bytes() for p in root.iterdir() if p.is_file()})
                manifest=json.loads(Path(str(output)+".manifest.json").read_text());self.assertEqual(manifest["status"],"failed" if failed_child else "complete")
                with gzip.open(str(output)+".runs.jsonl.gz","rt") as stream:self.assertEqual(len(list(stream)),len(calls))
                self.assertEqual(output.exists(),not failed_child);self.assertEqual(manifest["raw_identity"],campaign.identity(Path(str(output)+".runs.jsonl.gz")))


if __name__=="__main__":unittest.main()
