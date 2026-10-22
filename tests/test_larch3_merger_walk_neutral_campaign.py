"""Pure synthetic walk contracts; no project child or historical raw packet."""
import gzip
import hashlib
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools"))
import benchmark_larch3_merger_walk_neutral as campaign
from test_larch3_merger_collect_campaign import packet as prior_packet
from test_larch3_spr_min_feedback_campaign import line,mutate

prior=campaign.prior


def packet(config=None):
    # Shared ONLY synthetic prefix/lifetime scaffolding. The new16-row operation
    # is explicitly constructed, not a normalization of captured native output.
    config=config or campaign.CONFIGURATIONS[0];result=prior_packet(config);old=[prior.parse_response(s) for s in result["stdout"].splitlines()]
    start=[i for i,(t,n,d) in enumerate(old) if t=="merger_collect"][1];end=next(i for i in range(start,len(old)) if old[i][0]=="objects")
    operation=old[start:end];find=lambda suffix:[d for t,n,d in operation if t=="merger_collect"+suffix]
    s={k:find("")[0].get(k,0) for k in campaign.SUMMARY_FIELDS}
    s.update(move_seed=2718,pair_cap=32,max_steps=2,endpoint_eligible=3,endpoint_added=3,cumulative_graphs_added=16,cumulative_source_nodes=161,cumulative_source_edges=147,
        cumulative_duplicate_nodes=125,cumulative_duplicate_edges=111,cumulative_add_calls=16,cumulative_add_successes=16,cumulative_projection_edges=145,cumulative_projection_mutations=46,cumulative_projection_alleles=46,cumulative_projection_shared_updates=46)
    rows=[line(t,n,**d) for t,n,d in old[:start]]
    def emit(suffix,d):rows.append(line(campaign.TAG+suffix,"grow",**d))
    emit("",s);emit("_before",find("_before")[0]);emit("_after",find("_after")[0]|dict(nodes=21,edges=36))
    r={k:find("_phase")[0].get(k,0) for k in campaign.PHASE_FIELDS};source=int(r["native_source_current_bytes"]);control=int(r["search_controller_current_bytes"])
    r.update(native_controller_current_bytes=control+1000,minimum_budget_current_bytes=control+1000,sampling_reserved_bytes=source+control+1000+3*128*campaign.MIB,
        sampling_owned_live_bytes=source+control+1000+3000,publication_source_current_bytes=source,publication_controller_current_bytes=control,search_ns=12000)
    r.update({"endpoint_"+k:r["baseline_"+k] for k in prior.collect.BATCH_FIELDS});emit("_phase",r)
    for v in find("_view"):emit("_view",v)
    for i,stream in enumerate(campaign.streams()["moves"]):
        base=find("_job")[i];j={k:0 for k in campaign.JOB_FIELDS};j.update({k:v for k,v in base.items() if k in j and (k.startswith("working_") or k.startswith("baseline_"))})
        j.update(index=i,id=3+i,initialized=1,status=2,search_status=2,publication_status=2,walk_attempted=1,step_limit_reached=1,score_known=1,attempted_steps=2,completed_steps=2,accepted_steps=2,neutral_commits=2,
            initial_score=2,final_score=2,pairs=56,invalid_pairs=16,scored_pairs=40,ties=8,worse=32,query_count=42,initial_nodes=10,initial_edges=9,initial_node_slots=10,initial_edge_slots=9,live_nodes=10,live_edges=9,node_slots=52,edge_slots=177,
            initial_rng_state=stream["initial"],final_rng_state=stream["final"],rng_draws=2,baseline_ns=200,scan_ns=1000,selection_ns=100,replay_ns=100,topology_validation_ns=50,query_ns=1000,walk_total_ns=4000,
            working_attempted=58,working_applied=42,working_rejected=16,working_local_checks=42,working_node_slots=52,working_edge_slots=177,working_planned_additional_node_slots=66,working_trial_started=42,working_trial_committed=2,working_trial_rolled_back=40,
            prepare_ns=500,search_ns=4000,publication_ns=1000)
        j.update({"endpoint_"+k:base["baseline_"+k] for k in prior.collect.ASSIGNMENT_FIELDS});emit("_job",j)
    for i,stream in enumerate(campaign.streams()["moves"]):
        v={k:0 for k in campaign.LAST_FIELDS};v.update(index=i,id=3+i,attempted=1,completed=1,selected=1,committed=1,eligible=4,chosen_ordinal=(1,0,2)[i],chosen_index=(7,5,9)[i],chosen_src=(4,2,5)[i],chosen_dst=(5,5,4)[i],chosen_lca=3,chosen_score=2,
            initial_rng_state=stream["middle"],final_rng_state=stream["final"],rng_draws=1,selection_ns=100,replay_ns=100,topology_validation_ns=50,total_ns=1500,
            scan_attempted=1,scan_baseline_scored=1,scan_complete=1,scan_baseline_score=2,scan_score=2,scan_best_score=2,scan_best_index=(1<<64)-1,scan_src=(1<<64)-1,scan_dst=(1<<64)-1,scan_lca=(1<<64)-1,
            scan_pairs=28,scan_invalid_pairs=8,scan_scored_pairs=20,scan_ties=4,scan_worse=16,scan_query_count=21,scan_initial_nodes=10,scan_initial_edges=9,scan_initial_node_slots=31,scan_initial_edge_slots=93,
            scan_live_nodes=10,scan_live_edges=9,scan_node_slots=51,scan_edge_slots=173,scan_baseline_ns=100,scan_ns=500,scan_query_ns=500,scan_total_ns=1000,
            chosen_old_parent=(30,30,3)[i],chosen_old_destination_parent=(3,3,30)[i],chosen_new_parent=51,chosen_bridge_child=(2,4,30)[i],chosen_removed_count=4,chosen_new_count=4,chosen_suppressed=1)
        emit("_last",v)
    for owner in find("_owner"):emit("_owner",owner)
    for tag,name,oldrow in old[end:]:
        d=dict(oldrow)
        if tag in ("merger","merger_retire"):d.update(nodes=21,edges=36)
        if tag=="merger_publish_prepared":d.update(nodes=21,edges=36,output_nodes=21,output_edges=36,output_mutations=21,output_alleles=21,validated_nodes=21,validated_edges=36,
            plan_hit=0,plan_built=1,plan_invalidated=1,plan_source_nodes=21,plan_source_edges=36,plan_active_edges=36,plan_mutations=21,plan_bytes=1320,plan_prepare_ns=100,plan_total_ns=500,
            plan_key_ns=20,plan_order_ns=20,plan_clade_ns=20,plan_edge_sort_ns=20,plan_mutation_count_ns=20,plan_clade_assignments=36,plan_sort_calls=1,plan_mutation_count_edges=36,plan_mutation_write_edges=36,plan_transfer_roots=21)
        if tag=="object" and name=="joined":d.update(nodes=21,edges=36,mutations=21)
        if tag=="validation_job" and name=="joined":d.update(nodes_checked=21,edges_checked=36)
        if tag=="sample_min_many":d.update(minimum_source_nodes=21,minimum_source_edges=36,minimum_dp_nodes=21,minimum_dp_edges=36,minimum_dp_clades=31,minimum_payload_bytes=168)
        if tag=="sample_min_job":d.update(choice_groups=1,rng_draws=1,source_edges_examined=(10,13,13)[int(d["id"])])
        rows.append(line(tag,name,**d))
    script=campaign.stdin_source("/mock/source.pb");result.update(stdin=script,stdin_sha256=hashlib.sha256(script.encode()).hexdigest(),stdout="\n".join(rows)+"\n");return result


class WalkCampaign(unittest.TestCase):
    def proof(self,p=None,c=None):return campaign.audit_stdout(p or packet(c),c or campaign.CONFIGURATIONS[0],{})

    def test_positive_evolving_walk_not_frozen_collection(self):
        p=packet();a=self.proof(p);c=campaign.CONFIGURATIONS[1];b=self.proof(packet(c),c);self.assertEqual(campaign.comparison(a),campaign.comparison(b))
        row=campaign.measurement_row(campaign.CONFIGURATIONS[0],p,a)
        self.assertEqual(tuple(row[k] for k in ("cumulative_inputs","scan_pairs","scan_queries","accepted_steps","profitable_commits","neutral_commits","final_nodes","final_edges","final_mutations")),(16,252,189,6,0,6,21,36,21))
        self.assertEqual((row["private_allocations"],row["private_copied_bytes"]),(2325,22000));self.assertEqual((len(p["stdout"].splitlines()),len(p["stdin"].splitlines())),(72,21))
        self.assertEqual([len(getattr(campaign,n+"_FIELDS")) for n in ("SUMMARY","PHASE","VIEW","JOB","LAST","OWNER","MEASUREMENT")],[101,96,29,105,79,13,16])

    def test_every_real_field_required_and_no_rank_or_epoch_fiction(self):
        p=packet()
        for suffix,keys in (("",campaign.SUMMARY_FIELDS),("_before",prior.retained.STATUS_FIELDS),("_after",prior.retained.STATUS_FIELDS),("_phase",campaign.PHASE_FIELDS),("_view",campaign.VIEW_FIELDS),("_job",campaign.JOB_FIELDS),("_last",campaign.LAST_FIELDS),("_owner",campaign.OWNER_FIELDS)):
            for key in keys:
                with self.subTest(suffix=suffix,key=key),self.assertRaises(ValueError):self.proof(mutate(p,campaign.TAG+suffix,0,key,remove=True))
        for key in ("ranked_moves","committed_epochs","converged","source","handle"):
            with self.assertRaises(ValueError):self.proof(mutate(p,campaign.TAG+"_job",0,key,1))

    def test_uniform_stream_key_and_last_random_witness_not_scan_best(self):
        streams=campaign.streams();self.assertEqual([v["initial"] for v in streams["moves"]],[1262366148647285805,7416426623646233049,10804284288654754602])
        self.assertEqual([v["raw"] for v in streams["moves"]],[[9849181884234745880,7499864854581255065],[15014867494021303292,2041612901655972524],[14615491858969087604,8395887817546011766]])
        self.assertEqual([v["ordinals"] for v in streams["moves"]],[[0,1],[0,0],[0,2]]);self.assertEqual(streams["survivor_choices"],[1,0,0]);self.assertEqual(streams["survivor_probes"],[10,13,13])
        for suffix,i,key,value in (("_job",0,"initial_rng_state",0),("_job",0,"rng_draws",0),("_last",0,"eligible",2),("_last",0,"chosen_ordinal",0),("_last",0,"chosen_index",1),
            ("_last",0,"chosen_src",2),("_last",0,"scan_selected",1),("_last",0,"scan_best_index",7),("_last",0,"scan_src",4),("_last",0,"rng_draws",2)):
            with self.subTest(key=key),self.assertRaises(ValueError):self.proof(mutate(packet(),campaign.TAG+suffix,i,key,value))

    def test_real_commits_historical_slots_final_only_endpoint_science(self):
        for suffix,i,key,value in (("",0,"cumulative_graphs_added",19),("",0,"cumulative_source_nodes",191),("",0,"cumulative_projection_mutations",52),("",0,"endpoint_added",6),
            ("_job",0,"pairs",60),("_job",0,"accepted_steps",1),("_job",0,"profitable_commits",2),("_job",0,"working_trial_committed",0),("_job",0,"working_trial_rolled_back",42),
            ("_job",0,"working_node_slots",32),("_job",0,"working_planned_additional_node_slots",33),("_job",0,"endpoint_verified",0),("_job",0,"endpoint_mutations",5),("_last",0,"chosen_new_parent",30)):
            with self.subTest(key=key),self.assertRaises(ValueError):self.proof(mutate(packet(),campaign.TAG+suffix,i,key,value))
        for key,value in (("output_nodes",23),("plan_hit",1),("plan_clade_assignments",0),("plan_bytes",1319)):
            with self.assertRaises(ValueError):self.proof(mutate(packet(),"merger_publish_prepared",0,key,value))

    def test_current_limit_pool_roles_sourcefree_cleanup_and_timers(self):
        c=campaign.CONFIGURATIONS[1];p=packet(c)
        for suffix,i,key,value in (("_phase",0,"sampling_workers_used",3),("_phase",0,"search_workers_used",4),("_phase",0,"endpoint_workers_used",4),("_phase",0,"publication_source_current_bytes",0),
            ("_phase",0,"endpoint_reserved_bytes",1696*campaign.MIB),("",0,"temporary_source_current_bytes",1),("_owner",0,"working_current_bytes",1),
            ("_job",0,"walk_total_ns",1),("_last",0,"total_ns",1),("_last",0,"topology_validation_ns",101),("",0,"cumulative_snapshot_ns",1001)):
            with self.subTest(key=key),self.assertRaises(ValueError):self.proof(mutate(p,campaign.TAG+suffix,i,key,value),c)
        for i,limit in ((0,800),(1,1312)):
            for delta in (-1,1):
                with self.assertRaises(ValueError):self.proof(mutate(p,"validated",i,"reserved_bytes",limit*campaign.MIB+delta),c)
        for tag,i,key,value in (("objects",5,"main_owned_bytes",193),("sample_min_job",0,"rng_draws",0),("sample_min_job",1,"source_edges_examined",12),("sample_min_job",0,"handle","0:1")):
            with self.assertRaises(ValueError):self.proof(mutate(p,tag,i,key,value),c)

    def test_literal_input_recipe_and_preserved_old_defaults(self):
        recipe=campaign.fixed_recipe();self.assertEqual((recipe["responses_per_child"],recipe["scan_pairs"],recipe["scan_queries"],recipe["total_ingestions"]),(72,252,189,16));self.assertNotIn("max_moves",recipe)
        self.assertEqual(hashlib.sha256(campaign.fixture_bytes()).hexdigest(),"82155a6af93ea8dc7e59e6321a291cd0b79f6318fc9b9136f2805fefa40e7647")
        self.assertEqual(prior.audit_stdout(prior_packet(),prior.CONFIGURATIONS[0],{})["calls"][1]["summary"]["cumulative_graphs_added"],"13")
        with tempfile.TemporaryDirectory() as tmp,patch.object(prior,"archived",side_effect=lambda p:Path(p).resolve()):
            path=Path(tmp)/"input.pb";path.write_bytes(campaign.fixture_bytes());binding=campaign.input_binding(path);self.assertEqual(binding["world_costs"],[2,2,3,4,5,8]);self.assertEqual(binding["endpoint_ingestions"],3)
            path.write_bytes(path.read_bytes()+b"x")
            with self.assertRaises(ValueError):campaign.input_binding(path)

    def test_original_raw_before_check_stops_first_failure_and_no_overwrite(self):
        for failure in (0,1,2):
            with tempfile.TemporaryDirectory() as tmp:
                root=Path(tmp);binary=root/"larch3";runner=root/"runner";binary.write_bytes(b"mock");runner.write_bytes(b"mock");output=root/"epoch.tsv";calls=[]
                def run(command,runner,script,*limits):
                    c=campaign.CONFIGURATIONS[len(calls)];calls.append(c);p=packet(c);p.update(command=command,stdin=script,stdin_sha256=hashlib.sha256(script.encode()).hexdigest())
                    if len(calls)==failure:p.update(returncode=1,stderr="synthetic failure")
                    return p
                original=campaign.audit_stdout
                def audit(p,c,binding):
                    with gzip.open(str(output)+".runs.jsonl.gz","rt") as f:records=[json.loads(f.readline()) for _ in calls]
                    self.assertEqual(records[-1]["stdout"],p["stdout"]);return original(p,c,binding)
                args=["campaign","--workload",str(binary),"--runner",str(runner),"--output",str(output),"--source",str(root),"--libogi-source",str(root),"--ckit-source",str(root)]
                with patch.object(sys,"argv",args),patch.object(prior,"archived",side_effect=lambda p:Path(p).resolve()),patch.object(prior,"build_identity",return_value={}),patch.object(prior,"source_identity",return_value=dict(commit="frozen",source_sha256={})),patch.object(prior,"run_with_input",side_effect=run),patch.object(campaign,"audit_stdout",side_effect=audit):
                    self.assertEqual(campaign.main(),int(failure>0));self.assertEqual(len(calls),1 if failure==1 else 2)
                    before={p.name:p.read_bytes() for p in root.iterdir() if p.is_file()};self.assertEqual(campaign.main(),1);self.assertEqual(before,{p.name:p.read_bytes() for p in root.iterdir() if p.is_file()})
                manifest=json.loads(Path(str(output)+".manifest.json").read_text());self.assertEqual(manifest["status"],"failed" if failure else "complete")
                self.assertEqual(manifest["raw_identity"],prior.identity(Path(str(output)+".runs.jsonl.gz")));self.assertEqual(output.exists(),not failure)


if __name__=="__main__":unittest.main()
