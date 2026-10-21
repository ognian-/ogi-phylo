"""C66 host-only synthetic protocol/cache accounting; tiny native tests own science."""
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
import benchmark_larch3_merger_prepared as campaign
from test_larch3_merger_campaign import packet as retained_fixture, line, BINDING, CONFIG


def packet(config=None):
    config=config or CONFIG|dict(arm="prepared")
    result=retained_fixture(CONFIG|dict(arm="retained"));rows=[campaign.parse_response(text) for text in result["stdout"].splitlines()]
    output=[];prepared=config["arm"]=="prepared";cached=False;index=0
    # Explicit synthetic owner charge includes payload+allocator overhead;
    # no real measurement, native graph or historical packet is transformed.
    extra=800000;payload=600000
    for tag,name,original in rows:
        fields=copy.deepcopy(original)
        if prepared and tag=="merger_publish":
            index+=1;cached=True;tag="merger_publish_prepared"
            fields.update({key:0 for key in campaign.PLAN_FIELDS})
            fields.update(plan_attempted=1,plan_hit=int(index>1),plan_built=int(index==1),plan_invalidated=0,plan_valid=1,
                plan_source_nodes=13299,plan_source_edges=13298,plan_active_edges=13298,plan_mutations=17054,plan_bytes=payload,
                plan_prepare_ns=40 if index==1 else 2,plan_total_ns=95 if index==1 else 55,
                plan_key_ns=5 if index==1 else 0,plan_order_ns=7 if index==1 else 0,plan_clade_ns=8 if index==1 else 0,
                plan_edge_sort_ns=5 if index==1 else 0,plan_mutation_count_ns=10 if index==1 else 0,
                plan_emit_ns=10,plan_mutation_write_ns=10,plan_transfer_ns=15,plan_transfer_plan_ns=5,plan_seed_check_ns=5,plan_finalize_ns=15,
                plan_clade_assignments=13298 if index==1 else 0,plan_sort_calls=int(index==1),plan_mutation_count_edges=13298 if index==1 else 0,
                plan_mutation_write_edges=13298,plan_transfer_calls=1,plan_transfer_roots=13299,plan_problem=0,plan_problem_offset=0)
        if cached:
            for key in ("merger_current_bytes","merger_peak_bytes","workspace_owned_bytes","workspace_owned_peak_upper_bound_bytes"):
                if key in fields:fields[key]=int(fields[key])+extra
            if "merger_allocations" in fields:fields["merger_allocations"]=int(fields["merger_allocations"])+5
            if tag=="objects":fields["owned_bytes"]=int(fields["owned_bytes"])+extra
            if tag=="merger_retire":
                fields["released_peak_bytes"]=int(fields["released_peak_bytes"])+extra
                fields["released_allocations"]=int(fields["released_allocations"])+5
                cached=False
        output.append(line(tag,name,**fields))
    source=campaign.stdin_source("canonical.pb",config["arm"])
    result.update(command=campaign.cli_command(Path("larch3"),config),stdin=source,stdin_sha256=hashlib.sha256(source.encode()).hexdigest(),stdout="\n".join(output)+"\n")
    return result


def corrupt(config,tag,key,value,name=None,occurrence=0):
    result=packet(config);lines=result["stdout"].splitlines()
    for index,text in enumerate(lines):
        kind,who,fields=campaign.parse_response(text)
        if kind==tag and (name is None or name==who):
            if occurrence:occurrence-=1;continue
            if value is None:del fields[key]
            else:fields[key]=value
            lines[index]=line(kind,who,**fields);break
    else:raise AssertionError("missing synthetic mutation target")
    result["stdout"]="\n".join(lines)+"\n";return result


class PreparedMergerCheckerTests(unittest.TestCase):
    def test_exact_equal_lifecycles_only_publication_spelling_differs_old74_new105(self):
        recipe=campaign.fixed_recipe()
        self.assertEqual(campaign.CONFIGURATIONS,[dict(storage="chain",workers=1,arm=arm) for arm in ("uncached","prepared")])
        self.assertEqual(recipe["workspace_effects"],dict(uncached=33,prepared=33));self.assertEqual(recipe["stdout_lines"],dict(uncached=63,prepared=63))
        self.assertEqual(recipe["base_seeds"],dict(uncached=1,prepared=1));self.assertEqual(recipe["full_donor_validations"],dict(uncached=3,prepared=3));self.assertEqual(recipe["snapshot_count"],dict(uncached=3,prepared=3))
        self.assertEqual((len(campaign.PUBLISH_FIELDS),len(campaign.PLAN_FIELDS),len(campaign.PREPARED_FIELDS)),(74,31,105));self.assertIn("plan_bytes",campaign.PLAN_FIELDS);self.assertNotIn("plan_plan_bytes",campaign.PLAN_FIELDS)
        uncached=campaign.stdin_source("canonical.pb","uncached");prepared=campaign.stdin_source("canonical.pb","prepared")
        self.assertEqual(len(uncached.splitlines()),33);self.assertEqual(prepared.replace("merger_publish_prepared(","merger_publish("),uncached)
        self.assertEqual(prepared.count("merger_publish_prepared("),3);self.assertLess(prepared.index("drop(source)"),prepared.index("merger_publish_prepared(joined"))
        self.assertTrue(all(recipe[key]==0 for key in ("pb_exports","state_exports","script_exports","warmups","preparation_children","retries","history_walks","runs_20B")))
        with patch.object(campaign.retained,"input_binding",return_value=BINDING|dict(raw_mapping="+0 default (field6 absent)")):
            self.assertIn("+0 default",campaign.input_binding(Path("unused"))["raw_mapping"])

    def test_valid_baselines_science_ownership_fresh_transfer_and_history_counted_ONCE(self):
        common=None
        for config in campaign.CONFIGURATIONS:
            raw=packet(config);proof=campaign.audit_stdout(raw,config,BINDING);row=campaign.measurement_row(config,raw,proof);science=campaign.comparison(proof)
            if common is None:common=science
            self.assertEqual(science,common);self.assertEqual(set(campaign.MEASUREMENT_FIELDS)-set(row),set())
            self.assertEqual((len(raw["stdin"].splitlines()),len(raw["stdout"].splitlines()),len(proof["validations"])),(33,63,3))
            self.assertEqual((row["base_seed_count"],row["snapshot_count"],row["full_donor_validations"],row["source_node_scans"]),(1,3,3,39897))
            self.assertEqual([item["result"] for item in proof["publications"]],["1:1","2:1","0:2"]);self.assertEqual(proof["probe"]["handle"],"1:2")
            self.assertEqual(row["merge_allocations_sum"],int(proof["retire"]["released_allocations"])+sum(int(item["output_allocations"]) for item in proof["publications"]))
            self.assertEqual(row["merge_tracked_copy_sum_bytes"],int(proof["retire"]["released_tracked_copy_bytes"])+sum(int(item["output_tracked_copy_bytes"]) for item in proof["publications"]))
            if config["arm"]=="prepared":
                self.assertEqual((row["plan_reported"],row["plan_attempts"],row["plan_builds"],row["plan_hits"],row["plan_invalidations"]),(1,3,1,2,0))
                self.assertEqual((row["plan_clade_assignments"],row["plan_sort_calls"],row["plan_mutation_count_edges"],row["plan_mutation_write_edges"],row["plan_transfer_calls"],row["plan_transfer_roots"]),(13298,1,13298,39894,3,39897))
                self.assertEqual(row["plan_payload_max_bytes"],600000);self.assertLess(row["plan_payload_max_bytes"],int(proof["retire"]["merger_current_bytes"]))
            else:
                self.assertEqual(row["plan_reported"],0)
                for key in ("plan_attempts","plan_hits","plan_builds","plan_invalidations","plan_payload_max_bytes",*campaign.PLAN_SUM_FIELDS):self.assertEqual(row[key],"")

    def test_each_plan_stamp_build_hit_invalidation_and_actual_fresh_work(self):
        config=CONFIG|dict(arm="prepared")
        for occurrence in range(3):
            for key,value in (("plan_attempted","0"),("plan_valid","0"),("plan_source_nodes","13298"),("plan_source_edges","13299"),("plan_active_edges","13299"),("plan_mutations","1057"),
                    ("plan_built",str(int(occurrence!=0))),("plan_hit",str(int(occurrence==0))),("plan_invalidated","1"),
                    ("plan_clade_assignments",str(0 if occurrence==0 else 13298)),("plan_sort_calls",str(int(occurrence!=0))),
                    ("plan_mutation_count_edges",str(0 if occurrence==0 else 13298)),("plan_mutation_write_edges","0"),("plan_transfer_calls","0"),("plan_transfer_roots","0")):
                with self.subTest(occurrence=occurrence,key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"merger_publish_prepared",key,value,occurrence=occurrence),config,BINDING)

    def test_current_phase_views_nested_containment_and_hit_skips_planning_not_emission(self):
        config=CONFIG|dict(arm="prepared")
        for occurrence in (1,2):
            for key in ("plan_key_ns","plan_order_ns","plan_clade_ns","plan_edge_sort_ns","plan_mutation_count_ns"):
                with self.subTest(occurrence=occurrence,key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"merger_publish_prepared",key,"1",occurrence=occurrence),config,BINDING)
        for key,value in (("plan_prepare_ns","34"),("plan_total_ns","89"),("snapshot_ns","94"),("plan_transfer_plan_ns","16"),("plan_seed_check_ns","16"),("plan_emit_ns","51")):
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"merger_publish_prepared",key,value),config,BINDING)

    def test_plan_payload_not_whole_budget_and_exact_private_global_retirement(self):
        config=CONFIG|dict(arm="prepared")
        for tag,key,value,name,occurrence in (("merger_publish_prepared","plan_bytes","0",None,0),("merger_publish_prepared","plan_bytes","1200000",None,0),
                ("merger_publish_prepared","workspace_reserved_bytes",str(1152*campaign.MIB),None,0),("merger","merger_current_bytes","400000",None,1),
                ("objects","owned_bytes","2200020",None,2),("objects","private_reserved_bytes",str(384*campaign.MIB),None,2),
                ("merger_retire","released_current_bytes","800000",None,0),("merger_retire","released_allocations","13",None,0),
                ("object","mutations","17055","tmp0",1)):
            with self.subTest(tag=tag,key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,tag,key,value,name,occurrence),config,BINDING)
        raw=corrupt(config,"merger_publish_prepared","plan_bytes","600001",occurrence=1);proof=campaign.audit_stdout(raw,config,BINDING)
        with self.assertRaises(ValueError):campaign.measurement_row(config,raw,proof)

    def test_actual_newtag_and_every31_key_strict_no_raw_rewrite_or_schema_drift(self):
        config=CONFIG|dict(arm="prepared")
        for key in campaign.PLAN_FIELDS:
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"merger_publish_prepared",key,None),config,BINDING)
        with self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"merger_publish_prepared","plan_plan_bytes","600000"),config,BINDING)
        raw=packet(config);raw["stdout"]=raw["stdout"].replace("merger_publish_prepared ","merger_publish ",1)
        with self.assertRaises(ValueError):campaign.audit_stdout(raw,config,BINDING)
        config=CONFIG|dict(arm="uncached")
        with self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"merger_publish","plan_hit","0"),config,BINDING)
        for value in ("-1","nan","1.0","１２",str(1<<64)):
            with self.subTest(value=value),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(CONFIG|dict(arm="prepared"),"merger_publish_prepared","plan_bytes",value),CONFIG|dict(arm="prepared"),BINDING)

    def test_all_survivor_validation_fields_and_source_free_ABA_unchanged_botharms(self):
        for config in campaign.CONFIGURATIONS:
            for key in campaign.VALIDATION_FIELDS:
                with self.subTest(arm=config["arm"],key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"validation_job",key,"9999999","joined",1),config,BINDING)
            for tag,key,value,name in (("sample_batch","source","0:1","probe"),("sample_job","handle","0:2","probe_0"),("dropped","handle","1:1","probe_0")):
                with self.subTest(arm=config["arm"],key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,tag,key,value,name),config,BINDING)

    def run_main(self,root,failure=None):
        output=root/"epoch.tsv";workload=root/"larch3";runner=root/"measure";source=root/"source.pb"
        for path in (workload,runner,source):path.write_bytes(b"synthetic")
        calls=[]
        def invoked(command,runner,stdin,timeout,address_space):
            arm="prepared" if "merger_publish_prepared(" in stdin else "uncached";config=dict(storage="chain",workers=1,arm=arm)
            result=packet(config);result.update(command=command,stdin=stdin,stdin_sha256=hashlib.sha256(stdin.encode()).hexdigest());calls.append(config)
            if failure=="native":result.update(returncode=7,stderr="retained original synthetic failure")
            if failure=="checker":result["stdout"]=result["stdout"].replace("base_added=1","base_added=0",1)
            if failure=="timeout":result.update(returncode=-15,timed_out=True,stderr="retained original synthetic timeout")
            if failure=="prepared_checker" and arm=="prepared":result["stdout"]=result["stdout"].replace("plan_hit=1","plan_hit=0",1)
            self.assertEqual((timeout,address_space),(300,256<<30));return result
        argv=["checker","--workload",str(workload),"--runner",str(runner),"--input",str(source),"--output",str(output)]
        with patch.object(sys,"argv",argv),patch.object(campaign,"archived",side_effect=lambda path:Path(path).resolve()),\
                patch.object(campaign,"build_identity",return_value={}),patch.object(campaign,"source_identity",return_value=dict(commit="synthetic",source_sha256={})),\
                patch.object(campaign,"input_binding",return_value=BINDING|dict(source=campaign.identity(source))),patch.object(campaign,"run_with_input",side_effect=invoked) as run:
            expected=1 if failure and failure!="prepared_checker" else 2
            self.assertEqual(campaign.main(),1 if failure else 0);self.assertEqual(run.call_count,expected)
            original=Path(str(output)+".manifest.json").read_bytes();self.assertEqual(campaign.main(),1);self.assertEqual(run.call_count,expected)
            self.assertEqual(Path(str(output)+".manifest.json").read_bytes(),original)
        with gzip.open(str(output)+".runs.jsonl.gz","rt") as stream:raw=[json.loads(text) for text in stream]
        return json.loads(Path(str(output)+".manifest.json").read_text()),raw,calls

    def test_original_packets_before_strict_checker_stop_first_and_never_overwrite(self):
        for failure in (None,"native","checker","timeout","prepared_checker"):
            with self.subTest(failure=failure),tempfile.TemporaryDirectory() as temporary:
                root=Path(temporary);manifest,raw,calls=self.run_main(root,failure);count=1 if failure and failure!="prepared_checker" else 2
                self.assertEqual((manifest["raw_records"],len(raw)),(count,count));self.assertEqual(manifest["status"],"failed" if failure else "complete")
                self.assertTrue(raw[0]["stdin"] and raw[0]["stdout"]);self.assertEqual(manifest["raw_identity"],campaign.identity(Path(str(root/"epoch.tsv")+".runs.jsonl.gz")))
                if failure:self.assertFalse((root/"epoch.tsv").exists());self.assertTrue((root/"epoch.tsv.failure.json").exists())
                else:self.assertEqual(calls,campaign.CONFIGURATIONS);self.assertEqual(len((root/"epoch.tsv").read_text().splitlines()),3)


if __name__=="__main__":unittest.main()
