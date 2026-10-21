"""Pure synthetic App70 protocol/accounting controls; no native subprocesses."""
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
import benchmark_larch3_spr_min as campaign
from test_larch3_sample_min_campaign import packet as minimum_packet, BINDING, line


def packet(config=None):
    config=config or campaign.CONFIGURATIONS[0];fused=config["arm"]=="fused";M=campaign.MIB
    raw=minimum_packet(dict(storage="chain",workers=4));old=[campaign.parse_response(text) for text in raw["stdout"].splitlines()]
    prefix=next(i for i,(tag,_,_) in enumerate(old) if tag=="sample_min_many")
    result=[line(tag,name,**fields) for tag,name,fields in old[:prefix]]
    def first(tag):return copy.deepcopy(next(fields for kind,_,fields in old if kind==tag))
    def emit(tag,name=None,**fields):result.append(line(tag,name,**fields))
    def charged(prefix,current=0,peak=1000000):
        return {prefix+"_"+key:value for key,value in dict(limit_bytes=(32 if prefix=="controller" else 128)*M,current_bytes=current,peak_bytes=peak,scratch_peak_bytes=peak//2,allocations=5,tracked_copy_bytes=3000).items()}
    main=20;live=["joined"]
    def graph(handle,kind,n,e,m,current):return dict(handle=handle,kind=kind,nodes=n,edges=e,mutations=m,load=0,budget="private",private_owned_bytes=current,private_reserved_bytes=128*M)
    defs=dict(joined=graph("1:2","merged_result",13300,13301,17090,60000))
    def current():return main+sum(defs[name]["private_owned_bytes"] for name in live)
    def reservation():return (512+128*len(live))*M
    def objects():
        emit("objects",graphs=len(live),has_run=0,loads=1,inspections=0,main_owned_bytes=main,main_reserved_bytes=512*M,private_owned_bytes=current()-main,private_reserved_bytes=128*M*len(live),run_owned_bytes=0,run_reserved_bytes=0,owned_bytes=current(),reserved_bytes=reservation(),aggregate_limit_bytes=2048*M)
        for name in sorted(live,key=lambda name:campaign.handle(defs[name]["handle"])[0]):emit("object",name,**defs[name])
    def drop(name):
        live.remove(name);emit("dropped",name,handle=defs[name]["handle"],retained_graphs=len(live),loads=1,workspace_owned_bytes=current(),reserved_bytes=reservation())
    selected=[copy.deepcopy(fields) for tag,_,fields in old if tag=="sample_min_job"]
    minimum=first("sample_min_many");minimum["native_owned_live_bytes"]=str(60000+106416+90000)
    for job in selected:job["output_current_bytes"]="30000"
    if not fused:
        emit("sample_min_many","best",**minimum)
        for i,job in enumerate(selected):
            name="best_"+str(i);emit("sample_min_job",name,**job);defs[name]=graph(job["handle"],"sampled_tree",13299,13298,17051,30000);live.append(name)
        objects()
    summary={key:0 for key in (campaign.FUSED_FIELDS if fused else campaign.SPR_FIELDS)}
    summary.update(seed=2718,start=12,trials=1,count=3,published=3,reserved_bytes=(1440 if fused else 1824)*M,runtime_workers_requested=4,runtime_workers_prepared=4,runtime_prepare_ns=100,prepare_ns=5000,search_ns=10000,publication_ns=15000,total_ns=40000)
    for key in ("queue_bytes","stack_bytes","frame_bytes","scope_bytes","control_bytes","planned_bytes","reserved_bytes","metadata_bytes"):summary["runtime_"+key]=1000
    summary.update(charged("controller",peak=2000000 if fused else 1000000))
    control=1000000
    for phase in ("search","publication"):
        summary.update({phase+"_"+key:value for key,value in dict(started=1,workers_requested=4,workers_used=3,submitted=3,succeeded=3,failed=0,cancelled=0,reserved_bytes=(60000 if fused else 90000)+control+3*256*M).items()})
    views=[]
    if fused:
        summary.update({key:minimum[key] for key in campaign.PREPARATION_FIELDS})
        summary.update(source_slot=1,source_generation=2,sample_seed=1979,source_prepare_ns=100,sampling_ns=2000,native_source_current_bytes=60000,native_controller_current_bytes=1106416,search_source_current_bytes=60000,search_controller_current_bytes=control,publication_source_current_bytes=60000,publication_controller_current_bytes=control,
            sampling_workers_requested=4,sampling_workers_used=4,sampling_submitted=3,sampling_succeeded=3,sampling_failed=0,sampling_cancelled=0,sampling_reserved_bytes=60000+1106416+3*128*M,sampling_owned_live_bytes=60000+1106416+1500000,sampling_owned_peak_upper_bound_bytes=3000000,sampling_scratch_peak_upper_bound_bytes=2000000,sampling_allocations=20,sampling_tracked_copy_bytes=0,sampling_planned_bytes=1000,sampling_runtime_reserved_bytes=1000,sampling_metadata_bytes=1000,sampling_index_bytes=0,sampling_virtual_bytes=0,sampling_prepare_ns=100,sampling_batch_ns=1000)
        for job in selected:
            view={key:job[key] for key in campaign.VIEW_FIELDS if key in job};view.update(source="1:2",workspace_bytes=425600,payload_copied_bytes=0,emit_ns=0,genome_ns=0,finalize_ns=0,retained_bytes=500000);views.append(view)
    emit("spr_min_many" if fused else "spr","improved",**summary)
    for i,view in enumerate(views):emit("spr_min_view","improved_"+str(i),**view)
    jobs=[];trials=[];n,e,l,s=13299,13298,9984,7150;mask=(1<<64)-1
    # Local arithmetic is independent of the driver's RNG helpers.
    for i in range(3):
        accepted=int(i==1);candidate_score=(17049,17047,17048)[i];final_score=17048-accepted;nn=n+accepted
        state=(2718+0x9e3779b97f4a7c15*(13+i))&mask;state=((state^(state>>30))*0xbf58476d1ce4e5b9)&mask;state=((state^(state>>27))*0x94d049bb133111eb)&mask;state^=state>>31;initial=state
        values=[]
        for _ in range(2):
            state^=state>>12;state^=(state<<25)&mask;state^=state>>27;values.append((state*2685821657736338717)&mask)
        job={key:0 for key in campaign.native.JOB_FIELDS};trial={key:0 for key in campaign.native.TRIAL_FIELDS}
        job.update(initialized=1,status=2,search_status=2,publication_status=2,initial_score=17048,initial_ua_score=30,final_score=final_score,final_ua_score=30,initial_rng_state=initial,final_rng_state=state,initial_node_slots=n,initial_edge_slots=e,completed_trials=1,accepted=accepted,ties=int(i==2),worse=int(i==0),query_count=2,
            working_attempted=1,working_applied=1,working_local_checks=1,working_live_nodes=nn,working_live_edges=nn-1,working_node_slots=n+1,working_edge_slots=e+3,working_planned_additional_node_slots=1,working_trial_started=1,working_trial_committed=accepted,working_trial_rolled_back=1-accepted,
            compact_nodes=nn,compact_edges=nn-1,compact_mutations=17050,compact_count_edges=nn-1,compact_write_edges=nn-1,compact_samples=l,publication_source_score=17050,publication_source_ua_score=31,assigned_mutations=final_score,assigned_alleles=final_score,assigned_dp_passes=1,assigned_leaf_lookups=l*s,prepare_ns=500,search_ns=1000,publication_ns=2000,compact_ns=100,assigned_ns=100,validation_ns=100)
        trial.update(state_before=initial,state_after=state,attempts=1,invalid_proposals=0,incumbent_score=17048,incumbent_ua_score=30,candidate_score=candidate_score,candidate_ua_score=30,accepted=accepted,src=values[0]%n,dst=values[1]%n,old_parent=10,old_destination_parent=11,new_parent=n,bridge_child=mask,removed_count=2,new_count=3,removed_edge0=1,removed_edge1=2,new_edge0=e,new_edge1=e+1,new_edge2=e+2,node_slots=n+1,edge_slots=e+3,candidate_nodes=n+1,candidate_edges=n,retained_nodes=nn,retained_edges=nn-1,query_score=candidate_score,query_ua_score=30,proposal_ns=10,query_ns=100,decision_ns=10)
        def direct(row,prefix,nn,ee,ns,es):
            row.update({prefix+key:value for key,value in dict(nodes=nn,edges=ee,leaves=l,active_sites=s,tiles=(s+15)//16,dp_passes=1,node_site_cells=nn*s,edge_site_cells=ee*s,leaf_lookups=l*s,leaf_point_lookups=0,leaf_cursor_initializations=l,node_slots=ns,edge_slots=es,leaf_cursor_advances=l,leaf_cursor_entries=0,leaf_cursor_capacity=l,leaf_cursor_record_bytes=16,leaf_cursor_workspace_bytes=l*16,workspace_bytes=l*16+1000,genome_branch_visits=1+int(fused)).items()})
        direct(job,"initial_",n,e,n,e);job.update(initial_query_node_slots=n,initial_query_edge_slots=e)
        direct(trial,"query_",n+1,n,n+1,e+3)
        for prefix in ("assigned_","validation_"):job.update({prefix+key:value for key,value in dict(nodes=nn,edges=nn-1,leaves=l,active_sites=s,score=final_score,ua_score=30,node_site_cells=nn*s,edge_site_cells=(nn-1)*s,tiles=(s+15)//16).items()})
        job.update(charged("working",peak=2000000));job.update(charged("output",current=40000,peak=4000000))
        source="1:2" if fused else ("0:2","2:2","3:1")[i];destination=campaign.fixed_recipe()["output_handles"][config["arm"]][i]
        jobs.append(dict(id=12+i,source=source,handle=destination,**job));trials.append(dict(id=12+i,trial=0,**trial))
        name="improved_"+str(i);defs[name]=graph(destination,"fitch_tree",nn,nn-1,final_score,40000);live.append(name)
    for i,job in enumerate(jobs):emit("spr_min_job" if fused else "spr_job","improved_"+str(i),**job)
    for i,trial in enumerate(trials):emit("spr_min_trial" if fused else "spr_trial","improved_"+str(i),**trial)
    objects();drop("joined")
    if not fused:
        for name in ("best_0","best_1","best_2"):drop(name)
    validated=first("validated");validated.update(count=3,workers_requested=4,workers_used=3,submitted=3,succeeded=3,peak_active_job_lifetimes=3,reserved_bytes=1312*M,native_aggregate_reserved_bytes=120000+3*128*M+int(validated["control_bytes"]))
    emit("validated",**validated)
    for i in range(3):
        name="improved_"+str(i);g=defs[name];slot,generation=campaign.handle(g["handle"]);job=first("validation_job");job.update(input=i,source_slot=slot,source_generation=generation,nodes_checked=g["nodes"],edges_checked=g["edges"],tree_fast_path=1)
        emit("validation_job",name,**job)
    objects()
    for i in range(3):drop("improved_"+str(i))
    objects();source=campaign.stdin_source("canonical.pb",config["arm"])
    raw.update(command=campaign.cli_command(Path("larch3"),config),stdin=source,stdin_sha256=hashlib.sha256(source.encode()).hexdigest(),stdout="\n".join(result)+"\n")
    return raw


def corrupt(config,tag,key,value,name=None,occurrence=0):
    raw=packet(config);rows=raw["stdout"].splitlines();seen=0
    for i,text in enumerate(rows):
        t,n,d=campaign.parse_response(text)
        if t==tag and (name is None or n==name):
            if seen<occurrence:seen+=1;continue
            if value is None:del d[key]
            else:d[key]=value
            rows[i]=line(t,n,**d);break
    else:raise AssertionError("synthetic target absent")
    raw["stdout"]="\n".join(rows)+"\n";return raw


class MinimumSprCheckerTests(unittest.TestCase):
    def test_frozen_scopes_actual_commands_schemas_and_explicit_limits(self):
        recipe=campaign.fixed_recipe()
        self.assertEqual((len(campaign.SPR_FIELDS),len(campaign.FUSED_FIELDS),len(campaign.VIEW_FIELDS),len(campaign.JOB_FIELDS),len(campaign.TRIAL_FIELDS)),(51,98,29,142,68))
        self.assertEqual(recipe["workspace_effects"],dict(owned=27,fused=22));self.assertEqual(recipe["stdout_lines"],dict(owned=66,fused=54))
        self.assertEqual(recipe["runtime_preparations"],dict(owned=2,fused=1))
        for config in campaign.CONFIGURATIONS:
            arm=config["arm"];source=campaign.stdin_source("canonical.pb",arm);command=campaign.cli_command(Path("larch3"),config)
            self.assertEqual(len(source.splitlines()),recipe["workspace_effects"][arm])
            self.assertLess(source.index("drop(parent_0)"),source.index("merge(joined"))
            self.assertLess(source.index("spr_min_many" if arm=="fused" else "spr(improved"),source.index("drop(joined)"))
            self.assertLess(source.index("drop(joined)"),source.index("validate(improved"))
            for key,value in (("working-bytes",128*campaign.MIB),("score-bytes",128*campaign.MIB),("max-search-nodes",32768),("max-search-leaves",16384)):
                self.assertEqual(command[command.index("--"+key)+1],str(value))
            self.assertNotIn("extract_many",source);self.assertNotIn("save(",source)
        self.assertIn("spr(improved,2718,12,1,best_0,best_1,best_2);",campaign.stdin_source("canonical.pb","owned"))
        self.assertIn("spr_min_many(improved,joined,1979,2718,12,3,1);",campaign.stdin_source("canonical.pb","fused"))
        with patch.object(campaign.min_campaign,"input_binding",return_value=BINDING) as verify:self.assertEqual(campaign.input_binding(Path("canonical.pb")),BINDING)
        verify.assert_called_once_with(Path("canonical.pb"))
        self.assertEqual(recipe["spr_admission_bytes"],dict(owned=1824*campaign.MIB,fused=1440*campaign.MIB))

    def test_positive_owned_and_fused_accept_reject_tie_stored_min_NOT_Fitch_optimum(self):
        common=None
        for config in campaign.CONFIGURATIONS:
            raw=packet(config);proof=campaign.audit_stdout(raw,config,BINDING);science=campaign.comparison(proof)
            if common is None:common=science
            self.assertEqual(science,common);self.assertEqual([int(j["accepted"]) for j in proof["jobs"]],[0,1,0])
            self.assertEqual([int(j["ties"]) for j in proof["jobs"]],[0,0,1]);self.assertEqual([int(j["worse"]) for j in proof["jobs"]],[1,0,0])
            self.assertEqual([int(j["initial_score"]) for j in proof["jobs"]],[17048]*3)
            self.assertEqual(int((proof["minimum"] or proof["spr"])["minimum_mutations"]),17051)
            self.assertEqual([int(row["graphs"]) for row in proof["inventories"]],campaign.fixed_recipe()["inventory_graph_counts"][config["arm"]])
            row=campaign.measurement_row(config,raw,proof);self.assertEqual(set(row),set(campaign.MEASUREMENT_FIELDS));self.assertEqual(row["completed_trials"],3)
            self.assertEqual(row["minimum_wrapper_ns"]=="",config["arm"]=="fused")

    def test_distinct_wire_schemas_and_rows_never_relabel_or_normalize_raw(self):
        fused=campaign.CONFIGURATIONS[1]
        for tag,fields,name in (("spr_min_many",campaign.FUSED_FIELDS,"improved"),("spr_min_view",campaign.VIEW_FIELDS,"improved_0"),("spr_min_job",campaign.JOB_FIELDS,"improved_0"),("spr_min_trial",campaign.TRIAL_FIELDS,"improved_0")):
            for key in fields:
                with self.subTest(tag=tag,key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(fused,tag,key,None,name),fused,BINDING)
        for old,new in (("spr_min_many improved","spr improved"),("spr_min_view improved_0","sample_min_job improved_0"),("spr_min_job improved_0","spr_job improved_0")):
            raw=packet(fused);raw["stdout"]=raw["stdout"].replace(old,new,1)
            with self.assertRaises(ValueError):campaign.audit_stdout(raw,fused,BINDING)
        with self.assertRaises(ValueError):campaign.audit_stdout(corrupt(campaign.CONFIGURATIONS[0],"spr","sample_seed","1979"),campaign.CONFIGURATIONS[0],BINDING)

    def test_native_CURRENT_admission_exact_SOURCE_dedup_runtime_once_NOT_PEAK(self):
        for config in campaign.CONFIGURATIONS:
            proof=campaign.audit_stdout(packet(config),config,BINDING);s=proof["spr"]
            self.assertEqual(int(s["search_reserved_bytes"]),((60000 if config["arm"]=="fused" else 90000)+1000000+3*256*campaign.MIB))
            for phase in ("search","publication"):
                value=int(s[phase+"_reserved_bytes"])
                for wrong in (value-1,value+1,value-60000,value-1000000,1824*campaign.MIB):
                    with self.subTest(arm=config["arm"],phase=phase,wrong=wrong),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"spr_min_many" if config["arm"]=="fused" else "spr",phase+"_reserved_bytes",str(wrong)),config,BINDING)
        config=campaign.CONFIGURATIONS[1];proof=campaign.audit_stdout(packet(config),config,BINDING);s=proof["spr"]
        self.assertGreater(int(s["controller_peak_bytes"]),int(s["native_controller_current_bytes"]))
        self.assertGreater(int(s["native_controller_current_bytes"]),int(s["search_controller_current_bytes"]))
        for key in ("native_source_current_bytes","native_controller_current_bytes","search_source_current_bytes","search_controller_current_bytes","publication_source_current_bytes","publication_controller_current_bytes","sampling_reserved_bytes","sampling_owned_live_bytes"):
            original=int(s[key])
            for wrong in (original-1,original+1):
                with self.subTest(key=key,wrong=wrong),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"spr_min_many",key,str(wrong)),config,BINDING)

    def test_pool_roles_vs_retained_and_validation_clamps_and_exact_score128(self):
        for config in campaign.CONFIGURATIONS:
            proof=campaign.audit_stdout(packet(config),config,BINDING);tag="spr_min_many" if config["arm"]=="fused" else "spr"
            self.assertEqual([int(group[0]["reserved_bytes"]) for group in proof["validations"]],[800*campaign.MIB,1312*campaign.MIB])
            for key,wrong in (("runtime_workers_prepared","3"),("search_workers_used","4"),("publication_workers_used","4")):
                with self.subTest(arm=config["arm"],key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,tag,key,wrong),config,BINDING)
            for index in (0,1):
                with self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"validated","workers_used","4",occurrence=index),config,BINDING)
                for key in ("reserved_bytes","native_aggregate_reserved_bytes"):
                    actual=int(proof["validations"][index][0][key])
                    for wrong in (actual-1,actual+1):
                        with self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"validated",key,str(wrong),occurrence=index),config,BINDING)
            for name in ("joined","improved_0","improved_1","improved_2"):
                with self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"validation_job","scratch_limit_bytes",str(32*campaign.MIB),name),config,BINDING)
            with self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"sample_batch","workers_used","1","parent"),config,BINDING)
            with self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"fitch","workers_used","1","assigned"),config,BINDING)
        with self.assertRaises(ValueError):campaign.audit_stdout(corrupt(campaign.CONFIGURATIONS[1],"spr_min_many","sampling_workers_used","3"),campaign.CONFIGURATIONS[1],BINDING)

    def test_view_payload_retirement_selection_science_and_phase_nesting(self):
        config=campaign.CONFIGURATIONS[1]
        for tag,key,value,name in (("spr_min_many","minimum_mutations","17055",None),("spr_min_many","minimum_payload_bytes","13300",None),("spr_min_many","source_generation","1",None),
                ("spr_min_many","minimum_total_ns","79",None),("spr_min_many","sampling_ns","999",None),("spr_min_many","sampling_batch_ns","1",None),
                ("spr_min_view","source","0:1","improved_0"),("spr_min_view","selected_mutations","17050","improved_0"),("spr_min_view","payload_copied_bytes","1","improved_0"),
                ("spr_min_view","retained_bytes","425599","improved_0"),("spr_min_view","emit_ns","1","improved_0")):
            with self.subTest(tag=tag,key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,tag,key,value,name),config,BINDING)

    def test_three_trajectory_RNG_journals_logical_DP_dynamic_assignment_and_sourcefree_ABA(self):
        for config in campaign.CONFIGURATIONS:
            jtag,ttag=("spr_min_job","spr_min_trial") if config["arm"]=="fused" else ("spr_job","spr_trial")
            for tag,key,value,name in ((jtag,"handle","1:2","improved_0"),(jtag,"initial_score","17052","improved_0"),(jtag,"assigned_mutations","17049","improved_0"),
                    (jtag,"query_count","1","improved_1"),(jtag,"working_current_bytes","1","improved_2"),(jtag,"initial_node_site_cells","1","improved_1"),
                    (ttag,"state_after","0","improved_2"),(ttag,"accepted","1","improved_0"),(ttag,"new_edge1","0","improved_1"),(ttag,"query_node_site_cells","1","improved_2"),
                    ("object","kind","sampled_tree","improved_0"),("dropped","handle","1:1","joined"),("validation_job","source_generation","99","improved_0")):
                with self.subTest(arm=config["arm"],key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,tag,key,value,name),config,BINDING)

    def test_logical_comparison_excludes_physical_genome_work_NOT_scientific_DP_or_RNG(self):
        config=campaign.CONFIGURATIONS[1];baseline=campaign.comparison(campaign.audit_stdout(packet(config),config,BINDING))
        # Different source stores legitimately perform different sharing visits.
        changed=campaign.audit_stdout(corrupt(config,"spr_min_job","initial_genome_branch_visits","99999","improved_0"),config,BINDING)
        self.assertEqual(campaign.comparison(changed),baseline)
        changed=campaign.audit_stdout(corrupt(config,"spr_min_view","selection_signature","99999","improved_0"),config,BINDING)
        self.assertNotEqual(campaign.comparison(changed),baseline)

    def run_main(self,root,failure=None):
        output=root/"epoch.tsv";workload=root/"larch3";runner=root/"measure";source=root/"source.pb"
        for path in (workload,runner,source):path.write_bytes(b"synthetic")
        def invoked(command,runner,stdin,timeout,address_space):
            config=campaign.CONFIGURATIONS[int("spr_min_many" in stdin)];raw=packet(config);raw.update(command=command,stdin=stdin,stdin_sha256=hashlib.sha256(stdin.encode()).hexdigest())
            if failure=="native":raw.update(returncode=7,stderr="original mocked native failure")
            if failure=="checker":raw["stdout"]=raw["stdout"].replace("graphs_added=2","graphs_added=3",1)
            if failure=="second" and config["arm"]=="fused":raw["stdout"]=raw["stdout"].replace("minimum_prepared=1","minimum_prepared=0",1)
            self.assertEqual((timeout,address_space),(300,256<<30));return raw
        argv=["checker","--workload",str(workload),"--runner",str(runner),"--input",str(source),"--output",str(output)]
        with patch.object(sys,"argv",argv),patch.object(campaign,"archived",side_effect=lambda p:Path(p).resolve()),patch.object(campaign,"build_identity",return_value={}),patch.object(campaign,"source_identity",return_value=dict(commit="synthetic",source_sha256={})),patch.object(campaign,"input_binding",return_value=BINDING|dict(source=campaign.identity(source))),patch.object(campaign,"run_with_input",side_effect=invoked) as run:
            self.assertEqual(campaign.main(),1 if failure else 0);count=1 if failure in ("native","checker") else 2;self.assertEqual(run.call_count,count)
            before=Path(str(output)+".manifest.json").read_bytes();self.assertEqual(campaign.main(),1);self.assertEqual(run.call_count,count);self.assertEqual(Path(str(output)+".manifest.json").read_bytes(),before)
        with gzip.open(str(output)+".runs.jsonl.gz","rt") as stream:raw=[json.loads(l) for l in stream]
        return json.loads(Path(str(output)+".manifest.json").read_text()),raw

    def test_original_raw_before_checker_stop_first_no_redraw_no_overwrite(self):
        for failure in (None,"native","checker","second"):
            with self.subTest(failure=failure),tempfile.TemporaryDirectory() as temp:
                root=Path(temp);manifest,raw=self.run_main(root,failure);count=1 if failure in ("native","checker") else 2
                self.assertEqual((manifest["raw_records"],len(raw)),(count,count));self.assertEqual(manifest["status"],"failed" if failure else "complete")
                self.assertEqual(manifest["raw_identity"],campaign.identity(Path(str(root/"epoch.tsv")+".runs.jsonl.gz")))
                if failure:self.assertFalse((root/"epoch.tsv").exists());self.assertTrue((root/"epoch.tsv.failure.json").exists())
                else:self.assertEqual(len((root/"epoch.tsv").read_text().splitlines()),3)


if __name__=="__main__":unittest.main()

