"""Synthetic C43 transcript/checker regressions, NOT native biology oracles."""
import copy
import gzip
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools"))
import benchmark_larch3_fitch_stream as campaign
BINDING={"nodes":13299,"edges":13298,"leaves":9984,"mutations":17054,"source_alleles":17054,"reference_bytes":29903,"active_sites":7150}
CONFIG=dict(dataset="real10k",storage="chain",workers=4,fitch_genome_access="point")


def work(prefix,nodes,edges,slots,edge_slots):
    leaves,sites=BINDING["leaves"],BINDING["active_sites"]
    values={"nodes":nodes,"edges":edges,"leaves":leaves,"active_sites":sites,"tiles":(sites+15)//16,"dp_passes":1,
        "node_site_cells":nodes*sites,"edge_site_cells":edges*sites,"leaf_lookups":leaves*sites,"leaf_point_lookups":0,
        "leaf_cursor_initializations":leaves,"leaf_cursor_advances":20000+leaves,"leaf_cursor_entries":20000,"workspace_bytes":6000000,
        "node_slots":slots,"edge_slots":edge_slots,"leaf_cursor_record_bytes":600,"leaf_cursor_capacity":leaves,"leaf_cursor_workspace_bytes":600*leaves}
    return {prefix+k:v for k,v in values.items()}


def transcripts(policy="point"):
    jobs=[]; trials=[]; nodes,edges,leaves,sites=(BINDING[k] for k in ("nodes","edges","leaves","active_sites"))
    for i in range(4):
        j={k:0 for k in campaign.JOB_COLUMNS};t={k:0 for k in campaign.TRIAL_COLUMNS}
        initial,ua=17051,32;candidate=initial+(-1,0,1,2)[i];candidate_ua=(31,30,33,34)[i]
        accepted=int(candidate<initial);suppressed=int(i!=0);candidate_nodes=nodes+1-suppressed;retained_nodes=candidate_nodes if accepted else nodes
        state=campaign.keyed(2718,12+i);after,a=campaign.draw(state);after,b=campaign.draw(after)
        t.update(id=12+i,trial=0,state_before=state,state_after=after,attempts=1,invalid_proposals=0,incumbent_score=initial,
            incumbent_ua_score=ua,candidate_score=candidate,candidate_ua_score=candidate_ua,accepted=accepted,src=a%nodes,dst=b%nodes,
            old_parent=2,old_destination_parent=3,new_parent=nodes,bridge_child=4 if suppressed else campaign.MASK,
            removed_count=4 if suppressed else 2,new_count=4 if suppressed else 3,suppressed=suppressed,node_slots=nodes+1,
            edge_slots=edges+(4 if suppressed else 3),candidate_nodes=candidate_nodes,candidate_edges=candidate_nodes-1,
            retained_nodes=retained_nodes,retained_edges=retained_nodes-1,query_score=candidate,query_ua_score=candidate_ua,
            proposal_ns=100,decision_ns=100,query_ns=100,query_allocations=4,query_tracked_copy_bytes=0)
        for n in range(4):
            t["removed_edge"+str(n)]=n if n<t["removed_count"] else 0
            t["new_edge"+str(n)]=edges+n if n<t["new_count"] else 0
        t.update(work("query_",candidate_nodes,candidate_nodes-1,t["node_slots"],t["edge_slots"]))
        final,final_ua=(candidate,candidate_ua) if accepted else (initial,ua)
        j.update(id=12+i,source_slot=1,source_generation=1,slot=i+2,generation=1,initialized=1,status=2,search_status=2,publication_status=2,
            initial_score=initial,initial_ua_score=ua,final_score=final,final_ua_score=final_ua,initial_rng_state=state,final_rng_state=after,
            initial_node_slots=nodes,initial_edge_slots=edges,completed_trials=1,accepted=accepted,ties=int(i==1),worse=int(i>1),query_count=2,
            working_attempted=1,working_applied=1,working_rejected=0,working_local_checks=1,working_live_nodes=retained_nodes,
            working_live_edges=retained_nodes-1,working_node_slots=t["node_slots"],working_edge_slots=t["edge_slots"],
            working_planned_additional_node_slots=1,working_trial_started=1,working_trial_committed=accepted,working_trial_rolled_back=1-accepted,
            compact_nodes=retained_nodes,compact_edges=retained_nodes-1,compact_mutations=final+100,compact_remap_bytes=200,
            compact_payload_copied_bytes=100,compact_count_edges=retained_nodes-1,compact_write_edges=retained_nodes-1,compact_ns=200,
            compact_strings=BINDING["reference_bytes"]+100,compact_samples=leaves,
            publication_source_score=final+100,publication_source_ua_score=35,assigned_dp_passes=2,assigned_leaf_lookups=2*leaves*sites,
            assigned_mutations=final,assigned_alleles=final,assigned_ns=200,validation_ns=200,prepare_ns=100,search_ns=1000,publication_ns=1000,
            working_limit_bytes=128*campaign.MIB,working_current_bytes=0,working_peak_bytes=8000000,working_scratch_peak_bytes=7000000,
            working_allocations=5,working_tracked_copy_bytes=100,output_limit_bytes=128*campaign.MIB,output_current_bytes=1000+i,
            output_peak_bytes=9000000,output_scratch_peak_bytes=7000000,output_allocations=4,output_tracked_copy_bytes=200)
        j.update(work("initial_",nodes,edges,nodes,edges));j["initial_query_node_slots"]=j["initial_node_slots"];j["initial_query_edge_slots"]=j["initial_edge_slots"]
        for prefix,passes in (("assigned_",2),("validation_",1)):
            j.update({prefix+k:v for k,v in dict(nodes=retained_nodes,edges=retained_nodes-1,leaves=leaves,active_sites=sites,
                score=final,ua_score=final_ua,node_site_cells=passes*retained_nodes*sites,edge_site_cells=passes*(retained_nodes-1)*sites,
                tiles=passes*((sites+15)//16)).items()})

        j["output_genome_entries"]=25000
        j["assigned_workspace_bytes"]=400000 if policy=="point" else 4000000
        j["validation_workspace_bytes"]=400000 if policy=="point" else 8000000
        if policy=="stream":
            j["output_peak_bytes"]=11000000;j["output_scratch_peak_bytes"]=9000000
            j["output_allocations"]=7;j["output_tracked_copy_bytes"]=220
        roles=(("assigned_leaf_projection",2*leaves*sites,leaves,2,40000),
            ("validation_leaf_projection",leaves*sites,leaves,1,20000),
            ("validation_candidate_projection",retained_nodes*sites,retained_nodes,1,25000))
        for prefix,cells,records,passes,entries in roles:
            j[prefix+"_cells"]=cells;j[prefix+"_point_lookups"]=cells if policy=="point" else 0
            if policy=="stream":
                for key,value in dict(cursor_initializations=records*passes,cursor_advances=entries+records*passes,cursor_entries=entries,
                        cursor_record_bytes=304,cursor_capacity=records,cursor_workspace_bytes=304*records).items():j[prefix+"_"+key]=value
            for key in campaign.GENOME_FIELDS:j[prefix+"_genome_"+key]=200 if policy=="point" else 10
        for key in campaign.GENOME_FIELDS:
            j["assigned_genome_"+key]=j["assigned_leaf_projection_genome_"+key]
            j["validation_genome_"+key]=j["validation_leaf_projection_genome_"+key]+j["validation_candidate_projection_genome_"+key]
        jobs.append({k:str(j[k]) for k in campaign.JOB_COLUMNS});trials.append({k:str(t[k]) for k in campaign.TRIAL_COLUMNS})
    return jobs,trials


def lifecycle(policy="point"):
    jobs,_=transcripts(policy);private_current=sum(int(j["output_current_bytes"]) for j in jobs)
    rows=[]
    for index,name in enumerate(campaign.PHASES):
        outputs=index in (1,2);inputs=index<2;clear=index==3;main=0 if clear else 20 if index==2 else 150 if outputs else 100
        row=dict(phase=name,objects=0 if clear else 4 if index==2 else 6 if outputs else 2,loads=1,inspections=0,
            main_current=main,main_limit=512*campaign.MIB,main_peak=200 if index else 130,main_allocations=12 if index else 10,main_copies=50,
            private_current=private_current if outputs else 0,private_reserved=512*campaign.MIB if outputs else 0,
            private_peak_sum=sum(int(j["output_peak_bytes"]) for j in jobs) if outputs else 0,private_allocations=sum(int(j["output_allocations"]) for j in jobs) if outputs else 0,private_copies=sum(int(j["output_tracked_copy_bytes"]) for j in jobs) if outputs else 0,
            owned=main+(private_current if outputs else 0),reserved=(1024 if outputs else 512)*campaign.MIB,aggregate=2048*campaign.MIB,has_run=0)
        for i,graph in enumerate(campaign.NAMES):
            present=inputs if i<2 else outputs
            if not present:identity=(campaign.NO_SLOT,0,255,0,0,0,0,0,0,0,0)
            elif i<2:identity=(i,1,i,BINDING["nodes"],BINDING["edges"],BINDING["mutations"],int(i==0),0,0,0,0)
            else:
                job=jobs[i-2]
                identity=(i,1,3,int(job["assigned_nodes"]),int(job["assigned_edges"]),int(job["assigned_mutations"]),0,
                    int(job["output_current_bytes"]),128*campaign.MIB,int(job["output_allocations"]),int(job["output_tracked_copy_bytes"]))
            row.update({graph+"_"+k:v for k,v in zip(campaign.GRAPH_FIELDS,identity)})
        rows.append({k:str(v) for k,v in row.items()})
    return rows


def packet(policy="point"):
    jobs,_=transcripts(policy);values={"schema":"ogi-phylo-larch3-fitch-stream-v1","storage":"chain","fitch_genome_access":policy}
    values.update({k:"pass" for k in campaign.EXACT});values.update({"spr_"+k:"0" for k in campaign.SUMMARY_FIELDS})
    integers=dict(workers=4,load_count=1,source_nodes=BINDING["nodes"],source_edges=BINDING["edges"],source_leaves=BINDING["leaves"],
        source_mutations=BINDING["mutations"],source_alleles=BINDING["source_alleles"],reference_bytes=BINDING["reference_bytes"],
        spr_seed=2718,spr_start=12,spr_trials=1,spr_count=4,spr_published=4,spr_reserved_bytes=1568*campaign.MIB,
        spr_runtime_workers_requested=4,spr_runtime_workers_prepared=4,spr_runtime_queue_bytes=100,spr_runtime_stack_bytes=100,
        spr_runtime_frame_bytes=100,spr_runtime_scope_bytes=100,spr_runtime_control_bytes=70000,spr_runtime_planned_bytes=40000,
        spr_runtime_reserved_bytes=50000,spr_runtime_metadata_bytes=100,spr_runtime_prepare_ns=100,spr_prepare_ns=100,spr_total_ns=15000,
        spr_controller_limit_bytes=32*campaign.MIB,spr_controller_current_bytes=0,spr_controller_peak_bytes=1000000,
        spr_controller_scratch_peak_bytes=900000,spr_controller_allocations=5,spr_controller_tracked_copy_bytes=0,
        completed_trials=4,query_count=8,accepted=1,ties=1,worse=2,exhausted=0,workspace_owned_before_input_drop_bytes=4156,
        workspace_owned_after_input_drop_bytes=4026,workspace_reserved_bytes=1024*campaign.MIB,workspace_peak_upper_bound_bytes=69000200,
        main_budget_peak_bytes=200,cumulative_graph_allocations=28,cumulative_graph_tracked_copy_bytes=850,temporary_working_peak_sum_bytes=32000000,
        temporary_working_allocations=20,temporary_working_tracked_copy_bytes=400,retained_output_graph_planned_bytes=50,retained_output_graph_reserved_bytes=70,
        retained_output_graph_metadata_bytes=20,retained_output_graph_genome_index_bytes=10,retained_output_graph_virtual_bytes=0,
        reference_budget_peak_bytes=200,sample_budget_peak_bytes=200,direct_prepare_budget_peak_bytes=20,
        one_direct_working_budget_peak_bytes=8000000,one_direct_output_budget_peak_bytes=9000000)
    for prefix in ("search","publication"):
        integers.update({"spr_"+prefix+"_"+k:v for k,v in dict(started=1,workers_requested=4,workers_used=4,submitted=4,succeeded=4,failed=0,cancelled=0,
            reserved_bytes=1024*campaign.MIB+100000,ns=5000).items()})
    integers.update(workspace_peak_upper_bound_bytes=200+sum(int(j["working_peak_bytes"])+int(j["output_peak_bytes"]) for j in jobs)+1000000,
        cumulative_graph_allocations=12+sum(int(j["output_allocations"]) for j in jobs),
        cumulative_graph_tracked_copy_bytes=50+sum(int(j["output_tracked_copy_bytes"]) for j in jobs),
        direct_publication_point_lookups=sum((3*int(j["assigned_leaves"])+int(j["assigned_nodes"]))*int(j["assigned_active_sites"]) for j in jobs))
    values.update({k:str(v) for k,v in integers.items()});values.update({k+"_seconds":"0.001" for k in campaign.API_PHASES})
    values.update(resident_api_attribution_seconds="0.004",direct_controls_seconds="0.002",proof_tsv_seconds="0.001",cleanup_seconds="0.001",paired_total_seconds="0.009")
    return {"returncode":0,"timed_out":False,"command":["synthetic-only"],"stdout":"","stderr":"","metrics":values,
        "native_measurements":{"process_wall_seconds":"0.010","peak_rss_kib":"100","user_seconds":"0.008","system_seconds":"0.001"}}


def audit_all(record=None,job_rows=None,trial_rows=None,life_rows=None,policy="point"):
    record=packet(policy) if record is None else record
    j,t=transcripts(policy);job_rows=j if job_rows is None else job_rows;trial_rows=t if trial_rows is None else trial_rows
    life_rows=lifecycle(policy) if life_rows is None else life_rows
    campaign.check_packet(record,CONFIG|{"fitch_genome_access":policy},BINDING)
    for key,value in campaign.audit_lifecycle(life_rows,BINDING).items():campaign.required(record["metrics"],key,value)
    return campaign.audit_jobs(job_rows,trial_rows,life_rows,record["metrics"],BINDING,policy)


class SyntheticSPRBatchCheckerTests(unittest.TestCase):
    def test_frozen_proportional_whole_input_recipe(self):
        recipe=campaign.fixed_recipe()
        self.assertEqual(len(campaign.CONFIGURATIONS),8)
        self.assertEqual({(c["storage"],c["workers"],c["fitch_genome_access"]) for c in campaign.CONFIGURATIONS},{(s,w,p) for s in ("chain","cdra") for w in (1,4) for p in ("point","stream")})
        self.assertEqual((recipe["resident_loads"],recipe["resident_samples"],recipe["batch_jobs"],recipe["trials"],recipe["search_queries"]),(1,1,4,1,8))
        self.assertEqual((recipe["spr_seed"],recipe["start"],recipe["logical_ids"]),(2718,12,[12,13,14,15]))
        self.assertEqual((recipe["job_rows"],recipe["trial_rows"],recipe["lifecycle_rows"],recipe["artifacts_per_child"]),(4,4,4,3))
        self.assertEqual((recipe["max_search_nodes"],recipe["max_search_leaves"],recipe["max_node_site_work"]),(16384,10000,1000000000))
        self.assertEqual((recipe["transient_admission_bytes"],recipe["retained_reservation_bytes"]),(1568*campaign.MIB,1024*campaign.MIB))
        self.assertEqual((recipe["new_pb_exports"],recipe["new_state_exports"],recipe["warmups"],recipe["preparation_children"]),(0,0,0,0))
        self.assertEqual((recipe["timeout_seconds"],recipe["address_space_bytes"]),(300,256 << 30))

    def test_actual_initial_optimum_not_original_or_final_projection_cost(self):
        actual=audit_all();j=actual["jobs"]
        self.assertEqual((j[0]["initial_score"],j[0]["final_score"]),(17051,17050))
        self.assertGreater(j[0]["publication_source_score"],BINDING["mutations"])
        self.assertEqual(j[1]["initial_score"],j[1]["final_score"])
        self.assertEqual(j[1]["final_ua_score"],32) # Candidate tie UA30 must NOT replace incumbent.

    def test_corrupt_keyed_rng_state_draw_count_or_endpoints_rejected(self):
        for kind,key in (("job","initial_rng_state"),("job","final_rng_state"),("trial","state_before"),("trial","state_after"),
                ("trial","attempts"),("trial","invalid_proposals"),("trial","src"),("trial","dst")):
            with self.subTest(kind=kind,key=key):
                j,t=transcripts();row=j[0] if kind=="job" else t[0];row[key]=str(int(row[key])+1)
                with self.assertRaises(ValueError):audit_all(job_rows=j,trial_rows=t)

    def test_strict_acceptance_score_ua_and_slot_resolution(self):
        for kind,index,key in (("job",0,"initial_score"),("job",0,"initial_ua_score"),("job",0,"final_score"),("job",0,"final_ua_score"),
                ("trial",0,"incumbent_score"),("trial",0,"incumbent_ua_score"),("trial",0,"candidate_ua_score"),("trial",0,"query_score"),
                ("trial",0,"accepted"),("trial",1,"accepted"),("job",1,"ties"),("job",2,"worse"),("trial",0,"retained_nodes"),("job",0,"working_trial_committed")):
            with self.subTest(kind=kind,key=key):
                j,t=transcripts();row=j[index] if kind=="job" else t[index];row[key]=str(int(row[key])+1)
                with self.assertRaises(ValueError):audit_all(job_rows=j,trial_rows=t)

    def test_complete_move_and_stable_id_journal(self):
        for key in ("suppressed","bridge_child","new_parent","new_count","removed_count","new_edge0","removed_edge3","node_slots","edge_slots","candidate_nodes"):
            with self.subTest(key=key):
                j,t=transcripts();t[0][key]=str(int(t[0][key])+1)
                with self.assertRaises(ValueError):audit_all(job_rows=j,trial_rows=t)
        for records in ("jobs","trials"):
            j,t=transcripts();changed=j if records=="jobs" else t;changed.reverse()
            with self.assertRaises(ValueError):audit_all(job_rows=j,trial_rows=t)

    def test_actual_direct_and_publication_dp_cursor_work(self):
        for kind,key in (("job","initial_active_sites"),("job","initial_node_site_cells"),("job","initial_query_node_slots"),
                ("trial","query_nodes"),("trial","query_node_site_cells"),("trial","query_leaf_point_lookups"),("trial","query_leaf_cursor_advances"),
                ("trial","query_leaf_cursor_capacity"),("trial","query_leaf_cursor_workspace_bytes"),("job","assigned_dp_passes"),
                ("job","assigned_tiles"),("job","assigned_mutations"),("job","assigned_node_site_cells"),("job","validation_score"),
                ("job","validation_node_site_cells"),("job","compact_mutations"),("job","compact_count_edges"),("job","compact_samples")):
            with self.subTest(kind=kind,key=key):
                j,t=transcripts();row=j[0] if kind=="job" else t[0];row[key]=str(int(row[key])+1)
                with self.assertRaises(ValueError):audit_all(job_rows=j,trial_rows=t)

    def test_point_and_stream_have_equal_science_not_equal_work_or_budget_peaks(self):
        point=audit_all();stream=audit_all(policy="stream");self.assertEqual(point,stream)
        p,_=transcripts();s,_=transcripts("stream")
        pm=campaign.projection_summary([{k:int(v) for k,v in j.items()} for j in p])
        sm=campaign.projection_summary([{k:int(v) for k,v in j.items()} for j in s])
        self.assertEqual(pm["projection_cells"],sm["projection_cells"])
        self.assertEqual(pm["projection_point_lookups"],pm["projection_cells"])
        self.assertEqual(sm["projection_point_lookups"],0)
        self.assertGreater(sm["projection_cursor_initializations"],0)
        self.assertNotEqual(p[0]["output_peak_bytes"],s[0]["output_peak_bytes"])
        self.assertNotEqual(p[0]["output_tracked_copy_bytes"],s[0]["output_tracked_copy_bytes"])
        self.assertNotEqual(p[0]["assigned_genome_branch_visits"],s[0]["assigned_genome_branch_visits"])
        self.assertEqual((campaign.fixed_recipe()["typed_dispatches"],campaign.fixed_recipe()["large_replays"]),(0,0))

    def test_actual_nested_projection_roles_cells_point_reads_cursor_eof_payload(self):
        for policy in ("point","stream"):
            for role in campaign.PROJECTION_ROLES:
                for key in campaign.PROJECTION_COUNTERS:
                    with self.subTest(policy=policy,role=role,key=key):
                        j,t=transcripts(policy);name=role+"_"+key;j[0][name]=str(int(j[0][name])+1)
                        with self.assertRaises(ValueError):audit_all(job_rows=j,trial_rows=t,policy=policy)
        for key in ("output_genome_entries","assigned_workspace_bytes","validation_workspace_bytes","assigned_genome_branch_visits","validation_genome_leaf_visits"):
            j,t=transcripts("stream");j[0][key]="0"
            with self.subTest(key=key),self.assertRaises(ValueError):audit_all(job_rows=j,trial_rows=t,policy="stream")
        record=packet();record["metrics"]["direct_publication_point_lookups"]="0"
        with self.assertRaises(ValueError):audit_all(record)

    def test_actual_owners_input_drop_clear_and_resource_scalar_corroboration(self):
        for index,key in ((0,"source_kind"),(0,"tree_private_current"),(1,"out_0_kind"),(1,"out_0_private_current"),
                (1,"main_allocations"),(1,"main_copies"),(1,"reserved"),(2,"source_slot"),(2,"tree_generation"),
                (2,"out_0_private_allocations"),(2,"private_peak_sum"),(2,"main_peak"),(3,"owned"),(3,"main_current"),(3,"main_peak")):
            with self.subTest(index=index,key=key):
                life=lifecycle();life[index][key]=str(int(life[index][key])+1)
                with self.assertRaises(ValueError):audit_all(life_rows=life)
        for key in ("workspace_owned_before_input_drop_bytes","workspace_owned_after_input_drop_bytes","workspace_reserved_bytes",
                "workspace_peak_upper_bound_bytes","main_budget_peak_bytes","cumulative_graph_allocations","cumulative_graph_tracked_copy_bytes",
                "temporary_working_peak_sum_bytes","temporary_working_allocations","temporary_working_tracked_copy_bytes",
                "accepted","ties","worse","query_count"):
            with self.subTest(key=key):
                record=packet();record["metrics"][key]=str(int(record["metrics"][key])+1)
                with self.assertRaises(ValueError):audit_all(record)
        for key in ("working_current_bytes","working_limit_bytes","output_current_bytes","output_peak_bytes","output_allocations","output_tracked_copy_bytes"):
            j,t=transcripts();j[0][key]=str(int(j[0][key])+1)
            with self.subTest(key=key),self.assertRaises(ValueError):audit_all(job_rows=j,trial_rows=t)

    def test_runtime_geometry_not_owner_census_or_overlap(self):
        for key in ("spr_runtime_owned_live_bytes","spr_runtime_owned_peak_upper_bound_bytes","spr_runtime_allocations","spr_runtime_index_bytes"):
            record=packet();record["metrics"][key]="1"
            with self.subTest(key=key),self.assertRaises(ValueError):audit_all(record)
        for key in ("spr_runtime_workers_prepared","spr_search_workers_used","spr_publication_workers_used","spr_search_succeeded",
                "spr_publication_submitted","spr_count","spr_trials","spr_controller_current_bytes","spr_reserved_bytes"):
            record=packet();record["metrics"][key]=str(int(record["metrics"][key])+1)
            with self.subTest(key=key),self.assertRaises(ValueError):audit_all(record)

    def test_schema_numeric_failures_and_all_original_exact_flags(self):
        for key in campaign.EXACT+("schema","storage"):
            record=packet();record["metrics"][key]="bad"
            with self.subTest(key=key),self.assertRaises(ValueError):audit_all(record)
        for bad in ("-1","1.0","1 ","NaN","",str(1<<64),"１２"):
            j,t=transcripts();t[0]["query_score"]=bad
            with self.subTest(bad=bad),self.assertRaises(ValueError):audit_all(job_rows=j,trial_rows=t)
        for key in ("returncode","timed_out"):
            record=packet();record[key]=1
            with self.subTest(key=key),self.assertRaises(RuntimeError):audit_all(record)
        j,t=transcripts();j[0]["invented"]="0"
        with self.assertRaises(ValueError):audit_all(job_rows=j,trial_rows=t)

    def test_finite_disjoint_api_attribution_no_frontend_or_fake_replay(self):
        self.assertEqual(campaign.API_PHASES,("resident_api_load","resident_api_sample","resident_api_spr","resident_api_drop_inputs"))
        for key in campaign.API_PHASES+("resident_api_attribution","direct_controls","proof_tsv","cleanup","paired_total"):
            for bad in ("nan","inf","-1"):
                record=packet();record["metrics"][key+"_seconds"]=bad
                with self.subTest(key=key,bad=bad),self.assertRaises(ValueError):audit_all(record)
        for key,value in (("resident_api_drop_inputs_seconds","0.002"),("proof_tsv_seconds","0.010"),("paired_total_seconds","0.020")):
            record=packet();record["metrics"][key]=value
            with self.assertRaises(ValueError):audit_all(record)
        j,t=transcripts();t[0]["query_ns"]="1001"
        with self.assertRaises(ValueError):audit_all(job_rows=j,trial_rows=t)

    def test_direct_input_binding_external_only_no_historical_walk(self):
        with tempfile.TemporaryDirectory() as temporary:
            source=Path(temporary)/"real-10k.native.pb";source.write_bytes(b"synthetic");actual=campaign.identity(source)
            with patch.object(campaign,"INPUT",source),patch.object(campaign,"INPUT_BYTES",actual["bytes"]),patch.object(campaign,"INPUT_SHA256",actual["sha256"]):
                bound=campaign.input_binding(source)
                self.assertEqual(bound["source"],actual);self.assertEqual((bound["active_sites"],bound["unary_internals"]),(7150,0))
                source.write_bytes(b"changed")
                with self.assertRaises(ValueError):campaign.input_binding(source)
        for path in (campaign.ARCHIVE,campaign.ARCHIVE.parent,campaign.INPUT.parent):
            with self.assertRaises(ValueError):campaign.archived(path)

    def test_first_original_failed_child_preserved_without_retry(self):
        with tempfile.TemporaryDirectory() as temporary:
            root=Path(temporary);output=root/"epoch.tsv";directory=root/"evidence";workload,runner,source=root/"workload",root/"runner",root/"source.pb"
            for path in (workload,runner,source):path.write_bytes(b"synthetic fixture")
            record=packet();record["returncode"]=7;record["stderr"]="preserved synthetic failure"
            argv=["checker","--workload",str(workload),"--runner",str(runner),"--input",str(source),"--output",str(output),"--evidence-directory",str(directory)]
            with patch.object(sys,"argv",argv),patch.object(campaign,"archived",side_effect=lambda p:Path(p).resolve()),\
                    patch.object(campaign,"build_identity",return_value={}),patch.object(campaign,"source_identity",return_value={"commit":"synthetic","source_sha256":{}}),\
                    patch.object(campaign,"input_binding",return_value=BINDING|{"source":campaign.identity(source)}),patch.object(campaign,"run_command",return_value=record) as run:
                self.assertEqual(campaign.main(),1);self.assertEqual(run.call_count,1)
            with gzip.open(str(output)+".runs.jsonl.gz","rt") as stream:raw=[json.loads(line) for line in stream]
            self.assertEqual((len(raw),raw[0]["returncode"],raw[0]["stderr"]),(1,7,"preserved synthetic failure"))
            manifest=json.loads(Path(str(output)+".manifest.json").read_text())
            self.assertEqual((manifest["status"],manifest["raw_records"]),("failed",1))
            self.assertTrue(Path(str(output)+".failure.json").exists());self.assertFalse(output.exists())


if __name__=="__main__":unittest.main()
