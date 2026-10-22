"""Pure synthetic App73 protocol controls; never spawns a native child."""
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
import benchmark_larch3_spr_min_feedback as campaign
from test_larch3_spr_min_descent_campaign import wire_fields


def line(tag,name=None,**fields):
    # Native response flags are decimal0/1, never Python's True/False spelling.
    return " ".join([tag]+([name] if name is not None else [])+[k+"="+str(int(v) if isinstance(v,bool) else v) for k,v in fields.items()])


def packet(config=None):
    config=config or campaign.CONFIGURATIONS[0];workers=config["workers"];M=campaign.MIB;rows=[];live=["source"]
    defs={"source":dict(handle="0:1",kind="loaded_dag",nodes=11,edges=12,mutations=11,load=1,budget="main")}
    emit=lambda tag,name=None,**fields:rows.append(line(tag,name,**fields))
    def main_current():return (10020 if "source" in live else 192)+4320*sum(n!="source" for n in live)
    def owned():return main_current()+sum(defs[n].get("private_owned_bytes",0) for n in live)
    def reserved():return (512+128*sum(n!="source" for n in live))*M
    def objects():
        emit("objects",graphs=len(live),has_run=0,main_owned_bytes=main_current(),main_reserved_bytes=512*M,private_owned_bytes=owned()-main_current(),private_reserved_bytes=reserved()-512*M,
            run_owned_bytes=0,run_reserved_bytes=0,owned_bytes=owned(),reserved_bytes=reserved(),aggregate_limit_bytes=2048*M,loads=1,inspections=0)
        for n in sorted(live,key=lambda n:campaign.handle(defs[n]["handle"])[0]):emit("object",n,**defs[n])
    def drop(name):
        live.remove(name);emit("dropped",name,handle=defs[name]["handle"],retained_graphs=len(live),loads=1,workspace_owned_bytes=owned(),reserved_bytes=reserved())
    def charge(prefix,limit,current=0,peak=500000,allocations=5):
        return {prefix+"_"+k:v for k,v in dict(limit_bytes=limit*M,current_bytes=current,peak_bytes=peak,scratch_peak_bytes=peak//2,allocations=allocations,tracked_copy_bytes=1000).items()}
    def snapshot(prefix,n,e,m,hit,built,invalidated):
        result={prefix+k:0 for k in campaign.SNAPSHOT_FIELDS}
        result.update({prefix+k:v for k,v in dict(attempted=1,complete=1,validated=1,nodes=n,edges=e,mutations=m,alleles=m,snapshot_ns=600,validation_ns=200,
            plan_attempted=1,plan_hit=hit,plan_built=built,plan_invalidated=invalidated,plan_valid=1,plan_source_nodes=n,plan_source_edges=e,plan_active_edges=e,plan_mutations=m,
            plan_bytes=8*n+32*e,plan_prepare_ns=100*built,plan_total_ns=500,plan_key_ns=20*built,plan_order_ns=20*built,plan_clade_ns=20*built,plan_edge_sort_ns=20*built,plan_mutation_count_ns=20*built,
            plan_emit_ns=100,plan_mutation_write_ns=100,plan_transfer_ns=100,plan_transfer_plan_ns=50,plan_seed_check_ns=50,plan_finalize_ns=100,plan_clade_assignments=e*built,
            plan_sort_calls=built,plan_mutation_count_edges=e*built,plan_mutation_write_edges=e,plan_transfer_calls=1,plan_transfer_roots=n,validated_nodes=n,validated_edges=e,
            validation_leaf_set_nodes=n,validation_leaf_set_index_bytes=64).items()})
        return result
    emit("loaded","source",handle="0:1",loads=1);objects()
    summary={k:0 for k in campaign.SUMMARY_FIELDS}
    summary.update(source_slot=0,source_generation=1,result_slot=1,result_generation=1,sample_seed=1979,count=3,radius=2,pair_cap=20,max_epochs=3,rounds=2,attempted_rounds=2,completed_rounds=2,
        reserved_bytes=1696*M,initialized=1,base_attempted=1,base_added=1,published=1,initialize_ns=100,base_add_ns=100,total_ns=100000,graphs_added=10,source_nodes=101,source_edges=93,
        duplicate_nodes=75,duplicate_edges=67,add_calls=10,add_successes=10,snapshot_calls=3,snapshot_clade_assignments=38,snapshot_ns=1200,snapshot_transfer_calls=3,snapshot_transfer_roots=45,
        # Only first-incoming work is rendered; BASE's separate2/4 alternative
        # bucket is NOT added to the91/31 primary observations.
        projection_edges=91,projection_mutations=31,projection_alleles=31,projection_shared_updates=31)
    summary.update(snapshot("initial_",11,12,11,0,1,0));summary.update(charge("controller",32,peak=500000 if workers==1 else 900000));summary.update(charge("merger",256));summary.update(charge("output",128,100000))
    emit("spr_min_feedback","joined",**summary)
    control=100000 if workers==1 else 300000
    for r in range(2):
        source=(50000,100000)[r];dp=(104,152)[r];row={k:0 for k in campaign.ROUND_FIELDS}
        row.update(round=r,generation=r,start=3*r,count=3,attempted=1,completed=1,baseline_added=3,endpoint_eligible=3*(r==0),endpoint_added=3*(r==0),round_total_ns=21000,phase_prepare_ns=5000,phase_total_ns=20000,
            minimum_attempted=1,minimum_prepared=1,minimum_source_nodes=(11,17)[r],minimum_source_edges=(12,26)[r],minimum_mutations=(5,2)[r],minimum_dp_nodes=(11,17)[r],minimum_dp_edges=(12,26)[r],minimum_dp_clades=(11,23)[r],
            minimum_payload_bytes=(88,136)[r],minimum_validation_ns=100,minimum_dp_ns=100,minimum_total_ns=300,minimum_budget_current_bytes=control+dp,minimum_budget_peak_bytes=400000 if workers==1 else 800000,
            source_prepare_ns=1000,sampling_ns=2000,native_source_current_bytes=source,native_controller_current_bytes=control+dp,baseline_source_current_bytes=source,baseline_controller_current_bytes=control,
            search_source_current_bytes=source,search_controller_current_bytes=control,publication_source_current_bytes=source*(r==0),publication_controller_current_bytes=control*(r==0),
            runtime_workers_requested=workers,runtime_workers_prepared=workers,runtime_prepare_ns=10000,
            sampling_workers_requested=workers,sampling_workers_used=workers,sampling_submitted=3,sampling_succeeded=3,sampling_reserved_bytes=source+control+dp+3*128*M,
            sampling_owned_live_bytes=source+control+dp+3000,sampling_owned_peak_upper_bound_bytes=2000000,sampling_scratch_peak_upper_bound_bytes=2000000,
            sampling_allocations=30,sampling_planned_bytes=1000,sampling_runtime_reserved_bytes=1000,sampling_metadata_bytes=1000,sampling_index_bytes=512,sampling_virtual_bytes=1000,sampling_prepare_ns=10000,sampling_batch_ns=1500)
        for k in ("queue_bytes","stack_bytes","frame_bytes","scope_bytes","control_bytes","planned_bytes","reserved_bytes","metadata_bytes"):row["runtime_"+k]=1000
        for phase in ("baseline","search","endpoint"):
            if phase=="endpoint" and r:continue
            row.update({phase+"_"+k:v for k,v in dict(started=1,workers_requested=workers,workers_used=min(3,workers),submitted=3,succeeded=3,failed=0,cancelled=0,reserved_bytes=source+control+3*256*M,ns=4000 if phase=="search" else 3000).items()})
        row.update(snapshot("snapshot_",17,26,17,r==1,r==0,r==0));emit("spr_feedback_round","joined",**row)
        for i in range(3):
            v={k:0 for k in campaign.VIEW_FIELDS};v.update(round=r,generation=r,index=i,id=3*r+i,status=2,selected_nodes=10,selected_edges=9,selected_mutations=(5,2)[r],selected_alleles=(5,2)[r],
                clades=9,source_edges_examined=(10,11)[r],selection_signature=123456+r,workspace_bytes=(352,544)[r],plan_ns=100,sampling_ns=200,validation_nodes=10,validation_edges=9,validation_clades=9,validation_leaves=5,embedding_ns=100,validation_ns=200,retained_bytes=1000)
            emit("spr_feedback_view","joined",**v)
        for i in range(3):
            j={k:0 for k in campaign.JOB_FIELDS};j.update(round=r,generation=r,index=i,id=3*r+i,initialized=1,status=2,search_status=2,publication_status=2*(r==0),descent_attempted=1,converged=1,score_known=1,
                attempted_epochs=(3,1)[r],completed_epochs=(3,1)[r],committed_epochs=(2,0)[r],initial_score=(4,2)[r],final_score=2,pairs=(60,20)[r],invalid_pairs=(24,8)[r],scored_pairs=(36,12)[r],improving=(4,0)[r],ties=(20,4)[r],worse=(12,8)[r],query_count=(39,13)[r],
                initial_nodes=10,initial_edges=9,initial_node_slots=10,initial_edge_slots=9,live_nodes=10,live_edges=9,node_slots=(48,22)[r],edge_slots=(161,57)[r],baseline_ns=100,scan_ns=500,replay_ns=100*(r==0),topology_validation_ns=50*(r==0),query_ns=500,descent_total_ns=1000,descent_allocations=250,descent_tracked_copy_bytes=100,
                last_attempted=1,last_baseline_scored=1,last_complete=1,last_baseline_score=2,last_score=2,last_best_score=2,last_best_index=(1<<64)-1,last_src=(1<<64)-1,last_dst=(1<<64)-1,last_lca=(1<<64)-1,last_pairs=20,last_invalid_pairs=8,last_scored_pairs=12,last_ties=4,last_worse=8,last_query_count=13,
                working_attempted=(62,20)[r],working_applied=(38,12)[r],working_rejected=(24,8)[r],working_local_checks=(38,12)[r],working_live_nodes=10,working_live_edges=9,working_node_slots=(48,22)[r],working_edge_slots=(161,57)[r],
                working_planned_additional_node_slots=63,working_trial_started=(38,12)[r],working_trial_committed=(2,0)[r],working_trial_rolled_back=(36,12)[r],prepare_ns=500,search_ns=1000,publication_ns=1000*(r==0))
            for p in ("baseline","endpoint"):
                if p=="endpoint" and r:continue
                score=(4,2)[r] if p=="baseline" else 2
                j.update({p+"_"+k:v for k,v in dict(status=2,attempted=1,verified=1,add_attempted=1,added=1,problem=0,problem_offset=0,score=score,ua_score=0,compact_mutations=(5,2)[r],nodes=10,edges=9,mutations=score,alleles=score,assignment_ns=1000,add_ns=100).items()})
            emit("spr_feedback_job","joined",**j)
    for i in range(3):emit("spr_feedback_owner","joined",index=i,**charge("working",128,allocations=100),**charge("assigned",128,allocations=200))
    defs["joined"]=dict(handle="1:1",kind="merged_result",nodes=17,edges=26,mutations=17,load=0,budget="private",private_owned_bytes=100000,private_reserved_bytes=128*M);live.append("joined");objects();drop("source")
    def validate(names):
        count=len(names);controller=100000 if workers==1 else 300000
        val={k:0 for k in campaign.sampling.validator.VALIDATION_SUMMARY_FIELDS};val.update(count=count,workers_requested=workers,workers_used=min(count,workers),submitted=count,succeeded=count,peak_active_job_lifetimes=min(count,workers),
            reserved_bytes=(512+128*len(live)+32+count*128)*M,native_aggregate_reserved_bytes=sum(defs[n]["private_owned_bytes"] for n in names)+count*128*M+controller,control_bytes=controller,total_ns=5000,prepare_ns=1000,batch_ns=3000)
        val.update(charge("controller",32,peak=controller));emit("validated",**val)
        for i,name in enumerate(names):
            node=defs[name];slot,generation=campaign.handle(node["handle"]);v={k:0 for k in campaign.sampling.validator.VALIDATION_JOB_FIELDS}
            v.update(input=i,source_slot=slot,source_generation=generation,status=2,validation_ns=1000,tree_fast_path=int(name!="joined"),nodes_checked=node["nodes"],edges_checked=node["edges"],
                leaf_set_nodes=node["nodes"]*(name=="joined"),leaf_set_index_bytes=64*(name=="joined"))
            v.update(charge("scratch",128,peak=100));v["scratch_tagged_peak_bytes"]=v.pop("scratch_scratch_peak_bytes");emit("validation_job",name,**v)
    validate(("joined",))
    minimum={k:0 for k in campaign.sampling.MINIMUM_FIELDS};minimum.update(source="1:1",seed=1979,start=0,count=3,published=3,reserved_bytes=1056*M,source_prepared=1,workers_requested=workers,workers_used=workers,submitted=3,succeeded=3,
        native_aggregate_reserved_bytes=100000+16000+3*128*M+50000,native_owned_live_bytes=236000,source_prepare_ns=1000,batch_prepare_ns=1000,batch_ns=10000,total_ns=20000,
        minimum_attempted=1,minimum_prepared=1,minimum_source_nodes=17,minimum_source_edges=26,minimum_mutations=2,minimum_dp_nodes=17,minimum_dp_edges=26,minimum_dp_clades=23,minimum_payload_bytes=136,
        minimum_validation_ns=100,minimum_dp_ns=100,minimum_total_ns=300,minimum_budget_current_bytes=16000,minimum_budget_peak_bytes=20000,native_source_current_bytes=100000,native_controller_current_bytes=16000)
    minimum.update(charge("controller",32,peak=1000000));emit("sample_min_many","best",**minimum)
    for i,handle in enumerate(("0:2","2:1","3:1")):
        j={k:0 for k in ("id","handle")+campaign.sampling.sampling.JOB_FIELDS};j.update(id=i,handle=handle,status=2,selected_nodes=10,selected_edges=9,selected_mutations=2,selected_alleles=2,clades=9,source_edges_examined=11,selection_signature=202407,workspace_bytes=1024,payload_copied_bytes=200,
            plan_ns=50,emit_ns=50,genome_ns=50,finalize_ns=50,sampling_ns=400,validation_nodes=10,validation_edges=9,validation_clades=9,validation_leaves=5,semantics_ns=0,embedding_ns=100,validation_ns=200)
        j.update(charge("output",128,40000,50000));emit("sample_min_job","best_"+str(i),**j)
        defs["best_"+str(i)]=dict(handle=handle,kind="sampled_tree",nodes=10,edges=9,mutations=2,load=0,budget="private",private_owned_bytes=40000,private_reserved_bytes=128*M);live.append("best_"+str(i))
    objects();drop("joined");validate(("best_0","best_1","best_2"));objects()
    for i in range(3):drop("best_"+str(i))
    objects()
    return dict(command=campaign.cli_command(Path("/mock/larch3"),config),stdin=campaign.stdin_source("/mock/source.pb"),stdin_sha256=hashlib.sha256(campaign.stdin_source("/mock/source.pb").encode()).hexdigest(),
        stdout="\n".join(rows)+"\n",stderr="",returncode=0,timed_out=False,driver_seconds=.02,native_measurements=dict(process_wall_seconds="0.010000000",peak_rss_kib="10000",user_seconds="0.001000000",system_seconds="0.001000000"))


def mutate(original,tag,index,key,value=None,remove=False):
    result=copy.deepcopy(original);rows=result["stdout"].splitlines();positions=[i for i,row in enumerate(rows) if row.split()[0]==tag];words=rows[positions[index]].split();found=[i for i,w in enumerate(words) if w.split("=",1)[0]==key]
    if remove:
        if not found:raise AssertionError("negative control key absent")
        words.pop(found[0])
    elif found:words[found[0]]=key+"="+str(value)
    else:words.append(key+"="+str(value))
    rows[positions[index]]=" ".join(words);result["stdout"]="\n".join(rows)+"\n";return result


class FeedbackCampaign(unittest.TestCase):
    def proof(self,p=None,config=None):return campaign.audit_stdout(p or packet(config),config or campaign.CONFIGURATIONS[0],{})

    def test_literal_fixture_and_frozen_scope_have_no_old_descent_ids_or_quotas(self):
        self.assertEqual(line("flags",off=False,on=True),"flags off=0 on=1")
        top=wire_fields(campaign.fixture_bytes());nodes=[v for f,k,v in top if f==2];edges=[wire_fields(v) for f,k,v in top if f==1]
        self.assertEqual((len(nodes),len(edges),sum(sum(f==5 for f,k,v in e) for e in edges)),(11,12,11));self.assertEqual([v for f,k,v in top if f==4],[b"AA"])
        r=campaign.fixed_recipe();self.assertEqual((r["logical_ids"],r["ordinary_ingestions"],r["canonical_snapshots"]),([[0,1,2],[3,4,5]],10,3))
        self.assertEqual((r["commands_per_child"],r["responses_per_child"],r["validation_jobs_per_child"]),(16,49,4));self.assertEqual(r["feedback_admission_bytes"],1696*campaign.MIB)
        self.assertEqual(r["validation_admission_bytes"],[800*campaign.MIB,1312*campaign.MIB]);self.assertEqual(r["score_bytes"],128*campaign.MIB)
        self.assertEqual((len(campaign.SUMMARY_FIELDS),len(campaign.ROUND_FIELDS),len(campaign.VIEW_FIELDS),len(campaign.JOB_FIELDS),len(campaign.OWNER_FIELDS),len(campaign.MEASUREMENT_FIELDS)),(115,160,31,125,13,50))
        script=campaign.stdin_source("/mock/source.pb");self.assertEqual(len(script.splitlines()),16);self.assertIn("spr_min_feedback(joined,source,1979,3,2,20,3,2);",script);self.assertNotIn(",12,",script)
        with tempfile.TemporaryDirectory() as temporary:
            path=Path(temporary)/"input.pb";path.write_bytes(campaign.fixture_bytes())
            # Unit-local temporary files are not bulk acquisitions. Mock ONLY
            # this path policy; production archived() remains strict/unchanged.
            with patch.object(campaign,"archived",side_effect=lambda p:Path(p).resolve()):
                binding=campaign.input_binding(path);self.assertEqual(binding["round_minima"],[5,2]);self.assertNotIn("epoch_winners",binding);path.write_bytes(path.read_bytes()+b"x")
                with self.assertRaises(ValueError):campaign.input_binding(path)

    def test_valid_pair_owner_history_once_and_runtime_prepare_outside_rounds(self):
        p1=packet();p4=packet(campaign.CONFIGURATIONS[1]);a=self.proof(p1);b=self.proof(p4,campaign.CONFIGURATIONS[1])
        self.assertEqual(campaign.comparison(a),campaign.comparison(b));row=campaign.measurement_row(campaign.CONFIGURATIONS[0],p1,a)
        self.assertEqual((row["allocations"],row["tracked_copy_bytes"],row["runtime_prepare_once_ns"]),(915,9000,"10000"))
        self.assertEqual((row["baseline_ingestions"],row["endpoint_ingestions"],row["graphs_added"]),(6,3,"10"));self.assertEqual((row["pairs"],row["query_count"],row["committed_epochs"]),(240,156,6))
        self.assertGreater(int(a["feedback"]["rounds"][0]["runtime_prepare_ns"]),int(a["feedback"]["rounds"][0]["phase_prepare_ns"]))
        # Three STRICT nested timing scopes, not equal synthetic observations.
        s=a["feedback"]["summary"];rs=a["feedback"]["rounds"]
        plan=int(s["initial_plan_total_ns"])+sum(int(r["snapshot_plan_total_ns"]) for r in rs)
        wrapper=int(s["initial_snapshot_ns"])+sum(int(r["snapshot_snapshot_ns"]) for r in rs)
        self.assertEqual((int(s["snapshot_ns"]),plan,wrapper),(1200,1500,1800))
        for tag,index,key,value in (("spr_min_feedback",0,"snapshot_ns",1501),("spr_min_feedback",0,"initial_plan_total_ns",601),
            ("spr_feedback_round",0,"snapshot_plan_total_ns",601),("spr_min_feedback",0,"initial_snapshot_ns",499)):
            with self.subTest(tag=tag,key=key),self.assertRaises(ValueError):self.proof(mutate(p1,tag,index,key,value))

    def test_every_new_schema_field_required_and_no_fake_private_handles(self):
        p=packet()
        for tag,fields in (("spr_min_feedback",campaign.SUMMARY_FIELDS),("spr_feedback_round",campaign.ROUND_FIELDS),("spr_feedback_view",campaign.VIEW_FIELDS),("spr_feedback_job",campaign.JOB_FIELDS),("spr_feedback_owner",campaign.OWNER_FIELDS)):
            for key in fields:
                with self.subTest(tag=tag,key=key),self.assertRaises((ValueError,RuntimeError)):self.proof(mutate(p,tag,0,key,remove=True))
        for tag in ("spr_feedback_view","spr_feedback_job"):
            with self.assertRaises(ValueError):self.proof(mutate(p,tag,0,"source","0:1"))

    def test_canonical_source_feedback_and_no_duplicate_endpoint_are_strict(self):
        p=packet()
        for tag,index,key,value in (("spr_min_feedback",0,"snapshot_calls",2),("spr_min_feedback",0,"graphs_added",13),("spr_min_feedback",0,"projection_mutations",41),
            ("spr_feedback_round",1,"minimum_mutations",5),("spr_feedback_round",1,"endpoint_added",3),("spr_feedback_round",1,"endpoint_started",1),("spr_feedback_round",1,"publication_source_current_bytes",100000),
            ("spr_feedback_job",3,"endpoint_attempted",1),("spr_feedback_job",3,"baseline_added",0),("spr_feedback_job",0,"baseline_compact_mutations",4),("spr_feedback_job",0,"endpoint_mutations",5)):
            with self.subTest(tag=tag,key=key),self.assertRaises(ValueError):self.proof(mutate(p,tag,index,key,value))

    def test_primary_projection_bucket_excludes_real_alternative_work_exactly(self):
        p=packet();proof=self.proof(p);summary=proof["feedback"]["summary"]
        self.assertEqual((int(summary["source_edges"]),int(summary["projection_edges"])),(93,91))
        self.assertEqual([int(summary[k]) for k in ("projection_mutations","projection_alleles","projection_shared_updates")],[31,31,31])
        for key,wrong in (("projection_edges",90),("projection_edges",92),("projection_edges",93),
            ("projection_mutations",30),("projection_mutations",32),("projection_mutations",35),("projection_alleles",35),("projection_shared_updates",35)):
            with self.subTest(key=key,wrong=wrong),self.assertRaises(ValueError):self.proof(mutate(p,"spr_min_feedback",0,key,wrong))

    def test_phase_current_not_peak_and_validation_exact_128_limits(self):
        p=packet()
        for tag,index,key,value in (("spr_feedback_round",0,"sampling_reserved_bytes",403000000),("spr_feedback_round",0,"native_source_current_bytes",0),("spr_feedback_round",0,"search_controller_current_bytes",500000),
            ("spr_feedback_round",0,"baseline_reserved_bytes",1),("spr_feedback_round",1,"search_source_current_bytes",50000),("spr_feedback_round",0,"runtime_prepare_ns",9999),
            ("sample_min_many",0,"native_controller_current_bytes",20000),("sample_min_many",0,"native_source_current_bytes",100001),("sample_min_many",0,"native_aggregate_reserved_bytes",1)):
            with self.subTest(tag=tag,key=key),self.assertRaises(ValueError):self.proof(mutate(p,tag,index,key,value))
        for i,limit in ((0,800),(1,1312)):
            for delta in (-1,1):
                with self.assertRaises(ValueError):self.proof(mutate(p,"validated",i,"reserved_bytes",limit*campaign.MIB+delta))
        for scratch in (32,127,129):
            with self.assertRaises(ValueError):self.proof(mutate(p,"validation_job",0,"scratch_limit_bytes",scratch*campaign.MIB))

    def test_worker_roles_known_score_history_and_nested_timers(self):
        config=campaign.CONFIGURATIONS[1];p=packet(config)
        for tag,index,key,value in (("spr_feedback_round",0,"sampling_workers_used",3),("spr_feedback_round",0,"search_workers_used",4),("spr_feedback_round",0,"baseline_workers_used",4),
            ("spr_feedback_round",1,"endpoint_workers_used",3),("validated",0,"workers_used",4),("validated",1,"workers_used",4),("sample_min_many",0,"workers_used",3),
            ("spr_feedback_job",0,"score_known",0),("spr_feedback_job",0,"committed_epochs",0),("spr_feedback_job",3,"committed_epochs",1),("spr_feedback_job",0,"last_selected",1),
            ("spr_feedback_job",0,"working_planned_additional_node_slots",126),("spr_feedback_job",3,"node_slots",48),("spr_feedback_job",0,"descent_allocations",301),
            ("spr_feedback_round",0,"phase_prepare_ns",2000),("spr_feedback_round",0,"phase_total_ns",1000),("spr_feedback_job",0,"query_ns",1000),("spr_feedback_job",0,"topology_validation_ns",101)):
            with self.subTest(tag=tag,key=key),self.assertRaises(ValueError):self.proof(mutate(p,tag,index,key,value),config)

    def test_sourcefree_inventory_aba_cleanup_and_copied_science(self):
        p=packet()
        for tag,index,key,value in (("object",2,"private_owned_bytes",100001),("sample_min_job",0,"handle","0:1"),("object",3,"kind","anchored_fragment"),
            ("object",3,"mutations",5),("objects",4,"main_owned_bytes",193),("dropped",0,"retained_graphs",2),("spr_feedback_owner",0,"assigned_current_bytes",1)):
            with self.subTest(tag=tag,key=key),self.assertRaises(ValueError):self.proof(mutate(p,tag,index,key,value))
        a=self.proof(p);b=copy.deepcopy(a);b["feedback"]["jobs"][0][0]["working_ancestor_steps"]="999"
        self.assertNotEqual(campaign.comparison(a),campaign.comparison(b))

    def test_original_raw_precedes_checker_stopfirst_and_nooverwrite(self):
        for failure,second_failure in ((False,False),(True,False),(False,True)):
            with tempfile.TemporaryDirectory() as temporary:
                root=Path(temporary);source=root/"app";source.mkdir();workload=root/"workload";runner=root/"runner";workload.write_bytes(b"elf");runner.write_bytes(b"runner");output=root/"epoch.tsv"
                calls=[]
                def run(command,runpath,script,*limits):
                    config=campaign.CONFIGURATIONS[len(calls)];p=packet(config);p["command"]=command;p["stdin"]=script;p["stdin_sha256"]=hashlib.sha256(script.encode()).hexdigest();calls.append(config)
                    if failure or second_failure and len(calls)==2:p["returncode"]=1;p["stderr"]="synthetic failure"
                    return p
                actual_audit=campaign.audit_stdout
                def audit(p,config,binding):
                    # The writer flushed complete records but is STILL OPEN;
                    # do not demand its final gzip trailer before checking raw.
                    with gzip.open(str(output)+".runs.jsonl.gz","rt") as stream:original=[json.loads(stream.readline()) for _ in range(len(calls))]
                    self.assertEqual(len(original),len(calls));self.assertEqual(original[-1]["stdout"],p["stdout"])
                    return actual_audit(p,config,binding)
                source_info=dict(commit="frozen",source_sha256={},status_porcelain="",directory=str(source))
                args=["campaign","--workload",str(workload),"--runner",str(runner),"--source",str(source),"--libogi-source",str(source),"--ckit-source",str(source),"--output",str(output)]
                with patch.object(sys,"argv",args),patch.object(campaign,"archived",side_effect=lambda p:Path(p).resolve()),patch.object(campaign,"build_identity",return_value={}),patch.object(campaign,"source_identity",return_value=source_info),patch.object(campaign,"run_with_input",side_effect=run),patch.object(campaign,"audit_stdout",side_effect=audit):
                    result=campaign.main()
                    self.assertEqual(result,int(failure or second_failure));self.assertEqual(len(calls),1 if failure else 2)
                    before={p.name:p.read_bytes() for p in root.iterdir() if p.is_file()};self.assertEqual(campaign.main(),1);self.assertEqual(before,{p.name:p.read_bytes() for p in root.iterdir() if p.is_file()})
                manifest=json.loads(Path(str(output)+".manifest.json").read_text());self.assertEqual(manifest["status"],"failed" if failure or second_failure else "complete");self.assertEqual(manifest["raw_identity"],campaign.identity(Path(str(output)+".runs.jsonl.gz")))
                with gzip.open(str(output)+".runs.jsonl.gz","rt") as stream:self.assertEqual(len([json.loads(s) for s in stream]),len(calls))
                self.assertEqual(output.exists(),not(failure or second_failure));self.assertEqual(manifest["input_binding"]["source"],campaign.identity(root/"campaign73-feedback-fixture.native.pb"))


if __name__=="__main__":unittest.main()
