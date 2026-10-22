"""Synthetic retained collection packets: mocked children, never larch3."""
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
import benchmark_larch3_merger_collect as campaign
from test_larch3_spr_min_collect_campaign import packet as old_packet
from test_larch3_spr_min_feedback_campaign import line,mutate


def packet(config=None):
    config=config or campaign.CONFIGURATIONS[0];w=config["workers"];M=campaign.MIB;rows=[];active=True;live={}
    old=[campaign.parse_response(l) for l in old_packet(config)["stdout"].splitlines()]
    def find(tag):return [d for t,n,d in old if t==tag]
    def emit(tag,name=None,**d):rows.append(line(tag,name,**d))
    def charge(prefix,limit,current=0,allocations=5,copies=1000):
        return {prefix+"_"+k:v for k,v in dict(limit_bytes=limit*M,current_bytes=current,peak_bytes=500000,scratch_peak_bytes=250000,allocations=allocations,tracked_copy_bytes=copies).items()}
    def state(n,e,current=50000):
        return dict(generation=1,phase="ready",intent_count=0,matched_intents=0,reconciled_prefix_nodes=0,dirty=0,nodes=n,edges=e,problem=0,problem_offset=0,
            workspace_owned_bytes=current+2000,workspace_reserved_bytes=768*M,workspace_owned_peak_upper_bound_bytes=1000000,**charge("merger",256,current,20,2000))
    def inventory(status=None):
        private=sum(int(g["private_owned_bytes"]) for g in live.values());main=2000 if active else 192+4320*len(live)
        emit("objects",graphs=len(live),has_run=0,main_owned_bytes=main,main_reserved_bytes=512*M,private_owned_bytes=private,private_reserved_bytes=len(live)*128*M,run_owned_bytes=0,run_reserved_bytes=0,
            owned_bytes=main+private+(int(status["merger_current_bytes"]) if status else 0),reserved_bytes=(512+len(live)*128+256*active)*M,aggregate_limit_bytes=2048*M,loads=1,inspections=0)
        for name in sorted(live,key=lambda n:campaign.handle(live[n]["handle"])[0]):emit("object",name,**live[name])
        if active:emit("merger","grow",**status)
    emit("loaded","source",handle="0:1",loads=1)
    begin=state(11,12);begin.update(source="0:1",initialized=1,base_attempted=1,base_added=1,cancelled=0,initialize_ns=100,add_ns=100,total_ns=1000,workspace_owned_bytes=62020);emit("merger_begin","grow",**begin)
    emit("dropped","source",handle="0:1",retained_graphs=0,loads=1,workspace_owned_bytes=52000,reserved_bytes=768*M);inventory(state(11,12))
    for call in range(2):
        active_rank=call==0;start=call*3
        s={k:0 for k in campaign.SUMMARY_FIELDS};base=find("spr_min_collect")[0]
        s.update({k:base[k] for k in s if k.startswith("initial_") or k.startswith("controller_")})
        s.update(builder_generation=1,sample_seed=1979,start=start,count=3,radius=3,pair_cap=28,max_moves=2,reserved_bytes=1696*M,attempted=1,completed=1,total_ns=100000,baseline_added=3,alternatives_added=6*active_rank,
            cumulative_graphs_added=(10,13)[call],cumulative_source_nodes=(101,131)[call],cumulative_source_edges=(93,120)[call],cumulative_duplicate_nodes=(73,100)[call],cumulative_duplicate_edges=(62,89)[call],
            cumulative_add_calls=(10,13)[call],cumulative_add_successes=(10,13)[call],cumulative_snapshot_calls=call+1,cumulative_snapshot_ns=400*(call+1),
            cumulative_projection_edges=(91,118)[call],cumulative_projection_mutations=(34,40)[call],cumulative_projection_alleles=(34,40)[call],cumulative_projection_shared_updates=(34,40)[call])
        if call:
            for key,value in dict(nodes=19,edges=31,mutations=20,alleles=20,plan_source_nodes=19,plan_source_edges=31,plan_active_edges=31,plan_mutations=20,plan_bytes=1144,plan_clade_assignments=31,plan_mutation_count_edges=31,plan_mutation_write_edges=31,plan_transfer_roots=19,plan_invalidated=1,validated_nodes=19,validated_edges=31).items():s["initial_"+key]=value
        s.update(charge("temporary_source",128));emit("merger_collect","grow",**s)
        before=state((11,19)[call],(12,31)[call],50000 if not call else 70000);after=state(19,31,70000 if not call else 80000)
        emit("merger_collect_before","grow",**before);emit("merger_collect_after","grow",**after)
        r={k:find("spr_collect_round")[0][k] for k in campaign.PHASE_FIELDS};r.update(start=start,minimum_source_nodes=(11,19)[call],minimum_source_edges=(12,31)[call],minimum_mutations=(5,2)[call],
            minimum_dp_nodes=(11,19)[call],minimum_dp_edges=(12,31)[call],minimum_dp_clades=(11,27)[call],minimum_payload_bytes=(88,152)[call])
        emit("merger_collect_phase","grow",**r)
        for i,v0 in enumerate(find("spr_collect_view")):
            v={k:v0[k] for k in campaign.VIEW_FIELDS};v.update(id=start+i,selected_mutations=(5,2)[call],selected_alleles=(5,2)[call],source_edges_examined=(10,12)[call],workspace_bytes=(352,608)[call]);emit("merger_collect_view","grow",**v)
        for i,j0 in enumerate(find("spr_collect_job")):
            j={k:j0[k] for k in campaign.JOB_FIELDS};j.update(id=start+i,publication_status=2*active_rank,scan_baseline_score=(4,2)[call],profitable_pairs=6*active_rank,ties=(14,4)[call],worse=16*call,ranked_moves=2*active_rank,
                working_attempted=(30,28)[call],working_applied=(22,20)[call],working_node_slots=(32,30)[call],working_edge_slots=(97,89)[call],working_trial_started=(22,20)[call],working_trial_rolled_back=(22,20)[call],
                baseline_score=(4,2)[call],baseline_compact_mutations=(5,2)[call],baseline_mutations=(4,2)[call],baseline_alleles=(4,2)[call],last_publication_ns=1000*active_rank)
            emit("merger_collect_job","grow",**j)
        for rank in range(2):
            rank0=find("spr_collect_rank")[rank];rr={k:rank0[k] for k in campaign.RANK_FIELDS}
            if not active_rank:rr={k:0 for k in rr};rr["rank"]=rank
            emit("merger_collect_rank","grow",**rr)
            for i,move0 in enumerate(find("spr_collect_move")[rank*3:rank*3+3]):
                move={k:move0[k] for k in campaign.MOVE_FIELDS};move.update(id=start+i)
                if not active_rank:
                    move={k:0 for k in move};move.update(index=i,id=start+i,rank=rank,candidate_index=(1<<64)-1,src=(1<<64)-1,dst=(1<<64)-1,lca=(1<<64)-1)
                emit("merger_collect_move","grow",**move)
        for o in find("spr_collect_owner"):emit("merger_collect_owner","grow",**o)
        inventory(after)
    pub={k:0 for k in campaign.PUBLISH_FIELDS};pub.update(state(19,31,80000));pub.update(builder="grow",result="0:2",snapshot_attempted=1,snapshot_complete=1,validated=1,published=1,output_nodes=19,output_edges=31,output_mutations=20,output_alleles=20,snapshot_ns=600,validation_ns=100,total_ns=1000,validated_nodes=19,validated_edges=31)
    pub.update(charge("output",128,100000));pub.update(plan_attempted=1,plan_hit=1,plan_valid=1,plan_source_nodes=19,plan_source_edges=31,plan_active_edges=31,plan_mutations=20,plan_bytes=1144,plan_prepare_ns=0,plan_total_ns=400,plan_emit_ns=100,plan_mutation_write_ns=100,plan_transfer_ns=100,plan_finalize_ns=100,plan_mutation_write_edges=31,plan_transfer_calls=1,plan_transfer_roots=19);emit("merger_publish_prepared","joined",**pub)
    retire=state(19,31,80000);retire["merger_allocations"]=500;retire["merger_tracked_copy_bytes"]=5000
    retire.update({"released_"+key:0 if key=="current_bytes" else retire["merger_"+key] for key in campaign.collect.BUDGET_FIELDS});retire["total_ns"]=1000;emit("merger_retire","grow",**retire);active=False
    # The remaining old synthetic lifecycle is literal unchanged final19/31/20
    # validation/min2 behavior; no original packets or native children are read.
    tail=next(i for i,(t,n,d) in enumerate(old) if t=="validated");live["joined"]=dict(handle="0:2",kind="merged_result",nodes="19",edges="31",mutations="20",load="0",budget="private",private_owned_bytes="100000",private_reserved_bytes=str(128*M))
    for tag,name,d0 in old[tail:]:
        d=dict(d0)
        if tag=="sample_min_many":d["source"]="0:2"
        if tag=="sample_min_job" and name=="best_0":d["handle"]="1:1"
        if tag=="validation_job" and name=="joined":d.update(source_slot=0,source_generation=2)
        if tag=="validation_job" and name=="best_0":d.update(source_slot=1,source_generation=1)
        if tag=="object" or tag=="objects":continue
        if tag=="dropped":
            if name=="joined":d["handle"]="0:2"
            if name=="best_0":d["handle"]="1:1"
            live.pop(name);d["workspace_owned_bytes"]=str(192+4320*len(live)+sum(int(g["private_owned_bytes"]) for g in live.values()))
        emit(tag,name,**d)
        if tag=="sample_min_job":
            live[name]=dict(handle=d["handle"],kind="sampled_tree",nodes="10",edges="9",mutations="2",load="0",budget="private",private_owned_bytes=d["output_current_bytes"],private_reserved_bytes=d["output_limit_bytes"])
            if name=="best_2":inventory()
        if tag=="validation_job" and name=="best_2":inventory()
        if tag=="dropped" and name=="best_2":inventory()
    script=campaign.stdin_source("/mock/source.pb")
    return dict(command=campaign.cli_command(Path("/mock/larch3"),config),stdin=script,stdin_sha256=hashlib.sha256(script.encode()).hexdigest(),stdout="\n".join(rows)+"\n",stderr="",returncode=0,timed_out=False,
        native_measurements=dict(process_wall_seconds="0.010000000",peak_rss_kib="10000",user_seconds="0.001000000",system_seconds="0.001000000"))


class MergerCollectCampaign(unittest.TestCase):
    def proof(self,p=None,config=None):return campaign.audit_stdout(p or packet(config),config or campaign.CONFIGURATIONS[0],{})

    def test_positive_current_generation_no_hidden_end_snapshot_or_new_owner(self):
        a=self.proof();c=campaign.CONFIGURATIONS[1];b=self.proof(packet(c),c);self.assertEqual(campaign.comparison(a),campaign.comparison(b))
        row=campaign.measurement_row(campaign.CONFIGURATIONS[0],packet(),a)
        self.assertEqual((row["cumulative_inputs"],row["scan_pairs"],row["scan_queries"],row["assigned_ranks"]),("13",168,126,6))
        self.assertEqual((row["private_allocations"],row["private_copied_bytes"]),(2325,22000))
        self.assertEqual([len(getattr(campaign,k+"_FIELDS")) for k in ("SUMMARY","PHASE","VIEW","JOB","RANK","MOVE","OWNER")],[99,85,29,78,14,32,13])
        self.assertEqual((len(packet()["stdout"].splitlines()),len(campaign.stdin_source("/input").splitlines())),(77,21))
        self.assertEqual(campaign.fixed_recipe()["inventory_graphs"],[0,0,0,4,3,0])

    def test_exact_new_schema_no_graph_slot_fake_publication_or_epochs(self):
        p=packet()
        for suffix,key in (("","SUMMARY"),("_before",None),("_after",None),("_phase","PHASE"),("_view","VIEW"),("_job","JOB"),("_rank","RANK"),("_move","MOVE"),("_owner","OWNER")):
            for field in getattr(campaign,key+"_FIELDS") if key else campaign.retained.STATUS_FIELDS:
                with self.subTest(tag=suffix,field=field),self.assertRaises((ValueError,RuntimeError)):self.proof(mutate(p,"merger_collect"+suffix,0,field,remove=True))
        for field in ("builder_slot","published","base_added","round","source_slot"):
            with self.assertRaises(ValueError):self.proof(mutate(p,"merger_collect",0,field,1))

    def test_live_current_minimum_rank_skips_and_retained_cumulative_work(self):
        p=packet()
        for tag,i,k,v in (("merger_collect",1,"cumulative_graphs_added",10),("merger_collect",1,"cumulative_projection_mutations",34),("merger_collect",1,"cumulative_snapshot_calls",3),
            ("merger_collect_phase",1,"minimum_mutations",5),("merger_collect_job",3,"profitable_pairs",1),("merger_collect_rank",2,"eligible",3),("merger_collect_move",6,"begun",1),
            ("merger_collect_job",3,"ties",14),("merger_collect_job",0,"working_trial_committed",1),("merger_collect_move",0,"score",3),("merger_collect_move",0,"rolled_back",0)):
            with self.subTest(k=k),self.assertRaises(ValueError):self.proof(mutate(p,tag,i,k,v))

    def test_current_limit_workers_and_sourcefree_cleanup(self):
        c=campaign.CONFIGURATIONS[1];p=packet(c)
        for tag,i,k,v in (("merger_collect_phase",0,"sampling_workers_used",3),("merger_collect_phase",0,"search_workers_used",4),("merger_collect_rank",0,"assignment_workers_used",4),
            ("merger_collect_phase",0,"sampling_reserved_bytes",1696*campaign.MIB),("merger_collect_phase",0,"search_source_current_bytes",0),("merger_collect_after",0,"phase","staged"),
            ("merger_collect",0,"temporary_source_current_bytes",1),("merger_collect_owner",0,"assigned_current_bytes",1),("sample_min_job",0,"handle","0:1"),("objects",5,"main_owned_bytes",193)):
            with self.subTest(k=k),self.assertRaises(ValueError):self.proof(mutate(p,tag,i,k,v),c)
        for i,bound in ((0,800),(1,1312)):
            for delta in (-1,1):
                with self.assertRaises(ValueError):self.proof(mutate(p,"validated",i,"reserved_bytes",bound*campaign.MIB+delta),c)

    def test_native_plan_wrapper_nesting_and_percall_history(self):
        p=packet()
        for tag,i,k,v in (("merger_collect",0,"cumulative_snapshot_ns",501),("merger_collect",1,"cumulative_snapshot_ns",1001),("merger_collect",1,"initial_plan_total_ns",601),
            ("merger_collect_phase",0,"phase_total_ns",1),("merger_collect_job",0,"scan_total_ns",1),("merger_collect_move",0,"begin_ns",100000),
            ("merger_collect_before",1,"merger_allocations",0),("merger_collect",0,"total_ns",1)):
            with self.subTest(k=k),self.assertRaises(ValueError):self.proof(mutate(p,tag,i,k,v))

    def test_literal_input_and_strict_recipe_binding(self):
        recipe=campaign.fixed_recipe();self.assertEqual((recipe["base_seeds"],recipe["hidden_end_snapshots"],recipe["new_merge_owners"]),(1,0,0))
        self.assertEqual((recipe["commands_per_child"],recipe["responses_per_child"],recipe["validation_jobs_per_child"]),(21,77,4))
        self.assertEqual(hashlib.sha256(campaign.fixture_bytes()).hexdigest(),"82155a6af93ea8dc7e59e6321a291cd0b79f6318fc9b9136f2805fefa40e7647")
        with tempfile.TemporaryDirectory() as temp,patch.object(campaign,"archived",side_effect=lambda p:Path(p).resolve()):
            path=Path(temp)/"input.pb";path.write_bytes(campaign.fixture_bytes());binding=campaign.input_binding(path);self.assertEqual(binding["call_minima"],[5,2]);self.assertNotIn("rounds",binding)
            path.write_bytes(path.read_bytes()+b"x")
            with self.assertRaises(ValueError):campaign.input_binding(path)

    def test_original_raw_before_check_first_failure_and_exclusive_rechecks(self):
        for failed in (0,1,2):
            with tempfile.TemporaryDirectory() as temp:
                root=Path(temp);work=root/"larch3";runner=root/"runner";work.write_bytes(b"mock");runner.write_bytes(b"mock");output=root/"epoch.tsv";calls=[]
                def run(command,runner,script,*limits):
                    c=campaign.CONFIGURATIONS[len(calls)];calls.append(c);p=packet(c);p.update(command=command,stdin=script,stdin_sha256=hashlib.sha256(script.encode()).hexdigest())
                    if len(calls)==failed:p.update(returncode=1,stderr="synthetic failure")
                    return p
                original=campaign.audit_stdout
                def audit(p,c,binding):
                    with gzip.open(str(output)+".runs.jsonl.gz","rt") as f:observed=[json.loads(f.readline()) for _ in calls]
                    self.assertEqual(observed[-1]["stdout"],p["stdout"]);return original(p,c,binding)
                args=["campaign","--workload",str(work),"--runner",str(runner),"--output",str(output),"--source",str(root),"--libogi-source",str(root),"--ckit-source",str(root)]
                with patch.object(sys,"argv",args),patch.object(campaign,"archived",side_effect=lambda p:Path(p).resolve()),patch.object(campaign,"build_identity",return_value={}),patch.object(campaign,"source_identity",return_value=dict(commit="frozen",source_sha256={})),patch.object(campaign,"run_with_input",side_effect=run),patch.object(campaign,"audit_stdout",side_effect=audit):
                    self.assertEqual(campaign.main(),int(failed>0));self.assertEqual(len(calls),1 if failed==1 else 2)
                    before={p.name:p.read_bytes() for p in root.iterdir() if p.is_file()};self.assertEqual(campaign.main(),1);self.assertEqual(before,{p.name:p.read_bytes() for p in root.iterdir() if p.is_file()})
                manifest=json.loads(Path(str(output)+".manifest.json").read_text());self.assertEqual(manifest["status"],"failed" if failed else "complete")
                self.assertEqual(manifest["raw_identity"],campaign.identity(Path(str(output)+".runs.jsonl.gz")));self.assertEqual(output.exists(),not failed)


if __name__=="__main__":unittest.main()
