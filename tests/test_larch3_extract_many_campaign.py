"""Synthetic C54 checker regressions, NOT native/biological proof."""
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
import benchmark_larch3_extract_many as campaign
from test_larch3_fragment_fitch_campaign import packet as previous_fixture, line, BINDING, CONFIG


def packet(config=CONFIG):
    p=previous_fixture(config);old=[campaign.parse_response(l) for l in p["stdout"].splitlines()];singles=[r[2] for r in old if r[0]=="extracted"]
    batch={k:singles[0][k] for k in campaign.BATCH_FIELDS if k in singles[0]};batch.update(count=3,published=3,reserved_bytes=1056*campaign.MIB,total_ns=550)
    rows=[line("extract_many","frag",**batch)]
    for i,x in enumerate(singles):
        j={k:x.get(k,0) for k in campaign.EXTRACT_JOB_FIELDS};j.update(input=i,problem=0,problem_offset=0)
        rows.append(line("extract_job",f"frag_{i}",**j))
    lines=[];inserted=False
    for tag,name,fields in old:
        if tag=="extracted":
            if not inserted:lines.extend(rows);inserted=True
            continue
        if name in ("frag0","frag1","frag2"):name="frag_"+name[-1]
        if tag=="fitch_job":fields["source_ua_score"]="1"
        lines.append(line(tag,name,**fields))
    p["stdout"]="\n".join(lines)+"\n";return p


def corrupt(kind,key,value,name=None,occurrence=0):
    p=packet();lines=p["stdout"].splitlines()
    for i,l in enumerate(lines):
        tag,who,fields=campaign.parse_response(l)
        if tag==kind and (name is None or who==name):
            if occurrence:occurrence-=1;continue
            fields[key]=value;lines[i]=line(tag,who,**fields);break
    else:raise AssertionError("bad synthetic mutation")
    p["stdout"]="\n".join(lines)+"\n";return p


class ExtractManyCheckerTests(unittest.TestCase):
    def test_one_atlas_four_child_frozen_19_command_recipe(self):
        r=campaign.fixed_recipe();self.assertEqual((r["children"],r["workspace_effects"],r["stdout_lines"],r["extraction_calls"],r["fresh_source_atlases"],r["extraction_jobs"]),(4,19,50,1,1,3))
        self.assertEqual(r["batch_extract_admission_bytes"],1056*campaign.MIB);self.assertEqual(r["inventory_graph_counts"],[8,8,3,0])
        self.assertEqual((len(campaign.BATCH_FIELDS),len(campaign.EXTRACT_JOB_FIELDS),len(campaign.MEASUREMENT_FIELDS)),(22,38,20))
        self.assertTrue(all(r[k]==0 for k in ("pb_exports","state_exports","script_exports","warmups","retries","preparation_children","history_walks","runs_20B")))

    def test_real_source_command_names_policy_and_bounds(self):
        source=campaign.stdin_source("source.pb");self.assertEqual(len(source.splitlines()),19)
        self.assertIn("extract_many(frag,parent_0,12,13,15);",source);self.assertIn("fitch(assigned,frag_0,frag_1,frag_2);",source)
        self.assertNotIn("extract(",source);self.assertNotIn("save(",source);self.assertLess(source.index("drop(frag_2)"),source.rindex("validate("))
        command=campaign.cli_command("larch3",CONFIG)
        for k,v in (("fitch-genome-access","stream-bulk"),("fitch-emission","journal"),("output-bytes",str(128*campaign.MIB)),("controller-bytes",str(32*campaign.MIB))):self.assertEqual(command[command.index("--"+k)+1],v)

    def test_all_configs_50_lines_independent_kinds_and_exact_signature_string(self):
        for config in campaign.CONFIGURATIONS:
            p=packet(config);self.assertEqual(len(p["stdout"].splitlines()),50);proof=campaign.audit_stdout(p,config,BINDING)
            self.assertEqual([r["graphs"] for r in proof["inventories"]],["8","8","3","0"]);self.assertEqual(proof["science"]["selection_signature"],"18292765387683707212")
            self.assertTrue(all(g["kind"]=="anchored_fragment" for g in proof["graphs"][2]));self.assertEqual(proof["inventories"][-1]["main_owned_bytes"],"20")

    def test_shared_atlas_timing_count_and_controller_exactness(self):
        for key,value in (("source_slot","0"),("source_generation","2"),("count","4"),("published","2"),("reserved_bytes",str(800*campaign.MIB)),
                ("atlas_prepared","0"),("cancelled","1"),("atlas_nodes","697"),("atlas_edges","696"),("atlas_leaves","516"),("atlas_index_bytes","1"),
                ("controller_current_bytes","1"),("controller_limit_bytes","1"),("controller_peak_bytes","425567"),("controller_allocations","0")):
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt("extract_many",key,value,"frag"),CONFIG,BINDING)

    def test_per_output_anchor_ids_intervals_boundaries_counts_stages_and_problems(self):
        for key,value in (("input","1"),("handle_slot","3"),("handle_generation","2"),("source_node","8"),("source_parent","4"),("source_edge","10"),
                ("preorder_begin","72"),("preorder_end","770"),("subtree_nodes","697"),("subtree_leaves","515"),("boundary_entries","0"),
                ("extraction_nodes","696"),("extraction_edges","695"),("extraction_leaves","515"),("output_mutations","1056"),("output_alleles","1056"),
                ("anchor_prepared","0"),("extracted","0"),("verified","0"),("published","0"),("cancelled","1"),("problem","1"),("problem_offset","1")):
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt("extract_job",key,value,"frag_0"),CONFIG,BINDING)

    def test_shared_metrics_are_not_duplicated_per_job_or_fake_summed(self):
        proof=campaign.audit_stdout(packet(),CONFIG,BINDING);row=campaign.measurement_row(CONFIG,packet(),proof)
        self.assertEqual((row["atlas_prepare_ns"],row["extract_batch_ns"]),("40","550"));self.assertNotIn("atlas_prepare_total_ns",row)
        self.assertNotIn("extracts",proof);self.assertEqual(len(proof["extraction_jobs"]),3)
        for key in ("atlas_nodes","atlas_prepare_ns","controller_peak_bytes","output_nodes","output_edges"):
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt("extract_job",key,"1","frag_0"),CONFIG,BINDING)
        for kind,key,value,name in (("extract_many","atlas_total_ns","19","frag"),("extract_many","atlas_prepare_ns","29","frag"),
                ("extract_many","total_ns","504","frag"),("extract_job","extraction_total_ns","89","frag_0"),("extract_job","extract_ns","89","frag_0")):
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(kind,key,value,name),CONFIG,BINDING)

    def test_output_private_peaks_copies_current_corrobation_and_unused_workspace(self):
        proof=campaign.audit_stdout(packet(),CONFIG,BINDING);self.assertEqual(proof["extraction_jobs"][0]["extraction_workspace_bytes"],"0")
        for key,value in (("output_current_bytes","41"),("output_limit_bytes","1"),("output_peak_bytes","39"),("output_scratch_peak_bytes","71"),
                ("output_allocations","0"),("extraction_payload_copied_bytes","26"),("extraction_workspace_bytes","71")):
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt("extract_job",key,value,"frag_0"),CONFIG,BINDING)

    def test_downstream_Fitch_kinds_work_capacity_and_immutable_inventory_stay_strict(self):
        for kind,key,value,name,occurrence in (("fitch","workers_used","3","assigned",0),("fitch","peak_active_job_lifetimes","4","assigned",0),
                ("fitch_job","source","1:1","assigned_0",0),("fitch_job","score","1058","assigned_0",0),("fitch_job","dp_passes","2","assigned_0",0),
                ("object","kind","fitch_tree","assigned_0",2),("object","private_owned_bytes","41","frag_0",0),("objects","inspections","1",None,1)):
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(kind,key,value,name,occurrence),CONFIG,BINDING)

    def test_Fitch_input_score_is_bound_to_actual_extracted_records_not_cross_config_agreement(self):
        for config in campaign.CONFIGURATIONS:
            p=packet(config);lines=[]
            for text in p["stdout"].splitlines():
                tag,name,fields=campaign.parse_response(text)
                if tag=="fitch_job":fields["source_score"]=str(int(fields["source_score"])+7)
                lines.append(line(tag,name,**fields))
            p["stdout"]="\n".join(lines)+"\n"
            with self.subTest(config=config),self.assertRaises(ValueError):campaign.audit_stdout(p,config,BINDING)
        # These UA costs are benchmark endpoint facts, NOT the 31-entry
        # inherited boundary genome size and NOT a generic record-count rule.
        self.assertEqual(campaign.CANONICAL_FRAGMENT_ENDPOINTS,((1057,1),(1259,1),(136,1)))
        for i in range(3):
            for wrong in ("0","2","31"):
                with self.subTest(job=i,source_ua=wrong),self.assertRaises(ValueError):
                    campaign.audit_stdout(corrupt("fitch_job","source_ua_score",wrong,f"assigned_{i}"),CONFIG,BINDING)

    def test_survivor_validator_role_work_current_admission_and_all_input_drops(self):
        for field in campaign.VALIDATION_FIELDS:
            with self.subTest(field=field),self.assertRaises(ValueError):campaign.audit_stdout(corrupt("validation_job",field,"999","assigned_0",1),CONFIG,BINDING)
        for kind,key,value,name in (("validated","workers_used","4",None),("validated","native_aggregate_reserved_bytes","1",None),
                ("dropped","workspace_owned_bytes","621","source"),("dropped","workspace_owned_bytes","480","parent_0"),("dropped","reserved_bytes","1","frag_2")):
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(kind,key,value,name),CONFIG,BINDING)

    def test_strict_schema_unsigned_failure_prompt_and_actual_invocation(self):
        for bad in ("-1","nan","1.0","１２",str(1<<64)):
            with self.assertRaises(ValueError):campaign.audit_stdout(corrupt("extract_job","source_node",bad,"frag_0"),CONFIG,BINDING)
        for change in (lambda p:p.update(stdout=p["stdout"]+"larch3> "),lambda p:p.update(stdout=p["stdout"].replace("atlas_nodes=13299","atlas_nodes=13299 atlas_nodes=13299",1)),lambda p:p.update(stderr="diagnostic")):
            p=packet();change(p)
            with self.assertRaises(ValueError):campaign.audit_stdout(p,CONFIG,BINDING)
        p=packet();campaign.audit_invocation(p,p["command"],p["stdin"])
        for k in ("command","stdin","stdin_sha256"):
            q=copy.deepcopy(p);q[k]="bad"
            with self.assertRaises(ValueError):campaign.audit_invocation(q,p["command"],p["stdin"])

    def test_whole_process_finite_and_disjoint_phases_no_positive_timer_gate(self):
        for value in ("nan","inf","-1","0.000001"):
            p=packet();p["native_measurements"]["process_wall_seconds"]=value
            with self.assertRaises(ValueError):campaign.audit_stdout(p,CONFIG,BINDING)
        p=packet();lines=[]
        for l in p["stdout"].splitlines():
            tag,name,fields=campaign.parse_response(l)
            if tag in ("extract_many","extract_job"):fields={k:("0" if k.endswith("_ns") else v) for k,v in fields.items()}
            lines.append(line(tag,name,**fields))
        p["stdout"]="\n".join(lines)+"\n";campaign.audit_stdout(p,CONFIG,BINDING)

    def run_main(self,root,failure=None):
        output=root/"epoch.tsv";workload=root/"larch3";runner=root/"measure";source=root/"source.pb"
        for p in (workload,runner,source):p.write_bytes(b"synthetic")
        def invoked(command,runner,stdin,timeout,address_space):
            config=dict(storage=command[command.index("--storage")+1],workers=int(command[command.index("--workers")+1]));p=packet(config)
            p.update(command=command,stdin=stdin,stdin_sha256=hashlib.sha256(stdin.encode()).hexdigest())
            if failure=="native":p.update(returncode=7,stderr="preserved original synthetic failure")
            if failure=="checker":p["stdout"]=p["stdout"].replace("atlas_prepared=1","atlas_prepared=0",1)
            self.assertEqual((timeout,address_space),(300,256<<30));return p
        argv=["checker","--workload",str(workload),"--runner",str(runner),"--input",str(source),"--output",str(output)]
        with patch.object(sys,"argv",argv),patch.object(campaign,"archived",side_effect=lambda p:Path(p).resolve()),patch.object(campaign,"build_identity",return_value={}),\
                patch.object(campaign,"source_identity",return_value=dict(commit="synthetic",source_sha256={})),patch.object(campaign,"input_binding",return_value=BINDING|dict(source=campaign.identity(source),parent_sample_count=1,parent_sample_id=12)),\
                patch.object(campaign,"run_with_input",side_effect=invoked) as run:
            self.assertEqual(campaign.main(),1 if failure else 0);self.assertEqual(run.call_count,1 if failure else 4)
            previous=Path(str(output)+".manifest.json").read_bytes();self.assertEqual(campaign.main(),1);self.assertEqual(run.call_count,1 if failure else 4)
            self.assertEqual(Path(str(output)+".manifest.json").read_bytes(),previous)
        with gzip.open(str(output)+".runs.jsonl.gz","rt") as stream:records=[json.loads(l) for l in stream]
        return json.loads(Path(str(output)+".manifest.json").read_text()),records

    def test_four_synthetic_children_no_native_calls_or_artifacts(self):
        with tempfile.TemporaryDirectory() as temporary:
            root=Path(temporary);m,raw=self.run_main(root);self.assertEqual((m["status"],m["raw_records"],len(raw)),("complete",4,4))
            self.assertEqual(len((root/"epoch.tsv").read_text().splitlines()),5);self.assertEqual(len(list(root.glob("*.pb"))),1)
            self.assertTrue(all("extraction_batch" in o and len(o["extraction_jobs"])==3 and "extracts" not in o for o in m["observations"]))
            self.assertTrue(all(isinstance(o["science"]["selection_signature"],str) for o in m["observations"]))

    def test_original_native_and_checker_failures_flushed_before_checks_no_retry(self):
        for failure in ("native","checker"):
            with self.subTest(failure=failure),tempfile.TemporaryDirectory() as temporary:
                root=Path(temporary);m,raw=self.run_main(root,failure);self.assertEqual((m["status"],m["raw_records"],len(raw)),("failed",1,1))
                self.assertEqual(raw[0]["returncode"],7 if failure=="native" else 0);self.assertTrue(raw[0]["stdin"] and raw[0]["stdout"])
                self.assertFalse((root/"epoch.tsv").exists());self.assertTrue((root/"epoch.tsv.failure.json").exists())


if __name__=="__main__":unittest.main()
