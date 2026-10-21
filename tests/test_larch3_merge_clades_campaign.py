"""Synthetic C57 checker regressions, NOT native/full-science oracles."""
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
import benchmark_larch3_merge_clades as campaign
from test_larch3_merge_clade_campaign import packet as previous_fixture, line, BINDING, CONFIG


def packet(config=CONFIG,tree_result=False):
    p=previous_fixture(config,tree_result=tree_result);records=[campaign.parse_response(text) for text in p["stdout"].splitlines()];jobs=[r for tag,_,r in records if tag=="spr_job"]
    old=next(r for tag,_,r in records if tag=="merge_clade");common={key:old.get(key,0) for key in campaign.MERGE_FIELDS};common.update(count=3,added=3,graphs_added=4,anchored_calls=3,anchored_successes=3,total_ns=5000,
        merge_anchored_attempt_ns=1200,merge_anchored_local_ns=360,merge_anchored_count_ns=240,anchored_outside_node_scans=3*BINDING["nodes"],anchored_outside_edge_scans=3*BINDING["edges"])
    requests=[];local_n=local_e=clade_e=outside_n=outside_e=logical_n=logical_e=0;pn,pe=BINDING["nodes"],BINDING["edges"]
    for i,(clade,job) in enumerate(zip(campaign.CLADES,jobs)):
        k=clade["end"]-clade["begin"];fn,fe=int(job["assigned_nodes"]),int(job["assigned_edges"])
        requests.append(dict(input=i,fragment_slot=campaign.SPR_SLOTS[i],fragment_generation=2,source_node=clade["node"],source_parent=clade["parent"],source_edge=clade["edge"],preorder_begin=clade["begin"],
            preorder_end=clade["end"],subtree_nodes=k,subtree_leaves=clade["leaves"],boundary_entries=31,anchor_prepared=1,attempted=1,added=1,problem=0,problem_offset=0,anchor_prepare_ns=20+i,add_ns=500+100*i))
        local_n+=fn-1;local_e+=fe;clade_e+=fe-1;outside_n+=pn-k;outside_e+=pe-k;logical_n+=pn-k+fn-1;logical_e+=pe-k+fe
    common.update(anchored_local_nodes=local_n,anchored_local_edges=local_e,anchored_clade_edges=clade_e,anchored_outside_nodes=outside_n,anchored_outside_edges=outside_e,anchored_logical_nodes=logical_n,
        anchored_logical_edges=logical_e,source_nodes=pn+logical_n,source_edges=pe+logical_e,duplicate_nodes=pn+logical_n-int(common["output_nodes"])-3,duplicate_edges=pe+logical_e-int(common["output_edges"]))
    lines=[]
    for tag,name,fields in records:
        if tag=="merge_clade":
            lines.append(line("merge_clades",name,**common));lines.extend(line("merge_clades_request",name,**request) for request in requests)
        else:lines.append(line(tag,name,**fields))
    p["stdout"]="\n".join(lines)+"\n";return p


def corrupt(kind,key,value,name="joined",occurrence=0):
    p=packet();lines=p["stdout"].splitlines()
    for i,text in enumerate(lines):
        tag,who,fields=campaign.parse_response(text)
        if tag==kind and (name is None or who==name):
            if occurrence:occurrence-=1;continue
            fields[key]=value;lines[i]=line(tag,who,**fields);break
    else:raise AssertionError("bad synthetic mutation")
    p["stdout"]="\n".join(lines)+"\n";return p


class MergeCladesCheckerTests(unittest.TestCase):
    def test_fixed_recipe_same35_commands_134_responses_clean_metadata_and_ONEquota(self):
        r=campaign.fixed_recipe();self.assertEqual((r["children"],r["workspace_effects"],r["stdout_lines"],r["merge_count"],r["validation_jobs"],r["valid_trials"],r["search_queries"]),(4,35,134,3,14,24,27))
        self.assertEqual(r["inventory_graph_counts"],[8,8,4,7,7,4,5,5,1,0]);self.assertEqual(r["validation_admission_bytes"],[v*campaign.MIB for v in (1536,1152,1536,1152,1216,704)])
        self.assertEqual(r["merge_admission_bytes"],1440*campaign.MIB);self.assertEqual((len(campaign.MERGE_FIELDS),len(campaign.REQUEST_FIELDS),len(campaign.MEASUREMENT_FIELDS)),(105,18,26))
        for obsolete in ("merge_clade_calls","merge_node","merge_fragment","survivor_reservation_bytes","validation_survivor_admission_bytes","spr_before_input_drops_admission_bytes"):self.assertNotIn(obsolete,r)
        self.assertTrue(all(r[key]==0 for key in ("pb_exports","state_exports","script_exports","warmups","preparation_children","retries","history_walks","runs_20B")))

    def test_actual_three_pair_command_oldsingle_unchanged_and_explicit_limits(self):
        source=campaign.stdin_source("source.pb");self.assertEqual(len(source.splitlines()),35);self.assertEqual(source.count("merge_clades("),1)
        self.assertIn("merge_clades(joined,parent_0,12,improved_0,13,improved_1,15,improved_2);",source);self.assertNotIn("merge_clade(",source)
        self.assertEqual(len(campaign.prior.MERGE_FIELDS),117);campaign.prior.audit_stdout(previous_fixture(),CONFIG,BINDING)
        command=campaign.cli_command("larch3",CONFIG)
        for key,value in (("merge-bytes",str(256*campaign.MIB)),("working-bytes",str(128*campaign.MIB)),("output-bytes",str(128*campaign.MIB))):self.assertEqual(command[command.index("--"+key)+1],value)

    def test_four_configs_actual_small_rows_once_common_and_stable_owner_survival(self):
        for config in campaign.CONFIGURATIONS:
            p=packet(config);self.assertEqual(len(p["stdout"].splitlines()),134);proof=campaign.audit_stdout(p,config,BINDING)
            self.assertEqual((proof["merge"]["count"],proof["merge"]["added"],proof["merge"]["published"]),("3","3","1"))
            self.assertEqual([r["source_node"] for r in proof["merge_requests"]],["12","13","15"]);self.assertEqual(proof["graphs"][-2][0]["handle"],"4:2")
            self.assertEqual(proof["science"]["selection_signature"],"18292765387683707212");self.assertEqual([v["graphs"] for v in proof["inventories"]],["8","8","4","7","7","4","5","5","1","0"])
            row=campaign.measurement_row(config,p,proof);self.assertEqual(row["merge_add_total_ns"],1800);self.assertNotIn("merge_add_ns",row)

    def test_no_unique_tree_improvement_or_tree_fast_path_gate(self):
        for tree in (True,False):
            p=packet(tree_result=tree);proof=campaign.audit_stdout(p,CONFIG,BINDING);self.assertEqual(proof["merge"]["tree_fast_path"],str(int(tree)));self.assertEqual(proof["merge"]["graphs_added"],"4")

    def test_common_success_prefix_flags_and_separate_publication_not_added_count(self):
        for key,value in (("count","2"),("added","1"),("published","3"),("graphs_added","3"),("add_calls","3"),("add_successes","0"),("anchored_calls","1"),("anchored_successes","2"),
                ("anchored_failures","1"),("snapshot_calls","3"),("workers_used","4"),("source_bound","0"),("cancelled","1")):
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt("merge_clades",key,value),CONFIG,BINDING)

    def test_every_actual_ordered_request_anchor_identity_prefix_and_problem(self):
        for index in range(3):
            for key,value in (("input","9"),("fragment_slot","9"),("fragment_generation","1"),("source_node","99"),("source_parent","4"),("source_edge","99"),("preorder_begin","1"),
                    ("preorder_end","1"),("subtree_nodes","1"),("subtree_leaves","1"),("boundary_entries","1"),("anchor_prepared","0"),("attempted","0"),("added","0"),("problem","1"),("problem_offset","1")):
                with self.subTest(index=index,key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt("merge_clades_request",key,value,occurrence=index),CONFIG,BINDING)

    def test_requests_not_whole_budgets_atlases_generatedowners_or_extra_rows(self):
        for key in ("controller_peak_bytes","atlas_nodes","output_nodes","graphs_added"):
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt("merge_clades_request",key,"1"),CONFIG,BINDING)
        for change in (lambda s:s.replace("merge_clades_request joined ","merge_clades_request joined_0 ",1),lambda s:"\n".join(line for line in s.splitlines() if not line.startswith("merge_clades_request joined input=2"))+"\n",
                lambda s:s+next(line for line in s.splitlines() if line.startswith("merge_clades_request "))+"\n"):
            p=packet();p["stdout"]=change(p["stdout"])
            with self.assertRaises(ValueError):campaign.audit_stdout(p,CONFIG,BINDING)

    def test_three_independent_original_parent_variant_counts_not_cumulative_grafts(self):
        proof=campaign.audit_stdout(packet(),CONFIG,BINDING);m=proof["merge"];self.assertEqual(int(m["source_nodes"]),4*BINDING["nodes"]+3)
        self.assertEqual((int(m["anchored_outside_node_scans"]),int(m["anchored_outside_edge_scans"])),(3*BINDING["nodes"],3*BINDING["edges"]))
        for key in ("anchored_local_nodes","anchored_local_edges","anchored_clade_edges","anchored_outside_node_scans","anchored_outside_edge_scans","anchored_outside_nodes","anchored_outside_edges","anchored_logical_nodes","anchored_logical_edges","source_nodes","source_edges"):
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt("merge_clades",key,"1"),CONFIG,BINDING)
        with self.assertRaises(ValueError):campaign.audit_stdout(corrupt("merge_clades","source_nodes",str(4*BINDING["nodes"]+6)),CONFIG,BINDING)

    def test_mapping_overlaps_add_and_request_timers_are_serial_actual_not_tripled_common(self):
        clocks=dict(merge_anchored_mapping_ns=300,merge_add_attempt_ns=800,merge_anchored_bind_ns=920,bind_ns=950,merge_add_ranks_ns=100,total_ns=6000)
        def timed(changes):
            p=packet();lines=[]
            for text in p["stdout"].splitlines():
                tag,name,fields=campaign.parse_response(text)
                if tag=="merge_clades":fields.update(clocks|changes)
                lines.append(line(tag,name,**fields))
            p["stdout"]="\n".join(lines)+"\n";return p
        self.assertGreater(clocks["merge_anchored_mapping_ns"]+clocks["merge_add_attempt_ns"],clocks["merge_anchored_bind_ns"]);campaign.audit_stdout(timed({}),CONFIG,BINDING)
        for changes in (dict(merge_anchored_mapping_ns=921),dict(merge_add_attempt_ns=921),dict(bind_ns=919)):
            with self.subTest(changes=changes),self.assertRaises(ValueError):campaign.audit_stdout(timed(changes),CONFIG,BINDING)
        for kind,key,value in (("merge_clades","merge_anchored_attempt_ns","1801"),("merge_clades","total_ns","1"),("merge_clades_request","anchor_prepare_ns","6000"),("merge_clades_request","add_ns","6000")):
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(kind,key,value),CONFIG,BINDING)

    def test_shared_three_budget_cleanup_once_and_actual_native_work_scopes(self):
        for key,value in (("reserved_bytes",str(1696*campaign.MIB)),("controller_current_bytes","1"),("merger_current_bytes","1"),("output_current_bytes","0"),
                ("output_limit_bytes",str(384*campaign.MIB)),("merger_limit_bytes","1"),("atlas_index_bytes","1"),("anchored_map_bytes","0"),("merge_index_bytes","9000000"),("add_rank_sort_calls","3")):
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt("merge_clades",key,value),CONFIG,BINDING)

    def test_final_all15_semantics_sources_unchanged_and_result_survives_every_drop(self):
        for key in campaign.VALIDATION_FIELDS:
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt("validation_job",key,"9999999",occurrence=1),CONFIG,BINDING)
        for kind,key,value,name,index in (("object","kind","anchored_fragment","joined",0),("object","handle","4:1","joined",0),("object","private_owned_bytes","99999","parent_0",5),
                ("dropped","handle","0:1","improved_0",0),("spr_job","initial_score","999999","improved_0",0),("spr_trial","state_before","1","improved_0",7)):
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(kind,key,value,name,index),CONFIG,BINDING)

    def test_strict_unsigned_schemas_actual_invocation_wait4_and_zero_clocks(self):
        for value in ("-1","nan","1.0","１２",str(1<<64)):
            with self.assertRaises(ValueError):campaign.audit_stdout(corrupt("merge_clades_request","input",value),CONFIG,BINDING)
        p=packet();campaign.audit_invocation(p,p["command"],p["stdin"]);p["stdin_sha256"]="wrong"
        with self.assertRaises(ValueError):campaign.audit_invocation(p,p["command"],p["stdin"])
        for value in ("nan","inf","-1","0.000001"):
            p=packet();p["native_measurements"]["process_wall_seconds"]=value
            with self.assertRaises(ValueError):campaign.audit_stdout(p,CONFIG,BINDING)
        p=packet();lines=[]
        for text in p["stdout"].splitlines():
            tag,name,fields=campaign.parse_response(text)
            if tag in ("merge_clades","merge_clades_request"):fields={key:(0 if key.endswith("_ns") else value) for key,value in fields.items()}
            lines.append(line(tag,name,**fields))
        p["stdout"]="\n".join(lines)+"\n";campaign.audit_stdout(p,CONFIG,BINDING)

    def run_main(self,root,failure=None):
        output=root/"epoch.tsv";workload=root/"larch3";runner=root/"measure";source=root/"source.pb"
        for path in (workload,runner,source):path.write_bytes(b"synthetic")
        def invoked(command,runner,stdin,timeout,address_space):
            config=dict(storage=command[command.index("--storage")+1],workers=int(command[command.index("--workers")+1]));p=packet(config);p.update(command=command,stdin=stdin,stdin_sha256=hashlib.sha256(stdin.encode()).hexdigest())
            if failure=="native":p.update(returncode=7,stderr="preserved original synthetic failure")
            if failure=="checker":p["stdout"]=p["stdout"].replace("graphs_added=4","graphs_added=3",1)
            self.assertEqual((timeout,address_space),(300,256<<30));return p
        argv=["checker","--workload",str(workload),"--runner",str(runner),"--input",str(source),"--output",str(output)]
        with patch.object(sys,"argv",argv),patch.object(campaign,"archived",side_effect=lambda p:Path(p).resolve()),patch.object(campaign,"build_identity",return_value={}),\
                patch.object(campaign,"source_identity",return_value=dict(commit="synthetic",source_sha256={})),patch.object(campaign,"input_binding",return_value=BINDING|dict(source=campaign.identity(source),parent_sample_count=1,parent_sample_id=12)),\
                patch.object(campaign,"run_with_input",side_effect=invoked) as run:
            self.assertEqual(campaign.main(),1 if failure else 0);self.assertEqual(run.call_count,1 if failure else 4)
            original=Path(str(output)+".manifest.json").read_bytes();self.assertEqual(campaign.main(),1);self.assertEqual(run.call_count,1 if failure else 4);self.assertEqual(Path(str(output)+".manifest.json").read_bytes(),original)
        with gzip.open(str(output)+".runs.jsonl.gz","rt") as stream:raw=[json.loads(text) for text in stream]
        return json.loads(Path(str(output)+".manifest.json").read_text()),raw

    def test_four_synthetic_children_original_failures_retained_raw_before_check_no_retry(self):
        for failure in (None,"native","checker"):
            with self.subTest(failure=failure),tempfile.TemporaryDirectory() as temporary:
                root=Path(temporary);m,raw=self.run_main(root,failure);self.assertEqual((m["raw_records"],len(raw)),(1,1) if failure else (4,4));self.assertEqual(m["status"],"failed" if failure else "complete")
                self.assertTrue(raw[0]["stdin"] and raw[0]["stdout"]);self.assertEqual(len(list(root.glob("*.pb"))),1)
                if failure:self.assertTrue((root/"epoch.tsv.failure.json").exists());self.assertFalse((root/"epoch.tsv").exists())
                else:self.assertEqual(len((root/"epoch.tsv").read_text().splitlines()),5)


if __name__=="__main__":unittest.main()
