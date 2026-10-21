"""Host-only synthetic compact anchored-feedback controls; tiny native models own boundary science."""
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
import benchmark_larch3_merger_fragment as campaign
from test_larch3_merger_campaign import packet as reference_fixture, line, BINDING as BASE_BINDING
from test_larch3_merge_fragment_campaign import packet as extraction_fixture
BINDING=BASE_BINDING|dict(source_active_sites=7150)
LOCAL=dict(nodes=697,edges=696,leaves=516,active_sites=100)


def packet(config=None,accepted=0):
    config=config or dict(storage="chain",workers=1,arm="retained");retained=config["arm"]=="retained"
    result=reference_fixture(dict(storage="chain",workers=1,arm="retained"));old=[campaign.parse_response(l) for l in result["stdout"].splitlines()]
    def first(tag):return copy.deepcopy(next(r for t,_,r in old if t==tag))
    extract_rows=[campaign.parse_response(l) for l in extraction_fixture()["stdout"].splitlines()]
    def extracted(tag):return copy.deepcopy(next(r for t,_,r in extract_rows if t==tag))
    output=[];live=["source","parent_0","frag_0"];active=False;cached=False;main=1000020;native_n=13299;native_e=13298;last={};dirty=False;matched=0;intents=0
    n,e,l,s=697,696,516,100;feedback_n=n+accepted;joined_n=13300+accepted;joined_e=joined_n+1;joined_m=17100
    def charged(prefix,current,peak,alloc=10):return {prefix+"_"+k:v for k,v in dict(limit_bytes=(256 if prefix in ("merger","released") else 128)*campaign.MIB,current_bytes=current,peak_bytes=peak,scratch_peak_bytes=peak//2,allocations=alloc,tracked_copy_bytes=1000).items()}
    def graph(owner,kind,nodes,edges,mutations,current):return dict(handle=owner,kind=kind,nodes=nodes,edges=edges,mutations=mutations,load=0,budget="private",private_owned_bytes=current,private_reserved_bytes=128*campaign.MIB)
    defs=dict(source=dict(handle="0:1",kind="loaded_dag",nodes=13299,edges=13298,mutations=17054,load=1,budget="main"),parent_0=graph("1:1","sampled_tree",13299,13298,17054,10000),frag_0=graph("2:1","anchored_fragment",697,696,1057,20000),feedback_0=graph("1:2","anchored_fragment",feedback_n,feedback_n-1,80-accepted,30000))
    def total():return main+sum(int(defs[name].get("private_owned_bytes",0)) for name in live)+(1200000 if cached else 400000)*active
    def reserved():return (512+128*sum(name!="source" for name in live)+256*active)*campaign.MIB
    def emit(tag,name=None,**fields):output.append(line(tag,name,**fields))
    def status():
        nonlocal last
        last=dict(generation=1,phase="staged" if dirty else "ready",intent_count=intents,matched_intents=matched,reconciled_prefix_nodes=0 if dirty else native_n,dirty=int(dirty),nodes=native_n,edges=native_e,
            **charged("merger",1200000 if cached else 400000,1400000 if cached else 600000,20 if cached else 15),workspace_owned_bytes=total(),workspace_reserved_bytes=reserved(),workspace_owned_peak_upper_bound_bytes=5000000,problem=0,problem_offset=0)
        return copy.deepcopy(last)
    def objects():
        live.sort(key=lambda name:campaign.handle(defs[name]["handle"])[0]);private=sum(int(defs[name].get("private_owned_bytes",0)) for name in live)
        emit("objects",graphs=len(live),has_run=0,main_owned_bytes=main,main_reserved_bytes=512*campaign.MIB,private_owned_bytes=private,private_reserved_bytes=128*campaign.MIB*sum(name!="source" for name in live),run_owned_bytes=0,run_reserved_bytes=0,owned_bytes=total(),reserved_bytes=reserved(),aggregate_limit_bytes=2048*campaign.MIB,loads=1,inspections=0)
        for name in live:emit("object",name,**defs[name])
        if active:emit("merger","grow",**status())
    def drop(name):
        nonlocal main
        live.remove(name)
        if name=="source":main=20
        emit("dropped",name,handle=defs[name]["handle"],retained_graphs=len(live),loads=1,workspace_owned_bytes=total(),reserved_bytes=reserved())
    def validate(name):
        summary=first("validated");job=first("validation_job");g=defs[name];slot,generation=campaign.handle(g["handle"])
        summary.update(reserved_bytes=704*campaign.MIB,native_aggregate_reserved_bytes=int(g["private_owned_bytes"])+32*campaign.MIB+int(summary["control_bytes"]))
        job.update(source_slot=slot,source_generation=generation,nodes_checked=g["nodes"],edges_checked=g["edges"],tree_fast_path=int(name!="joined"))
        emit("validated",**summary);emit("validation_job",name,**job)
    emit("loaded","source",handle="0:1",loads=1)
    parent_batch=first("sample_batch");parent_batch.update(source="0:1",reserved_bytes=672*campaign.MIB)
    parent=first("sample_job");parent.update(handle="1:1")
    emit("sample_batch","parent",**parent_batch);emit("sample_job","parent_0",**parent)
    emit("extract_many","frag",**extracted("extract_many"));emit("extract_job","frag_0",**extracted("extract_job"));objects();drop("parent_0");objects()
    summary={key:0 for key in campaign.native.SUMMARY_FIELDS};summary.update(seed=2718,start=12,trials=1,count=1,published=1,reserved_bytes=928*campaign.MIB,runtime_workers_requested=1,runtime_workers_prepared=1,runtime_prepare_ns=100,prepare_ns=1000,search_ns=2000,publication_ns=3000,total_ns=10000)
    for key in ("queue_bytes","stack_bytes","frame_bytes","scope_bytes","control_bytes","planned_bytes","reserved_bytes","metadata_bytes"):summary["runtime_"+key]=1000
    for phase in ("search","publication"):
        for key,value in dict(started=1,workers_requested=1,workers_used=1,submitted=1,succeeded=1,failed=0,cancelled=0,reserved_bytes=20000+256*campaign.MIB+1000000).items():summary[phase+"_"+key]=value
    summary.update(controller_limit_bytes=32*campaign.MIB,controller_current_bytes=0,controller_peak_bytes=1000000,controller_scratch_peak_bytes=1000000,controller_allocations=5,controller_tracked_copy_bytes=0)
    job={key:0 for key in campaign.native.JOB_FIELDS};trial={key:0 for key in campaign.native.TRIAL_FIELDS}
    # Independent local RNG arithmetic, not the checker's keyed/draw calls.
    mask=(1<<64)-1;state=(2718+0x9e3779b97f4a7c15*13)&mask;state=((state^(state>>30))*0xbf58476d1ce4e5b9)&mask;state=((state^(state>>27))*0x94d049bb133111eb)&mask;state^=state>>31;initial_state=state
    values=[]
    for _ in range(2):state^=state>>12;state^=(state<<25)&mask;state^=state>>27;values.append((state*2685821657736338717)&mask)
    job.update(initialized=1,status=2,search_status=2,publication_status=2,initial_score=80,initial_ua_score=7,final_score=80-accepted,final_ua_score=7,initial_rng_state=initial_state,final_rng_state=state,initial_node_slots=n,initial_edge_slots=e,completed_trials=1,accepted=accepted,ties=0,worse=1-accepted,query_count=2,working_attempted=1,working_applied=1,working_rejected=0,working_local_checks=1,working_live_nodes=feedback_n,working_live_edges=feedback_n-1,working_node_slots=n+1,working_edge_slots=e+3,working_planned_additional_node_slots=1,working_trial_started=1,working_trial_committed=accepted,working_trial_rolled_back=1-accepted,compact_nodes=feedback_n,compact_edges=feedback_n-1,compact_mutations=100,compact_count_edges=feedback_n-1,compact_write_edges=feedback_n-1,compact_samples=l,publication_source_score=100,publication_source_ua_score=10,assigned_mutations=80-accepted,assigned_alleles=80-accepted,assigned_dp_passes=1,assigned_leaf_lookups=l*s,prepare_ns=500,search_ns=1000,publication_ns=2000,compact_ns=100,assigned_ns=100,validation_ns=100)
    trial.update(state_before=initial_state,state_after=state,attempts=1,invalid_proposals=0,incumbent_score=80,incumbent_ua_score=7,candidate_score=79 if accepted else 81,candidate_ua_score=7,accepted=accepted,src=values[0]%n,dst=values[1]%n,old_parent=10,old_destination_parent=11,new_parent=n,bridge_child=mask,removed_count=2,new_count=3,suppressed=0,removed_edge0=1,removed_edge1=2,new_edge0=e,new_edge1=e+1,new_edge2=e+2,node_slots=n+1,edge_slots=e+3,candidate_nodes=n+1,candidate_edges=n,retained_nodes=feedback_n,retained_edges=feedback_n-1,query_score=79 if accepted else 81,query_ua_score=7,proposal_ns=10,query_ns=100,decision_ns=10)
    def direct(row,prefix,nn,ee,ns,es):
        row.update({prefix+key:value for key,value in dict(nodes=nn,edges=ee,leaves=l,active_sites=s,tiles=(s+15)//16,dp_passes=1,node_site_cells=nn*s,edge_site_cells=ee*s,leaf_lookups=l*s,leaf_point_lookups=0,leaf_cursor_initializations=l,node_slots=ns,edge_slots=es,leaf_cursor_advances=l,leaf_cursor_entries=0,leaf_cursor_capacity=l,leaf_cursor_record_bytes=16,leaf_cursor_workspace_bytes=l*16,workspace_bytes=l*16+1000).items()})
    direct(job,"initial_",n,e,n,e);job.update(initial_query_node_slots=n,initial_query_edge_slots=e)
    direct(trial,"query_",n+1,n,n+1,e+3)
    for prefix in ("assigned_","validation_"):job.update({prefix+key:value for key,value in dict(nodes=feedback_n,edges=feedback_n-1,leaves=l,active_sites=s,score=80-accepted,ua_score=7,node_site_cells=feedback_n*s,edge_site_cells=(feedback_n-1)*s,tiles=(s+15)//16).items()})
    job.update(charged("working",0,2000000));job.update(charged("output",30000,4000000))
    emit("spr","feedback",**summary);emit("spr_job","feedback_0",id=12,source="2:1",handle="1:2",**job);emit("spr_trial","feedback_0",id=12,trial=0,**trial)
    live.append("feedback_0");objects();drop("frag_0");validate("feedback_0");objects()
    if retained:
        active=True;begin=status();begin.update(source="0:1",initialized=1,base_attempted=1,base_added=1,cancelled=0,initialize_ns=10,add_ns=100,total_ns=200)
        emit("merger_begin","grow",**begin);objects();native_n=joined_n;native_e=joined_e-1;dirty=True;intents=1
        added=status();added.update(source="1:2",cancelled=0,total_ns=200,source_nodes=feedback_n,source_edges=feedback_n-1,stage_attempted=1,stage_local_staged=1,stage_retained=1,stage_intent_index=0,stage_intent_count=1,stage_problem=0,stage_problem_offset=0,stage_total_ns=100)
        added.update({"stage_"+key:0 for key in campaign.previous.WORK_FIELDS})
        added.update(stage_setup_ns=10,stage_validation_ns=10,stage_local_ns=10,stage_statistics_ns=10,stage_local_nodes=feedback_n-1,stage_internal_edges=feedback_n-2,stage_statistics_leaf_sets=1,stage_projection_edges=feedback_n-1,stage_projection_mutations=80-accepted,stage_projection_alleles=80-accepted,stage_projection_shared_updates=80-accepted)
        emit("merger_stage_fragment","grow",**added);objects();drop("source");drop("feedback_0");objects();cached=True;dirty=False;matched=1;native_e=joined_e
    final={key:0 for key in (campaign.previous.PREPARED_FIELDS if retained else campaign.LEGACY_FIELDS)}
    final.update(output_nodes=joined_n,output_edges=joined_e,output_mutations=joined_m,output_alleles=joined_m,published=1,snapshot_attempted=1,snapshot_complete=1,validated=1,validated_nodes=joined_n,validated_edges=joined_e,snapshot_ns=200,validation_ns=100,total_ns=1000)
    final.update(charged("output",30000,4000000));destination="0:2" if retained else "2:2"
    defs["joined"]=graph(destination,"merged_result",joined_n,joined_e,joined_m,30000);live.append("joined")
    if retained:
        final.update(status());final.update(builder="grow",result=destination,reconcile_attempted=1,ready=1,first_waiting=mask,reconcile_intent_count=1,reconcile_prefix_nodes=joined_n,preflight_root_visits=1,preflight_node_scans=joined_n-1,preflight_partition_probes=20000,preflight_matches=1,processed_intents=1,preflight_ns=10,reconcile_total_ns=40,reconcile_context_ns=10,reconcile_context_attachments=1,reconcile_context_node_scans=joined_n-1,reconcile_context_partition_probes=20000,
            plan_attempted=1,plan_built=1,plan_valid=1,plan_source_nodes=native_n,plan_source_edges=native_e,plan_active_edges=joined_e,plan_mutations=joined_m,plan_bytes=8*native_n+32*native_e,plan_prepare_ns=50,plan_total_ns=100,plan_key_ns=5,plan_order_ns=10,plan_clade_ns=5,plan_edge_sort_ns=5,plan_mutation_count_ns=5,plan_emit_ns=10,plan_mutation_write_ns=10,plan_transfer_ns=10,plan_transfer_plan_ns=2,plan_seed_check_ns=2,plan_finalize_ns=10,plan_clade_assignments=joined_e,plan_sort_calls=1,plan_mutation_count_edges=joined_e,plan_mutation_write_edges=joined_e,plan_transfer_calls=1,plan_transfer_roots=joined_n)
        emit("merger_publish_prepared","joined",**final);objects();retire=status();retire.update({"released_"+key:(0 if key=="current_bytes" else retire["merger_"+key]) for key in campaign.previous.BUDGET_FIELDS});retire["total_ns"]=10
        emit("merger_retire","grow",**retire);active=False;cached=False
    else:
        final.update(handle=destination,count=2,added=2,reserved_bytes=1024*campaign.MIB,workers_requested=1,workers_used=1,graphs_added=1,source_nodes=13299,source_edges=13298,add_calls=1,add_successes=1,projection_edges=13298,projection_mutations=17054,projection_alleles=17054,projection_shared_updates=17054,alternative_scanned_edges=13298,snapshot_clade_assignments=joined_e,initialize_ns=10,add_attempt_ns=80,fragment_calls=1,fragment_successes=1,fragment_attempt_ns=80,fragment_setup_ns=10,fragment_validation_ns=10,fragment_local_ns=10,fragment_context_ns=10,fragment_statistics_ns=10,fragment_local_nodes=feedback_n-1,fragment_internal_edges=feedback_n-2,fragment_context_attachments=1,fragment_context_node_scans=13298,fragment_context_partition_probes=20000,fragment_statistics_leaf_sets=1,fragment_projection_edges=feedback_n-1,fragment_projection_mutations=80-accepted,fragment_projection_alleles=80-accepted,fragment_projection_shared_updates=80-accepted,snapshot_calls=1)
        final.update(charged("merger",0,600000));emit("merge_fragment","joined",**final)
        for index,source in enumerate(("0:1","1:2")):emit("merge_fragment_input","joined",index=index,source=source,attempted=1,added=1,problem=0,problem_offset=0,add_ns=100)
        objects();drop("source");drop("feedback_0")
    validate("joined");objects();probe_batch=first("sample_batch");probe_batch.update(source=destination,reserved_bytes=800*campaign.MIB)
    probe=first("sample_job");probe.update(handle="1:3" if retained else "0:2",choice_groups=1,rng_draws=1,source_edges_examined=joined_e)
    emit("sample_batch","probe",**probe_batch);emit("sample_job","probe_0",**probe);defs["probe_0"]=graph(probe["handle"],"sampled_tree",13299,13298,17054,10000);live.append("probe_0");objects();drop("joined");validate("probe_0");objects();drop("probe_0");objects()
    source=campaign.stdin_source("canonical.pb",config["arm"]);result.update(command=campaign.cli_command(Path("larch3"),config),stdin=source,stdin_sha256=hashlib.sha256(source.encode()).hexdigest(),stdout="\n".join(output)+"\n")
    return result


def corrupt(config,tag,key,value,name=None):
    result=packet(config);lines=result["stdout"].splitlines()
    for index,text in enumerate(lines):
        kind,who,fields=campaign.parse_response(text)
        if kind==tag and (name is None or who==name):
            if value is None:del fields[key]
            else:fields[key]=value
            lines[index]=line(kind,who,**fields);break
    else:raise AssertionError("synthetic target absent")
    result["stdout"]="\n".join(lines)+"\n";return result


class FragmentMergerCheckerTests(unittest.TestCase):
    def test_fixed_proper_clade_early_parent_drop_exact_recipe_and_caps(self):
        recipe=campaign.fixed_recipe();self.assertEqual((len(campaign.STAGE_FIELDS),len(campaign.LEGACY_FIELDS),len(campaign.previous.PREPARED_FIELDS)),(49,76,105))
        self.assertEqual(recipe["workspace_effects"],dict(fresh=25,retained=31));self.assertEqual(recipe["stdout_lines"],dict(fresh=51,retained=61))
        self.assertEqual(len(campaign.MEASUREMENT_FIELDS),48);self.assertEqual((recipe["runtime_root"],recipe["maximum_clade_nodes"],recipe["maximum_clade_leaves"]),(12,4096,2048))
        for config in campaign.CONFIGURATIONS:
            source=campaign.stdin_source("canonical.pb",config["arm"]);command=campaign.cli_command(Path("larch3"),config)
            self.assertEqual(len(source.splitlines()),recipe["workspace_effects"][config["arm"]])
            self.assertLess(source.index("extract_many(frag,parent_0,12)"),source.index("drop(parent_0)"));self.assertLess(source.index("drop(parent_0)"),source.index("spr(feedback,2718,12,1,frag_0)"))
            self.assertNotIn("13252",source);self.assertNotIn("save(",source)
            for key,value in (("max-search-nodes","4096"),("max-search-leaves","2048"),("working-bytes",str(128*campaign.MIB)),("max-node-site-work","1000000000"),("max-fitch-journal-entries","1000000")):
                self.assertEqual(command[command.index("--"+key)+1],value)
        source=campaign.stdin_source("canonical.pb","retained");self.assertLess(source.index("drop(feedback_0)"),source.index("merger_publish_prepared"))

    def test_binding_uses_current_runtime_clade_not_old_raw_edge_or_global_site_count(self):
        common=BASE_BINDING|dict(active_sites=7150)
        with patch.object(campaign.whole,"input_binding",return_value=common) as verify:
            actual=campaign.input_binding(Path("canonical.pb"))
        verify.assert_called_once_with(Path("canonical.pb"))
        self.assertEqual(actual,{key:value for key,value in common.items() if key!="active_sites"}|dict(source_active_sites=7150,selected_runtime_root=12,
            clade=dict(nodes=697,edges=696,leaves=516,boundary_entries=31),clade_bounds=dict(min_leaves=4,max_leaves=2048,max_nodes=4096)))
        self.assertTrue(set(actual).isdisjoint(("source_edge","selected_requests","raw_mapping","active_sites")))

    def test_valid_rejected_AND_accepted_nonzero_fixed_UA_dynamic_union(self):
        for accepted in (0,1):
            common=None
            for config in campaign.CONFIGURATIONS:
                raw=packet(config,accepted);proof=campaign.audit_stdout(raw,config,BINDING);science=campaign.comparison(proof)
                if common is None:common=science
                self.assertEqual(science,common);row=campaign.measurement_row(config,raw,proof);self.assertEqual(set(campaign.MEASUREMENT_FIELDS)-set(row),set())
                self.assertEqual(int(row["spr_accepted"]),accepted);self.assertEqual(int(row["feedback_nodes"]),697+accepted)
                self.assertEqual(proof["feedback"]["final_ua_score"],"7");self.assertEqual(proof["local_binding"],LOCAL)
                self.assertEqual(row["extracted_fragment_current_bytes"],"20000")
                self.assertEqual([int(r["graphs"]) for r in proof["inventories"]],campaign.fixed_recipe()["inventory_graph_counts"][config["arm"]])
                owner=proof["retire"] or proof["final"];prefix="released" if config["arm"]=="retained" else "merger"
                self.assertEqual(row["merge_allocations"],int(owner[prefix+"_allocations"])+int(proof["final"]["output_allocations"]))
                self.assertEqual(row["plan_hits"],"0" if config["arm"]=="retained" else "")
                self.assertEqual(int(row["context_node_scans"]),13300+accepted-1 if config["arm"]=="retained" else 13298)

    def test_native_SPR_admission_uses_ACTUAL_extracted_fragment_current_NOT_parent_or_workspace(self):
        raw=packet(dict(storage="chain",workers=1,arm="fresh"));rows=[campaign.parse_response(l) for l in raw["stdout"].splitlines()]
        def first(tag):return copy.deepcopy(next(row for kind,_,row in rows if kind==tag))
        summary,job,trial=first("spr"),first("spr_job"),first("spr_trial");fragment_current=20000;controller_current=359829
        actual=fragment_current+256*campaign.MIB+controller_current
        summary.update(controller_peak_bytes=str(controller_current),controller_scratch_peak_bytes=str(controller_current),search_reserved_bytes=str(actual),publication_reserved_bytes=str(actual))
        campaign.audit_spr(summary,job,trial,LOCAL,fragment_current)
        for phase in ("search","publication"):
            for wrong in (10000+256*campaign.MIB+controller_current,256*campaign.MIB+controller_current,fragment_current+256*campaign.MIB,
                    128*campaign.MIB+256*campaign.MIB+controller_current,928*campaign.MIB,actual+1):
                with self.subTest(phase=phase,wrong=wrong),self.assertRaises(ValueError):campaign.audit_spr(summary|{phase+"_reserved_bytes":str(wrong)},job,trial,LOCAL,fragment_current)
        with self.assertRaises(ValueError):campaign.audit_spr(summary,job,trial,LOCAL,fragment_current+1)
        with self.assertRaises(ValueError):campaign.audit_spr(summary|dict(reserved_bytes=str(927*campaign.MIB)),job,trial,LOCAL,fragment_current)

    def test_stage49_is_small_TREE_local_work_not_selected_DONOR_or_attachment(self):
        config=dict(storage="chain",workers=1,arm="retained")
        for key,value in (("source","2:1"),("source_nodes","696"),("source_edges","695"),("stage_attempted","0"),("stage_local_staged","0"),("stage_retained","0"),
                ("stage_intent_index","1"),("stage_intent_count","0"),("stage_projection_edges","695"),("stage_internal_edges","696"),("stage_local_nodes","697"),
                ("stage_context_attachments","1"),("stage_context_node_scans","13298"),("phase","ready"),("dirty","0"),("stage_total_ns","201"),("workspace_reserved_bytes",str(1024*campaign.MIB))):
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"merger_stage_fragment",key,value),config,BINDING)
        for key in campaign.STAGE_FIELDS:
            with self.subTest(missing=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"merger_stage_fragment",key,None),config,BINDING)
        with self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"merger_stage_fragment","subdag_source_validated","1"),config,BINDING)

    def test_compact_SPR_physical_journal_RNG_fixed_UA_and_extraction_are_checked(self):
        config=dict(storage="chain",workers=1,arm="fresh")
        for tag,key,value,name in (("extract_job","source_node","13252",None),("extract_job","boundary_entries","0",None),("extract_job","extraction_leaves","2049",None),
                ("spr_trial","state_after","0",None),("spr_trial","new_parent","696",None),("spr_trial","accepted","1",None),("spr_trial","candidate_edges","1",None),
                ("spr_job","assigned_score","1",None),("spr_job","assigned_ua_score","0",None),("spr_job","assigned_mutations","1",None),("spr_job","working_inventory_growths","1",None),
                ("spr_job","initial_node_site_cells","1",None),("spr_job","handle","3:1",None),("object","kind","fitch_tree","feedback_0")):
            with self.subTest(tag=tag,key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,tag,key,value,name),config,BINDING)

    def test_sourcefree_ABA_readiness_separate_scan_scopes_and_first_plan_build(self):
        config=dict(storage="chain",workers=1,arm="retained")
        for tag,key,value,name in (("merger_publish_prepared","result","2:2",None),("merger_publish_prepared","plan_hit","1",None),("merger_publish_prepared","plan_source_edges","13298",None),
                ("merger_publish_prepared","processed_intents","0",None),("merger_publish_prepared","preflight_node_scans","13298",None),("merger_publish_prepared","reconcile_context_node_scans","13298",None),
                ("merger_publish_prepared","waiting","1",None),("merger_publish_prepared","plan_total_ns","49",None),("merger_retire","released_current_bytes","1",None),
                ("objects","run_reserved_bytes",str(256*campaign.MIB),None),("sample_batch","source","0:1","probe"),("sample_job","handle","1:2","probe_0"),("dropped","handle","1:1","feedback_0")):
            with self.subTest(tag=tag,key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,tag,key,value,name),config,BINDING)
        fresh=dict(config,arm="fresh")
        for key,value in (("fragment_context_node_scans","13299"),("fragment_context_attachments","0"),("fragment_projection_edges","695"),("fragment_local_nodes","697"),("graphs_added","2"),("reserved_bytes",str(1152*campaign.MIB))):
            with self.subTest(legacy=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(fresh,"merge_fragment",key,value),fresh,BINDING)
        baseline=campaign.comparison(campaign.audit_stdout(packet(config),config,BINDING))
        for key in campaign.VALIDATION_FIELDS:
            with self.subTest(validator=key):
                try:changed=campaign.audit_stdout(corrupt(config,"validation_job",key,"9999999","joined"),config,BINDING)
                except ValueError:continue
                self.assertNotEqual(campaign.comparison(changed),baseline)

    def run_main(self,root,failure=None):
        output=root/"epoch.tsv";workload=root/"larch3";runner=root/"measure";source=root/"source.pb"
        for path in (workload,runner,source):path.write_bytes(b"synthetic")
        def invoked(command,runner,stdin,timeout,address_space):
            config=dict(storage="chain",workers=1,arm="retained" if "merger_stage_fragment(" in stdin else "fresh");result=packet(config);result.update(command=command,stdin=stdin,stdin_sha256=hashlib.sha256(stdin.encode()).hexdigest())
            if failure=="native":result.update(returncode=7,stderr="original synthetic native failure")
            if failure=="checker":result["stdout"]=result["stdout"].replace("graphs_added=1","graphs_added=2",1)
            if failure=="second" and config["arm"]=="retained":result["stdout"]=result["stdout"].replace("stage_retained=1","stage_retained=0",1)
            self.assertEqual((timeout,address_space),(300,256<<30));return result
        argv=["checker","--workload",str(workload),"--runner",str(runner),"--input",str(source),"--output",str(output)]
        with patch.object(sys,"argv",argv),patch.object(campaign,"archived",side_effect=lambda p:Path(p).resolve()),patch.object(campaign,"build_identity",return_value={}),patch.object(campaign,"source_identity",return_value=dict(commit="synthetic",source_sha256={})),patch.object(campaign,"input_binding",return_value=BINDING|dict(source=campaign.identity(source))),patch.object(campaign,"run_with_input",side_effect=invoked) as run:
            self.assertEqual(campaign.main(),1 if failure else 0);expected=1 if failure in ("native","checker") else 2;self.assertEqual(run.call_count,expected)
            original=Path(str(output)+".manifest.json").read_bytes();self.assertEqual(campaign.main(),1);self.assertEqual(run.call_count,expected);self.assertEqual(Path(str(output)+".manifest.json").read_bytes(),original)
        with gzip.open(str(output)+".runs.jsonl.gz","rt") as stream:raw=[json.loads(text) for text in stream]
        return json.loads(Path(str(output)+".manifest.json").read_text()),raw

    def test_raw_before_check_original_pair_stop_first_no_overwrite(self):
        for failure in (None,"native","checker","second"):
            with self.subTest(failure=failure),tempfile.TemporaryDirectory() as temp:
                root=Path(temp);manifest,raw=self.run_main(root,failure);expected=1 if failure in ("native","checker") else 2
                self.assertEqual((manifest["raw_records"],len(raw)),(expected,expected));self.assertEqual(manifest["status"],"failed" if failure else "complete")
                self.assertEqual(manifest["raw_identity"],campaign.identity(Path(str(root/"epoch.tsv")+".runs.jsonl.gz")));self.assertTrue(raw[0]["stdout"] and raw[0]["stdin"])
                if failure:self.assertFalse((root/"epoch.tsv").exists());self.assertTrue((root/"epoch.tsv.failure.json").exists())
                else:self.assertEqual(len((root/"epoch.tsv").read_text().splitlines()),3)


if __name__=="__main__":unittest.main()


