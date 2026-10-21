"""Synthetic C53 checker controls, NOT native or independent biology oracles."""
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
import benchmark_larch3_fragment_fitch as campaign
from test_larch3_extract_campaign import packet as extract_fixture, line

BINDING=dict(nodes=13299,edges=13298,mutations=17054,source_alleles=17054,leaves=9984,reference_bytes=29903,source_is_tree=True)
CONFIG=dict(storage="chain",workers=4)
PRIVATE=dict(parent_0=30,frag0=40,frag1=50,frag2=60,assigned_0=70,assigned_1=80,assigned_2=90)
SCORES=(1000,1200,130)


def packet(config=CONFIG):
    old=extract_fixture(config);lines=old["stdout"].splitlines()[:6]
    f={k:0 for k in campaign.FITCH_SUMMARY_FIELDS};f.update(count=3,initialized_sources=3,published=3,reserved_bytes=1440*campaign.MIB,submitted=3,succeeded=3,
        workers_requested=config["workers"],workers_used=config["workers"],peak_active_job_lifetimes=min(3,config["workers"]),initialization_ns=100,batch_ns=10000,
        controller_limit_bytes=32*campaign.MIB,controller_peak_bytes=200,controller_scratch_peak_bytes=100,controller_allocations=3)
    lines.append(line("fitch","assigned",**f));jobs=[]
    for i,c in enumerate(campaign.CLADES):
        sites=(32,33,2)[i];score=SCORES[i];j={k:0 for k in campaign.FITCH_JOB_FIELDS}
        j.update(status=2,nodes=c["nodes"],edges=c["edges"],leaves=c["leaves"],active_sites=sites,source_score=c["mutations"],source_ua_score=4+i,
            score=score,ua_score=2+i,mutations=score,alleles=score,tiles=(sites+15)//16,dp_passes=1,node_site_cells=c["nodes"]*sites,
            edge_site_cells=c["edges"]*sites,leaf_lookups=c["leaves"]*sites,workspace_bytes=20,payload_copied_bytes=10,reassignment_ns=500,
            validation_score=score,validation_ua_score=2+i,validation_node_site_cells=c["nodes"]*sites,validation_edge_site_cells=c["edges"]*sites,validation_ns=200,
            output_limit_bytes=128*campaign.MIB,output_current_bytes=PRIVATE[f"assigned_{i}"],output_peak_bytes=PRIVATE[f"assigned_{i}"]+30,
            output_scratch_peak_bytes=20,output_allocations=4,output_tracked_copy_bytes=25)
        jobs.append(j)
        lines.append(line("fitch_job",f"assigned_{i}",source=f"{2+i}:1",handle=f"{5+i}:1",**j))
    def inventory(names):
        private=sum(PRIVATE.get(n,0) for n in names);main=200 if "source" in names else 20;count=len(names)-int("source" in names)
        lines.append(line("objects",graphs=len(names),has_run=0,main_owned_bytes=main,main_reserved_bytes=512*campaign.MIB,private_owned_bytes=private,
            private_reserved_bytes=count*128*campaign.MIB,run_owned_bytes=0,run_reserved_bytes=0,owned_bytes=main+private,
            reserved_bytes=(512+128*count)*campaign.MIB,aggregate_limit_bytes=2048*campaign.MIB,loads=1,inspections=0))
        for name in names:
            shape=campaign.shape(name,BINDING,jobs);kind="loaded_dag" if name=="source" else "sampled_tree" if name=="parent_0" else "anchored_fragment"
            g=dict(handle=f"{campaign.slot(name)}:1",kind=kind,nodes=shape["nodes"],edges=shape["edges"],mutations=shape["mutations"],load=int(name=="source"),budget="main" if name=="source" else "private")
            if name!="source":g.update(private_owned_bytes=PRIVATE[name],private_reserved_bytes=128*campaign.MIB)
            lines.append(line("object",name,**g))
    def validate(before):
        s={k:0 for k in campaign.VALIDATION_SUMMARY_FIELDS};s.update(count=3,workers_requested=config["workers"],workers_used=min(3,config["workers"]),submitted=3,succeeded=3,
            peak_active_job_lifetimes=min(3,config["workers"]),reserved_bytes=(1536 if before else 1024)*campaign.MIB,
            native_aggregate_reserved_bytes=240+96*campaign.MIB+100,control_bytes=100,total_ns=300,prepare_ns=50,batch_ns=200,
            controller_limit_bytes=32*campaign.MIB,controller_peak_bytes=150,controller_allocations=3)
        lines.append(line("validated",**s))
        for i,name in enumerate(campaign.OUTPUT_NAMES):
            c=campaign.CLADES[i];j={k:0 for k in campaign.VALIDATION_JOB_FIELDS};j.update(input=i,source_slot=5+i,source_generation=1,status=2,validation_ns=100,
                scratch_limit_bytes=32*campaign.MIB,scratch_peak_bytes=160,scratch_tagged_peak_bytes=128,scratch_allocations=3,tree_fast_path=1,
                nodes_checked=c["nodes"],edges_checked=c["edges"],genome_branch_visits=150+i)
            lines.append(line("validation_job",name,**j))
    def drop(name,count,owned,private):
        lines.append(line("dropped",name,handle=f"{campaign.slot(name)}:1",retained_graphs=count,loads=1,workspace_owned_bytes=owned,reserved_bytes=(512+128*private)*campaign.MIB))
    names=campaign.INPUT_NAMES+campaign.OUTPUT_NAMES
    inventory(names);validate(True);inventory(names)
    for name,count,owned,private in (("source",7,500,7),("parent_0",6,410,6),("frag0",5,370,5),("frag1",4,320,4),("frag2",3,260,3)):drop(name,count,owned,private)
    validate(False);inventory(campaign.OUTPUT_NAMES)
    for name,count,owned in (("assigned_0",2,190),("assigned_1",1,110),("assigned_2",0,20)):drop(name,count,owned,count)
    inventory(())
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


class FragmentFitchCheckerTests(unittest.TestCase):
    def test_frozen_recipe_four_configs_21_commands_49_lines_no_exports(self):
        r=campaign.fixed_recipe();self.assertEqual((r["children"],r["workspace_effects"],r["stdout_lines"],r["fitch_jobs"],r["validation_jobs"]),(4,21,49,3,6))
        self.assertEqual((r["inventory_graph_counts"],r["parent_count"],r["parent_id"]),([8,8,3,0],1,12))
        self.assertEqual((r["fitch_admission_bytes"],r["retained_reservation_bytes"],r["validation_before_admission_bytes"],r["validation_survivor_admission_bytes"]),tuple(x*campaign.MIB for x in (1440,1408,1536,1024)))
        self.assertTrue(all(r[k]==0 for k in ("pb_exports","state_exports","script_exports","warmups","retries","preparation_children","history_walks","runs_20B")))

    def test_actual_source_and_explicit_mature_policy_flags(self):
        text=campaign.stdin_source("source.pb");self.assertEqual(len(text.splitlines()),21);self.assertIn("fitch(assigned,frag0,frag1,frag2);",text)
        self.assertEqual(text.count("validate(assigned_0,assigned_1,assigned_2);"),2);self.assertEqual(text.count("drop("),8);self.assertNotIn("save(",text)
        self.assertLess(text.index("drop(frag2)"),text.rindex("validate("));cmd=campaign.cli_command("larch3",CONFIG)
        for flag,value in (("fitch-genome-access","stream-bulk"),("fitch-emission","journal"),("tile-sites","16"),("max-active-sites","1000000"),
                ("max-node-site-work","1000000000"),("max-fitch-journal-entries","1000000"),("max-search-nodes","4096"),("max-search-leaves","2048")):
            self.assertEqual(cmd[cmd.index("--"+flag)+1],value)

    def test_clean_one_parent_binding_drops_donor_four_id_metadata(self):
        donor=BINDING|dict(source={"path":"synthetic"},batch_samples=4,logical_ids=[12,13,14,15],sample_seed=1979)
        with patch.object(campaign,"canonical_input_binding",return_value=donor):b=campaign.input_binding("never-read")
        self.assertEqual((b["parent_sample_id"],b["parent_sample_count"],b["extract_runtime_nodes"]),(12,1,[12,13,15]))
        self.assertNotIn("batch_samples",b);self.assertNotIn("logical_ids",b)

    def test_all_four_configs_exact_owner_roles_lifetimes_and_string_signature(self):
        for config in campaign.CONFIGURATIONS:
            p=packet(config);self.assertEqual(len(p["stdout"].splitlines()),49);proof=campaign.audit_stdout(p,config,BINDING)
            self.assertEqual([s["graphs"] for s in proof["inventories"]],["8","8","3","0"]);self.assertEqual(proof["inventories"][-1]["main_owned_bytes"],"20")
            self.assertEqual(proof["science"]["selection_signature"],"18292765387683707212")
            self.assertTrue(all(g["kind"]=="anchored_fragment" for g in proof["graphs"][2]));self.assertEqual(campaign.measurement_row(config,p,proof)["assigned_current_bytes"],"240")

    def test_fitch_capacity_not_effective_width_and_validation_effective_width(self):
        proof=campaign.audit_stdout(packet(),CONFIG,BINDING);self.assertEqual(proof["fitch"]["workers_used"],"4")
        self.assertEqual(proof["fitch"]["peak_active_job_lifetimes"],"3");self.assertEqual(proof["validations"][0][0]["workers_used"],"3")
        for kind,key,value in (("fitch","workers_used","3"),("fitch","peak_active_job_lifetimes","4"),("fitch","initialized_sources","1"),("validated","workers_used","4")):
            with self.subTest(kind=kind,key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(kind,key,value),CONFIG,BINDING)

    def test_exact_fitch_roles_scores_ua_components_and_logical_work(self):
        for key,value in (("source","3:1"),("handle","6:1"),("status","3"),("nodes","696"),("leaves","515"),("dp_passes","2"),("tiles","1"),
                ("score","1058"),("ua_score","1001"),("source_ua_score","1058"),("mutations","999"),("alleles","999"),
                ("node_site_cells","1"),("edge_site_cells","1"),("leaf_lookups","1"),("validation_score","999"),("validation_ua_score","3"),
                ("validation_node_site_cells","1"),("validation_edge_site_cells","1"),("active_sites","29904")):
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt("fitch_job",key,value,"assigned_0"),CONFIG,BINDING)
        # Source endpoint score is NOT assumed equal to source mutation-record count.
        campaign.audit_stdout(corrupt("fitch_job","source_score","1056","assigned_0"),CONFIG,BINDING)

    def test_fitch_output_controller_budgets_copies_and_nested_job_timers(self):
        for kind,key,value,name in (("fitch","reserved_bytes","1",None),("fitch","controller_current_bytes","1",None),("fitch","controller_peak_bytes","0",None),
                ("fitch_job","output_current_bytes","71","assigned_0"),("fitch_job","output_peak_bytes","69","assigned_0"),
                ("fitch_job","output_scratch_peak_bytes","101","assigned_0"),("fitch_job","output_allocations","0","assigned_0"),
                ("fitch_job","payload_copied_bytes","26","assigned_0"),("fitch_job","workspace_bytes","101","assigned_0"),("fitch_job","reassignment_ns","10000","assigned_0")):
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(kind,key,value,name),CONFIG,BINDING)

    def test_preserved_anchored_output_kind_inputs_and_readonly_inventory(self):
        for kind,key,value,name,occurrence in (("object","kind","fitch_tree","assigned_0",0),("object","kind","fitch_tree","assigned_0",2),
                ("object","kind","fitch_tree","frag0",0),("object","mutations","1001","assigned_0",0),("object","private_owned_bytes","71","assigned_0",1),
                ("object","private_owned_bytes","41","frag0",0),("objects","inspections","1",None,1),("objects","loads","2",None,1),
                ("dropped","workspace_owned_bytes","621","source",0),("dropped","workspace_owned_bytes","480","parent_0",0),("dropped","reserved_bytes","1","frag2",0)):
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(kind,key,value,name,occurrence),CONFIG,BINDING)

    def test_exact_validator_roles_current_admission_and_survivor_science(self):
        for key,value in (("native_aggregate_reserved_bytes","1"),("reserved_bytes","1"),("control_bytes","151"),("failed","1"),("total_ns","249")):
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt("validated",key,value),CONFIG,BINDING)
        for field in campaign.VALIDATION_FIELDS:
            with self.subTest(field=field),self.assertRaises(ValueError):campaign.audit_stdout(corrupt("validation_job",field,"999","assigned_0",1),CONFIG,BINDING)
        with self.assertRaises(ValueError):campaign.audit_stdout(corrupt("validation_job","source_slot","2","assigned_0"),CONFIG,BINDING)

    def test_previous_extraction_protocol_and_strict_schema_still_enforced(self):
        for kind,key,value,name in (("sample_batch","count","4","parent"),("extracted","source_node","8","frag0"),("extracted","boundary_entries","0","frag0"),
                ("extracted","output_alleles","1056","frag0"),("extracted","atlas_nodes","696","frag0")):
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(kind,key,value,name),CONFIG,BINDING)
        for bad in ("-1","nan","1.0","１２",str(1<<64)):
            with self.assertRaises(ValueError):campaign.audit_stdout(corrupt("fitch_job","score",bad,"assigned_0"),CONFIG,BINDING)
        for change in (lambda p:p.update(stdout=p["stdout"]+"larch3> "),lambda p:p.update(stdout=p["stdout"].replace("count=3","count=3 count=3",1)),lambda p:p.update(stderr="diagnostic")):
            p=packet();change(p)
            with self.assertRaises(ValueError):campaign.audit_stdout(p,CONFIG,BINDING)

    def test_invocation_failures_and_whole_process_intervals(self):
        p=packet();campaign.audit_invocation(p,p["command"],p["stdin"])
        for k in ("command","stdin","stdin_sha256"):
            q=copy.deepcopy(p);q[k]="bad"
            with self.assertRaises(ValueError):campaign.audit_invocation(q,p["command"],p["stdin"])
        for value in ("nan","inf","-1","0.000001"):
            q=copy.deepcopy(p);q["native_measurements"]["process_wall_seconds"]=value
            with self.assertRaises(ValueError):campaign.audit_stdout(q,CONFIG,BINDING)
        p=packet();p["returncode"]=7
        with self.assertRaises(RuntimeError):campaign.audit_stdout(p,CONFIG,BINDING)

    def run_main(self,root,failure=None):
        output=root/"epoch.tsv";workload=root/"larch3";runner=root/"measure";source=root/"source.pb"
        for p in (workload,runner,source):p.write_bytes(b"synthetic")
        def invoked(command,runner,stdin,timeout,address_space):
            config=dict(storage=command[command.index("--storage")+1],workers=int(command[command.index("--workers")+1]));p=packet(config)
            p.update(command=command,stdin=stdin,stdin_sha256=hashlib.sha256(stdin.encode()).hexdigest())
            if failure=="native":p.update(returncode=7,stderr="preserved original synthetic failure")
            if failure=="checker":p["stdout"]=p["stdout"].replace("kind=anchored_fragment","kind=fitch_tree",1)
            self.assertEqual((timeout,address_space),(300,256<<30));return p
        argv=["checker","--workload",str(workload),"--runner",str(runner),"--input",str(source),"--output",str(output)]
        with patch.object(sys,"argv",argv),patch.object(campaign,"archived",side_effect=lambda p:Path(p).resolve()),patch.object(campaign,"build_identity",return_value={}),\
                patch.object(campaign,"source_identity",return_value=dict(commit="synthetic",source_sha256={})),patch.object(campaign,"input_binding",return_value=BINDING|{"source":campaign.identity(source)}),\
                patch.object(campaign,"run_with_input",side_effect=invoked) as run:
            self.assertEqual(campaign.main(),1 if failure else 0);self.assertEqual(run.call_count,1 if failure else 4)
            old=Path(str(output)+".manifest.json").read_bytes();self.assertEqual(campaign.main(),1);self.assertEqual(run.call_count,1 if failure else 4)
            self.assertEqual(Path(str(output)+".manifest.json").read_bytes(),old)
        with gzip.open(str(output)+".runs.jsonl.gz","rt") as stream:raw=[json.loads(l) for l in stream]
        return json.loads(Path(str(output)+".manifest.json").read_text()),raw

    def test_four_synthetic_children_no_native_or_exports(self):
        with tempfile.TemporaryDirectory() as temporary:
            root=Path(temporary);m,raw=self.run_main(root);self.assertEqual((m["status"],m["raw_records"],len(raw)),("complete",4,4))
            self.assertEqual(len((root/"epoch.tsv").read_text().splitlines()),5);self.assertEqual(len(list(root.glob("*.pb"))),1)
            self.assertTrue(all(isinstance(o["science"]["selection_signature"],str) for o in m["observations"]))

    def test_original_native_and_checker_failures_retained_no_retry(self):
        for failure in ("native","checker"):
            with self.subTest(failure=failure),tempfile.TemporaryDirectory() as temporary:
                root=Path(temporary);m,raw=self.run_main(root,failure);self.assertEqual((m["status"],m["raw_records"],len(raw)),("failed",1,1))
                self.assertEqual(raw[0]["returncode"],7 if failure=="native" else 0);self.assertTrue(raw[0]["stdin"] and raw[0]["stdout"])
                self.assertFalse((root/"epoch.tsv").exists());self.assertTrue((root/"epoch.tsv.failure.json").exists())


if __name__=="__main__":unittest.main()
