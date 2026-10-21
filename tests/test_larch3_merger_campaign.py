"""Host-only C65 protocol/ownership controls, not the literal tiny DAG oracle."""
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
import benchmark_larch3_merger as campaign
from test_larch3_merge_subdags_final_campaign import packet as control_fixture, line, BINDING, CONFIG


def packet(config=None):
    config=config or CONFIG|dict(arm="retained")
    result=control_fixture(CONFIG|dict(arm="control"))
    if config["arm"]=="control":return result
    original=[campaign.parse_response(text) for text in result["stdout"].splitlines()]
    def first(tag,name=None):return copy.deepcopy(next(fields for kind,who,fields in original if kind==tag and (name is None or who==name)))
    output=[];live=["source"];main=1000020;active=False;state={};owner_current=400000
    graphdefs={name:first("object",name) for name in ("source","joined","probe_0")}
    graphdefs["joined"]["handle"]="0:2";graphdefs["probe_0"]["handle"]="1:2"
    validators=[]
    for index,(tag,_,fields) in enumerate(original):
        if tag=="validated":validators.append((copy.deepcopy(fields),copy.deepcopy(original[index+1][2])))
    def emit(tag,name=None,**fields):output.append(line(tag,name,**fields))
    def total():return main+sum(int(graphdefs[name].get("private_owned_bytes",0)) for name in live)+active*owner_current
    def reservation():return (512+128*sum(name!="source" for name in live)+active*256)*campaign.MIB
    def status(intents,matched,prefix,dirty,phase):
        nonlocal state
        state=dict(generation=1,phase=phase,intent_count=intents,matched_intents=matched,reconciled_prefix_nodes=prefix,dirty=dirty,nodes=13299,edges=13298,
            merger_limit_bytes=256*campaign.MIB,merger_current_bytes=owner_current,merger_peak_bytes=600000,merger_scratch_peak_bytes=200000,
            merger_allocations=10+intents,merger_tracked_copy_bytes=1000+100*intents,problem=0,problem_offset=0)
        return state|dict(workspace_owned_bytes=total(),workspace_reserved_bytes=reservation(),workspace_owned_peak_upper_bound_bytes=3000000)
    def objects():
        live.sort(key=lambda name:campaign.handle(graphdefs[name]["handle"])[0]);private=sum(int(graphdefs[name].get("private_owned_bytes",0)) for name in live)
        emit("objects",graphs=len(live),has_run=0,loads=1,inspections=0,main_owned_bytes=main,main_reserved_bytes=512*campaign.MIB,
            private_owned_bytes=private,private_reserved_bytes=128*campaign.MIB*sum(name!="source" for name in live),run_owned_bytes=0,run_reserved_bytes=0,
            owned_bytes=total(),reserved_bytes=reservation(),aggregate_limit_bytes=2048*campaign.MIB)
        for name in live:emit("object",name,**graphdefs[name])
        if active:emit("merger","grow",**state,workspace_owned_bytes=total(),workspace_reserved_bytes=reservation(),workspace_owned_peak_upper_bound_bytes=3000000)
    def stage(index):
        row=status(index+1,index,13299 if index else 0,1,"staged")
        row.update(source="0:1",cancelled=0,total_ns=300,stage_attempted=1,local_staged=1,retained=1,intent_index=index,stage_intent_count=index+1,stage_problem=0,stage_problem_offset=0,stage_total_ns=250)
        row.update({"stage_"+key:0 for key in campaign.WORK_FIELDS})
        row.update(stage_setup_ns=30,stage_validation_ns=50,stage_local_ns=100,stage_local_nodes=696,stage_internal_edges=695,
            stage_projection_edges=696,stage_projection_mutations=1057,stage_projection_alleles=1057,stage_projection_shared_updates=1057)
        row.update({key:first("merge_subdag")[key] for key in campaign.SUBDAG_FIELDS})
        emit("merger_stage","grow",**row)
    def publish(name,destination,index):
        graphdefs[name]=graphdefs["joined"]|dict(handle=destination);live.append(name)
        row=status(index,index,13299,0,"ready")
        row.update(builder="grow",result=destination,snapshot_attempted=1,snapshot_complete=1,validated=1,published=1,cancelled=0,
            output_nodes=13299,output_edges=13298,output_mutations=BINDING["mutations"],output_alleles=BINDING["source_alleles"],snapshot_ns=100,validation_ns=50,total_ns=500,validated_nodes=13299,validated_edges=13298)
        row.update({"output_"+key:first("merge_subdag")["output_"+key] for key in campaign.BUDGET_FIELDS})
        row.update(reconcile_attempted=1,waiting=0,ready=1,reconcile_intent_count=index,waiting_intents=0,first_waiting=(1<<64)-1,
            reconcile_prefix_nodes=13299,preflight_root_visits=1,preflight_node_scans=13298,preflight_partition_probes=7434,preflight_matches=1,processed_intents=1,
            preflight_ns=20,reconcile_total_ns=200,reconcile_problem=0,reconcile_problem_offset=0)
        row.update({"reconcile_"+key:0 for key in campaign.WORK_FIELDS});row.update(reconcile_context_ns=100,reconcile_context_attachments=1,reconcile_context_node_scans=13298,reconcile_context_partition_probes=7434)
        emit("merger_publish",name,**row);objects()
    def drop(name):
        nonlocal main
        live.remove(name)
        if name=="source":main=20
        emit("dropped",name,handle=graphdefs[name]["handle"],retained_graphs=len(live),loads=1,workspace_owned_bytes=total(),reserved_bytes=reservation())
    def validate(index,name):
        summary,job=copy.deepcopy(validators[index]);target=graphdefs[name];slot,generation=campaign.handle(target["handle"])
        summary["reserved_bytes"]=reservation()+64*campaign.MIB
        summary["native_aggregate_reserved_bytes"]=int(target["private_owned_bytes"])+32*campaign.MIB+int(summary["control_bytes"])
        job.update(source_slot=slot,source_generation=generation);emit("validated",**summary);emit("validation_job",name,**job)
    emit("loaded","source",**first("loaded"));objects();active=True
    row=status(0,0,13299,0,"ready");row.update(source="0:1",initialized=1,base_attempted=1,base_added=1,cancelled=0,initialize_ns=20,add_ns=100,total_ns=200)
    emit("merger_begin","grow",**row);objects();stage(0);publish("tmp0","1:1",1);stage(1);publish("tmp1","2:1",2)
    drop("tmp0");objects();stage(2);drop("source");objects();publish("joined","0:2",3);drop("tmp1");objects();validate(0,"joined");objects()
    row=status(3,3,13299,0,"ready");row.update({"released_"+key:(0 if key=="current_bytes" else row["merger_"+key]) for key in campaign.BUDGET_FIELDS});row["total_ns"]=10
    emit("merger_retire","grow",**row);active=False;objects();validate(1,"joined");objects()
    sample=first("sample_batch","probe");sample["source"]="0:2";probe=first("sample_job","probe_0");probe["handle"]="1:2"
    emit("sample_batch","probe",**sample);emit("sample_job","probe_0",**probe);live.append("probe_0");objects();drop("joined");validate(2,"probe_0");objects();drop("probe_0");objects()
    source=campaign.stdin_source("canonical.pb","retained")
    result.update(command=campaign.cli_command(Path("larch3"),config),stdin=source,stdin_sha256=hashlib.sha256(source.encode()).hexdigest(),stdout="\n".join(output)+"\n")
    return result


def corrupt(config,tag,key,value,name=None,occurrence=0):
    result=packet(config);lines=result["stdout"].splitlines()
    for index,text in enumerate(lines):
        kind,who,fields=campaign.parse_response(text)
        if kind==tag and (name is None or name==who):
            if occurrence:occurrence-=1;continue
            if value is None:del fields[key]
            else:fields[key]=value
            lines[index]=line(kind,who,**fields);break
    else:raise AssertionError("missing synthetic mutation target")
    result["stdout"]="\n".join(lines)+"\n";return result


class MergerCheckerTests(unittest.TestCase):
    def test_exact_equal_three_publication_recipe_and_separate_schema_contracts(self):
        recipe=campaign.fixed_recipe()
        self.assertEqual(campaign.CONFIGURATIONS,[dict(storage="chain",workers=1,arm=arm) for arm in ("control","retained")])
        self.assertEqual(recipe["workspace_effects"],dict(control=25,retained=33));self.assertEqual(recipe["stdout_lines"],dict(control=56,retained=63))
        self.assertEqual(recipe["base_seeds"],dict(control=3,retained=1));self.assertEqual(recipe["snapshot_count"],dict(control=3,retained=3));self.assertEqual(recipe["full_donor_validations"],dict(control=3,retained=3))
        self.assertEqual([len(keys) for keys in (campaign.BEGIN_FIELDS,campaign.STAGE_FIELDS,campaign.PUBLISH_FIELDS,campaign.RETIRE_FIELDS,campaign.STATUS_FIELDS,campaign.OBJECT_FIELDS)],[27,73,74,26,19,13])
        for arm,count in (("control",25),("retained",33)):
            source=campaign.stdin_source("canonical.pb",arm);self.assertEqual(len(source.splitlines()),count)
            for text in ("save(","extract(","fitch(","spr(","sample_batch(parent"):self.assertNotIn(text,source)
        retained=campaign.stdin_source("canonical.pb","retained")
        self.assertLess(retained.index("drop(source)"),retained.index("merger_publish(joined"));self.assertLess(retained.index("merger_retire"),retained.index("sample_batch"))
        with patch.object(campaign.prior,"input_binding",return_value=BINDING|dict(raw_mapping="+0 default (field6 absent)")):
            self.assertIn("+0 default",campaign.input_binding(Path("unused"))["raw_mapping"])

    def test_actual_packet_shapes_same_copied_science_and_different_ABA_lifetimes(self):
        common=None
        for config in campaign.CONFIGURATIONS:
            raw=packet(config);proof=campaign.audit_stdout(raw,config,BINDING);row=campaign.measurement_row(config,raw,proof)
            science=campaign.comparison(proof)
            if common is None:common=science
            self.assertEqual(science,common);self.assertEqual(set(campaign.MEASUREMENT_FIELDS)-set(row),set())
            self.assertEqual([int(item["graphs"]) for item in proof["inventories"]],campaign.fixed_recipe()["inventory_graph_counts"][config["arm"]])
            self.assertEqual((row["snapshot_count"],row["full_donor_validations"],row["source_node_scans"],row["local_nodes"],row["internal_edges"],row["context_node_scans"]),(3,3,39897,2088,2085,39894))
            self.assertEqual(proof["probe"]["handle"],"0:2" if config["arm"]=="control" else "1:2")
            if config["arm"]=="retained":
                self.assertEqual((row["base_seed_count"],row["preflight_root_visits"],row["preflight_node_scans"]),(1,3,39894));self.assertEqual(len(proof["merger_rows"]),8)
                # Final cumulative private histories count ONCE, not once per
                # status/operation; outputs are three independent owners.
                self.assertEqual(row["merge_allocations_sum"],13+sum(int(item["output_allocations"]) for item in proof["publications"]))
                self.assertEqual(row["merge_tracked_copy_sum_bytes"],1300+sum(int(item["output_tracked_copy_bytes"]) for item in proof["publications"]))

    def test_all_current_stage_source_selection_work_and_native_phase_contracts(self):
        config=CONFIG|dict(arm="retained")
        for key,value in (("source","1:1"),("intent_index","3"),("stage_intent_count","1"),("local_staged","0"),("retained","0"),
                ("subdag_source_validated","0"),("subdag_source_edge","11"),("subdag_source_node_scans","696"),("subdag_selection_node_visits","697"),
                ("stage_local_nodes","697"),("stage_internal_edges","696"),("stage_context_attachments","1"),("stage_projection_mutations","0"),("stage_projection_copied_builds","1"),
                ("subdag_selection_ns","31"),("subdag_alternative_ns","101"),("stage_total_ns","179"),("total_ns","249")):
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"merger_stage",key,value,occurrence=1),config,BINDING)
        for occurrence in range(3):
            with self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"merger_stage","subdag_source_validated","0",occurrence=occurrence),config,BINDING)

    def test_retained_readiness_prefix_no_reprocessing_and_current_publication_timers(self):
        config=CONFIG|dict(arm="retained")
        for key,value in (("phase","waiting"),("matched_intents","0"),("dirty","1"),("builder","other"),("result","1:2"),("published","0"),("waiting","1"),("ready","0"),("first_waiting","0"),
                ("preflight_root_visits","3"),("preflight_node_scans","39894"),("processed_intents","3"),("reconcile_context_attachments","3"),("reconcile_local_nodes","696"),
                ("reconcile_projection_edges","696"),("preflight_ns","101"),("reconcile_total_ns","119"),("total_ns","349"),("output_current_bytes","0")):
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"merger_publish",key,value,"joined"),config,BINDING)
        with self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"merger_stage","reconciled_prefix_nodes","0",occurrence=1),config,BINDING)

    def test_PRIVATE_builder_GLOBAL_workspace_accounting_held_once_retirement_and_old_rows(self):
        config=CONFIG|dict(arm="retained")
        for tag,key,value,name,occurrence in (("merger_begin","workspace_reserved_bytes",str(512*campaign.MIB),None,0),
                ("merger_stage","workspace_reserved_bytes",str(1024*campaign.MIB),None,0),("objects","owned_bytes","1000020",None,1),
                ("objects","run_reserved_bytes",str(256*campaign.MIB),None,1),("objects","private_reserved_bytes",str(256*campaign.MIB),None,1),
                ("merger","merger_current_bytes","0",None,0),("merger","workspace_owned_bytes","20",None,0),
                ("merger_retire","released_current_bytes","1",None,0),("merger_retire","released_allocations","99",None,0),
                ("object","mutations","9999","tmp0",1),("object","handle","0:1","joined",0),("dropped","handle","1:2","tmp0",0),
                ("validated","reserved_bytes",str(704*campaign.MIB),None,0)):
            with self.subTest(tag=tag,key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,tag,key,value,name,occurrence),config,BINDING)

    def test_every_new_key_exact_schema_unsigned_no_extra_or_missing_observation(self):
        config=CONFIG|dict(arm="retained")
        for tag,fields in (("merger_begin",campaign.BEGIN_FIELDS),("merger_stage",campaign.STAGE_FIELDS),("merger_publish",campaign.PUBLISH_FIELDS),("merger_retire",campaign.RETIRE_FIELDS),("merger",campaign.STATUS_FIELDS)):
            for key in fields:
                with self.subTest(tag=tag,key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,tag,key,None),config,BINDING)
            with self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,tag,"extra_key","0"),config,BINDING)
        for value in ("-1","nan","1.0","１２",str(1<<64)):
            with self.subTest(value=value),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"merger_begin","generation",value),config,BINDING)
        raw=packet(config);raw["native_measurements"]["process_wall_seconds"]="0.000001"
        with self.assertRaises(ValueError):campaign.audit_stdout(raw,config,BINDING)

    def test_all_survivor_validation_fields_source_free_sample_and_drop_generation(self):
        config=CONFIG|dict(arm="retained")
        for key in campaign.VALIDATION_FIELDS:
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"validation_job",key,"9999999","joined",1),config,BINDING)
        for tag,key,value,name in (("sample_batch","source","0:1","probe"),("sample_job","handle","0:2","probe_0"),("dropped","handle","1:1","probe_0")):
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,tag,key,value,name),config,BINDING)

    def run_main(self,root,failure=None):
        output=root/"epoch.tsv";workload=root/"larch3";runner=root/"measure";source=root/"source.pb"
        for path in (workload,runner,source):path.write_bytes(b"synthetic")
        calls=[]
        def invoked(command,runner,stdin,timeout,address_space):
            arm="retained" if "merger_begin(" in stdin else "control";config=dict(storage="chain",workers=1,arm=arm)
            result=packet(config);result.update(command=command,stdin=stdin,stdin_sha256=hashlib.sha256(stdin.encode()).hexdigest());calls.append(config)
            if failure=="native":result.update(returncode=7,stderr="retained original synthetic failure")
            if failure=="checker":result["stdout"]=result["stdout"].replace("graphs_added=1","graphs_added=2",1)
            if failure=="timeout":result.update(returncode=-15,timed_out=True,stderr="retained original synthetic timeout")
            self.assertEqual((timeout,address_space),(300,256<<30));return result
        argv=["checker","--workload",str(workload),"--runner",str(runner),"--input",str(source),"--output",str(output)]
        with patch.object(sys,"argv",argv),patch.object(campaign,"archived",side_effect=lambda path:Path(path).resolve()),\
                patch.object(campaign,"build_identity",return_value={}),patch.object(campaign,"source_identity",return_value=dict(commit="synthetic",source_sha256={})),\
                patch.object(campaign,"input_binding",return_value=BINDING|dict(source=campaign.identity(source))),patch.object(campaign,"run_with_input",side_effect=invoked) as run:
            self.assertEqual(campaign.main(),1 if failure else 0);self.assertEqual(run.call_count,1 if failure else 2)
            original=Path(str(output)+".manifest.json").read_bytes();self.assertEqual(campaign.main(),1);self.assertEqual(run.call_count,1 if failure else 2)
            self.assertEqual(Path(str(output)+".manifest.json").read_bytes(),original)
        with gzip.open(str(output)+".runs.jsonl.gz","rt") as stream:raw=[json.loads(text) for text in stream]
        return json.loads(Path(str(output)+".manifest.json").read_text()),raw,calls

    def test_only_two_original_packets_before_strict_check_stop_first_no_overwrite_retry(self):
        for failure in (None,"native","checker","timeout"):
            with self.subTest(failure=failure),tempfile.TemporaryDirectory() as temporary:
                root=Path(temporary);manifest,raw,calls=self.run_main(root,failure)
                self.assertEqual((manifest["raw_records"],len(raw)),(1,1) if failure else (2,2));self.assertEqual(manifest["status"],"failed" if failure else "complete")
                self.assertTrue(raw[0]["stdin"] and raw[0]["stdout"]);self.assertEqual(manifest["raw_identity"],campaign.identity(Path(str(root/"epoch.tsv")+".runs.jsonl.gz")))
                if failure:self.assertFalse((root/"epoch.tsv").exists());self.assertTrue((root/"epoch.tsv.failure.json").exists())
                else:self.assertEqual(calls,campaign.CONFIGURATIONS);self.assertEqual(len((root/"epoch.tsv").read_text().splitlines()),3)


if __name__=="__main__":unittest.main()
