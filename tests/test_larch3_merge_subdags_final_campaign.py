"""Synthetic C64 checker controls; literal native tests own real DAG science."""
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
import benchmark_larch3_merge_subdags_final as campaign
from test_larch3_merge_subdag_campaign import packet as singular_fixture, line, BINDING, CONFIG


def packet(config=None):
    config=config or CONFIG|dict(arm="batch")
    result=singular_fixture(config|dict(arm="direct"));rows=[campaign.parse_response(text) for text in result["stdout"].splitlines()]
    def first(tag,name=None):return copy.deepcopy(next(fields for kind,who,fields in rows if kind==tag and (name is None or who==name)))
    original=first("merge_subdag");graphdefs={name:first("object",name) for name in ("source","joined","probe_0")}
    validators=[]
    for index,(tag,_,fields) in enumerate(rows):
        if tag=="validated":validators.append((copy.deepcopy(fields),copy.deepcopy(rows[index+1][2])))
    output=[];live=["source"];main=1000020
    def emit(tag,name=None,**fields):output.append(line(tag,name,**fields))
    def objects():
        live.sort(key=lambda name:campaign.handle(graphdefs[name]["handle"])[0])
        private=sum(int(graphdefs[name].get("private_owned_bytes",0)) for name in live);count=sum(name!="source" for name in live)
        emit("objects",graphs=len(live),has_run=0,loads=1,inspections=0,main_owned_bytes=main,main_reserved_bytes=512*campaign.MIB,
            private_owned_bytes=private,private_reserved_bytes=count*128*campaign.MIB,run_owned_bytes=0,run_reserved_bytes=0,
            owned_bytes=main+private,reserved_bytes=(512+128*count)*campaign.MIB,aggregate_limit_bytes=2048*campaign.MIB)
        for name in live:emit("object",name,**graphdefs[name])
    def merge(name,owner,base,reservation):
        batch=config["arm"]=="batch";count=3 if batch else 1;tag="merge_subdags_final" if batch else "merge_subdag"
        row={key:(value if key=="handle" else int(value)) for key,value in original.items()}
        if batch:
            row={key:row[key] for key in campaign.single.reference.owners.ORDINARY_FIELDS+campaign.BATCH_FIELDS}
            row.update(count=4,added=4,duplicate_nodes=2088,duplicate_edges=2088,total_ns=1500,
                batch_count=3,batch_stage_attempted=3,batch_staged=3,batch_attach_attempted=3,batch_attached=3,batch_total_ns=800,
                batch_setup_ns=90,batch_validation_ns=70,batch_local_ns=300,batch_context_ns=150,batch_statistics_ns=20,
                batch_local_nodes=2088,batch_internal_edges=2085,batch_context_attachments=3,batch_context_node_scans=39894,
                batch_context_partition_probes=60000,batch_projection_edges=2088,batch_projection_mutations=3171,
                batch_projection_alleles=3171,batch_projection_shared_updates=3171,unique_donors=1,donor_validation_attempts=1,
                donors_validated=1,donor_validation_reuses=2,donor_validation_ns=40)
        row.update(handle=owner,reserved_bytes=reservation*campaign.MIB)
        emit(tag,name,**row)
        for index,source in enumerate([base]+["0:1"]*count):
            duration=100 if index==0 else (250 if index==1 else 200)
            emit(tag+"_input",name,index=index,source=source,attempted=1,added=1,problem=0,problem_offset=0,add_ns=duration)
        if batch:
            for index in range(3):
                selected={key:original[key] for key in campaign.SUBDAG_FIELDS}
                selected.update(index=index,source="0:1",validation_input=0,validation_attempted=int(index==0),
                    validation_reused=int(index!=0),donor_validation_ns=40 if index==0 else 0)
                emit(tag+"_selection",name,**selected)
        for index in range(count):
            emit(tag+"_fragment",name,index=index,source="0:1",stage_attempted=1,staged=1,attach_attempted=1,attached=1,
                problem=0,problem_offset=0,stage_ns=200 if index==0 else 150,attach_ns=50)
        graphdefs[name]=graphdefs["joined"]|dict(handle=owner);live.append(name);objects()
    def drop(name):
        nonlocal main
        live.remove(name)
        if name=="source":main=20
        emit("dropped",name,handle=graphdefs[name]["handle"],retained_graphs=len(live),loads=1,
            workspace_owned_bytes=main+sum(int(graphdefs[n].get("private_owned_bytes",0)) for n in live),
            reserved_bytes=(512+128*sum(n!="source" for n in live))*campaign.MIB)
    def validate(index,name):
        summary,job=copy.deepcopy(validators[index]);owner=graphdefs[name];slot,generation=campaign.handle(owner["handle"])
        summary["reserved_bytes"]=(512+128*sum(n!="source" for n in live)+64)*campaign.MIB
        summary["native_aggregate_reserved_bytes"]=int(owner["private_owned_bytes"])+32*campaign.MIB+int(summary["control_bytes"])
        job.update(source_slot=slot,source_generation=generation)
        emit("validated",**summary);emit("validation_job",name,**job)
    emit("loaded","source",**first("loaded"));objects()
    if config["arm"]=="batch":merge("joined","1:1","0:1",896)
    else:
        merge("tmp0","1:1","0:1",896);merge("tmp1","2:1","1:1",1024);drop("tmp0");objects()
        merge("joined","1:2","2:1",1024);drop("tmp1");objects()
    validate(0,"joined");objects();drop("source");validate(1,"joined");objects()
    sample=first("sample_batch","probe");sample["source"]=graphdefs["joined"]["handle"]
    emit("sample_batch","probe",**sample);emit("sample_job","probe_0",**first("sample_job","probe_0"))
    live.append("probe_0");objects();drop("joined");validate(2,"probe_0");objects();drop("probe_0");objects()
    source=campaign.stdin_source("canonical.pb",config["arm"])
    result.update(command=campaign.cli_command(Path("larch3"),config),stdin=source,stdin_sha256=hashlib.sha256(source.encode()).hexdigest(),stdout="\n".join(output)+"\n")
    return result


def corrupt(config,tag,key,value,name=None,occurrence=0):
    result=packet(config);lines=result["stdout"].splitlines()
    for index,text in enumerate(lines):
        kind,who,fields=campaign.parse_response(text)
        if kind==tag and (name is None or name==who):
            if occurrence:occurrence-=1;continue
            fields[key]=value;lines[index]=line(kind,who,**fields);break
    else:raise AssertionError("missing synthetic mutation target")
    result["stdout"]="\n".join(lines)+"\n";return result


class FinalSubdagsCheckerTests(unittest.TestCase):
    def test_exact_pair_same_original_donor_and_explicit_compound_cost(self):
        recipe=campaign.fixed_recipe();self.assertEqual(campaign.CONFIGURATIONS,[dict(storage="chain",workers=1,arm=arm) for arm in ("control","batch")])
        self.assertEqual(recipe["workspace_effects"],dict(control=25,batch=17));self.assertEqual(recipe["stdout_lines"],dict(control=56,batch=39))
        self.assertEqual(recipe["donor_validation_attempts"],dict(control=3,batch=1));self.assertEqual(recipe["donor_validation_reuses"],dict(control=0,batch=2))
        self.assertEqual((recipe["local_fragment_successes"],recipe["local_occurrences"],recipe["contexts_per_selection"]),(3,3,1))
        self.assertTrue(all(key not in recipe for key in ("parent_seed","parent_id","parent_sample_admission_bytes","extraction_admission_bytes","expected_contexts","clade")))
        self.assertEqual((len(campaign.MERGE_FIELDS),len(campaign.INPUT_FIELDS),len(campaign.SELECTION_FIELDS),len(campaign.FRAGMENT_FIELDS)),(82,7,32,10))
        self.assertEqual(recipe["validation_admission_bytes"],[704*campaign.MIB]*3)
        self.assertEqual(recipe["merge_admission_bytes"],dict(control=[n*campaign.MIB for n in (896,1024,1024)],batch=[896*campaign.MIB]))
        for arm,count in (("control",25),("batch",17)):
            source=campaign.stdin_source("canonical.pb",arm);self.assertEqual(len(source.splitlines()),count)
            for text in ("sample_batch(parent","extract(","save(","fitch(","spr("):self.assertNotIn(text,source)
        control=campaign.stdin_source("canonical.pb","control")
        self.assertIn("merge_subdag(tmp1,tmp0,source,13252);",control);self.assertIn("merge_subdag(joined,tmp1,source,13252);",control)
        self.assertLess(control.index("merge_subdag(tmp1"),control.index("drop(tmp0)"));self.assertLess(control.index("merge_subdag(joined"),control.index("drop(tmp1)"))

    def test_current_corrected_metadata_reused_no_historical_manifest_import(self):
        current=BINDING|dict(raw_mapping="wireedge13252 / +0 default (field6 absent)")
        with patch.object(campaign.single,"input_binding",return_value=current) as binding:
            actual=campaign.input_binding(Path("canonical.pb"))
        binding.assert_called_once_with(Path("canonical.pb"))
        self.assertIn("+0 default",actual["raw_mapping"]);self.assertEqual(actual["selected_requests"],[dict(donor="source",edge=13252)]*3)

    def test_both_real_lifecycles_same_copied_science_and_distinct_validation_reports(self):
        reference=None
        for config in campaign.CONFIGURATIONS:
            raw=packet(config);proof=campaign.audit_stdout(raw,config,BINDING)
            self.assertEqual(len(raw["stdout"].splitlines()),campaign.fixed_recipe()["stdout_lines"][config["arm"]])
            self.assertEqual([int(row["graphs"]) for row in proof["inventories"]],campaign.fixed_recipe()["inventory_graph_counts"][config["arm"]])
            self.assertEqual([row["handle"] for row in proof["merges"]],["1:1"] if config["arm"]=="batch" else ["1:1","2:1","1:2"])
            self.assertEqual(proof["graphs"][-2],proof["graphs"][-3][:1]);self.assertEqual(proof["graphs"][-2][0]["handle"],"0:2")
            science=campaign.comparison(proof)
            if reference is None:reference=science
            self.assertEqual(science,reference)
            row=campaign.measurement_row(config,raw,proof);self.assertFalse(set(campaign.MEASUREMENT_FIELDS)-set(row))
            batch=config["arm"]=="batch"
            self.assertEqual(row["snapshot_count"],1 if batch else 3);self.assertEqual(row["source_node_scans"],3*13299)
            self.assertEqual(row["local_nodes"],2088);self.assertEqual(row["internal_edges"],2085);self.assertEqual(row["context_node_scans"],39894)
            self.assertEqual(int(row["donor_validation_attempts"]),1 if batch else 3);self.assertEqual(int(row["donor_validation_reuses"]),2 if batch else 0)
            self.assertEqual(row["intermediate_current_max_bytes"]>0,not batch)

    def test_validation_identity_representative_flags_timing_and_no_cross_request_cache(self):
        config=CONFIG|dict(arm="batch")
        for key,value in (("unique_donors","3"),("donor_validation_attempts","3"),("donors_validated","0"),("donor_validation_reuses","0"),("donor_validation_ns","41")):
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"merge_subdags_final",key,value),config,BINDING)
        for occurrence in range(3):
            for key,value in (("index","3"),("source","1:1"),("validation_input","1"),
                    ("validation_attempted",str(int(occurrence!=0))),("validation_reused",str(int(occurrence==0))),("donor_validation_ns","41")):
                with self.subTest(row=occurrence,key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"merge_subdags_final_selection",key,value,occurrence=occurrence),config,BINDING)
        config=CONFIG|dict(arm="control")
        for name in ("tmp0","tmp1","joined"):
            with self.subTest(name=name),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"merge_subdag","subdag_source_validated","0",name),config,BINDING)

    def test_all_selection_and_local_counts_ordered_rows_and_private_quota_shapes(self):
        config=CONFIG|dict(arm="batch")
        for key,value in (("graphs_added","3"),("add_calls","3"),("batch_count","1"),("batch_local_nodes","696"),("batch_internal_edges","695"),("batch_context_attachments","1")):
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"merge_subdags_final",key,value),config,BINDING)
        for occurrence in range(3):
            for key,value in (("subdag_source_edge","11"),("subdag_source_node_scans","696"),("subdag_selection_node_visits","697"),("subdag_alternative_checks","1")):
                with self.subTest(row=occurrence,key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"merge_subdags_final_selection",key,value,occurrence=occurrence),config,BINDING)
            with self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"merge_subdags_final_fragment","attached","0",occurrence=occurrence),config,BINDING)
        for occurrence in range(4):
            with self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"merge_subdags_final_input","source","1:1",occurrence=occurrence),config,BINDING)
        config=CONFIG|dict(arm="control")
        for tag,key,value,name in (("merge_subdag_input","source","0:1","tmp1"),("merge_subdag_input","source","1:2","joined"),
                ("merge_subdag","reserved_bytes",str(896*campaign.MIB),"tmp1"),("merge_subdag","handle","1:1","joined"),
                ("dropped","handle","1:2","tmp0"),("dropped","workspace_owned_bytes","20","tmp0")):
            with self.subTest(tag=tag,key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,tag,key,value,name),config,BINDING)
        with self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"merge_subdag_input","source","1:1","tmp1",1),config,BINDING)

    def test_timers_shared_validation_is_nested_not_double_added_and_schema_unsigned(self):
        config=CONFIG|dict(arm="batch");campaign.audit_stdout(packet(config),config,BINDING)
        for key,value in (("batch_setup_ns","59"),("batch_local_ns","89"),("batch_validation_ns","39"),("batch_total_ns","669"),("total_ns","1109"),("add_attempt_ns","101")):
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"merge_subdags_final",key,value),config,BINDING)
        for value in ("-1","nan","1.0","１２",str(1<<64)):
            with self.subTest(value=value),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"merge_subdags_final","unique_donors",value),config,BINDING)
        raw=packet(config);raw["native_measurements"]["process_wall_seconds"]="0.000001"
        with self.assertRaises(ValueError):campaign.audit_stdout(raw,config,BINDING)

    def test_every_survivor_validation_field_and_source_free_sample_ABA(self):
        for config in campaign.CONFIGURATIONS:
            for key in campaign.VALIDATION_FIELDS:
                with self.subTest(arm=config["arm"],key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"validation_job",key,"9999999","joined",1),config,BINDING)
            for tag,key,value,name in (("sample_batch","source","0:1","probe"),("sample_job","handle","0:1","probe_0"),("dropped","handle","0:1","probe_0")):
                with self.subTest(arm=config["arm"],tag=tag),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,tag,key,value,name),config,BINDING)
            raw=packet(config);campaign.audit_invocation(raw,raw["command"],raw["stdin"]);raw["stdin_sha256"]="changed"
            with self.assertRaises(ValueError):campaign.audit_invocation(raw,raw["command"],raw["stdin"])

    def run_main(self,root,failure=None):
        output=root/"epoch.tsv";workload=root/"larch3";runner=root/"measure";source=root/"source.pb"
        for path in (workload,runner,source):path.write_bytes(b"synthetic")
        calls=[]
        def invoked(command,runner,stdin,timeout,address_space):
            arm="batch" if "merge_subdags_final(" in stdin else "control";config=dict(storage="chain",workers=1,arm=arm)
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

    def test_main_only_two_original_packets_before_check_no_redraw_retry_or_overwrite(self):
        for failure in (None,"native","checker","timeout"):
            with self.subTest(failure=failure),tempfile.TemporaryDirectory() as temporary:
                root=Path(temporary);manifest,raw,calls=self.run_main(root,failure)
                self.assertEqual((manifest["raw_records"],len(raw)),(1,1) if failure else (2,2));self.assertEqual(manifest["status"],"failed" if failure else "complete")
                self.assertTrue(raw[0]["stdin"] and raw[0]["stdout"]);self.assertEqual(manifest["raw_identity"],campaign.identity(Path(str(root/"epoch.tsv")+".runs.jsonl.gz")))
                if failure:self.assertFalse((root/"epoch.tsv").exists());self.assertTrue((root/"epoch.tsv.failure.json").exists())
                else:self.assertEqual(calls,campaign.CONFIGURATIONS);self.assertEqual(len((root/"epoch.tsv").read_text().splitlines()),3)


if __name__=="__main__":unittest.main()
