"""Synthetic C41 checker regressions, not native sampling/biology oracles."""
import gzip
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools"))
import benchmark_larch3_sample_batch as campaign

BINDING = {"nodes":13299,"edges":13298,"leaves":9984,"mutations":17054,"source_alleles":17054,"reference_bytes":29903}
CONFIG = dict(dataset="real10k",storage="chain",workers=4)


def lifecycle():
    rows = []
    for index,name in enumerate(campaign.PHASES):
        output,source,clear = index in (1,2,3),index < 3,index == 4
        row = dict(phase=name,objects=0 if clear else 4 if index == 3 else 5 if output else 1,loads=1,inspections=0,
            main_current=0 if clear else 20 if index == 3 else 120 if output else 100,main_limit=512*campaign.MIB,
            main_peak=150 if index else 130,main_allocations=12 if index else 10,main_copies=50,
            private_current=120 if output else 0,private_reserved=512*campaign.MIB if output else 0,
            private_peak_sum=160 if output else 0,private_allocations=16 if output else 0,private_copies=100 if output else 0,
            owned=0 if clear else 140 if index == 3 else 240 if output else 100,
            reserved=(1024 if output else 512)*campaign.MIB,aggregate=2048*campaign.MIB,has_run=0)
        for i,graph in enumerate(campaign.NAMES):
            present = source if i == 0 else output
            identity = (i,1,int(i != 0),BINDING["nodes"],BINDING["edges"],BINDING["mutations"],int(i == 0),
                30 if i else 0,128*campaign.MIB if i else 0,4 if i else 0,25 if i else 0) if present else (campaign.NO_SLOT,0,255,0,0,0,0,0,0,0,0)
            row.update({graph+"_"+k:v for k,v in zip(campaign.GRAPH_FIELDS,identity)})
        rows.append({k:str(v) for k,v in row.items()})
    return rows


def jobs():
    return [{k:str(v) for k,v in dict(id=12+i,slot=1+i,generation=1,status=2,problem=0,problem_offset=0,
        selected_nodes=BINDING["nodes"],selected_edges=BINDING["edges"],selected_mutations=BINDING["mutations"],selected_alleles=BINDING["source_alleles"],
        clades=BINDING["edges"],choice_groups=0,rng_draws=0,source_edges_examined=BINDING["edges"],selection_signature=1979,
        workspace_bytes=30,payload_copied_bytes=20,plan_ns=100,emit_ns=100,genome_ns=100,finalize_ns=100,sampling_ns=500,
        validation_nodes=BINDING["nodes"],validation_edges=BINDING["edges"],validation_clades=BINDING["edges"],validation_leaves=BINDING["leaves"],
        semantics_ns=100,embedding_ns=100,validation_ns=200,output_limit_bytes=128*campaign.MIB,output_current_bytes=30,output_peak_bytes=40,
        output_scratch_peak_bytes=10,output_allocations=4,output_tracked_copy_bytes=25).items()} for i in range(4)]


def packet():
    values = {"schema":"ogi-phylo-larch3-sample-batch-v1","storage":"chain"}
    values.update({k:"pass" for k in campaign.EXACT})
    integers = dict(workers=4,load_count=1,source_nodes=BINDING["nodes"],source_edges=BINDING["edges"],source_mutations=BINDING["mutations"],
        source_alleles=BINDING["source_alleles"],source_leaves=BINDING["leaves"],reference_bytes=BINDING["reference_bytes"],sample_seed=1979,sample_start=12,
        sample_count=4,sample_published=4,sample_reserved_bytes=1056*campaign.MIB,sample_source_prepared=1,sample_cancelled=0,
        sample_workers_requested=4,sample_workers_used=4,sample_submitted=4,sample_succeeded=4,sample_failed=0,sample_cancelled_jobs=0,
        sample_native_aggregate_reserved_bytes=512*campaign.MIB+200,sample_native_owned_live_bytes=240,sample_native_owned_peak_upper_bound_bytes=360,
        sample_native_scratch_peak_upper_bound_bytes=50,sample_native_allocations=31,sample_native_tracked_copy_bytes=150,
        sample_native_planned_bytes=50,sample_native_reserved_bytes=70,sample_native_metadata_bytes=20,sample_native_index_bytes=10,sample_native_virtual_bytes=0,
        sample_source_prepare_ns=100,sample_batch_prepare_ns=100,sample_batch_ns=1000,sample_total_ns=1400,
        sample_controller_limit_bytes=32*campaign.MIB,sample_controller_current_bytes=0,sample_controller_peak_bytes=50,sample_controller_scratch_peak_bytes=40,
        sample_controller_allocations=3,sample_controller_tracked_copy_bytes=0,workspace_owned_before_source_drop_bytes=240,
        workspace_owned_after_source_drop_bytes=140,workspace_reserved_bytes=1024*campaign.MIB,workspace_peak_upper_bound_bytes=360,main_budget_peak_bytes=150,
        cumulative_graph_allocations=28,cumulative_graph_tracked_copy_bytes=150,retained_output_graph_planned_bytes=50,retained_output_graph_reserved_bytes=70,
        retained_output_graph_metadata_bytes=20,retained_output_graph_genome_index_bytes=10,retained_output_graph_virtual_bytes=0,
        frontend_memory_budget_peak_bytes=20,reference_budget_peak_bytes=200,direct_prepare_budget_peak_bytes=20,one_direct_output_budget_peak_bytes=40)
    values.update({k:str(v) for k,v in integers.items()})
    values.update({k+"_seconds":"0.001" for k in campaign.COMMAND_PHASES})
    values.update(resident_command_attribution_seconds="0.005",direct_controls_seconds="0.002",proof_tsv_seconds="0.001",cleanup_seconds="0.001",paired_total_seconds="0.010")
    return {"returncode":0,"timed_out":False,"command":["synthetic-only"],"stdout":"","stderr":"","metrics":values,
        "native_measurements":{"process_wall_seconds":"0.011","peak_rss_kib":"100","user_seconds":"0.008","system_seconds":"0.001"}}


def audit_all(record=None,job_rows=None,life_rows=None):
    record = packet() if record is None else record
    job_rows = jobs() if job_rows is None else job_rows
    life_rows = lifecycle() if life_rows is None else life_rows
    campaign.check_packet(record,CONFIG,BINDING)
    for key,value in campaign.audit_lifecycle(life_rows,BINDING).items():
        campaign.required(record["metrics"],key,value)
    return campaign.audit_jobs(job_rows,life_rows,record["metrics"],BINDING)


class SyntheticSampleBatchCheckerTests(unittest.TestCase):
    def test_frozen_four_children_no_initial_sample_or_exports(self):
        r = campaign.fixed_recipe()
        self.assertEqual({(c["storage"],c["workers"]) for c in campaign.CONFIGURATIONS},{("chain",1),("chain",4),("cdra",1),("cdra",4)})
        self.assertEqual((r["resident_loads"],r["initial_serial_samples"],r["source_preparations"],r["count"],r["independent_outputs"]),(1,0,1,4,4))
        self.assertEqual(r["logical_ids"],[12,13,14,15])
        self.assertEqual((r["direct_reference_imports"],r["direct_sampler_preparations"],r["direct_samples"],r["maximum_live_direct_outputs"]),(1,1,4,1))
        self.assertEqual((r["job_rows"],r["lifecycle_rows"],r["artifacts_per_child"]),(4,5,2))
        self.assertEqual((r["new_pb_exports"],r["new_state_exports"],r["warmups"],r["preparation_children"]),(0,0,0,0))
        self.assertEqual((r["transient_admission_bytes"],r["retained_reservation_bytes"]),(1056*campaign.MIB,1024*campaign.MIB))
        self.assertFalse(any("overlap" in k for k in campaign.SUMMARY_FIELDS))

    def test_success_no_choice_tree_and_prepared_workers_not_overlap(self):
        science = audit_all()
        self.assertEqual(science,[science[0]]*4)
        self.assertEqual((science[0]["choice_groups"],science[0]["rng_draws"]),(0,0))
        record = packet()
        for k in ("workers","sample_workers_requested","sample_workers_used"):
            record["metrics"][k] = "1"
        campaign.check_packet(record,CONFIG|{"workers":1},BINDING)

    def test_exact_per_id_topology_provenance_work_and_status(self):
        for key in ("id","slot","generation","status","problem","problem_offset","selected_nodes","selected_edges","selected_mutations","selected_alleles",
                "clades","choice_groups","rng_draws","source_edges_examined","selection_signature","validation_nodes","validation_edges","validation_clades","validation_leaves"):
            with self.subTest(key=key):
                changed = jobs();changed[0][key] = str(int(changed[0][key])+1)
                with self.assertRaises(ValueError):
                    audit_all(job_rows=changed)
        for changed in (jobs()[:-1],jobs()[::-1],jobs()+[jobs()[0]]):
            with self.assertRaises(ValueError):
                audit_all(job_rows=changed)

    def test_output_work_budget_timings_and_lifecycle_corroboration(self):
        for key,value in (("workspace_bytes",41),("payload_copied_bytes",26),("output_limit_bytes",1),("output_current_bytes",31),
                ("output_peak_bytes",41),("output_scratch_peak_bytes",41),("output_allocations",5),("output_tracked_copy_bytes",26),
                ("plan_ns",501),("semantics_ns",201),("sampling_ns",900)):
            with self.subTest(key=key):
                changed = jobs();changed[0][key] = str(value)
                with self.assertRaises(ValueError):
                    audit_all(job_rows=changed)

    def test_replay_all_counters_and_copied_graph_rows_are_exact(self):
        for key in ("objects","loads","inspections","main_current","main_peak","main_allocations","main_copies","private_current","private_reserved",
                "private_peak_sum","private_allocations","private_copies","owned","reserved","source_generation","out_0_kind","out_1_generation","out_2_private_copies"):
            changed = lifecycle();changed[2][key] = str(int(changed[2][key])+1)
            with self.subTest(key=key),self.assertRaises(ValueError):
                audit_all(life_rows=changed)

    def test_source_drop_private_owner_and_empty_reservation_invariants(self):
        for index,key,value in ((0,"out_0_slot",1),(0,"source_kind",1),(0,"source_private_current",1),(1,"source_mutations",1),
                (1,"out_0_kind",3),(1,"out_1_slot",1),(1,"out_2_private_limit",1),(1,"main_allocations",10),(1,"main_copies",51),
                (1,"owned",241),(1,"reserved",1056*campaign.MIB),(1,"private_allocations",17),(1,"private_peak_sum",119),
                (3,"source_slot",0),(3,"out_0_mutations",1),(3,"out_1_private_copies",26),(3,"main_current",100),(3,"main_allocations",13),(3,"private_peak_sum",161),
                (4,"owned",1),(4,"main_peak",151),(4,"private_copies",1),(4,"out_3_generation",1)):
            with self.subTest(index=index,key=key):
                changed = lifecycle();changed[index][key] = str(value)
                if index == 1:
                    changed[2][key] = str(value)
                with self.assertRaises(ValueError):
                    audit_all(life_rows=changed)
        for changed in (lifecycle()[:-1],lifecycle()[::-1]):
            with self.assertRaises(ValueError):
                audit_all(life_rows=changed)

    def test_workspace_native_and_one_direct_output_scalar_sums(self):
        for k in ("workspace_owned_before_source_drop_bytes","workspace_owned_after_source_drop_bytes","workspace_reserved_bytes","workspace_peak_upper_bound_bytes",
                "main_budget_peak_bytes","cumulative_graph_allocations","cumulative_graph_tracked_copy_bytes","sample_native_owned_live_bytes",
                "sample_native_owned_peak_upper_bound_bytes","sample_native_allocations","sample_native_tracked_copy_bytes","one_direct_output_budget_peak_bytes"):
            record = packet();record["metrics"][k] = str(int(record["metrics"][k])+1)
            with self.subTest(key=k),self.assertRaises(ValueError):
                audit_all(record)

    def test_native_attempt_controller_backing_and_finite_recipe(self):
        for k,value in (("sample_count",3),("sample_start",13),("sample_seed",1),("sample_published",3),("sample_source_prepared",0),
                ("sample_cancelled",1),("sample_workers_used",1),("sample_submitted",3),("sample_succeeded",3),("sample_failed",1),("sample_cancelled_jobs",1),
                ("sample_reserved_bytes",1024*campaign.MIB),("sample_controller_limit_bytes",1),("sample_controller_current_bytes",1),
                ("sample_controller_peak_bytes",0),("sample_controller_scratch_peak_bytes",51),("sample_controller_allocations",0),
                ("sample_native_aggregate_reserved_bytes",512*campaign.MIB),("sample_native_scratch_peak_upper_bound_bytes",361),
                ("sample_native_metadata_bytes",1),("sample_native_reserved_bytes",69),("sample_source_prepare_ns",1000),("sample_total_ns",2000000)):
            record = packet();record["metrics"][k] = str(value)
            with self.subTest(key=k,value=value),self.assertRaises(ValueError):
                audit_all(record)

    def test_numeric_schemas_flags_and_original_failure_status(self):
        for k in campaign.EXACT+("schema","storage"):
            record = packet();record["metrics"][k] = "bad"
            with self.assertRaises(ValueError):
                audit_all(record)
        for bad in ("-1","1.0","1 ","NaN","",str(1 << 64),"１２"):
            changed = jobs();changed[0]["selected_nodes"] = bad
            with self.assertRaises(ValueError):
                audit_all(job_rows=changed)
        for extra in (True,False):
            changed = jobs()
            if extra:
                changed[0]["invented"] = "0"
            else:
                del changed[0]["plan_ns"]
            with self.assertRaises(ValueError):
                audit_all(job_rows=changed)
        for k,v in (("returncode",1),("timed_out",True)):
            record = packet();record[k] = v
            with self.assertRaises(RuntimeError):
                audit_all(record)

    def test_finite_nonnegative_disjoint_attribution_includes_drop_api(self):
        self.assertIn("resident_drop_source",campaign.COMMAND_PHASES)
        for k in campaign.COMMAND_PHASES+("resident_command_attribution","direct_controls","proof_tsv","cleanup","paired_total"):
            for bad in ("nan","inf","-1"):
                record = packet();record["metrics"][k+"_seconds"] = bad
                with self.assertRaises(ValueError):
                    audit_all(record)
        for k,v in (("resident_drop_source_seconds","0.002"),("proof_tsv_seconds","0.010"),("paired_total_seconds","0.012")):
            record = packet();record["metrics"][k] = v
            with self.assertRaises(ValueError):
                audit_all(record)

    def test_direct_input_binding_and_external_paths_no_history(self):
        with tempfile.TemporaryDirectory() as temporary:
            source = Path(temporary)/"real-10k.native.pb";source.write_bytes(b"synthetic")
            actual = campaign.identity(source)
            with patch.object(campaign,"INPUT",source),patch.object(campaign,"INPUT_BYTES",actual["bytes"]),patch.object(campaign,"INPUT_SHA256",actual["sha256"]):
                binding = campaign.input_binding(source)
                self.assertEqual(binding["source"],actual)
                self.assertEqual((binding["batch_samples"],binding["logical_ids"],binding["source_alleles"]),(4,[12,13,14,15],17054))
                source.write_bytes(b"changed")
                with self.assertRaises(ValueError):
                    campaign.input_binding(source)
        for path in (campaign.ARCHIVE,campaign.ARCHIVE.parent,campaign.INPUT.parent):
            with self.assertRaises(ValueError):
                campaign.archived(path)

    def test_first_original_failed_child_preserved_before_validation_no_retry(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary);output = root/"epoch.tsv";directory = root/"evidence"
            workload,runner,source = root/"workload",root/"runner",root/"source.pb"
            for path in (workload,runner,source):
                path.write_bytes(b"synthetic fixture")
            record = packet();record["returncode"] = 7;record["stderr"] = "preserved synthetic failure"
            argv = ["checker","--workload",str(workload),"--runner",str(runner),"--input",str(source),"--output",str(output),"--evidence-directory",str(directory)]
            with patch.object(sys,"argv",argv),patch.object(campaign,"archived",side_effect=lambda p:Path(p).resolve()),\
                    patch.object(campaign,"build_identity",return_value={}),patch.object(campaign,"source_identity",return_value={"commit":"synthetic","source_sha256":{}}),\
                    patch.object(campaign,"input_binding",return_value=BINDING|{"source":campaign.identity(source)}),patch.object(campaign,"run_command",return_value=record) as run:
                self.assertEqual(campaign.main(),1)
                self.assertEqual(run.call_count,1)
            with gzip.open(str(output)+".runs.jsonl.gz","rt") as stream:
                raw = [json.loads(line) for line in stream]
            self.assertEqual((len(raw),raw[0]["returncode"],raw[0]["stderr"]),(1,7,"preserved synthetic failure"))
            manifest = json.loads(Path(str(output)+".manifest.json").read_text())
            self.assertEqual((manifest["status"],manifest["raw_records"]),("failed",1))
            self.assertTrue(Path(str(output)+".failure.json").exists())
            self.assertFalse(output.exists())


if __name__ == "__main__":
    unittest.main()
