"""Synthetic validator-checker regressions, NOT native/biological oracles."""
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
import benchmark_larch3_validate as campaign

BINDING=dict(nodes=13299,edges=13298,mutations=17054,source_alleles=17054,leaves=9984)
CONFIG=dict(storage="chain",workers=4)


def line(tag,name=None,**values):
    return " ".join([tag]+([name] if name is not None else [])+[f"{k}={v}" for k,v in values.items()])


def packet(config=CONFIG):
    lines=[line("loaded","source",handle="0:1",loads=1)]
    batch={k:0 for k in campaign.SUMMARY_FIELDS};batch.update(seed=1979,start=12,count=4,published=4,reserved_bytes=1056*campaign.MIB,source_prepared=1,
        workers_requested=config["workers"],workers_used=config["workers"],submitted=4,succeeded=4,native_aggregate_reserved_bytes=512*campaign.MIB+100,
        native_owned_live_bytes=320,native_owned_peak_upper_bound_bytes=400,source_prepare_ns=100,batch_prepare_ns=100,batch_ns=10000,total_ns=10300,
        controller_limit_bytes=32*campaign.MIB,controller_peak_bytes=50,controller_allocations=3)
    lines.append(line("sample_batch","out",source="0:1",**batch))
    for i in range(4):
        job={k:0 for k in campaign.JOB_FIELDS};job.update(status=2,selected_nodes=BINDING["nodes"],selected_edges=BINDING["edges"],selected_mutations=BINDING["mutations"],
            selected_alleles=BINDING["source_alleles"],clades=BINDING["edges"],source_edges_examined=BINDING["edges"],selection_signature="18292765387683707212",
            workspace_bytes=20,payload_copied_bytes=10,plan_ns=100,emit_ns=100,genome_ns=100,finalize_ns=100,sampling_ns=500,
            validation_nodes=BINDING["nodes"],validation_edges=BINDING["edges"],validation_clades=BINDING["edges"],validation_leaves=BINDING["leaves"],
            semantics_ns=100,embedding_ns=100,validation_ns=200,output_limit_bytes=128*campaign.MIB,output_current_bytes=30,output_peak_bytes=40,
            output_scratch_peak_bytes=20,output_allocations=4,output_tracked_copy_bytes=25)
        lines.append(line("sample_job",f"out_{i}",id=12+i,handle=f"{1+i}:1",**job))
    def inventory(names):
        n=sum(name!="source" for name in names);main=200 if "source" in names else 20
        values=dict(graphs=len(names),has_run=0,main_owned_bytes=main,main_reserved_bytes=512*campaign.MIB,private_owned_bytes=30*n,
            private_reserved_bytes=128*campaign.MIB*n,run_owned_bytes=0,run_reserved_bytes=0,owned_bytes=main+30*n,
            reserved_bytes=(512+128*n)*campaign.MIB,aggregate_limit_bytes=2048*campaign.MIB,loads=1,inspections=0)
        lines.append(line("objects",**values))
        for name in names:
            private=name!="source";slot=int(name[-1])+1 if private else 0
            fields=dict(handle=f"{slot}:1",kind="sampled_tree" if private else "loaded_dag",nodes=BINDING["nodes"],edges=BINDING["edges"],
                mutations=BINDING["mutations"],load=0 if private else 1,budget="private" if private else "main")
            if private:fields.update(private_owned_bytes=30,private_reserved_bytes=128*campaign.MIB)
            lines.append(line("object",name,**fields))
    def validate(names):
        count=len(names);s={k:0 for k in campaign.VALIDATION_SUMMARY_FIELDS};current=290 if count==4 else 30
        s.update(count=count,workers_requested=config["workers"],workers_used=min(count,config["workers"]),submitted=count,succeeded=count,
            peak_active_job_lifetimes=min(count,config["workers"]),reserved_bytes=(1056+32*count)*campaign.MIB,
            native_aggregate_reserved_bytes=current+count*32*campaign.MIB+100,control_bytes=100,total_ns=300,prepare_ns=50,batch_ns=200,
            controller_limit_bytes=32*campaign.MIB,controller_peak_bytes=150,controller_allocations=3)
        lines.append(line("validated",**s))
        for i,name in enumerate(names):
            job={k:0 for k in campaign.VALIDATION_JOB_FIELDS};source=name=="source"
            job.update(input=i,source_slot=0 if source else int(name[-1])+1,source_generation=1,status=2,validation_ns=100,
                scratch_limit_bytes=32*campaign.MIB,scratch_peak_bytes=160,scratch_tagged_peak_bytes=128,scratch_allocations=3,
                tree_fast_path=1,nodes_checked=BINDING["nodes"],edges_checked=BINDING["edges"],genome_branch_visits=201 if source else 101,
                genome_leaf_visits=102,genome_shared_subtrees_skipped=103,genome_shared_entries_skipped=104)
            lines.append(line("validation_job",name,**job))
    names=["source"]+[f"out_{i}" for i in range(4)]
    inventory(names);validate(names[:4]);validate(["out_3"]);inventory(names)
    lines.append(line("dropped","source",handle="0:1",retained_graphs=4,loads=1,workspace_owned_bytes=140,reserved_bytes=1024*campaign.MIB))
    validate(["out_3"]);inventory(names[1:])
    for i in range(4):lines.append(line("dropped",f"out_{i}",handle=f"{1+i}:1",retained_graphs=3-i,loads=1,
        workspace_owned_bytes=20+30*(3-i),reserved_bytes=(512+128*(3-i))*campaign.MIB))
    inventory([])
    return dict(returncode=0,timed_out=False,command=["synthetic-only"],stdin="synthetic",stdin_sha256=hashlib.sha256(b"synthetic").hexdigest(),
        stdout="\n".join(lines)+"\n",stderr="",native_measurements=dict(process_wall_seconds="0.1",peak_rss_kib="100",user_seconds="0.07",system_seconds="0.02"))


def corrupt(kind,key,value,name=None,occurrence=0):
    result=packet();lines=result["stdout"].splitlines()
    for i,text in enumerate(lines):
        found,who,fields=campaign.parse_response(text)
        if found==kind and (name is None or who==name):
            if occurrence:occurrence-=1;continue
            fields[key]=value;lines[i]=line(found,who,**fields);break
    else:raise AssertionError("bad synthetic mutation")
    result["stdout"]="\n".join(lines)+"\n";return result


class ValidationCheckerTests(unittest.TestCase):
    def test_fixed_four_children_six_validators_no_export_recipe(self):
        r=campaign.fixed_recipe();self.assertEqual((r["children"],r["workspace_effects"],r["validation_counts"],r["validation_jobs"]),(4,15,[4,1,1],6))
        self.assertEqual((r["objects_graph_counts"],r["loads"],r["inspections"]),([5,5,4,0],1,0))
        self.assertTrue(all(r[k]==0 for k in ("pb_exports","state_exports","script_exports","warmups","retries","preparation_children","history_walks","runs_20B")))
        self.assertEqual((r["timeout_seconds"],r["address_space_bytes"]),(300,256<<30))
        self.assertEqual((r["validation_four_admission_bytes"],r["validation_single_admission_bytes"]),(1184*campaign.MIB,1088*campaign.MIB))
        self.assertEqual(len(campaign.VALIDATION_FIELDS),15);self.assertEqual(len(campaign.MEASUREMENT_FIELDS),20)

    def test_actual_literal_stdin_command_and_every_explicit_budget(self):
        text=campaign.stdin_source('/tmp/a"b\\c.pb');self.assertEqual(len(text.splitlines()),15);self.assertEqual(text.count("validate("),3)
        self.assertIn('load(source,"/tmp/a\\"b\\\\c.pb");',text);self.assertNotIn("save(",text);self.assertNotIn("const ",text)
        self.assertLess(text.index("drop(source)"),text.rindex("validate(out_3)"));self.assertTrue(text.endswith("objects;\nquit;\n"))
        cmd=campaign.cli_command("larch3",CONFIG)
        for flag,mib in (("memory",512),("parser",16),("controller",32),("score",32),("output",128),("aggregate",2048)):
            self.assertEqual(cmd[cmd.index("--"+flag+"-bytes")+1],str(mib*campaign.MIB))
        self.assertNotIn("--script",cmd);self.assertNotIn("--stay",cmd)

    def test_all_configs_actual_reports_inventories_and_exact_u64_string(self):
        for config in campaign.CONFIGURATIONS:
            proof=campaign.audit_stdout(packet(config),config,BINDING)
            self.assertEqual([s["graphs"] for s in proof["inventories"]],["5","5","4","0"])
            self.assertTrue(all(s["loads"]=="1" and s["inspections"]=="0" for s in proof["inventories"]))
            self.assertEqual([len(v[1]) for v in proof["validations"]],[4,1,1]);self.assertEqual(proof["inventories"][-1]["main_owned_bytes"],"20")
            self.assertEqual(proof["science"][0]["selection_signature"],"18292765387683707212")
            row=campaign.measurement_row(config,packet(config),proof)
            self.assertEqual((row["validation_entered"],row["validation_nodes_checked"],row["validation_edges_checked"]),(6,79794,79788))

    def test_source_vs_sample_representation_work_is_not_forced_equal(self):
        proof=campaign.audit_stdout(packet(),CONFIG,BINDING)
        self.assertNotEqual(proof["validation_work"][0][0],proof["validation_work"][0][1])
        self.assertEqual(proof["validation_work"][1],proof["validation_work"][2])
        with self.assertRaises(ValueError):campaign.audit_stdout(corrupt("validation_job","genome_branch_visits","1","out_3",1),CONFIG,BINDING)
        for field in campaign.VALIDATION_FIELDS:
            if field.startswith("genome_"):
                with self.subTest(field=field),self.assertRaises(ValueError):campaign.audit_stdout(corrupt("validation_job",field,"999","out_0"),CONFIG,BINDING)

    def test_validation_status_order_identity_treefast_and_native_fields(self):
        cases=(("input","0"),("source_slot","0"),("source_generation","2"),("status","3"),("problem","1"),("problem_offset","1"),
            ("tree_fast_path","0"),("nodes_checked","1"),("edges_checked","1"))
        for key,value in cases:
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt("validation_job",key,value,"out_0"),CONFIG,BINDING)
        for key in campaign.VALIDATION_FIELDS[3:11]:
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt("validation_job",key,"1","out_0"),CONFIG,BINDING)

    def test_validation_private_total_and_scratch_peaks_are_distinct(self):
        campaign.audit_stdout(packet(),CONFIG,BINDING) # Total160 != scratch-tagged128 is legitimate.
        for key,value in (("scratch_limit_bytes","1"),("scratch_current_bytes","1"),("scratch_peak_bytes","0"),
                ("scratch_tagged_peak_bytes","161"),("scratch_allocations","0"),("validation_ns","201")):
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt("validation_job",key,value,"out_0"),CONFIG,BINDING)

    def test_validation_pool_observation_controller_reservations_and_timers(self):
        cases=(("count","3"),("workers_requested","1"),("workers_used","1"),("succeeded","3"),("failed","1"),("cancelled","1"),
            ("peak_active_job_lifetimes","0"),("peak_active_job_lifetimes","5"),("reserved_bytes","1"),("native_aggregate_reserved_bytes","1"),
            ("control_bytes","0"),("control_bytes","151"),("controller_current_bytes","1"),("controller_limit_bytes","1"),
            ("controller_peak_bytes",str(33*campaign.MIB)),("controller_scratch_peak_bytes","151"),("controller_allocations","0"),("total_ns","249"))
        for key,value in cases:
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt("validated",key,value),CONFIG,BINDING)
        # Effective single-input width is1 even when requested capacity is4.
        with self.assertRaises(ValueError):campaign.audit_stdout(corrupt("validated","workers_used","4",occurrence=1),CONFIG,BINDING)

    def test_validation_preserves_exact_inventory_and_surviving_private_owners(self):
        cases=(("objects","inspections","1",None,1),("objects","loads","2",None,1),("objects","owned_bytes","1",None,1),
            ("object","kind","loaded_dag","out_0",1),("object","private_owned_bytes","31","out_0",1),
            ("object","handle","0:2","source",1),("dropped","retained_graphs","3","source",0),
            ("dropped","workspace_owned_bytes","141","source",0),("dropped","reserved_bytes","1","out_0",0))
        for kind,key,value,name,occurrence in cases:
            with self.subTest(kind=kind,key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(kind,key,value,name,occurrence),CONFIG,BINDING)

    def test_sampling_science_and_output_owner_controls_are_still_checked(self):
        for kind,key,value,name in (("sample_batch","source","1:1","out"),("sample_batch","count","3","out"),
                ("sample_batch","controller_current_bytes","1","out"),("sample_batch","total_ns","1","out"),
                ("sample_job","id","13","out_0"),("sample_job","rng_draws","1","out_0"),("sample_job","selection_signature","1","out_0"),
                ("sample_job","output_current_bytes","31","out_0"),("sample_job","output_peak_bytes","1","out_0"),
                ("sample_job","workspace_bytes","0","out_0"),("sample_job","sampling_ns","1","out_0")):
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(kind,key,value,name),CONFIG,BINDING)

    def test_strict_schema_unsigned_values_order_extra_output_and_child_failures(self):
        for bad in ("-1","1.0","nan","１２",str(1<<64)):
            with self.subTest(bad=bad),self.assertRaises(ValueError):campaign.audit_stdout(corrupt("validation_job","nodes_checked",bad,"out_0"),CONFIG,BINDING)
        for change in (lambda p:p.update(stdout=p["stdout"]+"larch3> "),lambda p:p.update(stdout=p["stdout"].replace("count=4","count=4 count=4",1)),
                lambda p:p.update(stdout="\n".join(p["stdout"].splitlines()[1:])+"\n"),lambda p:p.update(stderr="diagnostic")):
            p=packet();change(p)
            with self.assertRaises(ValueError):campaign.audit_stdout(p,CONFIG,BINDING)
        for key in ("returncode","timed_out"):
            p=packet();p[key]=1
            with self.assertRaises(RuntimeError):campaign.audit_stdout(p,CONFIG,BINDING)

    def test_real_invocation_binding_finite_measurements_and_disjoint_native_attempts(self):
        p=packet();campaign.audit_invocation(p,p["command"],p["stdin"])
        for key in ("command","stdin","stdin_sha256"):
            q=copy.deepcopy(p);q[key]="bad"
            with self.assertRaises(ValueError):campaign.audit_invocation(q,p["command"],p["stdin"])
        for value in ("nan","inf","-1","0.000001"):
            q=copy.deepcopy(p);q["native_measurements"]["process_wall_seconds"]=value
            with self.assertRaises(ValueError):campaign.audit_stdout(q,CONFIG,BINDING)

    def run_main(self,root,failure=None):
        output=root/"epoch.tsv";workload=root/"larch3";runner=root/"measure";source=root/"source.pb"
        for p in (workload,runner,source):p.write_bytes(b"synthetic")
        binding=BINDING|{"source":campaign.identity(source)}
        def invoked(command,runner,stdin,timeout,address_space):
            config=dict(storage=command[command.index("--storage")+1],workers=int(command[command.index("--workers")+1]));result=packet(config)
            result.update(command=command,stdin=stdin,stdin_sha256=hashlib.sha256(stdin.encode()).hexdigest())
            if failure=="native":result.update(returncode=7,stderr="preserved original synthetic failure")
            if failure=="checker":result["stdout"]=result["stdout"].replace("tree_fast_path=1","tree_fast_path=0",1)
            self.assertEqual((timeout,address_space),(300,256<<30));return result
        argv=["checker","--workload",str(workload),"--runner",str(runner),"--input",str(source),"--output",str(output)]
        with patch.object(sys,"argv",argv),patch.object(campaign,"archived",side_effect=lambda p:Path(p).resolve()),patch.object(campaign,"build_identity",return_value={}),\
                patch.object(campaign,"source_identity",return_value=dict(commit="synthetic",source_sha256={})),patch.object(campaign,"input_binding",return_value=binding),\
                patch.object(campaign,"run_with_input",side_effect=invoked) as run:
            self.assertEqual(campaign.main(),1 if failure else 0);self.assertEqual(run.call_count,1 if failure else 4)
            saved=Path(str(output)+".manifest.json").read_bytes();self.assertEqual(campaign.main(),1);self.assertEqual(run.call_count,1 if failure else 4)
            self.assertEqual(Path(str(output)+".manifest.json").read_bytes(),saved)
        with gzip.open(str(output)+".runs.jsonl.gz","rt") as stream:records=[json.loads(l) for l in stream]
        return json.loads(Path(str(output)+".manifest.json").read_text()),records

    def test_four_synthetic_children_no_native_jobs_or_exports(self):
        with tempfile.TemporaryDirectory() as temporary:
            root=Path(temporary);manifest,records=self.run_main(root)
            self.assertEqual((manifest["status"],manifest["raw_records"],len(records)),("complete",4,4))
            self.assertEqual(len(manifest["observations"]),4);self.assertEqual(len((root/"epoch.tsv").read_text().splitlines()),5)
            self.assertFalse(list(root.glob("*.l3")));self.assertFalse(list(root.glob("*.tsv.failure.json")))
            self.assertTrue(all(isinstance(o["science"][0]["selection_signature"],str) for o in manifest["observations"]))

    def test_native_and_checker_original_failure_preserved_before_validation_no_retry(self):
        for failure in ("native","checker"):
            with self.subTest(failure=failure),tempfile.TemporaryDirectory() as temporary:
                root=Path(temporary);manifest,records=self.run_main(root,failure)
                self.assertEqual((manifest["status"],manifest["raw_records"],len(records)),("failed",1,1))
                self.assertEqual(records[0]["returncode"],7 if failure=="native" else 0)
                self.assertTrue(records[0]["stdin"] and records[0]["stdout"]);self.assertFalse((root/"epoch.tsv").exists())
                self.assertTrue((root/"epoch.tsv.failure.json").exists())


if __name__=="__main__":unittest.main()
