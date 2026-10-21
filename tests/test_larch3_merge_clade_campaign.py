"""Synthetic C56 checker controls, NOT native or independent biology proof."""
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
import benchmark_larch3_merge_clade as campaign
from test_larch3_fragment_spr_campaign import packet as previous_fixture, line, BINDING, CONFIG


def packet(config=CONFIG,tree_result=False):
    old=[campaign.parse_response(text) for text in previous_fixture(config,improve=not tree_result)["stdout"].splitlines()[:-4]]
    parent=copy.deepcopy(next(fields for tag,name,fields in old if tag=="object" and name=="parent_0"));result=[];at=phase=0
    mapping={"0:2":"0:2","1:2":"2:2","2:2":"3:2"}
    while at<len(old):
        tag,name,fields=old[at];fields=copy.deepcopy(fields);at+=1
        if tag=="objects":
            count=int(fields["graphs"]);graphs=[]
            for _ in range(count):
                kind,n,g=old[at];at+=1;g=copy.deepcopy(g)
                if n in campaign.IMPROVED:g["handle"]=mapping[g["handle"]]
                graphs.append((n,g))
            if phase>=2:graphs.append(("parent_0",copy.deepcopy(parent)));graphs.sort(key=lambda g:int(g[1]["handle"].split(":")[0]))
            private=sum(int(g.get("private_owned_bytes",0)) for _,g in graphs);private_count=sum(g["budget"]=="private" for _,g in graphs)
            fields.update(graphs=len(graphs),private_owned_bytes=private,private_reserved_bytes=private_count*128*campaign.MIB,owned_bytes=int(fields["main_owned_bytes"])+private,reserved_bytes=(512+128*private_count)*campaign.MIB)
            result.append(line(tag,name,**fields));result.extend(line("object",n,**g) for n,g in graphs);phase+=1;continue
        if tag=="dropped" and name=="parent_0":continue
        if tag=="dropped" and name!="source":
            count=int(fields["retained_graphs"])+1;fields.update(retained_graphs=count,workspace_owned_bytes=int(fields["workspace_owned_bytes"])+int(parent["private_owned_bytes"]),reserved_bytes=(512+128*count)*campaign.MIB)
        if tag=="spr":fields["reserved_bytes"]=1824*campaign.MIB
        if tag=="spr_job":fields["handle"]=mapping[fields["handle"]]
        if tag=="validation_job" and name in campaign.IMPROVED:fields["source_slot"]=campaign.SPR_SLOTS[campaign.IMPROVED.index(name)]
        if tag=="validated":
            original=int(fields["reserved_bytes"])//campaign.MIB;fields["reserved_bytes"]=(1536 if original==1408 else 1152 if original==1024 else original)*campaign.MIB
        result.append(line(tag,name,**fields))
    parsed=[campaign.parse_response(text) for text in result];jobs=[r for tag,_,r in parsed if tag=="spr_job"]
    merged={key:0 for key in campaign.MERGE_FIELDS};pn,pe=BINDING["nodes"],BINDING["edges"];fn,fe=int(jobs[0]["assigned_nodes"]),int(jobs[0]["assigned_edges"]);k=696
    logical_n=pn-k+fn-1;logical_e=pe-k+fe;n=pn if tree_result else pn+11;e=pe if tree_result else pe+19
    merged.update(handle_slot=4,handle_generation=2,parent_slot=1,parent_generation=1,fragment_slot=0,fragment_generation=2,source_node=12,source_parent=5,source_edge=11,
        preorder_begin=73,preorder_end=769,subtree_nodes=k,subtree_leaves=516,boundary_entries=31,reserved_bytes=1440*campaign.MIB,output_nodes=n,output_edges=e,output_mutations=17054 if tree_result else 17060,output_alleles=17054 if tree_result else 17060,
        workers_requested=config["workers"],workers_used=1,atlas_nodes=pn,atlas_edges=pe,atlas_leaves=BINDING["leaves"],atlas_index_bytes=32*pn,atlas_validation_ns=1200,atlas_plan_ns=500,atlas_total_ns=1800,
        atlas_prepare_ns=2000,initialize_ns=100,bind_ns=300,anchor_prepare_ns=20,add_ns=500,validation_ns=300,total_ns=4000,
        graphs_added=2,source_nodes=pn+logical_n,source_edges=pe+logical_e,duplicate_nodes=pn+logical_n-n-1,duplicate_edges=pe+logical_e-e,unique_leaf_sets=13000,unique_partitions=3000,
        merge_index_bytes=800000,stored_genome_nodes=10000,stored_genome_entries=30000,add_calls=1,add_successes=1,anchored_calls=1,anchored_successes=1,
        anchored_local_nodes=fn-1,anchored_local_edges=fe,anchored_clade_edges=fe-1,anchored_outside_node_scans=pn,anchored_outside_edge_scans=pe,anchored_outside_nodes=pn-k,anchored_outside_edges=pe-k,
        anchored_logical_nodes=logical_n,anchored_logical_edges=logical_e,anchored_map_bytes=(pn+pe)*8,snapshot_calls=1,add_rank_sort_calls=1,add_rank_sort_comparisons=100000,add_rank_sort_workspace_bytes=80000,
        merge_add_attempt_ns=100,merge_add_ranks_ns=20,merge_anchored_attempt_ns=400,merge_anchored_bind_ns=200,merge_anchored_mapping_ns=30,merge_anchored_local_ns=120,merge_anchored_count_ns=80,merge_snapshot_ns=100,
        tree_fast_path=int(tree_result),nodes_checked=n,edges_checked=e,genome_branch_visits=1000000,genome_leaf_visits=30000,genome_shared_subtrees_skipped=1234,genome_shared_entries_skipped=50000)
    for key in ("atlas_prepared","merger_initialized","source_bound","anchor_prepared","added","snapshot_attempted","snapshot_complete","validated","published"):merged[key]=1
    if not tree_result:merged.update(leaf_set_nodes=n,leaf_set_index_bytes=100000,leaf_union_visits=200000,leaf_multiway_calls=1000,leaf_multiway_operands=3000,leaf_multiway_node_visits=10000,leaf_multiway_new_branches=100,leaf_multiway_workspace_bytes=100000)
    for prefix,limit,peak in (("controller",32,600000),("merger",256,8000000),("output",128,4000000)):
        merged.update({prefix+"_"+key:value for key,value in dict(limit_bytes=limit*campaign.MIB,current_bytes=1000000 if prefix=="output" else 0,peak_bytes=peak,scratch_peak_bytes=200000,allocations=30,tracked_copy_bytes=10000).items()})
    result.append(line("merge_clade","joined",**merged));pgraphs={name:g for tag,name,g in parsed if tag=="object" and name in ("parent_0",)+campaign.IMPROVED}
    pgraphs["joined"]=dict(handle="4:2",kind="merged_result",nodes=n,edges=e,mutations=merged["output_mutations"],load=0,budget="private",private_owned_bytes=1000000,private_reserved_bytes=128*campaign.MIB)
    order=(campaign.IMPROVED[0],"parent_0")+campaign.IMPROVED[1:]+("joined",)
    def inventory(names):
        private=sum(int(pgraphs[name]["private_owned_bytes"]) for name in names)
        result.append(line("objects",graphs=len(names),has_run=0,main_owned_bytes=20,main_reserved_bytes=512*campaign.MIB,private_owned_bytes=private,private_reserved_bytes=len(names)*128*campaign.MIB,
            run_owned_bytes=0,run_reserved_bytes=0,owned_bytes=20+private,reserved_bytes=(512+128*len(names))*campaign.MIB,aggregate_limit_bytes=2048*campaign.MIB,loads=1,inspections=0))
        result.extend(line("object",name,**pgraphs[name]) for name in names)
    def validate(reservation):
        summary={key:0 for key in campaign.VALIDATION_SUMMARY_FIELDS};summary.update(count=1,workers_requested=config["workers"],workers_used=1,submitted=1,succeeded=1,peak_active_job_lifetimes=1,reserved_bytes=reservation*campaign.MIB,
            native_aggregate_reserved_bytes=1000000+32*campaign.MIB+100,control_bytes=100,total_ns=300,prepare_ns=50,batch_ns=200,controller_limit_bytes=32*campaign.MIB,controller_peak_bytes=150,controller_allocations=3)
        result.append(line("validated",**summary));j={key:0 for key in campaign.VALIDATION_JOB_FIELDS};j.update(input=0,source_slot=4,source_generation=2,status=2,validation_ns=100,scratch_limit_bytes=32*campaign.MIB,scratch_peak_bytes=2000000,scratch_tagged_peak_bytes=1000000,scratch_allocations=3)
        j.update({key:merged[key] for key in campaign.VALIDATION_FIELDS});result.append(line("validation_job","joined",**j))
    inventory(order);validate(1216);inventory(order);private=sum(int(g["private_owned_bytes"]) for g in pgraphs.values())
    for i,name in enumerate(("parent_0",)+campaign.IMPROVED):
        private-=int(pgraphs[name]["private_owned_bytes"]);count=4-i;result.append(line("dropped",name,handle=pgraphs[name]["handle"],retained_graphs=count,loads=1,workspace_owned_bytes=20+private,reserved_bytes=(512+128*count)*campaign.MIB))
    validate(704);inventory(("joined",));result.append(line("dropped","joined",handle="4:2",retained_graphs=0,loads=1,workspace_owned_bytes=20,reserved_bytes=512*campaign.MIB));inventory(())
    p=previous_fixture(config,improve=not tree_result);p["stdout"]="\n".join(result)+"\n";return p


def corrupt(kind,key,value,name=None,occurrence=0):
    p=packet();lines=p["stdout"].splitlines()
    for i,text in enumerate(lines):
        tag,who,fields=campaign.parse_response(text)
        if tag==kind and (name is None or who==name):
            if occurrence:occurrence-=1;continue
            fields[key]=value;lines[i]=line(tag,who,**fields);break
    else:raise AssertionError("bad synthetic mutation")
    p["stdout"]="\n".join(lines)+"\n";return p


class MergeCladeCheckerTests(unittest.TestCase):
    def test_fixed_four_child_35_command_131_line_recipe_and_all_LIMITs(self):
        r=campaign.fixed_recipe();self.assertEqual((r["children"],r["workspace_effects"],r["stdout_lines"],r["validation_jobs"],r["valid_trials"]),(4,35,131,14,24))
        self.assertEqual(r["inventory_graph_counts"],[8,8,4,7,7,4,5,5,1,0]);self.assertEqual((r["spr_admission_bytes"],r["merge_admission_bytes"],r["joined_validation_before_drops_bytes"],r["joined_validation_survivor_bytes"]),tuple(v*campaign.MIB for v in (1824,1440,1216,704)))
        self.assertEqual((len(campaign.MERGE_FIELDS),len(set(campaign.MERGE_FIELDS)),len(campaign.MEASUREMENT_FIELDS)),(117,117,26))
        self.assertTrue(all(r[key]==0 for key in ("pb_exports","state_exports","script_exports","warmups","preparation_children","retries","history_walks","runs_20B")))

    def test_actual_script_retained_parent_one_merge_and_explicit_merge_limit(self):
        source=campaign.stdin_source("source.pb");self.assertEqual(len(source.splitlines()),35);self.assertEqual(source.count("merge_clade("),1)
        self.assertIn("merge_clade(joined,parent_0,12,improved_0);",source);self.assertGreater(source.index("drop(parent_0)"),source.index("merge_clade("));self.assertNotIn("save(",source)
        command=campaign.cli_command("larch3",CONFIG)
        for key,value in (("working-bytes",str(128*campaign.MIB)),("merge-bytes",str(256*campaign.MIB)),("fitch-genome-access","stream-bulk"),("fitch-emission","journal")):
            self.assertEqual(command[command.index("--"+key)+1],value)

    def test_all_configs_117fields_actual_ABA_order_and_both_inputs_survive(self):
        for config in campaign.CONFIGURATIONS:
            p=packet(config);self.assertEqual(len(p["stdout"].splitlines()),131);proof=campaign.audit_stdout(p,config,BINDING)
            self.assertEqual([v["graphs"] for v in proof["inventories"]],["8","8","4","7","7","4","5","5","1","0"])
            self.assertEqual([j["handle"] for j in proof["spr_jobs"]],["0:2","2:2","3:2"]);self.assertEqual(proof["graphs"][-2][0]["handle"],"4:2")
            self.assertEqual(proof["science"]["selection_signature"],"18292765387683707212");self.assertEqual(proof["merge"]["workers_used"],"1")

    def test_tree_or_DAG_result_without_novelty_or_improvement_gate(self):
        for tree in (False,True):
            proof=campaign.audit_stdout(packet(tree_result=tree),CONFIG,BINDING)
            self.assertEqual(proof["merge"]["tree_fast_path"],str(int(tree)));self.assertEqual(proof["merge"]["graphs_added"],"2")
            self.assertEqual(proof["graphs"][-2][0]["kind"],"merged_result")

    def test_exact_checked_parent_fragment_output_handles_and_anchor(self):
        for key,value in (("handle_slot","0"),("handle_generation","1"),("parent_slot","0"),("parent_generation","2"),("fragment_slot","2"),("fragment_generation","1"),
                ("source_node","13"),("source_parent","4"),("source_edge","12"),("preorder_begin","72"),("preorder_end","770"),("subtree_nodes","697"),("subtree_leaves","515"),("boundary_entries","1")):
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt("merge_clade",key,value,"joined"),CONFIG,BINDING)

    def test_native_successful_prefix_is_not_unique_geometry(self):
        for key,value in (("graphs_added","1"),("add_calls","2"),("add_successes","0"),("add_failures","1"),("anchored_calls","0"),("anchored_successes","0"),("anchored_failures","1"),
                ("snapshot_calls","2"),("snapshot_failures","1"),("workers_used","4"),("published","0"),("added","0"),("source_bound","0"),("cancelled","1")):
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt("merge_clade",key,value,"joined"),CONFIG,BINDING)

    def test_local_outside_full_scans_and_equivalent_input_counts(self):
        for key in ("anchored_local_nodes","anchored_local_edges","anchored_clade_edges","anchored_outside_node_scans","anchored_outside_edge_scans","anchored_outside_nodes","anchored_outside_edges","anchored_logical_nodes","anchored_logical_edges","source_nodes","source_edges"):
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt("merge_clade",key,"1","joined"),CONFIG,BINDING)

    def test_three_separate_budget_cleanup_and_global_map_rank_work(self):
        for key,value in (("reserved_bytes",str(1024*campaign.MIB)),("controller_current_bytes","1"),("merger_current_bytes","1"),("output_current_bytes","0"),("merger_limit_bytes",str(128*campaign.MIB)),
                ("controller_peak_bytes","425567"),("merge_index_bytes","9000000"),("anchored_map_bytes","0"),("add_rank_sort_workspace_bytes","0"),("add_rank_sort_calls","0"),("add_rank_sort_comparisons","0")):
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt("merge_clade",key,value,"joined"),CONFIG,BINDING)

    def test_native_and_outer_timer_nesting_no_fragment_total_or_parallel_sum(self):
        for key,value in (("atlas_total_ns","1"),("atlas_prepare_ns","1"),("merge_anchored_mapping_ns","201"),("merge_add_attempt_ns","201"),("merge_add_ranks_ns","101"),
                ("merge_anchored_local_ns","500"),("merge_anchored_attempt_ns","501"),("merge_snapshot_ns","4001"),("total_ns","1")):
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt("merge_clade",key,value,"joined"),CONFIG,BINDING)
        p=packet();lines=[]
        for text in p["stdout"].splitlines():
            tag,name,fields=campaign.parse_response(text)
            if tag=="merge_clade":fields={k:(0 if k.endswith("_ns") else v) for k,v in fields.items()}
            lines.append(line(tag,name,**fields))
        p["stdout"]="\n".join(lines)+"\n";campaign.audit_stdout(p,CONFIG,BINDING)

    def test_mapping_allocation_plus_in_add_fill_partly_overlap_ordinary_add_timer(self):
        # Native scope model:100 allocation before add +200 map fill IN add.
        # Other add work600 => add800, mapping300, bind920 (incl overhead20).
        # Both intervals fit bind although their SUM1100 does not. This is the
        # real merge.cpp1043/856 accumulator contract, not timing slack.
        clocks=dict(merge_anchored_mapping_ns=300,merge_add_attempt_ns=800,merge_anchored_bind_ns=920,bind_ns=950,merge_add_ranks_ns=100)
        def timed_packet(changes):
            p=packet();lines=[]
            for text in p["stdout"].splitlines():
                tag,name,fields=campaign.parse_response(text)
                if tag=="merge_clade":fields.update(clocks|changes)
                lines.append(line(tag,name,**fields))
            p["stdout"]="\n".join(lines)+"\n";return p
        self.assertGreater(clocks["merge_anchored_mapping_ns"]+clocks["merge_add_attempt_ns"],clocks["merge_anchored_bind_ns"])
        campaign.audit_stdout(timed_packet({}),CONFIG,BINDING)
        for changes in (dict(merge_anchored_mapping_ns=921),dict(merge_add_attempt_ns=921),dict(bind_ns=919)):
            with self.subTest(changes=changes),self.assertRaises(ValueError):campaign.audit_stdout(timed_packet(changes),CONFIG,BINDING)

    def test_joined_all15_semantics_not_assumed_tree_fast_path_and_survive_drops(self):
        for key in campaign.VALIDATION_FIELDS:
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt("validation_job",key,"9999999","joined",1),CONFIG,BINDING)
        for kind,key,value,name,occurrence in (("merge_clade","output_nodes","9984","joined",0),("merge_clade","nodes_checked","1","joined",0),("object","kind","anchored_fragment","joined",0),
                ("object","private_owned_bytes","999999","parent_0",5),("object","mutations","1","improved_0",3),("dropped","handle","4:1","joined",0),("validated","reserved_bytes","1",None,4)):
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(kind,key,value,name,occurrence),CONFIG,BINDING)

    def test_original_SPR_science_with_new_handles_and_parent_quota(self):
        for kind,key,value,name,occurrence in (("spr","reserved_bytes",str(1696*campaign.MIB),"improved",0),("spr_job","handle","1:2","improved_1",0),("spr_job","initial_ua_score","31","improved_0",0),
                ("spr_trial","state_before","1","improved_0",7),("spr_trial","accepted","1","improved_0",0),("spr_trial","query_node_site_cells","1","improved_0",0)):
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(kind,key,value,name,occurrence),CONFIG,BINDING)

    def test_unsigned_schema_extra_response_wait4_and_invocation_controls(self):
        for value in ("-1","nan","1.0","１２",str(1<<64)):
            with self.assertRaises(ValueError):campaign.audit_stdout(corrupt("merge_clade","graphs_added",value,"joined"),CONFIG,BINDING)
        with self.assertRaises(ValueError):campaign.audit_stdout(corrupt("merge_clade","invented_novelty","1","joined"),CONFIG,BINDING)
        for value in ("nan","inf","-1","0.000001"):
            p=packet();p["native_measurements"]["process_wall_seconds"]=value
            with self.assertRaises(ValueError):campaign.audit_stdout(p,CONFIG,BINDING)
        p=packet();campaign.audit_invocation(p,p["command"],p["stdin"]);p["stdin_sha256"]="wrong"
        with self.assertRaises(ValueError):campaign.audit_invocation(p,p["command"],p["stdin"])

    def run_main(self,root,failure=None):
        output=root/"epoch.tsv";workload=root/"larch3";runner=root/"measure";source=root/"source.pb"
        for path in (workload,runner,source):path.write_bytes(b"synthetic")
        def invoked(command,runner,stdin,timeout,address_space):
            config=dict(storage=command[command.index("--storage")+1],workers=int(command[command.index("--workers")+1]));p=packet(config);p.update(command=command,stdin=stdin,stdin_sha256=hashlib.sha256(stdin.encode()).hexdigest())
            if failure=="native":p.update(returncode=7,stderr="preserved original synthetic failure")
            if failure=="checker":p["stdout"]=p["stdout"].replace("graphs_added=2","graphs_added=1",1)
            self.assertEqual((timeout,address_space),(300,256<<30));return p
        argv=["checker","--workload",str(workload),"--runner",str(runner),"--input",str(source),"--output",str(output)]
        with patch.object(sys,"argv",argv),patch.object(campaign,"archived",side_effect=lambda p:Path(p).resolve()),patch.object(campaign,"build_identity",return_value={}),\
                patch.object(campaign,"source_identity",return_value=dict(commit="synthetic",source_sha256={})),patch.object(campaign,"input_binding",return_value=BINDING|dict(source=campaign.identity(source),parent_sample_count=1,parent_sample_id=12)),\
                patch.object(campaign,"run_with_input",side_effect=invoked) as run:
            self.assertEqual(campaign.main(),1 if failure else 0);self.assertEqual(run.call_count,1 if failure else 4)
            original=Path(str(output)+".manifest.json").read_bytes();self.assertEqual(campaign.main(),1);self.assertEqual(run.call_count,1 if failure else 4);self.assertEqual(Path(str(output)+".manifest.json").read_bytes(),original)
        with gzip.open(str(output)+".runs.jsonl.gz","rt") as stream:raw=[json.loads(text) for text in stream]
        return json.loads(Path(str(output)+".manifest.json").read_text()),raw

    def test_four_synthetic_children_raw_first_failure_preserved_no_native_or_retry(self):
        for failure in (None,"native","checker"):
            with self.subTest(failure=failure),tempfile.TemporaryDirectory() as temporary:
                root=Path(temporary);m,raw=self.run_main(root,failure);self.assertEqual((m["raw_records"],len(raw)),(1,1) if failure else (4,4));self.assertEqual(m["status"],"failed" if failure else "complete")
                self.assertTrue(raw[0]["stdin"] and raw[0]["stdout"]);self.assertEqual(len(list(root.glob("*.pb"))),1)
                if failure:self.assertTrue((root/"epoch.tsv.failure.json").exists());self.assertFalse((root/"epoch.tsv").exists())
                else:self.assertEqual(len((root/"epoch.tsv").read_text().splitlines()),5)


if __name__=="__main__":unittest.main()
