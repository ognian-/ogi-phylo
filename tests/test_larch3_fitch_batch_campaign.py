"""Synthetic Campaign39 checker regressions, not native biological oracles."""
import copy
import gzip
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools"))
import benchmark_larch3_fitch_batch as campaign

BINDING = {"nodes":13299,"edges":13298,"leaves":9984,"mutations":17054,"reference_bytes":29903}
CONFIG = dict(dataset="real10k",storage="chain",workers=4)


def lifecycle():
    rows = []
    for index,name in enumerate(campaign.PHASES):
        outputs,clear = index in (1,2),index == 3
        row = dict(phase=name,objects=0 if clear else 6 if outputs else 2,loads=1,inspections=0,
            main_current=0 if clear else 120 if outputs else 100,main_limit=512*campaign.MIB,
            main_peak=150 if index else 130,main_allocations=12 if index else 10,main_copies=50,
            private_current=160 if outputs else 0,private_reserved=512*campaign.MIB if outputs else 0,
            private_peak_sum=240 if outputs else 0,private_allocations=20 if outputs else 0,private_copies=100 if outputs else 0,
            owned=0 if clear else 280 if outputs else 100,reserved=(1024 if outputs else 512)*campaign.MIB,
            aggregate=2048*campaign.MIB,has_run=0)
        for i,graph in enumerate(campaign.NAMES):
            present = not clear and (i < 2 or outputs)
            identity = (i,1,0 if i == 0 else 1 if i == 1 else 3,BINDING["nodes"],BINDING["edges"],
                BINDING["mutations"] if i < 2 else 100,int(i == 0),0 if i < 2 else 40,
                0 if i < 2 else 128*campaign.MIB,0 if i < 2 else 5,0 if i < 2 else 25) if present else (campaign.NO_SLOT,0,255,0,0,0,0,0,0,0,0)
            row.update({graph+"_"+field:value for field,value in zip(campaign.GRAPH_FIELDS,identity)})
        rows.append({key:str(value) for key,value in row.items()})
    return rows


def jobs():
    rows = []
    for i in range(4):
        row = dict(id=i,source_slot=1,source_generation=1,slot=i+2,generation=1,status=2,nodes=BINDING["nodes"],edges=BINDING["edges"],leaves=BINDING["leaves"],
            active_sites=17,source_score=120,source_ua_score=5,score=100,ua_score=3,mutations=100,alleles=100,tiles=4,dp_passes=2,
            node_site_cells=2*BINDING["nodes"]*17,edge_site_cells=2*BINDING["edges"]*17,leaf_lookups=2*BINDING["leaves"]*17,
            workspace_bytes=30,payload_copied_bytes=20,reassignment_ns=500,validation_score=100,validation_ua_score=3,
            validation_node_site_cells=BINDING["nodes"]*17,validation_edge_site_cells=BINDING["edges"]*17,validation_ns=200,
            output_limit_bytes=128*campaign.MIB,output_current_bytes=40,output_peak_bytes=60,output_scratch_peak_bytes=30,output_allocations=5,output_tracked_copy_bytes=25)
        rows.append({key:str(value) for key,value in row.items()})
    return rows


def packet():
    values = {"schema":"ogi-phylo-larch3-fitch-batch-v1","storage":"chain"}
    values.update({key:"pass" for key in campaign.EXACT})
    integers = dict(workers=4,sample_seed=1979,sample_id=12,load_count=1,source_nodes=BINDING["nodes"],source_edges=BINDING["edges"],
        source_mutations=BINDING["mutations"],reference_bytes=BINDING["reference_bytes"],fitch_count=4,fitch_initialized_sources=1,fitch_published=4,
        fitch_reserved_bytes=1056*campaign.MIB,fitch_submitted=4,fitch_succeeded=4,fitch_failed=0,fitch_cancelled=0,
        fitch_workers_requested=4,fitch_workers_used=4,fitch_peak_active_job_lifetimes=1,fitch_initialization_ns=100,fitch_batch_ns=1000,
        fitch_controller_limit_bytes=32*campaign.MIB,fitch_controller_current_bytes=0,fitch_controller_peak_bytes=50,
        fitch_controller_scratch_peak_bytes=40,fitch_controller_allocations=3,fitch_controller_tracked_copy_bytes=0,
        workspace_owned_live_bytes=280,workspace_reserved_bytes=1024*campaign.MIB,workspace_peak_upper_bound_bytes=440,main_budget_peak_bytes=150,
        cumulative_graph_allocations=32,cumulative_graph_tracked_copy_bytes=150,graph_planned_bytes=50,graph_reserved_bytes=70,
        graph_metadata_bytes=20,graph_genome_index_bytes=10,graph_retained_virtual_bytes=0,frontend_memory_budget_peak_bytes=20,
        reference_budget_peak_bytes=200,direct_sample_budget_peak_bytes=200,direct_output_budget_peak_bytes=200)
    integers.update({"direct_"+key:int(jobs()[0][key]) for key in ("nodes","edges","leaves","active_sites","source_score","source_ua_score","score","ua_score","mutations","alleles","dp_passes")})
    values.update({key:str(value) for key,value in integers.items()})
    values.update({key+"_seconds":"0.001" for key in campaign.COMMAND_PHASES})
    values.update(resident_command_attribution_seconds="0.005",direct_controls_seconds="0.002",proof_tsv_seconds="0.001",
        cleanup_seconds="0.001",paired_total_seconds="0.010")
    return {"returncode":0,"timed_out":False,"command":["synthetic-only"],"stdout":"","stderr":"","metrics":values,
        "native_measurements":{"process_wall_seconds":"0.011","peak_rss_kib":"100","user_seconds":"0.008","system_seconds":"0.001"}}


def audit_all(record=None,job_rows=None,life_rows=None):
    record = packet() if record is None else record
    job_rows = jobs() if job_rows is None else job_rows
    life_rows = lifecycle() if life_rows is None else life_rows
    campaign.check_packet(record,CONFIG,BINDING)
    observed = campaign.audit_lifecycle(life_rows,BINDING)
    for key,value in observed.items():
        campaign.required(record["metrics"],key,value)
    return campaign.audit_jobs(job_rows,life_rows,record["metrics"],BINDING)


class SyntheticFitchBatchCheckerTests(unittest.TestCase):
    def test_exact_finite_repeated_input_recipe_zero_exports(self):
        recipe = campaign.fixed_recipe()
        self.assertEqual(len(campaign.CONFIGURATIONS),4)
        self.assertEqual({(r["storage"],r["workers"]) for r in campaign.CONFIGURATIONS},{("chain",1),("chain",4),("cdra",1),("cdra",4)})
        self.assertEqual({r["dataset"] for r in campaign.CONFIGURATIONS},{"real10k"})
        self.assertEqual((recipe["resident_loads"],recipe["resident_samples"],recipe["batch_jobs"],recipe["distinct_input_handles"],recipe["independent_outputs"]),(1,1,4,1,4))
        self.assertEqual((recipe["direct_serial_outputs"],recipe["job_rows"],recipe["lifecycle_rows"],recipe["artifacts_per_child"]),(1,4,4,2))
        self.assertEqual((recipe["new_pb_exports"],recipe["new_state_exports"],recipe["warmups"],recipe["preparation_children"]),(0,0,0,0))
        self.assertEqual((recipe["timeout_seconds"],recipe["address_space_bytes"]),(300,256 << 30))
        self.assertEqual(campaign.ARTIFACTS,("jobs.tsv","lifecycle.tsv"))

    def test_repeated_inputs_and_p4_overlap_one_are_valid(self):
        signatures = audit_all()
        self.assertEqual(len(signatures),4)
        self.assertEqual(signatures,[signatures[0]]*4)
        for overlap in range(1,5):
            record = packet();record["metrics"]["fitch_peak_active_job_lifetimes"] = str(overlap)
            audit_all(record)
        record = packet()
        for key in ("workers","fitch_workers_requested","fitch_workers_used"):
            record["metrics"][key] = "1"
        campaign.check_packet(record,CONFIG|{"workers":1},BINDING)

    def test_actual_two_pass_and_verification_work_score_ua(self):
        for field in ("nodes","edges","leaves","active_sites","source_score","source_ua_score","score","ua_score","mutations","alleles","tiles","dp_passes",
                "node_site_cells","edge_site_cells","leaf_lookups","validation_score","validation_ua_score","validation_node_site_cells","validation_edge_site_cells"):
            with self.subTest(field=field):
                changed = jobs();changed[0][field] = str(int(changed[0][field])+1)
                with self.assertRaises(ValueError):
                    audit_all(job_rows=changed)

    def test_job_identity_and_schema_are_exact(self):
        for field in ("id","source_slot","source_generation","slot","generation","status"):
            with self.subTest(field=field):
                changed = jobs();changed[0][field] = str(int(changed[0][field])+1)
                with self.assertRaises(ValueError):
                    audit_all(job_rows=changed)
        for changed in (jobs()[:-1],jobs()[::-1],jobs()+[jobs()[0]]):
            with self.assertRaises(ValueError):
                audit_all(job_rows=changed)
        for extra in (True,False):
            changed = jobs()
            if extra:
                changed[0]["invented"] = "0"
            else:
                del changed[0]["tiles"]
            with self.assertRaises(ValueError):
                audit_all(job_rows=changed)

    def test_actual_output_private_current_allocation_copy_peak_corroboration(self):
        for field,value in (("output_limit_bytes",1),("output_current_bytes",41),("output_peak_bytes",61),
                ("output_scratch_peak_bytes",61),("output_allocations",6),("output_tracked_copy_bytes",26),
                ("workspace_bytes",61),("payload_copied_bytes",26)):
            with self.subTest(field=field):
                changed = jobs();changed[2][field] = str(value)
                with self.assertRaises(ValueError):
                    audit_all(job_rows=changed)

    def test_replay_is_exact_in_all_counters_and_copied_rows(self):
        for field in ("main_current","main_peak","main_allocations","main_copies","private_current","private_peak_sum","private_allocations","private_copies",
                "owned","reserved","loads","inspections","out_1_generation","out_2_private_current","out_3_private_allocations","out_0_private_copies"):
            with self.subTest(field=field):
                changed = lifecycle();changed[2][field] = str(int(changed[2][field])+1)
                with self.assertRaises(ValueError):
                    audit_all(life_rows=changed)

    def test_actual_lifecycle_identity_owner_sums_clear_and_quota(self):
        for index,field,value in ((0,"source_kind",1),(0,"tree_private_current",1),(0,"out_0_slot",2),
                (1,"out_1_slot",2),(1,"out_0_kind",1),(1,"tree_generation",2),(1,"source_mutations",1),
                (1,"out_0_private_limit",1),(1,"main_current",480),(1,"owned",640),(1,"private_current",161),
                (1,"private_peak_sum",159),(1,"reserved",1056*campaign.MIB),(1,"objects",5),(1,"loads",2),
                (1,"has_run",1),(1,"main_allocations",10),(1,"main_copies",51),
                (3,"owned",1),(3,"main_current",1),(3,"out_0_private_allocations",1),(3,"main_peak",151),(3,"main_copies",51)):
            with self.subTest(index=index,field=field):
                changed = lifecycle();changed[index][field] = str(value)
                # Changes to post-batch state also reach replay so this exercises
                # the actual owner/identity checks rather than only equality.
                if index == 1:
                    changed[2][field] = str(value)
                with self.assertRaises(ValueError):
                    audit_all(life_rows=changed)
        for changed in (lifecycle()[:-1],lifecycle()[::-1]):
            with self.assertRaises(ValueError):
                audit_all(life_rows=changed)

    def test_corrupted_native_scalar_totals_and_direct_values_rejected(self):
        for field in ("workspace_owned_live_bytes","workspace_reserved_bytes","main_budget_peak_bytes","workspace_peak_upper_bound_bytes",
                "cumulative_graph_allocations","cumulative_graph_tracked_copy_bytes","direct_score","direct_source_ua_score","direct_active_sites"):
            with self.subTest(field=field):
                record = packet();record["metrics"][field] = str(int(record["metrics"][field])+1)
                with self.assertRaises(ValueError):
                    audit_all(record)

    def test_batch_attempt_summary_bounds_and_actual_overlap_not_cpu_gate(self):
        for field,value in (("fitch_count",3),("fitch_initialized_sources",4),("fitch_published",3),("fitch_reserved_bytes",1024*campaign.MIB),
                ("fitch_submitted",3),("fitch_succeeded",3),("fitch_failed",1),("fitch_cancelled",1),("fitch_workers_used",1),
                ("fitch_peak_active_job_lifetimes",0),("fitch_peak_active_job_lifetimes",5),
                ("fitch_controller_current_bytes",1),("fitch_controller_limit_bytes",1),("fitch_controller_peak_bytes",0),
                ("fitch_controller_scratch_peak_bytes",51),("fitch_controller_allocations",0),("fitch_batch_ns",2000000)):
            with self.subTest(field=field,value=value):
                record = packet();record["metrics"][field] = str(value)
                with self.assertRaises(ValueError):
                    audit_all(record)

    def test_native_flags_schema_storage_and_original_failures(self):
        for key in campaign.EXACT+("schema","storage"):
            record = packet();record["metrics"][key] = "wrong"
            with self.assertRaises(ValueError):
                audit_all(record)
        for key,value in (("returncode",1),("timed_out",True)):
            record = packet();record[key] = value
            with self.assertRaises(RuntimeError):
                audit_all(record)

    def test_numeric_rows_reject_negative_padding_text_and_overflow(self):
        for bad in ("-1","1.0","1 ","NaN","",str(1 << 64),"１２"):
            changed = jobs();changed[0]["score"] = bad
            with self.assertRaises(ValueError):
                audit_all(job_rows=changed)
            record = packet();record["metrics"]["fitch_count"] = bad
            with self.assertRaises(ValueError):
                audit_all(record)

    def test_phase_attribution_is_finite_nonnegative_and_disjoint(self):
        for key in campaign.COMMAND_PHASES+("resident_command_attribution","direct_controls","proof_tsv","cleanup","paired_total"):
            for bad in ("nan","inf","-1"):
                record = packet();record["metrics"][key+"_seconds"] = bad
                with self.assertRaises(ValueError):
                    audit_all(record)
        for key,value in (("resident_load_seconds","0.002"),("proof_tsv_seconds","0.010"),("paired_total_seconds","0.012")):
            record = packet();record["metrics"][key] = value
            with self.assertRaises(ValueError):
                audit_all(record)
        for key in ("process_wall_seconds","peak_rss_kib","user_seconds","system_seconds"):
            record = packet();record["native_measurements"][key] = "nan"
            with self.assertRaises(ValueError):
                audit_all(record)

    def test_direct_input_identity_only_no_manifest_or_history(self):
        with tempfile.TemporaryDirectory() as temporary:
            source = Path(temporary)/"real-10k.native.pb";source.write_bytes(b"synthetic input")
            actual = campaign.identity(source)
            with patch.object(campaign,"INPUT",source),patch.object(campaign,"INPUT_BYTES",actual["bytes"]),patch.object(campaign,"INPUT_SHA256",actual["sha256"]):
                binding = campaign.input_binding(source)
                self.assertEqual(binding["source"],actual)
                self.assertEqual((binding["choice_groups"],binding["distinct_source_handles"],binding["repeated_source_jobs"]),(0,1,4))
                source.write_bytes(b"changed bytes")
                with self.assertRaises(ValueError):
                    campaign.input_binding(source)

    def test_archived_guard_rejects_git_parent_and_archive_itself(self):
        self.assertTrue(campaign.archived(campaign.ARCHIVE/"synthetic") .is_relative_to(campaign.ARCHIVE))
        for path in (campaign.ARCHIVE,campaign.ARCHIVE.parent,campaign.INPUT.parent):
            with self.assertRaises(ValueError):
                campaign.archived(path)

    def test_first_original_failed_child_is_retained_before_check_no_retry(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary);output = root/"epoch.tsv";directory = root/"evidence"
            workload,runner,source = root/"workload",root/"runner",root/"source.pb"
            for path in (workload,runner,source):
                path.write_bytes(b"synthetic host fixture")
            binding = BINDING|{"source":campaign.identity(source)}
            record = packet();record["returncode"] = 7;record["stderr"] = "retained synthetic failure"
            argv = ["checker","--workload",str(workload),"--runner",str(runner),"--input",str(source),"--output",str(output),"--evidence-directory",str(directory)]
            with patch.object(sys,"argv",argv),patch.object(campaign,"archived",side_effect=lambda p:Path(p).resolve()),\
                    patch.object(campaign,"build_identity",return_value={}),patch.object(campaign,"source_identity",return_value={"commit":"synthetic","source_sha256":{}}),\
                    patch.object(campaign,"input_binding",return_value=binding),patch.object(campaign,"run_command",return_value=record) as run:
                self.assertEqual(campaign.main(),1)
                self.assertEqual(run.call_count,1)
            with gzip.open(str(output)+".runs.jsonl.gz","rt") as stream:
                raw = [json.loads(line) for line in stream]
            self.assertEqual((len(raw),raw[0]["returncode"],raw[0]["stderr"]),(1,7,"retained synthetic failure"))
            manifest = json.loads(Path(str(output)+".manifest.json").read_text())
            self.assertEqual((manifest["status"],manifest["raw_records"]),("failed",1))
            self.assertTrue(Path(str(output)+".failure.json").exists())
            self.assertFalse(output.exists())


if __name__ == "__main__":
    unittest.main()
