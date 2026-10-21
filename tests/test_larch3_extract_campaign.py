"""Synthetic fixed-clade checker regressions, NOT native/biological oracles."""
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
import benchmark_larch3_extract as campaign
from test_larch3_validate_campaign import packet as sampling_fixture, line

BINDING=dict(nodes=13299,edges=13298,mutations=17054,source_alleles=17054,leaves=9984)
CONFIG=dict(storage="chain",workers=4)
PRIVATE={"parent_0":30,"frag0":40,"frag1":50,"frag2":60}


def packet(config=CONFIG):
    old=[campaign.parse_response(l) for l in sampling_fixture(config)["stdout"].splitlines()]
    summary=copy.deepcopy(old[1][2]);summary.update(count="1",published="1",submitted="1",succeeded="1",reserved_bytes=str(672*campaign.MIB),native_owned_live_bytes="230")
    lines=[line("loaded","source",handle="0:1",loads=1),line("sample_batch","parent",**summary),line("sample_job","parent_0",**old[2][2])]
    for i,c in enumerate(campaign.CLADES):
        x={k:0 for k in campaign.EXTRACT_FIELDS}
        x.update(handle_slot=2+i,handle_generation=1,source_slot=1,source_generation=1,source_node=c["node"],source_parent=c["parent"],source_edge=c["edge"],
            preorder_begin=c["begin"],preorder_end=c["end"],subtree_nodes=c["nodes"]-1,subtree_leaves=c["leaves"],boundary_entries=31,reserved_bytes=(800+128*i)*campaign.MIB,
            atlas_prepared=1,anchor_prepared=1,extracted=1,verified=1,published=1,atlas_nodes=13299,atlas_edges=13298,atlas_leaves=9984,atlas_index_bytes=425568,
            atlas_validation_ns=10,atlas_plan_ns=10,atlas_total_ns=30,atlas_prepare_ns=40,anchor_prepare_ns=5,extract_ns=100,verification_ns=50,total_ns=200,
            extraction_nodes=c["nodes"],extraction_edges=c["edges"],extraction_leaves=c["leaves"],output_mutations=c["mutations"],output_alleles=c["alleles"],
            extraction_payload_copied_bytes=20,extraction_plan_ns=20,extraction_emit_ns=30,extraction_finalize_ns=40,extraction_total_ns=90,
            controller_limit_bytes=32*campaign.MIB,controller_peak_bytes=500000,controller_scratch_peak_bytes=400000,controller_allocations=4,
            output_limit_bytes=128*campaign.MIB,output_current_bytes=PRIVATE[f"frag{i}"],output_peak_bytes=PRIVATE[f"frag{i}"]+30,
            output_scratch_peak_bytes=10,output_allocations=4,output_tracked_copy_bytes=25)
        lines.append(line("extracted",f"frag{i}",**x))
    def inventory(names):
        private=sum(PRIVATE.get(n,0) for n in names);main=200 if "source" in names else 20;count=len(names)-int("source" in names)
        lines.append(line("objects",graphs=len(names),has_run=0,main_owned_bytes=main,main_reserved_bytes=512*campaign.MIB,private_owned_bytes=private,
            private_reserved_bytes=count*128*campaign.MIB,run_owned_bytes=0,run_reserved_bytes=0,owned_bytes=main+private,
            reserved_bytes=(512+128*count)*campaign.MIB,aggregate_limit_bytes=2048*campaign.MIB,loads=1,inspections=0))
        for name in names:
            shape=campaign.graph_shape(name,BINDING);kind="loaded_dag" if name=="source" else "sampled_tree" if name=="parent_0" else "anchored_fragment"
            g=dict(handle=f"{campaign.slot(name)}:1",kind=kind,nodes=shape["nodes"],edges=shape["edges"],mutations=shape["mutations"],load=int(name=="source"),budget="main" if name=="source" else "private")
            if name!="source":g.update(private_owned_bytes=PRIVATE[name],private_reserved_bytes=128*campaign.MIB)
            lines.append(line("object",name,**g))
    def validate(names):
        count=len(names);s={k:0 for k in campaign.VALIDATION_SUMMARY_FIELDS}
        s.update(count=count,workers_requested=config["workers"],workers_used=min(count,config["workers"]),submitted=count,succeeded=count,
            peak_active_job_lifetimes=min(count,config["workers"]),reserved_bytes=(1184 if count==4 else 1024)*campaign.MIB,
            native_aggregate_reserved_bytes=sum(PRIVATE[n] for n in names)+count*32*campaign.MIB+100,control_bytes=100,total_ns=300,prepare_ns=50,batch_ns=200,
            controller_limit_bytes=32*campaign.MIB,controller_peak_bytes=150,controller_allocations=3)
        lines.append(line("validated",**s))
        for i,name in enumerate(names):
            shape=campaign.graph_shape(name,BINDING);j={k:0 for k in campaign.VALIDATION_JOB_FIELDS}
            j.update(input=i,source_slot=campaign.slot(name),source_generation=1,status=2,validation_ns=100,scratch_limit_bytes=32*campaign.MIB,
                scratch_peak_bytes=160,scratch_tagged_peak_bytes=128,scratch_allocations=3,tree_fast_path=1,nodes_checked=shape["nodes"],edges_checked=shape["edges"],genome_branch_visits=70+campaign.slot(name))
            lines.append(line("validation_job",name,**j))
    def drop(name,count,owned,private):
        lines.append(line("dropped",name,handle=f"{campaign.slot(name)}:1",retained_graphs=count,loads=1,workspace_owned_bytes=owned,reserved_bytes=(512+128*private)*campaign.MIB))
    names=["source","parent_0","frag0","frag1","frag2"]
    inventory(names);validate(names[1:]);inventory(names);drop("source",4,260,4);drop("parent_0",3,170,3);validate(names[2:]);inventory(names[2:])
    drop("frag0",2,130,2);drop("frag1",1,80,1);drop("frag2",0,20,0);inventory([])
    return dict(returncode=0,timed_out=False,command=["synthetic-only"],stdin="synthetic",stdin_sha256=hashlib.sha256(b"synthetic").hexdigest(),
        stdout="\n".join(lines)+"\n",stderr="",native_measurements=dict(process_wall_seconds="0.1",peak_rss_kib="100",user_seconds="0.07",system_seconds="0.02"))


def corrupt(kind,key,value,name=None,occurrence=0):
    p=packet();lines=p["stdout"].splitlines()
    for i,l in enumerate(lines):
        tag,who,fields=campaign.parse_response(l)
        if tag==kind and (name is None or who==name):
            if occurrence:occurrence-=1;continue
            fields[key]=value;lines[i]=line(tag,who,**fields);break
    else:raise AssertionError("bad synthetic mutation")
    p["stdout"]="\n".join(lines)+"\n";return p


class ExtractCheckerTests(unittest.TestCase):
    def test_fixed_17_effect_four_child_no_export_recipe_and_clade_facts(self):
        r=campaign.fixed_recipe();self.assertEqual((r["children"],r["workspace_effects"],r["validation_counts"],r["validation_jobs"]),(4,17,[4,3],7))
        self.assertEqual((r["inventory_graph_counts"],r["loads"],r["inspections"]),([5,5,3,0],1,0));self.assertEqual([c["node"] for c in r["clades"]],[12,13,15])
        self.assertEqual([(c["nodes"],c["edges"],c["leaves"],c["mutations"],c["alleles"]) for c in r["clades"]],[(697,696,516,1057,1057),(994,993,756,1259,1259),(118,117,86,136,136)])
        self.assertEqual((r["timeout_seconds"],r["address_space_bytes"]),(300,256<<30));self.assertEqual(len(campaign.EXTRACT_FIELDS),54)
        self.assertTrue(all(r[k]==0 for k in ("pb_exports","state_exports","script_exports","warmups","retries","preparation_children","history_walks","runs_20B")))

    def test_actual_literal_script_and_explicit_budgets_caps_no_hidden_prep(self):
        text=campaign.stdin_source('/tmp/a"b\\c.pb');self.assertEqual(len(text.splitlines()),17);self.assertEqual(text.count("extract("),3);self.assertEqual(text.count("validate("),2)
        self.assertIn('sample_batch(parent,source,1979,12,1);',text);self.assertNotIn("save(",text);self.assertNotIn("clades(",text)
        self.assertLess(text.index("drop(parent_0)"),text.index("validate(frag0,frag1,frag2)"))
        cmd=campaign.cli_command("larch3",CONFIG)
        for flag,mib in (("memory",512),("parser",16),("controller",32),("score",32),("output",128),("aggregate",2048)):
            self.assertEqual(cmd[cmd.index("--"+flag+"-bytes")+1],str(mib*campaign.MIB))
        self.assertEqual(cmd[-4:],["--max-search-nodes","4096","--max-search-leaves","2048"])

    def test_all_four_configs_37_lines_owners_and_exact_u64_string(self):
        for config in campaign.CONFIGURATIONS:
            p=packet(config);self.assertEqual(len(p["stdout"].splitlines()),37);proof=campaign.audit_stdout(p,config,BINDING)
            self.assertEqual([s["graphs"] for s in proof["inventories"]],["5","5","3","0"]);self.assertEqual(proof["inventories"][-1]["main_owned_bytes"],"20")
            self.assertEqual(proof["science"]["selection_signature"],"18292765387683707212");self.assertEqual([len(v[1]) for v in proof["validations"]],[4,3])
            measured=campaign.measurement_row(config,p,proof)
            self.assertEqual(measured["retained_fragment_bytes"],"150");self.assertEqual(measured["atlas_prepare_total_ns"],120)
            self.assertNotIn("atlas_total_ns",measured);self.assertEqual(len(campaign.MEASUREMENT_FIELDS),20)

    def test_actual_anchor_attachment_interval_boundary_and_output_counts(self):
        for key,value in (("source_node","8"),("source_parent","4"),("source_edge","10"),("preorder_begin","72"),("preorder_end","770"),
                ("subtree_nodes","697"),("subtree_leaves","515"),("boundary_entries","0"),("handle_slot","1"),("handle_generation","2"),
                ("source_slot","0"),("source_generation","2"),("extraction_nodes","696"),("extraction_edges","695"),("extraction_leaves","515"),
                ("output_mutations","1056"),("output_alleles","1056")):
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt("extracted",key,value,"frag0"),CONFIG,BINDING)

    def test_full_atlas_cost_flags_and_nested_native_attempt_timers(self):
        for key,value in (("atlas_nodes","696"),("atlas_edges","695"),("atlas_leaves","516"),("atlas_index_bytes","1"),("atlas_prepared","0"),
                ("anchor_prepared","0"),("extracted","0"),("verified","0"),("published","0"),("cancelled","1"),("atlas_total_ns","19"),
                ("atlas_prepare_ns","29"),("extraction_total_ns","89"),("extract_ns","89"),("total_ns","194")):
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt("extracted",key,value,"frag0"),CONFIG,BINDING)
        # No requirement that coarse timers be positive or that unused native workspace be nonzero.
        p=packet();lines=[]
        for l in p["stdout"].splitlines():
            tag,name,fields=campaign.parse_response(l)
            if tag=="extracted":fields={k:("0" if k.endswith("_ns") else v) for k,v in fields.items()}
            lines.append(line(tag,name,**fields))
        p["stdout"]="\n".join(lines)+"\n";campaign.audit_stdout(p,CONFIG,BINDING)

    def test_controller_private_admission_copy_and_actual_current_corrobation(self):
        for key,value in (("reserved_bytes","1"),("controller_current_bytes","1"),("controller_limit_bytes","1"),("controller_peak_bytes","425567"),
                ("controller_scratch_peak_bytes","500001"),("controller_allocations","0"),("output_current_bytes","41"),("output_limit_bytes","1"),
                ("output_peak_bytes","39"),("output_scratch_peak_bytes","71"),("output_allocations","0"),("extraction_payload_copied_bytes","26")):
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt("extracted",key,value,"frag0"),CONFIG,BINDING)

    def test_role_specific_validation_preserved_after_both_drops_not_all_roles_equal(self):
        p=packet();proof=campaign.audit_stdout(p,CONFIG,BINDING);self.assertNotEqual(proof["validation_work"][0][1],proof["validation_work"][0][2])
        self.assertEqual(proof["validation_work"][0][1:],proof["validation_work"][1])
        for field in campaign.VALIDATION_FIELDS:
            with self.subTest(field=field),self.assertRaises(ValueError):campaign.audit_stdout(corrupt("validation_job",field,"999","frag0",1),CONFIG,BINDING)

    def test_validation_native_selected_current_vs_workspace_limit_and_effective_workers(self):
        for key,value in (("workers_used","1"),("peak_active_job_lifetimes","0"),("peak_active_job_lifetimes","5"),("native_aggregate_reserved_bytes","1"),
                ("reserved_bytes","1"),("control_bytes","151"),("total_ns","249"),("controller_current_bytes","1"),("succeeded","3"),("failed","1")):
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt("validated",key,value),CONFIG,BINDING)
        with self.assertRaises(ValueError):campaign.audit_stdout(corrupt("validated","workers_used","4",occurrence=1),CONFIG,BINDING)
        for key,value in (("input","0"),("source_slot","1"),("scratch_current_bytes","1"),("scratch_tagged_peak_bytes","161"),("validation_ns","201")):
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt("validation_job",key,value,"frag0"),CONFIG,BINDING)

    def test_readonly_inventory_and_independently_owned_fragment_drop_accounting(self):
        for kind,key,value,name,occurrence in (("object","kind","sampled_tree","frag0",1),("object","mutations","1","frag0",0),
                ("objects","inspections","1",None,1),("object","private_owned_bytes","41","frag0",2),("dropped","workspace_owned_bytes","380","source",0),
                ("dropped","workspace_owned_bytes","260","parent_0",0),("dropped","reserved_bytes","1","parent_0",0),("dropped","workspace_owned_bytes","140","frag0",0)):
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(kind,key,value,name,occurrence),CONFIG,BINDING)

    def test_sample_parent_and_strict_unsigned_schema_response_failure_controls(self):
        for key,value in (("count","4"),("reserved_bytes",str(1056*campaign.MIB)),("controller_current_bytes","1"),("total_ns","1")):
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt("sample_batch",key,value,"parent"),CONFIG,BINDING)
        for bad in ("-1","nan","1.0","１２",str(1<<64)):
            with self.assertRaises(ValueError):campaign.audit_stdout(corrupt("extracted","boundary_entries",bad,"frag0"),CONFIG,BINDING)
        for change in (lambda p:p.update(stdout=p["stdout"]+"larch3> "),lambda p:p.update(stdout=p["stdout"].replace("boundary_entries=31","boundary_entries=31 boundary_entries=31",1)),lambda p:p.update(stderr="diagnostic")):
            p=packet();change(p)
            with self.assertRaises(ValueError):campaign.audit_stdout(p,CONFIG,BINDING)
        p=packet();p["returncode"]=7
        with self.assertRaises(RuntimeError):campaign.audit_stdout(p,CONFIG,BINDING)

    def test_invocation_and_whole_process_measurements(self):
        p=packet();campaign.audit_invocation(p,p["command"],p["stdin"])
        for k in ("command","stdin","stdin_sha256"):
            q=copy.deepcopy(p);q[k]="bad"
            with self.assertRaises(ValueError):campaign.audit_invocation(q,p["command"],p["stdin"])
        for value in ("nan","inf","-1","0.000001"):
            q=copy.deepcopy(p);q["native_measurements"]["process_wall_seconds"]=value
            with self.assertRaises(ValueError):campaign.audit_stdout(q,CONFIG,BINDING)

    def run_main(self,root,failure=None):
        output=root/"epoch.tsv";workload=root/"larch3";runner=root/"measure";source=root/"source.pb"
        for p in (workload,runner,source):p.write_bytes(b"synthetic")
        def invoked(command,runner,stdin,timeout,address_space):
            config=dict(storage=command[command.index("--storage")+1],workers=int(command[command.index("--workers")+1]));p=packet(config)
            p.update(command=command,stdin=stdin,stdin_sha256=hashlib.sha256(stdin.encode()).hexdigest())
            if failure=="native":p.update(returncode=7,stderr="preserved original synthetic failure")
            if failure=="checker":p["stdout"]=p["stdout"].replace("boundary_entries=31","boundary_entries=0",1)
            self.assertEqual((timeout,address_space),(300,256<<30));return p
        argv=["checker","--workload",str(workload),"--runner",str(runner),"--input",str(source),"--output",str(output)]
        with patch.object(sys,"argv",argv),patch.object(campaign,"archived",side_effect=lambda p:Path(p).resolve()),patch.object(campaign,"build_identity",return_value={}),\
                patch.object(campaign,"source_identity",return_value=dict(commit="synthetic",source_sha256={})),patch.object(campaign,"input_binding",return_value=BINDING|{"source":campaign.identity(source)}),\
                patch.object(campaign,"run_with_input",side_effect=invoked) as run:
            self.assertEqual(campaign.main(),1 if failure else 0);self.assertEqual(run.call_count,1 if failure else 4)
            old=Path(str(output)+".manifest.json").read_bytes();self.assertEqual(campaign.main(),1);self.assertEqual(run.call_count,1 if failure else 4)
            self.assertEqual(Path(str(output)+".manifest.json").read_bytes(),old)
        with gzip.open(str(output)+".runs.jsonl.gz","rt") as stream:records=[json.loads(l) for l in stream]
        return json.loads(Path(str(output)+".manifest.json").read_text()),records

    def test_four_synthetic_children_no_native_or_export_artifacts(self):
        with tempfile.TemporaryDirectory() as temporary:
            root=Path(temporary);m,raw=self.run_main(root);self.assertEqual((m["status"],m["raw_records"],len(raw)),("complete",4,4))
            self.assertEqual(len((root/"epoch.tsv").read_text().splitlines()),5);self.assertEqual(len(list(root.glob("*.pb"))),1) # Only the synthetic input.
            self.assertTrue(all(isinstance(o["science"]["selection_signature"],str) for o in m["observations"]))

    def test_original_native_and_checker_failures_retained_before_checks_no_retry(self):
        for failure in ("native","checker"):
            with self.subTest(failure=failure),tempfile.TemporaryDirectory() as temporary:
                root=Path(temporary);m,raw=self.run_main(root,failure);self.assertEqual((m["status"],m["raw_records"],len(raw)),("failed",1,1))
                self.assertEqual(raw[0]["returncode"],7 if failure=="native" else 0);self.assertTrue(raw[0]["stdin"] and raw[0]["stdout"])
                self.assertFalse((root/"epoch.tsv").exists());self.assertTrue((root/"epoch.tsv.failure.json").exists())


if __name__=="__main__":unittest.main()
