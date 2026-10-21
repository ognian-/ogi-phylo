"""Synthetic Campaign63 packet-checker tests, not a native DAG science oracle."""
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
import benchmark_larch3_merge_subdag as campaign
from test_larch3_merge_fragment_campaign import packet as reference_fixture, line, BINDING, CONFIG


def packet(config=None):
    config=config or CONFIG|dict(arm="direct")
    original=reference_fixture(config)
    if config["arm"]=="reference":return original
    rows=[campaign.parse_response(text) for text in original["stdout"].splitlines()]
    def first(tag,name=None):return copy.deepcopy(next(fields for kind,who,fields in rows if kind==tag and (name is None or who==name)))
    graphdefs={name:first("object",name) for name in ("source","joined","probe_0")}
    graphdefs["joined"]["handle"]="1:1"
    summary={key:first("merge_fragment")[key] for key in campaign.reference.owners.ORDINARY_FIELDS}
    summary.update({key:0 for key in (*campaign.BATCH_FIELDS,*campaign.SUBDAG_FIELDS)})
    summary.update(handle="1:1",reserved_bytes=896*campaign.MIB,total_ns=1000,merger_peak_bytes=600000,
        batch_attempted=1,batch_complete=1,batch_count=1,batch_stage_attempted=1,batch_staged=1,batch_attach_attempted=1,batch_attached=1,
        batch_final_prefix_nodes=13299,batch_total_ns=400,batch_setup_ns=30,batch_validation_ns=50,batch_local_ns=100,
        batch_context_ns=50,batch_statistics_ns=20,batch_local_nodes=696,batch_internal_edges=695,batch_context_attachments=1,
        batch_context_node_scans=13298,batch_context_partition_probes=20000,batch_projection_edges=696,
        batch_projection_mutations=1057,batch_projection_alleles=1057,batch_projection_shared_updates=1057,
        subdag_source_edge=13252,subdag_source_parent=5,subdag_source_root=12,subdag_source_nodes=13299,subdag_source_edges=13298,
        subdag_selected_nodes=696,subdag_selected_edges=696,subdag_selected_leaves=516,subdag_boundary_entries=31,
        subdag_source_validated=1,subdag_selection_complete=1,subdag_selection_ns=20,subdag_selection_scratch_bytes=250000,
        subdag_source_node_scans=13299,subdag_selection_node_visits=696,subdag_selection_edge_visits=695,
        subdag_selection_incoming_scans=695,subdag_alternative_ns=30,subdag_alternative_scanned_edges=696)
    validators=[]
    for index,(kind,_,fields) in enumerate(rows):
        if kind=="validated":validators.append((copy.deepcopy(fields),copy.deepcopy(rows[index+1][2])))
    result=[];live=["source"];main=1000020
    def emit(tag,name=None,**fields):result.append(line(tag,name,**fields))
    def objects():
        private=sum(int(graphdefs[name].get("private_owned_bytes",0)) for name in live)
        count=sum(name!="source" for name in live)
        emit("objects",graphs=len(live),has_run=0,loads=1,inspections=0,main_owned_bytes=main,main_reserved_bytes=512*campaign.MIB,
            private_owned_bytes=private,private_reserved_bytes=count*128*campaign.MIB,run_owned_bytes=0,run_reserved_bytes=0,
            owned_bytes=main+private,reserved_bytes=(512+128*count)*campaign.MIB,aggregate_limit_bytes=2048*campaign.MIB)
        for name in live:emit("object",name,**graphdefs[name])
    def validate(index,name):
        batch,job=copy.deepcopy(validators[index]);owner=graphdefs[name];slot,generation=campaign.handle(owner["handle"])
        batch["reserved_bytes"]=(512+128*sum(n!="source" for n in live)+64)*campaign.MIB
        batch["native_aggregate_reserved_bytes"]=int(owner["private_owned_bytes"])+32*campaign.MIB+int(batch["control_bytes"])
        job.update(source_slot=slot,source_generation=generation)
        emit("validated",**batch);emit("validation_job",name,**job)
    def drop(name):
        nonlocal main
        live.remove(name)
        if name=="source":main=20
        emit("dropped",name,handle=graphdefs[name]["handle"],retained_graphs=len(live),loads=1,
            workspace_owned_bytes=main+sum(int(graphdefs[n].get("private_owned_bytes",0)) for n in live),
            reserved_bytes=(512+128*sum(n!="source" for n in live))*campaign.MIB)
    emit("loaded","source",**first("loaded"));objects()
    emit("merge_subdag","joined",**summary)
    for index,duration in enumerate((100,250)):
        emit("merge_subdag_input","joined",index=index,source="0:1",attempted=1,added=1,problem=0,problem_offset=0,add_ns=duration)
    emit("merge_subdag_fragment","joined",index=0,source="0:1",stage_attempted=1,staged=1,attach_attempted=1,attached=1,
        problem=0,problem_offset=0,stage_ns=200,attach_ns=50)
    live.append("joined");objects();validate(0,"joined");objects();drop("source");validate(1,"joined");objects()
    sample=first("sample_batch","probe");sample["source"]="1:1"
    emit("sample_batch","probe",**sample);emit("sample_job","probe_0",**first("sample_job","probe_0"))
    live=["probe_0","joined"];objects();drop("joined");validate(2,"probe_0");objects();drop("probe_0");objects()
    source=campaign.stdin_source("canonical.pb","direct")
    original.update(command=campaign.cli_command(Path("larch3"),config),stdin=source,stdin_sha256=hashlib.sha256(source.encode()).hexdigest(),stdout="\n".join(result)+"\n")
    return original


def corrupt(config,tag,key,value,name=None,occurrence=0):
    result=packet(config);lines=result["stdout"].splitlines()
    for index,text in enumerate(lines):
        kind,who,fields=campaign.parse_response(text)
        if kind==tag and (name is None or name==who):
            if occurrence:occurrence-=1;continue
            fields[key]=value;lines[index]=line(kind,who,**fields);break
    else:raise AssertionError("missing synthetic mutation target")
    result["stdout"]="\n".join(lines)+"\n";return result


class DirectSubdagCheckerTests(unittest.TestCase):
    def test_exact_one_pair_current_wire_edge_and_tree_only_equivalence(self):
        recipe=campaign.fixed_recipe()
        self.assertEqual(campaign.CONFIGURATIONS,[dict(storage="chain",workers=1,arm=arm) for arm in ("reference","direct")])
        self.assertEqual((recipe["children"],recipe["source_edge"],recipe["sample_runtime_edge"]),(2,13252,11))
        self.assertEqual(recipe["workspace_effects"],dict(reference=21,direct=17));self.assertEqual(recipe["stdout_lines"],dict(reference=43,direct=32))
        self.assertEqual(recipe["validation_admission_bytes"],dict(reference=[n*campaign.MIB for n in (960,704,704)],direct=[704*campaign.MIB]*3))
        self.assertEqual(recipe["merge_admission_bytes"],dict(reference=1152*campaign.MIB,direct=896*campaign.MIB))
        self.assertTrue(recipe["source_is_tree"])
        self.assertEqual((len(campaign.MERGE_FIELDS),len(campaign.INPUT_FIELDS),len(campaign.FRAGMENT_FIELDS)),(103,7,10))
        for arm,count in (("reference",21),("direct",17)):
            source=campaign.stdin_source("canonical.pb",arm);self.assertEqual(len(source.splitlines()),count)
            for text in ("save(","fitch(","spr("):self.assertNotIn(text,source)
        direct=campaign.stdin_source("canonical.pb","direct")
        self.assertIn("merge_subdag(joined,source,source,13252);",direct)
        self.assertNotIn("extract",direct);self.assertNotIn("sample_batch(parent",direct)
        self.assertEqual(campaign.stdin_source("canonical.pb","reference"),campaign.reference.stdin_source("canonical.pb"))
        self.assertTrue(all(recipe[key]==0 for key in ("pb_exports","state_exports","script_exports","warmups","preparation_children","retries","history_walks","runs_20B","fitch_jobs","spr_jobs")))

    def test_direct_input_binding_without_native_or_history_walk(self):
        with patch.object(campaign.reference,"input_binding",return_value=BINDING) as binding:
            result=campaign.input_binding(Path("canonical.pb"))
        binding.assert_called_once_with(Path("canonical.pb"))
        self.assertEqual((result["source_edge"],result["source_parent"],result["source_root"]),(13252,5,12))

    def test_two_distinct_lifecycles_exact_science_single_aliased_main_owner_and_ABA(self):
        reference=None
        for config in campaign.CONFIGURATIONS:
            raw=packet(config);proof=campaign.audit_stdout(raw,config,BINDING)
            self.assertEqual(len(raw["stdout"].splitlines()),campaign.fixed_recipe()["stdout_lines"][config["arm"]])
            self.assertEqual([int(row["graphs"]) for row in proof["inventories"]],campaign.fixed_recipe()["inventory_graph_counts"][config["arm"]])
            compare=campaign.comparison(proof)
            if reference is None:reference=compare
            self.assertEqual(compare,reference)
            self.assertEqual(proof["graphs"][-2],proof["graphs"][-3][:1])
            self.assertEqual(proof["graphs"][-2][0]["handle"],"0:2")
            measured=campaign.measurement_row(config,raw,proof);self.assertFalse(set(campaign.MEASUREMENT_FIELDS)-set(measured))
            direct=config["arm"]=="direct"
            self.assertEqual(int(measured["direct_source_node_scans"]),13299 if direct else 0)
            self.assertEqual(int(measured["parent_current_bytes"])>0,not direct)
            self.assertEqual(int(measured["fragment_current_bytes"])>0,not direct)

    def test_full_donor_validation_exact_selector_local_and_alternative_work(self):
        config=CONFIG|dict(arm="direct")
        for key,value in (("subdag_source_edge","11"),("subdag_source_parent","57"),("subdag_source_root","844"),
                ("subdag_source_validated","0"),("subdag_selection_complete","0"),("subdag_source_node_scans","696"),
                ("subdag_selection_node_visits","697"),("subdag_selection_edge_visits","696"),("subdag_selection_incoming_scans","696"),
                ("subdag_selected_nodes","697"),("subdag_selected_edges","695"),("subdag_selected_leaves","2"),("subdag_boundary_entries","36"),
                ("subdag_alternative_scanned_edges","695"),("subdag_alternative_checks","1"),("subdag_alternative_projection_edges","1"),
                ("batch_count","3"),("batch_local_nodes","697"),("batch_internal_edges","696"),("batch_context_attachments","0"),
                ("batch_projection_mutations","0"),("graphs_added","2"),("source_nodes","26598"),("fragment_calls","1")):
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"merge_subdag",key,value),config,BINDING)

    def test_nested_selector_alternative_active_and_outer_timers_not_double_added(self):
        config=CONFIG|dict(arm="direct");campaign.audit_stdout(packet(config),config,BINDING)
        for key,value in (("subdag_selection_ns","31"),("subdag_alternative_ns","101"),("subdag_selection_scratch_bytes","600001"),
                ("batch_total_ns","269"),("batch_local_ns","401"),("total_ns","709"),("add_attempt_ns","101")):
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"merge_subdag",key,value),config,BINDING)
        current=packet(config);current["native_measurements"]["process_wall_seconds"]="0.000001"
        with self.assertRaises(ValueError):campaign.audit_stdout(current,config,BINDING)

    def test_checked_two_common_rows_one_stage_row_no_phantom_quota(self):
        config=CONFIG|dict(arm="direct")
        for tag,key,value,name,occurrence in (("merge_subdag","handle","3:1",None,0),
                ("merge_subdag","reserved_bytes",str(1152*campaign.MIB),None,0),
                ("merge_subdag_input","source","1:1",None,0),("merge_subdag_input","source","2:1",None,1),
                ("merge_subdag_input","added","0",None,1),("merge_subdag_input","add_ns","249",None,1),
                ("merge_subdag_fragment","source","2:1",None,0),("merge_subdag_fragment","index","1",None,0),
                ("merge_subdag_fragment","staged","0",None,0),("merge_subdag_fragment","attached","0",None,0),
                ("validated","reserved_bytes",str(768*campaign.MIB),None,0),("object","budget","private","source",0),
                ("objects","private_reserved_bytes",str(128*campaign.MIB),None,0)):
            with self.subTest(tag=tag,key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,tag,key,value,name,occurrence),config,BINDING)

    def test_all_survivor_work_unsigned_schema_and_owned_source_free_sample(self):
        config=CONFIG|dict(arm="direct")
        for key in campaign.VALIDATION_FIELDS:
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"validation_job",key,"9999999","joined",1),config,BINDING)
        for value in ("-1","nan","1.0","１２",str(1<<64)):
            with self.subTest(value=value),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"merge_subdag","subdag_source_edge",value),config,BINDING)
        for tag,key,value,name in (("sample_batch","source","3:1","probe"),("sample_job","handle","0:1","probe_0"),
                ("dropped","handle","0:1","probe_0"),("object","nodes","1","probe_0")):
            with self.subTest(tag=tag,key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,tag,key,value,name),config,BINDING)
        current=packet(config);campaign.audit_invocation(current,current["command"],current["stdin"]);current["stdin_sha256"]="changed"
        with self.assertRaises(ValueError):campaign.audit_invocation(current,current["command"],current["stdin"])

    def run_main(self,root,failure=None):
        output=root/"epoch.tsv";workload=root/"larch3";runner=root/"measure";source=root/"source.pb"
        for path in (workload,runner,source):path.write_bytes(b"synthetic")
        calls=[]
        def invoked(command,runner,stdin,timeout,address_space):
            arm="direct" if "merge_subdag(" in stdin else "reference"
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
            self.assertEqual(campaign.main(),1 if failure else 0);self.assertEqual(run.call_count,1 if failure else 2)
            original=Path(str(output)+".manifest.json").read_bytes()
            self.assertEqual(campaign.main(),1);self.assertEqual(run.call_count,1 if failure else 2)
            self.assertEqual(Path(str(output)+".manifest.json").read_bytes(),original)
        with gzip.open(str(output)+".runs.jsonl.gz","rt") as stream:raw=[json.loads(text) for text in stream]
        return json.loads(Path(str(output)+".manifest.json").read_text()),raw,calls

    def test_main_two_only_original_before_checker_no_retry_redraw_or_overwrite(self):
        for failure in (None,"native","checker","timeout"):
            with self.subTest(failure=failure),tempfile.TemporaryDirectory() as temporary:
                root=Path(temporary);manifest,raw,calls=self.run_main(root,failure)
                self.assertEqual((manifest["raw_records"],len(raw)),(1,1) if failure else (2,2))
                self.assertEqual(manifest["status"],"failed" if failure else "complete")
                self.assertTrue(raw[0]["stdin"] and raw[0]["stdout"])
                self.assertEqual(manifest["raw_identity"],campaign.identity(Path(str(root/"epoch.tsv")+".runs.jsonl.gz")))
                if failure:self.assertFalse((root/"epoch.tsv").exists());self.assertTrue((root/"epoch.tsv.failure.json").exists())
                else:self.assertEqual(calls,campaign.CONFIGURATIONS);self.assertEqual(len((root/"epoch.tsv").read_text().splitlines()),3)


if __name__=="__main__":unittest.main()
