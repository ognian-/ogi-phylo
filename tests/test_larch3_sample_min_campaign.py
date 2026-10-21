"""Host-only synthetic C69 protocol/ownership controls, not tiny DAG science."""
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
import benchmark_larch3_sample_min as campaign
from test_larch3_merge_fragment_campaign import packet as fixture, sample_rows, line, BINDING as CANONICAL
BINDING=CANONICAL|dict(active_sites=7150)


def packet(config=None):
    config=config or dict(storage="chain",workers=1);workers=config["workers"]
    old=fixture();rows=[campaign.parse_response(text) for text in old["stdout"].splitlines()]
    def first(tag):return copy.deepcopy(next(d for t,_,d in rows if t==tag))
    result=[];live=["source","parent_0","assigned_0"];main=1000020
    def charged(prefix,limit,current=0,peak=100000):return {prefix+"_"+key:value for key,value in dict(limit_bytes=limit*campaign.MIB,current_bytes=current,peak_bytes=peak,scratch_peak_bytes=peak//2,allocations=5,tracked_copy_bytes=3000).items()}
    def graph(owner,kind,n,e,m,current):return dict(handle=owner,kind=kind,nodes=n,edges=e,mutations=m,load=0,budget="private",private_owned_bytes=current,private_reserved_bytes=128*campaign.MIB)
    defs=dict(source=dict(handle="0:1",kind="loaded_dag",nodes=13299,edges=13298,mutations=17054,load=1,budget="main"),parent_0=graph("1:1","sampled_tree",13299,13298,17054,10000),assigned_0=graph("2:1","fitch_tree",13299,13298,17051,40000),joined=graph("1:2","merged_result",13300,13301,17090,60000))
    def emit(tag,name=None,**fields):result.append(line(tag,name,**fields))
    def current():return main+sum(defs[name].get("private_owned_bytes",0) for name in live)
    def reserved():return (512+128*sum(name!="source" for name in live))*campaign.MIB
    def objects():
        live.sort(key=lambda name:campaign.handle(defs[name]["handle"])[0]);private=sum(defs[name].get("private_owned_bytes",0) for name in live)
        emit("objects",graphs=len(live),has_run=0,loads=1,inspections=0,main_owned_bytes=main,main_reserved_bytes=512*campaign.MIB,private_owned_bytes=private,private_reserved_bytes=128*campaign.MIB*sum(name!="source" for name in live),run_owned_bytes=0,run_reserved_bytes=0,owned_bytes=current(),reserved_bytes=reserved(),aggregate_limit_bytes=2048*campaign.MIB)
        for name in live:emit("object",name,**defs[name])
    def drop(name):
        nonlocal main
        live.remove(name)
        if name=="source":main=20
        emit("dropped",name,handle=defs[name]["handle"],retained_graphs=len(live),loads=1,workspace_owned_bytes=current(),reserved_bytes=reserved())
    def validate(names):
        count=len(names);summary=first("validated");summary.update(count=count,workers_requested=workers,workers_used=min(count,workers),submitted=count,succeeded=count,peak_active_job_lifetimes=min(count,workers),reserved_bytes=reserved()+(32+128*count)*campaign.MIB,native_aggregate_reserved_bytes=sum(defs[name]["private_owned_bytes"] for name in names)+count*128*campaign.MIB+int(summary["control_bytes"]))
        emit("validated",**summary)
        for i,name in enumerate(names):
            job=first("validation_job");g=defs[name];slot,generation=campaign.handle(g["handle"]);job.update(input=i,source_slot=slot,source_generation=generation,nodes_checked=g["nodes"],edges_checked=g["edges"],scratch_limit_bytes=128*campaign.MIB,tree_fast_path=int(name!="joined"));emit("validation_job",name,**job)
    emit("loaded","source",handle="0:1",loads=1)
    parent_batch,parent=sample_rows(config,"0:1","1:1",672)
    emit("sample_batch","parent",**parent_batch);emit("sample_job","parent_0",**parent)
    fitch={key:0 for key in campaign.FITCH_FIELDS};fitch.update(count=1,initialized_sources=1,published=1,reserved_bytes=800*campaign.MIB,submitted=1,succeeded=1,workers_requested=workers,workers_used=workers,peak_active_job_lifetimes=1,initialization_ns=100,batch_ns=500);fitch.update(charged("controller",32))
    assigned={key:0 for key in campaign.fitch.JOB_FIELDS};assigned.update(status=2,nodes=13299,edges=13298,leaves=9984,active_sites=7150,source_score=17054,source_ua_score=35,score=17051,ua_score=32,mutations=17051,alleles=17051,tiles=(7150+15)//16,dp_passes=1,node_site_cells=13299*7150,edge_site_cells=13298*7150,leaf_lookups=9984*7150,workspace_bytes=1000,payload_copied_bytes=2000,reassignment_ns=100,validation_score=17051,validation_ua_score=32,validation_node_site_cells=13299*7150,validation_edge_site_cells=13298*7150,validation_ns=100);assigned.update(charged("output",128,40000))
    emit("fitch","assigned",**fitch);emit("fitch_job","assigned_0",source="1:1",handle="2:1",**assigned);objects();drop("parent_0");objects()
    merged={key:0 for key in campaign.MERGE_FIELDS};merged.update(handle="1:2",count=2,added=2,published=1,reserved_bytes=1024*campaign.MIB,workers_requested=workers,workers_used=1,graphs_added=2,source_nodes=26598,source_edges=26596,add_calls=2,add_successes=2,projection_edges=26596,projection_mutations=34105,projection_alleles=34105,projection_shared_updates=34105,alternative_scanned_edges=26596,snapshot_attempted=1,snapshot_complete=1,validated=1,output_nodes=13300,output_edges=13301,output_mutations=17090,output_alleles=17090,snapshot_clade_assignments=13301,validated_nodes=13300,validated_edges=13301,initialize_ns=10,add_attempt_ns=190,snapshot_ns=100,validation_ns=100,total_ns=500);merged.update(charged("merger",256));merged.update(charged("output",128,60000))
    emit("merged","joined",**merged)
    for i,source in enumerate(("0:1","2:1")):emit("merge_input","joined",index=i,source=source,attempted=1,added=1,problem=0,problem_offset=0,add_ns=100)
    live.append("joined");objects();drop("source");drop("assigned_0");validate(("joined",));objects()
    minimum={key:0 for key in campaign.MINIMUM_FIELDS};source_current=60000;controller_current=8*13300+16;runtime=100000 if workers==1 else 300000
    minimum.update(source="1:2",seed=1979,start=12,count=3,published=3,reserved_bytes=1056*campaign.MIB,source_prepared=1,workers_requested=workers,workers_used=workers,submitted=3,succeeded=3,native_aggregate_reserved_bytes=source_current+controller_current+3*128*campaign.MIB+runtime,native_owned_live_bytes=source_current+controller_current+60000,native_owned_peak_upper_bound_bytes=3000000,source_prepare_ns=100,batch_prepare_ns=10,batch_ns=1000,total_ns=1200,
        minimum_attempted=1,minimum_prepared=1,minimum_source_nodes=13300,minimum_source_edges=13301,minimum_mutations=17051,minimum_dp_nodes=13300,minimum_dp_edges=13301,minimum_dp_clades=13300,minimum_payload_bytes=8*13300,minimum_validation_ns=60,minimum_dp_ns=20,minimum_total_ns=90,minimum_budget_current_bytes=controller_current,minimum_budget_peak_bytes=2000000,native_source_current_bytes=source_current,native_controller_current_bytes=controller_current)
    # Deliberately large validation PEAK: neither admission nor live ownership
    # may replace plan/current with this pre-runtime source-validation history.
    minimum.update(charged("controller",32,peak=2000000));emit("sample_min_many","best",**minimum)
    for i,owner in enumerate(("0:2","2:2","3:1")):
        _,job=sample_rows(config,"1:2",owner,1056);job.update(id=12+i,selected_mutations=17051,selected_alleles=17051,choice_groups=1,rng_draws=1,source_edges_examined=13301,selection_signature=12345+i);job.update(charged("output",128,20000))
        emit("sample_min_job","best_"+str(i),**job);defs["best_"+str(i)]=graph(owner,"sampled_tree",13299,13298,17051,20000);live.append("best_"+str(i))
    objects();drop("joined");validate(("best_0","best_1","best_2"));objects()
    for name in ("best_0","best_1","best_2"):drop(name)
    objects();source=campaign.stdin_source("canonical.pb")
    old.update(command=campaign.cli_command(Path("larch3"),config),stdin=source,stdin_sha256=hashlib.sha256(source.encode()).hexdigest(),stdout="\n".join(result)+"\n");return old


def corrupt(config,tag,key,value,name=None,occurrence=0):
    raw=packet(config);lines=raw["stdout"].splitlines();seen=0
    for i,text in enumerate(lines):
        t,n,d=campaign.parse_response(text)
        if t==tag and (name is None or n==name):
            if seen<occurrence:seen+=1;continue
            if value is None:del d[key]
            else:d[key]=value
            lines[i]=line(t,n,**d);break
    else:raise AssertionError("synthetic target absent")
    raw["stdout"]="\n".join(lines)+"\n";return raw


class MinimumSamplingCheckerTests(unittest.TestCase):
    def test_frozen_genuine_DAG_recipe_counts_limits_and_early_source_lifetimes(self):
        recipe=campaign.fixed_recipe();self.assertEqual((len(campaign.MINIMUM_FIELDS),len(campaign.FITCH_FIELDS),len(campaign.FITCH_JOB_FIELDS)),(54,19,32));self.assertEqual(len(campaign.MEASUREMENT_FIELDS),47)
        source=campaign.stdin_source("canonical.pb");self.assertEqual(len(source.splitlines()),22);self.assertLess(source.index("drop(parent_0)"),source.index("merge(joined"));self.assertLess(source.index("drop(joined)"),source.index("validate(best_0"))
        self.assertIn("sample_min_many(best,joined,1979,12,3);",source);self.assertNotIn("spr(",source);self.assertNotIn("save(",source)
        self.assertEqual((recipe["minimum_admission_bytes"],recipe["merge_admission_bytes"]),(1056*campaign.MIB,1024*campaign.MIB))
        self.assertEqual(campaign.input_binding.__code__.co_argcount,1)

    def test_both_worker_positive_packets_copied_science_owned_survivors(self):
        common=None
        for config in campaign.CONFIGURATIONS:
            raw=packet(config);proof=campaign.audit_stdout(raw,config,BINDING);science=campaign.comparison(proof)
            if common is None:common=science
            self.assertEqual(science,common);row=campaign.measurement_row(config,raw,proof);self.assertEqual(set(row),set(campaign.MEASUREMENT_FIELDS));self.assertEqual(int(row["workers_used"]),config["workers"])
            self.assertEqual(row["selected_current_bytes"],60000);self.assertEqual([int(r["graphs"]) for r in proof["inventories"]],[3,2,3,1,4,3,0]);self.assertGreater(int(proof["minimum"]["minimum_budget_peak_bytes"]),int(proof["minimum"]["native_controller_current_bytes"])+proof["inferred_runtime_owned_bytes"])

    def test_exact_minimum54_and_job34_schemas_not_old_uniform_relabel(self):
        config=dict(storage="chain",workers=4)
        for key in campaign.MINIMUM_FIELDS:
            with self.subTest(missing=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"sample_min_many",key,None),config,BINDING)
        for key in ("id","handle")+campaign.sampling.JOB_FIELDS:
            with self.subTest(jobmissing=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"sample_min_job",key,None,"best_0"),config,BINDING)
        raw=packet(config);raw["stdout"]=raw["stdout"].replace("sample_min_job best_0","sample_job best_0",1)
        with self.assertRaises(ValueError):campaign.audit_stdout(raw,config,BINDING)
        with self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"sample_min_many","plan_hit","1"),config,BINDING)

    def test_actual_CURRENT_native_admission_and_observed_residual_NOT_peak_or_opaque_oracle(self):
        config=dict(storage="chain",workers=4)
        for key,value in (("native_source_current_bytes","60001"),("native_controller_current_bytes","2000000"),("minimum_budget_current_bytes","2000000"),("native_owned_live_bytes","60000"),("reserved_bytes",str(1024*campaign.MIB)),("native_aggregate_reserved_bytes",str(1056*campaign.MIB+1))):
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"sample_min_many",key,value),config,BINDING)
        # Admission is a reported native observation, not an off-by-one oracle
        # for an unrendered opaque runtime plan. Source/current/live are exact;
        # native tests independently compare PUBLIC requirements.owned_bytes.
        raw=packet(config);rows=[campaign.parse_response(l) for l in raw["stdout"].splitlines()];original=next(d for t,_,d in rows if t=="sample_min_many")
        changed=corrupt(config,"sample_min_many","native_aggregate_reserved_bytes",str(int(original["native_aggregate_reserved_bytes"])+1))
        proof=campaign.audit_stdout(changed,config,BINDING);self.assertEqual(proof["inferred_runtime_owned_bytes"],300001)

    def test_exact_default128_validation_scratch_and_source_scoped_admissions(self):
        config=dict(storage="chain",workers=4);recipe=campaign.fixed_recipe()
        self.assertEqual(recipe["validation_scratch_default_bytes"],128*campaign.MIB)
        self.assertEqual(recipe["validation_admission_bytes"],[(640+32+128)*campaign.MIB,(896+32+3*128)*campaign.MIB])
        for configuration in campaign.CONFIGURATIONS:self.assertNotIn("--score-bytes",campaign.cli_command(Path("larch3"),configuration))
        proof=campaign.audit_stdout(packet(config),config,BINDING)
        for index,(summary,jobs) in enumerate(proof["validations"]):
            count=len(jobs);self.assertEqual(int(summary["reserved_bytes"]),recipe["validation_admission_bytes"][index])
            self.assertTrue(all(int(job["scratch_limit_bytes"])==128*campaign.MIB for job in jobs))
            for key in ("reserved_bytes","native_aggregate_reserved_bytes"):
                for wrong in (int(summary[key])-1,int(summary[key])+1):
                    with self.subTest(batch=index,key=key,wrong=wrong),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"validated",key,str(wrong),occurrence=index),config,BINDING)
        for name in ("joined","best_0","best_1","best_2"):
            for wrong in (32*campaign.MIB,128*campaign.MIB-1,128*campaign.MIB+1):
                with self.subTest(name=name,wrong=wrong),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"validation_job","scratch_limit_bytes",str(wrong),name),config,BINDING)
            with self.subTest(name=name,current=1),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"validation_job","scratch_current_bytes","1",name),config,BINDING)

    def test_DP_minimum_scope_genuine_union_and_private_selected_record_sums(self):
        config=dict(storage="chain",workers=1)
        for tag,key,value,name in (("sample_min_many","minimum_prepared","0",None),("sample_min_many","minimum_dp_nodes","13299",None),("sample_min_many","minimum_dp_edges","13300",None),("sample_min_many","minimum_payload_bytes","13300",None),("sample_min_many","minimum_total_ns","79",None),
                ("sample_min_many","minimum_mutations","17055",None),("sample_min_job","selected_mutations","17054","best_1"),("sample_min_job","selected_alleles","17050","best_2"),("sample_min_job","handle","1:2","best_0"),
                ("merged","output_edges","13299",None),("fitch_job","mutations","17052",None),("fitch_job","ua_score","0",None),("fitch","reserved_bytes",str(928*campaign.MIB),None)):
            with self.subTest(tag=tag,key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,tag,key,value,name),config,BINDING)

    def test_sourcefree_ABA_inventory_and_role_validation_work_are_checked(self):
        config=dict(storage="chain",workers=4)
        for tag,key,value,name in (("object","kind","fitch_tree","best_0"),("object","private_reserved_bytes",str(256*campaign.MIB),"best_0"),("dropped","handle","1:1","joined"),("sample_min_many","source","0:1",None),("objects","has_run","1",None),("validation_job","source_generation","1","best_0"),("validation_job","tree_fast_path","1","joined"),("sample_min_many","workers_used","3",None),("sample_batch","workers_used","1","parent")):
            with self.subTest(tag=tag,key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,tag,key,value,name),config,BINDING)
        baseline=campaign.comparison(campaign.audit_stdout(packet(config),config,BINDING))
        for key in campaign.VALIDATION_FIELDS:
            with self.subTest(validator=key):
                try:changed=campaign.audit_stdout(corrupt(config,"validation_job",key,"9999999","best_0"),config,BINDING)
                except ValueError:continue
                self.assertNotEqual(campaign.comparison(changed),baseline)

    def test_worker_role_scopes_FULL_sampling_Fitch_pool_vs_validator_job_clamp(self):
        config=dict(storage="chain",workers=4);proof=campaign.audit_stdout(packet(config),config,BINDING)
        self.assertEqual(campaign.fixed_recipe()["minimum_workers_used"],[1,4])
        for key in ("parent_batch","assigned_batch","minimum"):self.assertEqual(int(proof[key]["workers_used"]),4)
        self.assertEqual(int(proof["assigned_batch"]["peak_active_job_lifetimes"]),1)
        self.assertEqual(int(proof["merged"]["workers_used"]),1)
        self.assertEqual([int(group[0]["workers_used"]) for group in proof["validations"]],[1,3])
        for tag,name in (("sample_batch","parent"),("fitch","assigned"),("sample_min_many","best")):
            for wrong in (1,3):
                with self.subTest(pool=tag,wrong=wrong),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,tag,"workers_used",str(wrong),name),config,BINDING)
        for index in (0,1):
            with self.subTest(validator=index),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"validated","workers_used","4",occurrence=index),config,BINDING)
        with self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"merged","workers_used","4"),config,BINDING)
        with self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"fitch","peak_active_job_lifetimes","4"),config,BINDING)

    def run_main(self,root,failure=None):
        output=root/"epoch.tsv";workload=root/"larch3";runner=root/"measure";source=root/"source.pb"
        for path in (workload,runner,source):path.write_bytes(b"synthetic")
        def invoked(command,runner,stdin,timeout,address_space):
            config=dict(storage="chain",workers=int(command[command.index("--workers")+1]));raw=packet(config);raw.update(command=command,stdin=stdin,stdin_sha256=hashlib.sha256(stdin.encode()).hexdigest())
            if failure=="native":raw.update(returncode=7,stderr="original mocked native failure")
            if failure=="checker":raw["stdout"]=raw["stdout"].replace("graphs_added=2","graphs_added=3",1)
            if failure=="second" and config["workers"]==4:raw["stdout"]=raw["stdout"].replace("minimum_prepared=1","minimum_prepared=0",1)
            self.assertEqual((timeout,address_space),(300,256<<30));return raw
        argv=["checker","--workload",str(workload),"--runner",str(runner),"--input",str(source),"--output",str(output)]
        with patch.object(sys,"argv",argv),patch.object(campaign,"archived",side_effect=lambda p:Path(p).resolve()),patch.object(campaign,"build_identity",return_value={}),patch.object(campaign,"source_identity",return_value=dict(commit="synthetic",source_sha256={})),patch.object(campaign,"input_binding",return_value=BINDING|dict(source=campaign.identity(source))),patch.object(campaign,"run_with_input",side_effect=invoked) as run:
            self.assertEqual(campaign.main(),1 if failure else 0);count=1 if failure in ("native","checker") else 2;self.assertEqual(run.call_count,count)
            before=Path(str(output)+".manifest.json").read_bytes();self.assertEqual(campaign.main(),1);self.assertEqual(run.call_count,count);self.assertEqual(Path(str(output)+".manifest.json").read_bytes(),before)
        with gzip.open(str(output)+".runs.jsonl.gz","rt") as stream:raw=[json.loads(l) for l in stream]
        return json.loads(Path(str(output)+".manifest.json").read_text()),raw

    def test_raw_before_check_original_pair_stop_first_no_overwrite(self):
        for failure in (None,"native","checker","second"):
            with self.subTest(failure=failure),tempfile.TemporaryDirectory() as temp:
                root=Path(temp);manifest,raw=self.run_main(root,failure);count=1 if failure in ("native","checker") else 2
                self.assertEqual((manifest["raw_records"],len(raw)),(count,count));self.assertEqual(manifest["status"],"failed" if failure else "complete");self.assertEqual(manifest["raw_identity"],campaign.identity(Path(str(root/"epoch.tsv")+".runs.jsonl.gz")))
                if failure:self.assertFalse((root/"epoch.tsv").exists());self.assertTrue((root/"epoch.tsv.failure.json").exists())
                else:self.assertEqual(len((root/"epoch.tsv").read_text().splitlines()),3)


if __name__=="__main__":unittest.main()
