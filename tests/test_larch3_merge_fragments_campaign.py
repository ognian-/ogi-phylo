"""Synthetic Campaign61 host-checker controls, not native scientific evidence."""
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
import benchmark_larch3_merge_fragments as campaign
from test_larch3_merge_fragment_campaign import packet as single_fixture, line, BINDING, CONFIG


def packet(config=None):
    config=config or CONFIG|dict(arm="batch")
    result=single_fixture(config)
    rows=[campaign.parse_response(text) for text in result["stdout"].splitlines()]
    def first(tag,name=None):return copy.deepcopy(next(fields for kind,who,fields in rows if kind==tag and (name is None or who==name)))
    components={tag:first(tag) for tag in ("loaded","sample_batch","sample_job","extract_many","extract_job","merge_fragment")}
    sample_probe=first("sample_batch","probe");probe=first("sample_job","probe_0")
    graphdefs={name:first("object",name) for name in ("source","parent_0","frag_0","joined","probe_0")}
    validators=[]
    for index,(tag,_,fields) in enumerate(rows):
        if tag=="validated":validators.append((copy.deepcopy(fields),copy.deepcopy(rows[index+1][2])))
    output=[];live=["source","parent_0","frag_0"];main=1000020
    def emit(tag,name=None,**fields):output.append(line(tag,name,**fields))
    def objects():
        live.sort(key=lambda name:campaign.handle(graphdefs[name]["handle"])[0])
        count=sum(name!="source" for name in live);private=sum(int(graphdefs[name].get("private_owned_bytes",0)) for name in live)
        emit("objects",graphs=len(live),has_run=0,loads=1,inspections=0,main_owned_bytes=main,main_reserved_bytes=512*campaign.MIB,
            private_owned_bytes=private,private_reserved_bytes=count*128*campaign.MIB,run_owned_bytes=0,run_reserved_bytes=0,
            owned_bytes=main+private,reserved_bytes=(512+128*count)*campaign.MIB,aggregate_limit_bytes=2048*campaign.MIB)
        for name in live:emit("object",name,**graphdefs[name])
    def merge(name,owner,source,reservation,count):
        tag="merge_fragments" if config["arm"]=="batch" else "merge_fragment"
        merged={key:(value if key=="handle" else int(value)) for key,value in components["merge_fragment"].items()}
        merged.update(handle=owner,count=count+1,added=count+1,reserved_bytes=reservation*campaign.MIB,total_ns=500+(count-1)*100)
        for key in campaign.LOCAL_FIELDS:
            if key!="fragment_statistics_leaf_sets":merged[key]*=count
        for key in ("duplicate_nodes","duplicate_edges","fragment_attempt_ns","fragment_setup_ns","fragment_validation_ns","fragment_local_ns","fragment_context_ns","fragment_statistics_ns"):
            merged[key]*=count
        # Deliberately different complete-input ancestry across snapshots; it
        # is not exported and the host proof must not pretend to compare it.
        emit(tag,name,**merged)
        for index,target in enumerate([source]+["2:1"]*count):
            emit(tag+"_input",name,index=index,source=target,attempted=1,added=1,problem=0,problem_offset=0,add_ns=100)
        graphdefs[name]=graphdefs["joined"]|dict(handle=owner)
        live.append(name);objects()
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
    emit("loaded","source",**components["loaded"])
    emit("sample_batch","parent",**components["sample_batch"]);emit("sample_job","parent_0",**components["sample_job"])
    emit("extract_many","frag",**components["extract_many"]);emit("extract_job","frag_0",**components["extract_job"]);objects()
    if config["arm"]=="batch":merge("joined","3:1","0:1",1152,3)
    else:
        merge("tmp0","3:1","0:1",1152,1);merge("tmp1","4:1","3:1",1280,1);drop("tmp0");objects()
        merge("joined","3:2","4:1",1280,1);drop("tmp1");objects()
    validate(0,"joined");objects()
    for name in ("source","parent_0","frag_0"):drop(name)
    validate(1,"joined");objects()
    sample_probe["source"]=graphdefs["joined"]["handle"]
    emit("sample_batch","probe",**sample_probe);emit("sample_job","probe_0",**probe)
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


class OrderedFragmentCheckerTests(unittest.TestCase):
    def test_frozen_eight_children_exact_scripts_responses_and_admission(self):
        recipe=campaign.fixed_recipe();self.assertEqual((recipe["children"],len(campaign.CONFIGURATIONS)),(8,8))
        for arm,effects,responses in (("batch",21,45),("control",29,73)):
            source=campaign.stdin_source("canonical.pb",arm)
            self.assertEqual((len(source.splitlines()),recipe["workspace_effects"][arm],recipe["stdout_lines"][arm]),(effects,effects,responses))
            self.assertIn("sample_batch(parent,source,1979,12,1);",source)
            self.assertIn("extract_many(frag,parent_0,12);",source)
            for operation in ("save(","fitch(","spr("):self.assertNotIn(operation,source)
            self.assertLess(source.index("drop(frag_0)"),source.index("sample_batch(probe"))
        self.assertIn("merge_fragments(joined,source,frag_0,frag_0,frag_0);",campaign.stdin_source("canonical.pb","batch"))
        control=campaign.stdin_source("canonical.pb","control")
        self.assertLess(control.index("merge_fragment(tmp1"),control.index("drop(tmp0)"))
        self.assertLess(control.index("merge_fragment(joined"),control.index("drop(tmp1)"))
        self.assertEqual(recipe["merge_admission_bytes"],dict(batch=[1152*campaign.MIB],control=[n*campaign.MIB for n in (1152,1280,1280)]))
        self.assertEqual((len(campaign.MERGE_FIELDS),len(campaign.INPUT_FIELDS)),(76,7))
        self.assertTrue(all(recipe[key]==0 for key in ("pb_exports","state_exports","script_exports","warmups","preparation_children","retries","history_walks","runs_20B","fitch_jobs","spr_jobs")))

    def test_direct_canonical_identity_reuses_no_historical_or_native_acquisition(self):
        with patch.object(campaign.single,"input_binding",return_value=BINDING) as binding:
            result=campaign.input_binding(Path("canonical.pb"))
        binding.assert_called_once_with(Path("canonical.pb"))
        self.assertEqual(result["ordered_fragments"],["frag_0"]*3)

    def test_all_eight_configurations_exact_copied_local_work_and_source_free_owners(self):
        reference=None
        for config in campaign.CONFIGURATIONS:
            original=packet(config);proof=campaign.audit_stdout(original,config,BINDING)
            comparable=campaign.comparison(proof)
            if reference is None:reference=comparable
            self.assertEqual(comparable,reference)
            self.assertEqual(len(original["stdout"].splitlines()),campaign.fixed_recipe()["stdout_lines"][config["arm"]])
            self.assertEqual([int(row["graphs"]) for row in proof["inventories"]],campaign.fixed_recipe()["inventory_graph_counts"][config["arm"]])
            self.assertEqual([row["handle"] for row in proof["merges"]],["3:1"] if config["arm"]=="batch" else ["3:1","4:1","3:2"])
            self.assertEqual(proof["graphs"][-2],proof["graphs"][-3][:1])
            measured=campaign.measurement_row(config,original,proof)
            self.assertFalse(set(campaign.MEASUREMENT_FIELDS)-set(measured))
            self.assertEqual(measured["snapshot_count"],1 if config["arm"]=="batch" else 3)
            self.assertEqual(measured["fragment_context_node_scans"],3*13298)
            self.assertEqual(measured["intermediate_current_max_bytes"]>0,config["arm"]=="control")

    def test_four_batch_rows_repeated_handle_prefix_and_local_not_complete_counts(self):
        config=CONFIG|dict(arm="batch")
        for key,value in (("count","2"),("added","3"),("graphs_added","3"),("source_nodes","39897"),
                ("add_calls","3"),("snapshot_calls","3"),("fragment_calls","1"),("fragment_local_nodes","696"),
                ("fragment_internal_edges","695"),("fragment_context_attachments","1"),("fragment_context_node_scans","13298"),
                ("fragment_projection_mutations","1057"),("fragment_projection_copied_materializations","1"),
                ("anchored_calls","1"),("workers_used","4"),("reserved_bytes",str(1184*campaign.MIB))):
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"merge_fragments",key,value),config,BINDING)
        for occurrence in range(4):
            for key,value in (("index","4"),("attempted","0"),("added","0"),("problem","1"),("problem_offset","1"),("source","1:1")):
                with self.subTest(row=occurrence,key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"merge_fragments_input",key,value,occurrence=occurrence),config,BINDING)

    def test_control_successor_before_retirement_ABA_and_real_intermediate_quotas(self):
        config=CONFIG|dict(arm="control")
        for tag,key,value,name,occurrence in (("merge_fragment_input","source","0:1","tmp1",0),
                ("merge_fragment_input","source","3:1","joined",0),("merge_fragment","handle","3:1","joined",0),
                ("merge_fragment","reserved_bytes",str(1152*campaign.MIB),"tmp1",0),
                ("merge_fragment","reserved_bytes",str(1152*campaign.MIB),"joined",0),
                ("dropped","handle","3:2","tmp0",0),("object","private_owned_bytes","1","tmp1",1),
                ("dropped","workspace_owned_bytes","20","tmp0",0),("object","budget","private","source",0)):
            with self.subTest(tag=tag,key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,tag,key,value,name,occurrence),config,BINDING)

    def test_nested_timers_schema_unsigned_and_single_snapshot_scopes(self):
        for arm in ("batch","control"):
            config=CONFIG|dict(arm=arm);tag="merge_fragments" if arm=="batch" else "merge_fragment"
            for key,value in (("add_attempt_ns","101"),("fragment_attempt_ns","9999"),("fragment_local_ns","9999"),("total_ns","1"),
                    ("snapshot_calls","0"),("fragment_calls","-1"),("fragment_calls","nan"),("fragment_calls","１２"),("fragment_calls",str(1<<64))):
                with self.subTest(arm=arm,key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,tag,key,value),config,BINDING)
            original=packet(config);original["native_measurements"]["process_wall_seconds"]="0.000001"
            with self.assertRaises(ValueError):campaign.audit_stdout(original,config,BINDING)
            original=packet(config);campaign.audit_invocation(original,original["command"],original["stdin"])
            original["stdin_sha256"]="changed"
            with self.assertRaises(ValueError):campaign.audit_invocation(original,original["command"],original["stdin"])

    def test_final_owner_drop_sample_and_all_survivor_validation_fields(self):
        for arm in ("batch","control"):
            config=CONFIG|dict(arm=arm)
            for key in campaign.VALIDATION_FIELDS:
                with self.subTest(arm=arm,key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"validation_job",key,"9999999","joined",1),config,BINDING)
            for tag,key,value,name in (("sample_batch","source","0:1","probe"),("sample_job","handle","0:1","probe_0"),
                    ("object","nodes","1","probe_0"),("dropped","handle","0:1","probe_0")):
                with self.subTest(arm=arm,key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,tag,key,value,name),config,BINDING)

    def run_main(self,root,failure=None):
        output=root/"epoch.tsv";workload=root/"larch3";runner=root/"measure";source=root/"source.pb"
        for path in (workload,runner,source):path.write_bytes(b"synthetic")
        calls=[]
        def invoked(command,runner,stdin,timeout,address_space):
            arm="batch" if "merge_fragments(" in stdin else "control"
            config=dict(storage=command[command.index("--storage")+1],workers=int(command[command.index("--workers")+1]),arm=arm)
            result=packet(config);result.update(command=command,stdin=stdin,stdin_sha256=hashlib.sha256(stdin.encode()).hexdigest());calls.append(config)
            if failure=="native":result.update(returncode=7,stderr="retained original synthetic failure")
            if failure=="checker":result["stdout"]=result["stdout"].replace("graphs_added=1","graphs_added=2",1)
            if failure=="timeout":result.update(returncode=-15,timed_out=True,stderr="retained original synthetic timeout")
            self.assertEqual((timeout,address_space),(300,256<<30));return result
        argv=["checker","--workload",str(workload),"--runner",str(runner),"--input",str(source),"--output",str(output)]
        with patch.object(sys,"argv",argv),patch.object(campaign,"archived",side_effect=lambda path:Path(path).resolve()),\
                patch.object(campaign,"build_identity",return_value={}),patch.object(campaign,"source_identity",return_value=dict(commit="synthetic",source_sha256={})),\
                patch.object(campaign,"input_binding",return_value=BINDING|dict(source=campaign.identity(source))),patch.object(campaign,"run_with_input",side_effect=invoked) as run:
            self.assertEqual(campaign.main(),1 if failure else 0);self.assertEqual(run.call_count,1 if failure else 8)
            original=Path(str(output)+".manifest.json").read_bytes()
            self.assertEqual(campaign.main(),1);self.assertEqual(run.call_count,1 if failure else 8)
            self.assertEqual(Path(str(output)+".manifest.json").read_bytes(),original)
        with gzip.open(str(output)+".runs.jsonl.gz","rt") as stream:raw=[json.loads(text) for text in stream]
        return json.loads(Path(str(output)+".manifest.json").read_text()),raw,calls

    def test_main_exact_eight_archive_before_check_no_retry_and_no_overwrite(self):
        for failure in (None,"native","checker","timeout"):
            with self.subTest(failure=failure),tempfile.TemporaryDirectory() as temporary:
                root=Path(temporary);manifest,raw,calls=self.run_main(root,failure)
                self.assertEqual((manifest["raw_records"],len(raw)),(1,1) if failure else (8,8))
                self.assertEqual(manifest["status"],"failed" if failure else "complete")
                self.assertTrue(raw[0]["stdin"] and raw[0]["stdout"])
                self.assertEqual(manifest["raw_identity"],campaign.identity(Path(str(root/"epoch.tsv")+".runs.jsonl.gz")))
                if failure:self.assertFalse((root/"epoch.tsv").exists());self.assertTrue((root/"epoch.tsv.failure.json").exists())
                else:self.assertEqual(calls,campaign.CONFIGURATIONS);self.assertEqual(len((root/"epoch.tsv").read_text().splitlines()),9)


if __name__=="__main__":unittest.main()
