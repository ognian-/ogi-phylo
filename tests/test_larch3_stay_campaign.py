"""Synthetic CLI/checker regressions, NOT native execution or biology oracles."""
import copy
import gzip
import hashlib
import json
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import Mock, patch
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools"))
import benchmark_larch3_stay as campaign

BINDING=dict(nodes=13299,edges=13298,mutations=17054,source_alleles=17054,leaves=9984)
CONFIG=dict(storage="chain",workers=4)


def line(tag,name=None,**values):
    return " ".join([tag]+([name] if name is not None else [])+[f"{k}={v}" for k,v in values.items()])


def packet(config=CONFIG):
    lines=[line("loaded","source",handle="0:1",loads=1)]
    def inventory(names,inspections):
        n=sum(name!="source" for name in names);main=100 if names==["source"] else 20
        values=dict(graphs=len(names),has_run=0,main_owned_bytes=main,main_reserved_bytes=512*campaign.MIB,
            private_owned_bytes=30*n,private_reserved_bytes=128*campaign.MIB*n,run_owned_bytes=0,run_reserved_bytes=0,
            owned_bytes=main+30*n,reserved_bytes=(512+128*n)*campaign.MIB,aggregate_limit_bytes=2048*campaign.MIB,loads=1,inspections=inspections)
        lines.append(line("objects",**values))
        for name in names:
            private=name!="source";i=int(name[-1])+1 if private else 0
            fields=dict(handle=f"{i}:1",kind="sampled_tree" if private else "loaded_dag",nodes=BINDING["nodes"],edges=BINDING["edges"],mutations=BINDING["mutations"],load=0 if private else 1,budget="private" if private else "main")
            if private:fields.update(private_owned_bytes=30,private_reserved_bytes=128*campaign.MIB)
            lines.append(line("object",name,**fields))
    def saved(name):
        values={k:0 for k in campaign.SAVE_FIELDS};values.update(nodes=BINDING["nodes"],edges=BINDING["edges"],mutations=BINDING["mutations"],alleles=BINDING["source_alleles"],
            encoded_bytes=6,bytes_written=6,write_calls=1,buffer_bytes=65536,scratch_charge_bytes=65552,allocations=1,total_ns=100)
        lines.append(line("saved",name,handle="0:1" if name=="source" else f"{int(name[-1])+1}:1",**values))
    inventory(["source"],0)
    lines.append(line("stats","source",handle="0:1",nodes=BINDING["nodes"],edges=BINDING["edges"],mutations=BINDING["mutations"],workspace_owned_bytes=100,load=1,kind=0,reserved_bytes=512*campaign.MIB))
    saved("source")
    batch={k:0 for k in campaign.SUMMARY_FIELDS};batch.update(seed=1979,start=12,count=4,published=4,reserved_bytes=1056*campaign.MIB,source_prepared=1,
        workers_requested=config["workers"],workers_used=config["workers"],submitted=4,succeeded=4,native_aggregate_reserved_bytes=512*campaign.MIB+100,
        native_owned_live_bytes=240,native_owned_peak_upper_bound_bytes=400,source_prepare_ns=100,batch_prepare_ns=100,batch_ns=10000,total_ns=10300,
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
    saved("source");lines.append(line("dropped","source",handle="0:1",retained_graphs=4,loads=1,workspace_owned_bytes=140,reserved_bytes=1024*campaign.MIB))
    inventory([f"out_{i}" for i in range(4)],1)
    for i in range(4):saved(f"out_{i}")
    for i in range(4):lines.append(line("dropped",f"out_{i}",handle=f"{1+i}:1",retained_graphs=3-i,loads=1,workspace_owned_bytes=20+30*(3-i),reserved_bytes=(512+128*(3-i))*campaign.MIB))
    inventory([],1)
    return dict(returncode=0,timed_out=False,command=["synthetic-only"],stdin="synthetic",stdin_sha256=hashlib.sha256(b"synthetic").hexdigest(),
        stdout="\n".join(lines)+"\n",stderr="",native_measurements=dict(process_wall_seconds="0.1",peak_rss_kib="100",user_seconds="0.07",system_seconds="0.02"))


def corrupt(kind,key,value,name=None):
    result=packet();lines=result["stdout"].splitlines()
    for i,text in enumerate(lines):
        found,who,fields=campaign.response(text)
        if found==kind and (name is None or who==name):
            fields[key]=value;lines[i]=line(found,who,**fields);break
    else:raise AssertionError("bad synthetic mutation")
    result["stdout"]="\n".join(lines)+"\n";return result


class StayCheckerTests(unittest.TestCase):
    def test_exact_bounded_eight_actual_cli_recipe(self):
        r=campaign.fixed_recipe();self.assertEqual((r["children"],r["configurations"],r["mode_order"]),(8,4,["literal","stay"]))
        self.assertEqual((r["count"],r["logical_ids"],r["workspace_effects"],r["stdin_effects_after_setup"]),(4,[12,13,14,15],18,17))
        self.assertEqual((r["pb_exports"],r["pb_exports_per_child"],r["setup_files"],r["extra_stdin_files"]),(48,6,1,0))
        self.assertEqual((r["warmups"],r["retries"],r["history_walks"],r["runs_20B"],r["SPR"],r["Fitch"]),(0,0,0,0,0,0))
        self.assertEqual((r["timeout_seconds"],r["address_space_bytes"]),(300,256<<30))
        self.assertEqual({(c["storage"],c["workers"]) for c in campaign.CONFIGURATIONS},{("chain",1),("chain",4),("cdra",1),("cdra",4)})

    def test_real_cli_commands_and_explicit_stdin_recipe(self):
        setup=campaign.setup_source('/tmp/a"b\\c.pb');self.assertIn('const data="/tmp/a\\"b\\\\c.pb";',setup)
        self.assertTrue(setup.endswith("load(source,input);\n"));self.assertNotIn("quit",setup)
        for mode in campaign.MODES:
            command=campaign.cli_command("larch3",CONFIG,mode,"setup.l3");text=campaign.stdin_source(mode,"source.pb","/tmp/output")
            self.assertEqual("--stay" in command,mode=="stay");self.assertEqual(len(text.splitlines()),17 if mode=="stay" else 18)
            self.assertEqual(text.count("save("),6);self.assertEqual(text.count("sample_batch("),1);self.assertTrue(text.endswith("objects;\nquit;\n"))
            if mode=="stay":self.assertTrue(text.startswith("objects;\n"));self.assertEqual(command[-5:],["--script","setup.l3","--script-mode","submission","--stay"])
            else:self.assertTrue(text.startswith('load(source,"source.pb");\n'));self.assertNotIn("--script",command)
        for bad in ("","x"*4096,"bad\npath","bad\0path"):
            with self.assertRaises(ValueError):campaign.quoted(bad)

    def test_full_response_retained_names_drop_survival_and_cleanup_scope(self):
        proof=campaign.audit_stdout(packet(),CONFIG,BINDING)
        self.assertEqual(proof["job_ids"],["12","13","14","15"])
        self.assertEqual([r["graphs"] for r in proof["inventories"]],["1","4","0"])
        self.assertEqual([r["loads"] for r in proof["inventories"]],["1","1","1"])
        self.assertEqual([r["inspections"] for r in proof["inventories"]],["0","1","1"])
        self.assertEqual(proof["inventories"][-1]["main_owned_bytes"],"20") # Descriptors/frontend can remain before destruction.
        self.assertTrue(all(isinstance(j["selection_signature"],str) for j in proof["science"]))
        campaign.audit_stdout(packet(CONFIG|{"workers":1}),CONFIG|{"workers":1},BINDING)

    def test_exact_source_sample_science_job_ids_status_and_unsigned_fields(self):
        cases=(("loaded","loads","2","source"),("stats","handle","1:1","source"),("stats","nodes","1","source"),
            ("sample_batch","seed","1","out"),("sample_batch","count","3","out"),("sample_batch","source","1:1","out"),
            ("sample_job","id","13","out_0"),("sample_job","handle","2:1","out_0"),("sample_job","status","3","out_0"),
            ("sample_job","choice_groups","1","out_0"),("sample_job","rng_draws","1","out_0"),("sample_job","selected_mutations","1","out_0"),
            ("sample_job","selection_signature","1","out_0"),("sample_job","validation_leaves","1","out_0"))
        for kind,key,value,name in cases:
            with self.subTest(kind=kind,key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(kind,key,value,name),CONFIG,BINDING)
        for bad in ("-1","1.0","nan","１２",str(1<<64)):
            with self.subTest(bad=bad),self.assertRaises(ValueError):campaign.audit_stdout(corrupt("sample_job","rng_draws",bad,"out_0"),CONFIG,BINDING)

    def test_actual_owner_load_inspection_reservation_and_drop_scalars(self):
        cases=(("objects","loads","2",None),("objects","inspections","1",None),("objects","owned_bytes","101",None),
            ("objects","reserved_bytes","1",None),("object","kind","sampled_tree","source"),("object","private_owned_bytes","31","out_0"),
            ("dropped","retained_graphs","3","source"),("dropped","workspace_owned_bytes","141","source"),
            ("dropped","reserved_bytes","1","out_0"),("dropped","workspace_owned_bytes","1","out_3"))
        for kind,key,value,name in cases:
            with self.subTest(kind=kind,key=key,name=name),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(kind,key,value,name),CONFIG,BINDING)

    def test_actual_writer_query_controller_budget_and_timing_bounds(self):
        cases=(("saved","bytes_written","7","source"),("saved","buffer_bytes","1","source"),("saved","scratch_charge_bytes",str(129<<10),"source"),
            ("sample_batch","controller_current_bytes","1","out"),("sample_batch","native_aggregate_reserved_bytes","1","out"),
            ("sample_batch","total_ns","1","out"),("sample_job","output_current_bytes","31","out_0"),
            ("sample_job","output_peak_bytes","1","out_0"),("sample_job","payload_copied_bytes","26","out_0"),
            ("sample_job","workspace_bytes","0","out_0"),("sample_job","output_allocations","0","out_0"),("sample_job","sampling_ns","1","out_0"))
        for kind,key,value,name in cases:
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(kind,key,value,name),CONFIG,BINDING)

    def test_schema_response_order_prompts_failures_and_measurements_rejected(self):
        for mutate in (lambda p:p.update(stdout=p["stdout"]+"larch3> "),lambda p:p.update(stdout=p["stdout"].replace("loads=1","loads=1 loads=1",1)),
                lambda p:p.update(stdout="\n".join(p["stdout"].splitlines()[1:])+"\n"),lambda p:p.update(stderr="diagnostic")):
            changed=packet();mutate(changed)
            with self.assertRaises(ValueError):campaign.audit_stdout(changed,CONFIG,BINDING)
        for key in ("returncode","timed_out"):
            changed=packet();changed[key]=1
            with self.assertRaises(RuntimeError):campaign.audit_stdout(changed,CONFIG,BINDING)
        for value in ("nan","inf","-1"):
            changed=packet();changed["native_measurements"]["process_wall_seconds"]=value
            with self.assertRaises(ValueError):campaign.audit_stdout(changed,CONFIG,BINDING)

    def test_original_argv_input_and_signature_bytes_bound(self):
        p=packet();campaign.audit_invocation(p,p["command"],p["stdin"])
        for key in ("command","stdin","stdin_sha256"):
            changed=copy.deepcopy(p);changed[key]="bad"
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_invocation(changed,p["command"],p["stdin"])

    def test_full_projected_byte_comparisons_and_actual_writer_sizes(self):
        with tempfile.TemporaryDirectory() as temporary:
            root=Path(temporary);prefix=root/"first";proof=campaign.audit_stdout(packet(),CONFIG,BINDING)
            for key in campaign.ARTIFACTS:Path(str(prefix)+"."+key+".pb").write_bytes(b"SOURCE" if key.startswith("source") else b"SAMPLE")
            first=campaign.audit_artifacts(prefix,proof["saves"]);campaign.compare_artifacts(first,first)
            path=Path(first["source-after"]["path"]);path.write_bytes(b"CHANGE")
            with self.assertRaises(ValueError):campaign.audit_artifacts(prefix,proof["saves"])
            path.write_bytes(b"SOURCE");Path(first["sample-15"]["path"]).write_bytes(b"CHANGE")
            with self.assertRaises(ValueError):campaign.audit_artifacts(prefix,proof["saves"])
            Path(first["sample-15"]["path"]).write_bytes(b"SAMPLE");Path(first["source-after"]["path"]).write_bytes(b"short")
            with self.assertRaises(ValueError):campaign.audit_artifacts(prefix,proof["saves"])

    def test_runner_start_failure_and_timeout_do_not_spawn_real_native_jobs(self):
        with patch.object(campaign.subprocess,"Popen",side_effect=OSError("synthetic startup")):
            self.assertEqual(campaign.run_with_input(["never-run"],"never-run","input",1,1)["returncode"],127)
        child=Mock(pid=123,returncode=-15);child.communicate.side_effect=[subprocess.TimeoutExpired("synthetic",1),("original","timeout")]
        with patch.object(campaign.subprocess,"Popen",return_value=child),patch.object(campaign.os,"killpg") as stop:
            record=campaign.run_with_input(["never-run"],"never-run","input",1,1)
            self.assertTrue(record["timed_out"]);self.assertEqual(record["stdout"],"original");stop.assert_called_once()

    def run_main(self,root,failure=False):
        output=root/"epoch.tsv";directory=root/"evidence";workload=root/"larch3";runner=root/"measure";source=root/"source.pb"
        for p in (workload,runner,source):p.write_bytes(b"synthetic")
        binding=BINDING|{"source":campaign.identity(source)}
        def invoked(command,runner,stdin,timeout,address_space):
            config=dict(storage=command[command.index("--storage")+1],workers=int(command[command.index("--workers")+1]));result=packet(config)
            result.update(command=command,stdin=stdin,stdin_sha256=hashlib.sha256(stdin.encode()).hexdigest())
            for name,path in re.findall(r'save\((source|out_\d),"([^"]+)"\);',stdin):Path(path).write_bytes(b"SOURCE" if name=="source" else b"SAMPLE")
            if failure:result.update(returncode=7,stderr="preserved original synthetic failure")
            self.assertEqual((timeout,address_space),(300,256<<30));return result
        argv=["checker","--workload",str(workload),"--runner",str(runner),"--input",str(source),"--output",str(output),"--evidence-directory",str(directory)]
        with patch.object(sys,"argv",argv),patch.object(campaign,"archived",side_effect=lambda p:Path(p).resolve()),patch.object(campaign,"build_identity",return_value={}),\
                patch.object(campaign,"source_identity",return_value=dict(commit="synthetic",source_sha256={})),patch.object(campaign,"input_binding",return_value=binding),\
                patch.object(campaign,"run_with_input",side_effect=invoked) as run:
            self.assertEqual(campaign.main(),1 if failure else 0);self.assertEqual(run.call_count,1 if failure else 8)
            saved=Path(str(output)+".manifest.json").read_bytes();self.assertEqual(campaign.main(),1);self.assertEqual(run.call_count,1 if failure else 8)
            self.assertEqual(Path(str(output)+".manifest.json").read_bytes(),saved)
        with gzip.open(str(output)+".runs.jsonl.gz","rt") as stream:records=[json.loads(l) for l in stream]
        return json.loads(Path(str(output)+".manifest.json").read_text()),records,directory

    def test_eight_synthetic_children_complete_all48_artifacts_without_native(self):
        with tempfile.TemporaryDirectory() as temporary:
            manifest,records,directory=self.run_main(Path(temporary))
            self.assertEqual((manifest["status"],manifest["raw_records"],len(records)),("complete",8,8))
            self.assertEqual([r["mode"] for r in records],["literal","stay"]*4)
            self.assertEqual(len(list(directory.glob("*.pb"))),48);self.assertEqual(len(list(directory.glob("*.l3"))),1)
            self.assertTrue(all(isinstance(o["science"][0]["selection_signature"],str) for o in manifest["observations"]))

    def test_first_original_failure_and_partial_files_retained_no_retry(self):
        with tempfile.TemporaryDirectory() as temporary:
            manifest,records,directory=self.run_main(Path(temporary),True)
            self.assertEqual((manifest["status"],manifest["raw_records"],len(records)),("failed",1,1))
            self.assertEqual((records[0]["returncode"],records[0]["stderr"]),(7,"preserved original synthetic failure"))
            self.assertTrue(records[0]["stdin"]);self.assertTrue(list(directory.glob("*.pb")))
            self.assertTrue((Path(temporary)/"epoch.tsv.failure.json").exists())


if __name__=="__main__":unittest.main()
