"""Synthetic Campaign62 host controls; independent native tests own science."""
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
import benchmark_larch3_merge_fragments_final as campaign
from test_larch3_merge_fragments_campaign import packet as ordered_fixture, line, BINDING, CONFIG


def packet(config=None):
    config=config or CONFIG|dict(arm="final")
    original=ordered_fixture(config|dict(arm="batch"))
    if config["arm"]=="final":
        result=[]
        for text in original["stdout"].splitlines():
            tag,name,fields=campaign.parse_response(text)
            if tag=="merge_fragments":
                row={key:fields[key] for key in campaign.COMMON_FIELDS}
                row.update({key:0 for key in campaign.BATCH_FIELDS})
                row.update(total_ns=1000,batch_attempted=1,batch_complete=1,batch_count=3,batch_stage_attempted=3,
                    batch_staged=3,batch_attach_attempted=3,batch_attached=3,batch_final_prefix_nodes=13299,
                    batch_total_ns=400,batch_setup_ns=10,batch_validation_ns=30,batch_local_ns=100,
                    batch_context_ns=100,batch_statistics_ns=20,batch_local_nodes=2088,batch_internal_edges=2085,
                    batch_context_attachments=3,batch_context_node_scans=39894,batch_context_partition_probes=60000,
                    batch_projection_edges=2088,batch_projection_mutations=3171,batch_projection_alleles=3171,
                    batch_projection_shared_updates=3171)
                result.append(line("merge_fragments_final",name,**row))
            elif tag=="merge_fragments_input":
                result.append(line("merge_fragments_final_input",name,**fields))
                if int(fields["index"])==3:
                    for index in range(3):
                        result.append(line("merge_fragments_final_fragment",name,index=index,source="2:1",stage_attempted=1,
                            staged=1,attach_attempted=1,attached=1,problem=0,problem_offset=0,stage_ns=60,attach_ns=40))
            else:result.append(text)
        original["stdout"]="\n".join(result)+"\n"
    source=campaign.stdin_source("canonical.pb",config["arm"])
    original.update(command=campaign.cli_command(Path("larch3"),config),stdin=source,stdin_sha256=hashlib.sha256(source.encode()).hexdigest())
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


class FinalFragmentCheckerTests(unittest.TestCase):
    def test_exact_eight_children_same_owner_snapshot_recipe_no_old_materialization_claim(self):
        recipe=campaign.fixed_recipe()
        self.assertEqual((recipe["children"],len(campaign.CONFIGURATIONS),recipe["workspace_effects"],recipe["snapshot_count"]),(8,8,21,1))
        self.assertEqual(recipe["stdout_lines"],dict(ordered=45,final=48))
        for arm,command in (("ordered","merge_fragments"),("final","merge_fragments_final")):
            source=campaign.stdin_source("canonical.pb",arm)
            self.assertEqual(len(source.splitlines()),21)
            self.assertIn(command+"(joined,source,frag_0,frag_0,frag_0);",source)
            self.assertIn("sample_batch(parent,source,1979,12,1);",source)
            self.assertLess(source.index("drop(frag_0)"),source.index("sample_batch(probe"))
            for text in ("tmp0","tmp1","save(","fitch(","spr("):self.assertNotIn(text,source)
        self.assertEqual((len(campaign.FINAL_FIELDS),len(campaign.INPUT_FIELDS),len(campaign.FRAGMENT_FIELDS)),(77,7,10))
        self.assertTrue(all(recipe[key]==0 for key in ("pb_exports","state_exports","script_exports","warmups","preparation_children","retries","history_walks","runs_20B","fitch_jobs","spr_jobs")))
        self.assertEqual(recipe["merge_admission_bytes"],1152*campaign.MIB)
        self.assertEqual(recipe["validation_admission_bytes"],[n*campaign.MIB for n in (960,704,704)])

    def test_direct_canonical_input_no_historical_or_native_acquisition(self):
        with patch.object(campaign.ordered.single,"input_binding",return_value=BINDING) as binding:
            result=campaign.input_binding(Path("canonical.pb"))
        binding.assert_called_once_with(Path("canonical.pb"))
        self.assertEqual(result["fragment_arguments"],["frag_0"]*3)

    def test_all_eight_configurations_separate_native_contracts_same_copied_science_and_owners(self):
        reference=None
        for config in campaign.CONFIGURATIONS:
            raw=packet(config);proof=campaign.audit_stdout(raw,config,BINDING)
            self.assertEqual(len(raw["stdout"].splitlines()),48 if config["arm"]=="final" else 45)
            self.assertEqual([int(row["graphs"]) for row in proof["inventories"]],[3,4,4,1,2,1,0])
            self.assertEqual(proof["graphs"][-2],proof["graphs"][-3][:1])
            self.assertEqual(proof["graphs"][-2][0]["handle"],"0:2")
            compare=campaign.comparison(proof)
            if reference is None:reference=compare
            self.assertEqual(compare,reference)
            final=config["arm"]=="final"
            self.assertEqual(len(proof["staged_fragments"]),3 if final else 0)
            self.assertEqual("batch_count" in proof["merge_science"],final)
            self.assertEqual("fragment_calls" in proof["merge_science"],not final)
            row=campaign.measurement_row(config,raw,proof)
            self.assertFalse(set(campaign.MEASUREMENT_FIELDS)-set(row))
            self.assertEqual(row["snapshot_count"],1);self.assertEqual(int(row["context_node_scans"]),39894)
            self.assertEqual(row["final_stage_active_ns"],180 if final else 0)
            self.assertEqual(row["final_attach_active_ns"],120 if final else 0)
            self.assertEqual(int(row["final_batch_ns"])>0,final)
            self.assertEqual(int(row["ordered_fragment_attempt_ns"])>0,not final)

    def test_new_batch_progress_work_final_prefix_and_legacy_keys_not_reinterpreted(self):
        config=CONFIG|dict(arm="final")
        for key,value in (("batch_attempted","0"),("batch_complete","0"),("batch_count","4"),("batch_stage_attempted","2"),
                ("batch_staged","2"),("batch_attach_attempted","2"),("batch_attached","2"),("batch_final_prefix_nodes","13298"),
                ("batch_problem","1"),("batch_problem_offset","1"),("batch_local_nodes","696"),("batch_internal_edges","695"),
                ("batch_context_attachments","1"),("batch_context_node_scans","13298"),("batch_context_partition_probes","0"),
                ("batch_projection_edges","696"),("batch_projection_mutations","1057"),("batch_projection_alleles","1057"),
                ("batch_projection_copied_builds","1"),("graphs_added","3"),("add_calls","3"),("fragment_calls","3")):
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"merge_fragments_final",key,value),config,BINDING)
        config=CONFIG|dict(arm="ordered")
        with self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"merge_fragments","batch_count","3"),config,BINDING)

    def test_every_staged_and_attached_row_and_copied_common_input_agree(self):
        config=CONFIG|dict(arm="final")
        for occurrence in range(3):
            for key,value in (("index","3"),("source","1:1"),("stage_attempted","0"),("staged","0"),("attach_attempted","0"),
                    ("attached","0"),("problem","1"),("problem_offset","1"),("stage_ns","61"),("attach_ns","41")):
                with self.subTest(row=occurrence,key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"merge_fragments_final_fragment",key,value,occurrence=occurrence),config,BINDING)
        for occurrence in range(4):
            for key,value in (("index","4"),("source","1:1"),("attempted","0"),("added","0"),("problem","1")):
                with self.subTest(row=occurrence,key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"merge_fragments_final_input",key,value,occurrence=occurrence),config,BINDING)

    def test_disjoint_active_work_envelopes_without_double_counting_phases(self):
        config=CONFIG|dict(arm="final")
        # Phases260 plus active300 exceeds total400 if wrongly double-counted;
        # both are contained individually and active+statistics320 fits.
        campaign.audit_stdout(packet(config),config,BINDING)
        for key,value in (("batch_total_ns","319"),("batch_local_ns","401"),("total_ns","709"),("add_attempt_ns","101")):
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"merge_fragments_final",key,value),config,BINDING)
        current=packet(config);current["native_measurements"]["process_wall_seconds"]="0.000001"
        with self.assertRaises(ValueError):campaign.audit_stdout(current,config,BINDING)

    def test_all_survivor_work_unsigned_schema_and_ABA_source_free_descendant(self):
        for arm in ("ordered","final"):
            config=CONFIG|dict(arm=arm)
            for key in campaign.VALIDATION_FIELDS:
                with self.subTest(arm=arm,key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"validation_job",key,"9999999","joined",1),config,BINDING)
            for tag,key,value,name in (("sample_batch","source","0:1","probe"),("sample_job","handle","0:1","probe_0"),
                    ("object","private_owned_bytes","1","joined"),("dropped","handle","0:1","probe_0")):
                with self.subTest(arm=arm,key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,tag,key,value,name),config,BINDING)
        config=CONFIG|dict(arm="final")
        for value in ("-1","nan","1.0","１２",str(1<<64)):
            with self.subTest(value=value),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"merge_fragments_final","batch_count",value),config,BINDING)
        current=packet(config);campaign.audit_invocation(current,current["command"],current["stdin"]);current["stdin_sha256"]="changed"
        with self.assertRaises(ValueError):campaign.audit_invocation(current,current["command"],current["stdin"])

    def run_main(self,root,failure=None):
        output=root/"epoch.tsv";workload=root/"larch3";runner=root/"measure";source=root/"source.pb"
        for path in (workload,runner,source):path.write_bytes(b"synthetic")
        calls=[]
        def invoked(command,runner,stdin,timeout,address_space):
            arm="final" if "merge_fragments_final(" in stdin else "ordered"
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

    def test_main_exact_eight_archives_original_before_check_no_retry_or_overwrite(self):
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
