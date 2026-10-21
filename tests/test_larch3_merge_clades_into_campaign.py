"""Synthetic C58 host checker controls, NOT native or biological oracles."""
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
import benchmark_larch3_merge_clades_into as campaign
from test_larch3_merge_clades_campaign import packet as old_fixture, line, BINDING, CONFIG


def packet(config=None,tree_result=False):
    config=config or CONFIG|dict(arm="fused")
    original=old_fixture(config,tree_result=tree_result)
    rows=[campaign.parse_response(text) for text in original["stdout"].splitlines()]
    def first(tag,name=None):return copy.deepcopy(next(row for kind,who,row in rows if kind==tag and (name is None or who==name)))
    components={tag:first(tag) for tag in ("loaded","sample_batch","sample_job","extract_many","fitch","spr")}
    extracted=[first("extract_job",f"frag_{i}") for i in range(3)]
    assigned=[first("fitch_job",name) for name in campaign.OUTPUT_NAMES]
    jobs=[first("spr_job",name) for name in campaign.IMPROVED]
    trials=[copy.deepcopy(row) for kind,_,row in rows if kind=="spr_trial"]
    components["spr"]["reserved_bytes"]=1824*campaign.MIB
    for index,job in enumerate(jobs):job["handle"]=f"{index+2}:2"
    graphdefs={}
    for kind,name,row in rows:
        if kind=="object" and name not in graphdefs:graphdefs[name]=copy.deepcopy(row)
    for index,name in enumerate(campaign.IMPROVED):graphdefs[name]["handle"]=f"{index+2}:2"
    validators=[]
    for index,(kind,_,row) in enumerate(rows):
        if kind=="validated":validators.append((copy.deepcopy(row),[copy.deepcopy(rows[index+1+j][2]) for j in range(int(row["count"]))]))
    common={key:first("merge_clades")[key] for key in campaign.MERGE_FIELDS}
    pn,pe=BINDING["nodes"],BINDING["edges"];fused=config["arm"]=="fused"
    requests=[];ln=le=ce=on=oe=vn=ve=0
    for index,(clade,job) in enumerate(zip(campaign.CLADES[:2],jobs)):
        k=clade["end"]-clade["begin"];fn,fe=int(job["assigned_nodes"]),int(job["assigned_edges"])
        requests.append(dict(input=index,fragment_slot=index+2,fragment_generation=2,source_node=clade["node"],source_parent=clade["parent"],source_edge=clade["edge"],
            preorder_begin=clade["begin"],preorder_end=clade["end"],subtree_nodes=k,subtree_leaves=clade["leaves"],boundary_entries=31,
            anchor_prepared=1,attempted=1,added=1,problem=0,problem_offset=0,anchor_prepare_ns=20+index,add_ns=500+100*index))
        ln+=fn-1;le+=fe;ce+=fe-1;on+=pn-k;oe+=pe-k;vn+=pn-k+fn-1;ve+=pe-k+fe
    common.update(handle_slot=5,handle_generation=2,count=2,added=2,graphs_added=4 if fused else 3,
        add_calls=2 if fused else 1,add_successes=2 if fused else 1,anchored_calls=2,anchored_successes=2,
        add_rank_sort_calls=1,source_nodes=pn+vn+(pn if fused else 0),source_edges=pe+ve+(pe if fused else 0),
        anchored_local_nodes=ln,anchored_local_edges=le,anchored_clade_edges=ce,anchored_outside_nodes=on,anchored_outside_edges=oe,
        anchored_logical_nodes=vn,anchored_logical_edges=ve,anchored_outside_node_scans=2*pn,anchored_outside_edge_scans=2*pe,
        merge_add_attempt_ns=200 if fused else 100,merge_anchored_attempt_ns=1000,total_ns=6000)
    common["duplicate_nodes"]=int(common["source_nodes"])-int(common["output_nodes"])-3
    common["duplicate_edges"]=int(common["source_edges"])-int(common["output_edges"])
    if fused:common.update(base_slot=0,base_generation=1,base_attempted=1,base_added=1,base_problem=0,base_problem_offset=0,base_add_ns=200)
    ordinary={key:0 for key in campaign.ORDINARY_FIELDS};ordinary.update(handle="6:2",count=2,added=2,published=1,reserved_bytes=1536*campaign.MIB,
        workers_requested=config["workers"],workers_used=1,snapshot_attempted=1,snapshot_complete=1,validated=1,graphs_added=2,
        source_nodes=int(common["output_nodes"])+pn,source_edges=int(common["output_edges"])+pe,add_calls=2,add_successes=2,
        projection_edges=int(common["output_edges"])+pe,projection_mutations=int(common["output_mutations"])+BINDING["mutations"],
        projection_alleles=int(common["output_alleles"])+BINDING["source_alleles"],snapshot_clade_assignments=common["output_edges"],
        validated_nodes=common["output_nodes"],validated_edges=common["output_edges"],initialize_ns=100,add_attempt_ns=200,snapshot_ns=100,validation_ns=300,total_ns=1500)
    ordinary.update({key:common[key] for key in campaign.OUTPUT_FIELDS})
    for prefix in ("merger","output"):
        for field in ("limit_bytes","current_bytes","peak_bytes","scratch_peak_bytes","allocations","tracked_copy_bytes"):ordinary[prefix+"_"+field]=common[prefix+"_"+field]
    ordinary["duplicate_nodes"]=int(ordinary["source_nodes"])-int(ordinary["output_nodes"])-1
    ordinary["duplicate_edges"]=int(ordinary["source_edges"])-int(ordinary["output_edges"])
    result=[];live=[];main=1000020
    def emit(tag,name=None,**fields):result.append(line(tag,name,**fields))
    def objects():
        private=sum(int(graphdefs[name].get("private_owned_bytes",0)) for name in live)
        count=sum(name!="source" for name in live)
        emit("objects",graphs=len(live),has_run=0,main_owned_bytes=main,main_reserved_bytes=512*campaign.MIB,
            private_owned_bytes=private,private_reserved_bytes=count*128*campaign.MIB,run_owned_bytes=0,run_reserved_bytes=0,
            owned_bytes=main+private,reserved_bytes=(512+128*count)*campaign.MIB,aggregate_limit_bytes=2048*campaign.MIB,loads=1,inspections=0)
        for name in live:emit("object",name,**graphdefs[name])
    def validate(index,names):
        summary,entries=copy.deepcopy(validators[index]);summary["reserved_bytes"]=(512+128*sum(name!="source" for name in live)+32+32*len(names))*campaign.MIB
        summary["native_aggregate_reserved_bytes"]=sum(int(graphdefs[name]["private_owned_bytes"]) for name in names)+32*len(names)*campaign.MIB+int(summary["control_bytes"])
        emit("validated",**summary)
        for ordinal,(name,entry) in enumerate(zip(names,entries)):
            slot,generation=campaign.handle(graphdefs[name]["handle"]);entry.update(input=ordinal,source_slot=slot,source_generation=generation)
            emit("validation_job",name,**entry)
    def drop(name):
        nonlocal main
        live.remove(name)
        if name=="source":main=20
        emit("dropped",name,handle=graphdefs[name]["handle"],retained_graphs=len(live),loads=1,
            workspace_owned_bytes=main+sum(int(graphdefs[n].get("private_owned_bytes",0)) for n in live),
            reserved_bytes=(512+128*sum(n!="source" for n in live))*campaign.MIB)
    emit("loaded","source",**components["loaded"]);emit("sample_batch","parent",**components["sample_batch"]);emit("sample_job","parent_0",**components["sample_job"])
    emit("extract_many","frag",**components["extract_many"])
    for index,entry in enumerate(extracted):emit("extract_job",f"frag_{index}",**entry)
    emit("fitch","assigned",**components["fitch"])
    for name,entry in zip(campaign.OUTPUT_NAMES,assigned):emit("fitch_job",name,**entry)
    live=list(campaign.INPUT_NAMES+campaign.OUTPUT_NAMES);objects();validate(0,campaign.OUTPUT_NAMES);objects()
    for name in ("frag_0","frag_1","frag_2"):drop(name)
    validate(1,campaign.OUTPUT_NAMES);objects();emit("spr","improved",**components["spr"])
    for name,entry in zip(campaign.IMPROVED,jobs):emit("spr_job",name,**entry)
    for index,entry in enumerate(trials):emit("spr_trial",campaign.IMPROVED[index//8],**entry)
    live=["source","parent_0",*campaign.IMPROVED,*campaign.OUTPUT_NAMES];objects();validate(2,campaign.IMPROVED);objects()
    for name in campaign.OUTPUT_NAMES:drop(name)
    validate(3,campaign.IMPROVED);objects()
    destination="joined" if fused else "tmp";tag="merge_clades_into" if fused else "merge_clades"
    emit(tag,destination,**common)
    for entry in requests:emit(tag+"_request",destination,**entry)
    graphdefs[destination]=dict(handle="5:2",kind="merged_result",nodes=common["output_nodes"],edges=common["output_edges"],mutations=common["output_mutations"],
        load=0,budget="private",private_owned_bytes=common["output_current_bytes"],private_reserved_bytes=128*campaign.MIB)
    live.append(destination)
    if not fused:
        objects();emit("merged","joined",**ordinary)
        for index,source in enumerate(("5:2","0:1")):emit("merge_input","joined",index=index,source=source,attempted=1,added=1,problem=0,problem_offset=0,add_ns=200)
        graphdefs["joined"]=graphdefs["tmp"]|dict(handle="6:2");live.append("joined");objects();drop("tmp")
    objects();validate(4,("joined",));objects()
    for name in ("source","parent_0",*campaign.IMPROVED):drop(name)
    validate(5,("joined",));objects();drop("joined");objects()
    original["stdout"]="\n".join(result)+"\n"
    return original


def corrupt(config,kind,key,value,name=None,occurrence=0):
    result=packet(config);lines=result["stdout"].splitlines()
    for index,text in enumerate(lines):
        tag,who,fields=campaign.parse_response(text)
        if tag==kind and (name is None or name==who):
            if occurrence:occurrence-=1;continue
            fields[key]=value;lines[index]=line(tag,who,**fields);break
    else:raise AssertionError("bad synthetic mutation")
    result["stdout"]="\n".join(lines)+"\n";return result


class MergeCladesIntoCheckerTests(unittest.TestCase):
    def test_direct_canonical_input_binding_without_history_or_new_acquisition(self):
        path=Path("unchanged-canonical.pb")
        with patch.object(campaign.single.previous.flow,"input_binding",return_value=BINDING) as binding:
            actual=campaign.input_binding(path)
        binding.assert_called_once_with(path)
        self.assertEqual(actual["base_owner"],"main");self.assertEqual(actual["merge_nodes"],[12,13])
        self.assertEqual(actual["merge_fragments"],["improved_0","improved_1"])
        self.assertEqual(actual["nodes"],BINDING["nodes"])

    def test_frozen_eight_children_commands_scopes_and_no_exports(self):
        recipe=campaign.fixed_recipe();self.assertEqual((recipe["children"],recipe["valid_trials"],recipe["search_queries"],recipe["merge_count"]),(8,24,27,2))
        self.assertEqual(len(campaign.CONFIGURATIONS),8);self.assertEqual(recipe["base_owner"],"main")
        for arm,count in (("control",39),("fused",35)):
            source=campaign.stdin_source("source.pb",arm);self.assertEqual(len(source.splitlines()),count)
            self.assertLess(source.index("merge"),source.index("drop(source)"));self.assertIn("spr(improved,2718,12,8,assigned_0,assigned_1,assigned_2);",source)
            self.assertNotIn("save(",source);self.assertEqual(source.count("merge_clades_into("),int(arm=="fused"))
            self.assertEqual(source.count("merge(joined,tmp,source);"),int(arm=="control"));self.assertEqual(source.count("drop(tmp);"),int(arm=="control"))
        self.assertEqual((len(campaign.MERGE_FIELDS),len(campaign.BASE_FIELDS),len(campaign.REQUEST_FIELDS),len(campaign.ORDINARY_FIELDS)),(105,7,18,49))
        self.assertTrue(all(recipe[key]==0 for key in ("pb_exports","state_exports","script_exports","warmups","preparation_children","retries","history_walks","runs_20B")))
        self.assertEqual(recipe["validation_admission_bytes"],[value*campaign.MIB for value in (1536,1152,1536,1152,1216,704)])

    def test_both_arms_all_backings_workers_owner_survival_and_exact_copied_science(self):
        reference=None
        for config in campaign.CONFIGURATIONS:
            current=packet(config);proof=campaign.audit_stdout(current,config,BINDING)
            self.assertEqual(len(current["stdout"].splitlines()),campaign.fixed_recipe()["stdout_lines"][config["arm"]])
            self.assertEqual([int(row["graphs"]) for row in proof["inventories"]],campaign.fixed_recipe()["inventory_graph_counts"][config["arm"]])
            self.assertEqual([row["handle"] for row in proof["spr_jobs"]],["2:2","3:2","4:2"])
            self.assertEqual(proof["graphs"][-2][0]["handle"],"5:2" if config["arm"]=="fused" else "6:2")
            comparable=campaign.comparison(proof)
            if reference is None:reference=comparable
            self.assertEqual(comparable,reference)
            row=campaign.measurement_row(config,current,proof);self.assertEqual(row["snapshot_count"],1 if config["arm"]=="fused" else 2)
            self.assertEqual(row["clade_anchor_add_total_ns"],1100)
            self.assertEqual(int(row["temporary_current_bytes"])>0,config["arm"]=="control")

    def test_occurrence_histories_intentionally_not_equal_or_novelty_gated(self):
        proofs={}
        for arm in ("control","fused"):
            config=CONFIG|dict(arm=arm);proofs[arm]=campaign.audit_stdout(packet(config),config,BINDING)
        self.assertNotEqual(proofs["control"]["final"]["source_nodes"],proofs["fused"]["final"]["source_nodes"])
        self.assertEqual(campaign.comparison(proofs["control"]),campaign.comparison(proofs["fused"]))
        for arm in ("control","fused"):
            config=CONFIG|dict(arm=arm);proof=campaign.audit_stdout(packet(config,tree_result=True),config,BINDING)
            self.assertEqual(proof["validation_work"][4][0]["tree_fast_path"],"1")

    def test_every_fused_base_and_ordered_request_checked_flag_problem_ABA_and_count(self):
        config=CONFIG|dict(arm="fused")
        for key,value in (("base_slot","1"),("base_generation","2"),("base_attempted","0"),("base_added","0"),("base_problem","1"),("base_problem_offset","1"),
                ("count","3"),("added","1"),("graphs_added","3"),("add_calls","1"),("add_rank_sort_calls","2"),("snapshot_calls","2"),("workers_used","4"),("published","2"),("reserved_bytes",str(1568*campaign.MIB))):
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"merge_clades_into",key,value),config,BINDING)
        for occurrence in range(2):
            for key,value in (("input","2"),("fragment_slot","0"),("fragment_generation","1"),("source_node","15"),("subtree_leaves","1"),("added","0"),("problem","1")):
                with self.subTest(occurrence=occurrence,key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"merge_clades_into_request",key,value,occurrence=occurrence),config,BINDING)

    def test_control_tmp_then_BASE_order_two_snapshot_admissions_and_projection_work(self):
        config=CONFIG|dict(arm="control")
        for kind,key,value,name in (("merged","handle","5:2","joined"),("merged","reserved_bytes",str(1568*campaign.MIB),"joined"),
                ("merge_input","source","0:1","joined"),("merge_input","added","0","joined"),("merged","source_nodes","1","joined"),
                ("merged","projection_edges","0","joined"),("merged","projection_mutations","0","joined"),("merged","snapshot_clade_assignments","0","joined"),
                ("dropped","handle","5:1","tmp"),("object","budget","private","source")):
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,kind,key,value,name),config,BINDING)

    def test_full_original_parent_variants_and_fused_global_add_timer_includes_BASE(self):
        config=CONFIG|dict(arm="fused")
        for key in ("anchored_local_nodes","anchored_local_edges","anchored_clade_edges","anchored_outside_node_scans","anchored_outside_edge_scans","anchored_outside_nodes","anchored_outside_edges","anchored_logical_nodes","anchored_logical_edges","source_nodes","source_edges"):
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"merge_clades_into",key,"1"),config,BINDING)
        # Global ordinary-add timing legitimately exceeds initial parent bind;
        # late BASE add owns the extra interval, not hidden tolerance.
        packet_ok=corrupt(config,"merge_clades_into","merge_add_attempt_ns","450")
        campaign.audit_stdout(packet_ok,config,BINDING)
        for key,value in (("merge_add_attempt_ns","501"),("base_add_ns","6000"),("total_ns","1"),("merge_anchored_attempt_ns","1101")):
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"merge_clades_into",key,value),config,BINDING)

    def test_all_owner_MAIN_private_quotas_all15_survivor_semantics_and_rng(self):
        config=CONFIG|dict(arm="fused")
        for kind,key,value,name,occurrence in (("objects","private_reserved_bytes",str(8*128*campaign.MIB),None,0),
                ("object","private_owned_bytes","1","improved_2",1),("spr_job","handle","0:2","improved_0",0),
                ("spr_trial","state_before","1","improved_0",7),("merge_clades_into","controller_current_bytes","1","joined",0),
                ("merge_clades_into","merger_current_bytes","1","joined",0),("merge_clades_into","output_current_bytes","0","joined",0),
                ("dropped","reserved_bytes",str(1280*campaign.MIB),"source",0)):
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,kind,key,value,name,occurrence),config,BINDING)
        for key in campaign.VALIDATION_FIELDS:
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"validation_job",key,"9999999","joined",1),config,BINDING)

    def test_unsigned_schema_invocation_wait4_and_failure_checks(self):
        config=CONFIG|dict(arm="fused")
        for value in ("-1","nan","1.0","１２",str(1<<64)):
            with self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"merge_clades_into","base_slot",value),config,BINDING)
        for value in ("nan","inf","-1","0.000001"):
            current=packet(config);current["native_measurements"]["process_wall_seconds"]=value
            with self.assertRaises(ValueError):campaign.audit_stdout(current,config,BINDING)
        current=packet(config);campaign.audit_invocation(current,current["command"],current["stdin"])
        current["stdin_sha256"]="wrong"
        with self.assertRaises(ValueError):campaign.audit_invocation(current,current["command"],current["stdin"])

    def run_main(self,root,failure=None):
        output=root/"epoch.tsv";workload=root/"larch3";runner=root/"measure";source=root/"source.pb"
        for path in (workload,runner,source):path.write_bytes(b"synthetic")
        calls=[]
        def invoked(command,runner,stdin,timeout,address_space):
            arm="fused" if "merge_clades_into(" in stdin else "control"
            config=dict(storage=command[command.index("--storage")+1],workers=int(command[command.index("--workers")+1]),arm=arm)
            current=packet(config);current.update(command=command,stdin=stdin,stdin_sha256=hashlib.sha256(stdin.encode()).hexdigest());calls.append(config)
            if failure=="native":current.update(returncode=7,stderr="retained original synthetic failure")
            if failure=="checker":current["stdout"]=current["stdout"].replace("graphs_added=3","graphs_added=2",1)
            if failure=="timeout":current.update(returncode=-15,timed_out=True,stderr="retained original synthetic timeout")
            self.assertEqual((timeout,address_space),(300,256<<30));return current
        argv=["checker","--workload",str(workload),"--runner",str(runner),"--input",str(source),"--output",str(output)]
        with patch.object(sys,"argv",argv),patch.object(campaign,"archived",side_effect=lambda path:Path(path).resolve()),patch.object(campaign,"build_identity",return_value={}),\
                patch.object(campaign,"source_identity",return_value=dict(commit="synthetic",source_sha256={})),patch.object(campaign,"input_binding",return_value=BINDING|dict(source=campaign.identity(source))),\
                patch.object(campaign,"run_with_input",side_effect=invoked) as run:
            self.assertEqual(campaign.main(),1 if failure else 0);self.assertEqual(run.call_count,1 if failure else 8)
            original=Path(str(output)+".manifest.json").read_bytes();self.assertEqual(campaign.main(),1);self.assertEqual(run.call_count,1 if failure else 8)
            self.assertEqual(Path(str(output)+".manifest.json").read_bytes(),original)
        with gzip.open(str(output)+".runs.jsonl.gz","rt") as stream:raw=[json.loads(text) for text in stream]
        return json.loads(Path(str(output)+".manifest.json").read_text()),raw,calls

    def test_finite_eight_children_original_raw_before_checker_failure_no_retry(self):
        for failure in (None,"native","checker","timeout"):
            with self.subTest(failure=failure),tempfile.TemporaryDirectory() as temporary:
                root=Path(temporary);manifest,raw,calls=self.run_main(root,failure)
                self.assertEqual((manifest["raw_records"],len(raw)),(1,1) if failure else (8,8))
                self.assertEqual(manifest["status"],"failed" if failure else "complete");self.assertTrue(raw[0]["stdin"] and raw[0]["stdout"])
                if failure:self.assertTrue((root/"epoch.tsv.failure.json").exists());self.assertFalse((root/"epoch.tsv").exists())
                else:self.assertEqual(calls,campaign.CONFIGURATIONS);self.assertEqual(len((root/"epoch.tsv").read_text().splitlines()),9)
                self.assertEqual(len(list(root.glob("*.pb"))),1)


if __name__=="__main__":unittest.main()
