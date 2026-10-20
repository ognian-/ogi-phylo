"""Synthetic named-merge checker regressions, not native scientific oracles."""
import copy
import gzip
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools"))
import benchmark_larch3_named_merge as campaign

BINDING = {"nodes":13299,"edges":13298,"leaves":9984,"mutations":17054,"reference_bytes":29903}
CONFIG = dict(dataset="real10k",storage="chain",workers=4)


def lifecycle():
    rows = []
    for i,name in enumerate(campaign.PHASES):
        result,inputs,clear = i in (1,2,3),i < 3,i == 4
        row = dict(phase=name,objects=0 if clear else 1 if i == 3 else 3 if result else 2,loads=1,inspections=0,
            main_current=0 if clear else 20 if i == 3 else 120 if result else 100,main_limit=512*campaign.MIB,
            main_peak=150 if i else 130,main_allocations=12 if i else 10,main_copies=50,
            private_current=30 if result else 0,private_reserved=128*campaign.MIB if result else 0,
            private_peak_sum=40 if result else 0,private_allocations=4 if result else 0,private_copies=0,
            owned=0 if clear else 50 if i == 3 else 150 if result else 100,
            reserved=(640 if result else 512)*campaign.MIB,aggregate=2048*campaign.MIB,has_run=0)
        for graph,slot,kind in (("source",0,0),("tree",1,1),("joined",2,2)):
            present = result if graph == "joined" else inputs
            identity = (slot,1,kind,BINDING["nodes"],BINDING["edges"],BINDING["mutations"],int(graph == "source"),
                30 if graph == "joined" else 0,128*campaign.MIB if graph == "joined" else 0,4 if graph == "joined" else 0,0) if present else (campaign.NO_SLOT,0,255,0,0,0,0,0,0,0,0)
            row.update({graph+"_"+key:value for key,value in zip(campaign.GRAPH_FIELDS,identity)})
        rows.append({key:str(value) for key,value in row.items()})
    return rows


def inputs():
    return [{key:str(value) for key,value in dict(index=i,source_slot=int(i != 0),source_generation=1,attempted=1,added=1,
        problem=0,problem_offset=0,add_ns=1100,nodes=BINDING["nodes"],edges=BINDING["edges"],kind=int(i != 0)).items()} for i in range(3)]


def packet():
    values = {"schema":"ogi-phylo-larch3-named-merge-v1","storage":"chain"}
    values.update({key:"pass" for key in campaign.EXACT})
    integers = dict(workers=4,sample_seed=1979,sample_id=12,load_count=1,source_nodes=BINDING["nodes"],source_edges=BINDING["edges"],
        source_mutations=BINDING["mutations"],reference_bytes=BINDING["reference_bytes"],merge_count=3,merge_added=3,merge_published=1,
        merge_output_nodes=BINDING["nodes"],merge_output_edges=BINDING["edges"],merge_output_mutations=BINDING["mutations"],merge_output_alleles=BINDING["mutations"],
        merge_reserved_bytes=896*campaign.MIB,merge_workers_requested=4,merge_workers_used=1,merge_snapshot_attempted=1,merge_snapshot_complete=1,
        merge_validated=1,merge_cancelled=0,merge_graphs_added=3,merge_source_nodes=3*BINDING["nodes"],merge_source_edges=3*BINDING["edges"],
        merge_duplicate_nodes=2*(BINDING["nodes"]-1),merge_duplicate_edges=2*BINDING["edges"],merge_add_calls=3,merge_add_successes=3,merge_add_failures=0,
        merge_projection_edges=3*BINDING["edges"],merge_projection_mutations=3*BINDING["mutations"],merge_projection_alleles=3*BINDING["mutations"],
        merge_projection_shared_updates=3*BINDING["mutations"],merge_alternative_scanned_edges=3*BINDING["edges"],merge_alternative_checks=0,
        merge_snapshot_clade_assignments=BINDING["edges"],merge_validated_nodes=BINDING["nodes"],merge_validated_edges=BINDING["edges"],
        merge_initialize_ns=1000,merge_add_attempt_ns=3000,merge_snapshot_ns=2000,merge_validation_ns=1000,merge_total_ns=10000,
        merge_merger_limit_bytes=256*campaign.MIB,merge_merger_current_bytes=0,merge_merger_peak_bytes=60,merge_merger_scratch_peak_bytes=25,
        merge_merger_allocations=9,merge_merger_tracked_copy_bytes=5,merge_output_limit_bytes=128*campaign.MIB,merge_output_current_bytes=30,
        merge_output_peak_bytes=40,merge_output_scratch_peak_bytes=10,merge_output_allocations=4,merge_output_tracked_copy_bytes=0,
        direct_nodes=BINDING["nodes"],direct_edges=BINDING["edges"],direct_mutations=BINDING["mutations"],direct_alleles=BINDING["mutations"],
        direct_leaves=BINDING["leaves"],result_choice_groups=0,workspace_owned_before_input_drop_bytes=150,workspace_owned_after_input_drop_bytes=50,
        workspace_reserved_bytes=640*campaign.MIB,workspace_peak_upper_bound_bytes=250,main_budget_peak_bytes=150,cumulative_graph_allocations=16,
        cumulative_graph_tracked_copy_bytes=50,result_graph_planned_bytes=50,result_graph_reserved_bytes=70,result_graph_metadata_bytes=20,
        result_graph_genome_index_bytes=10,result_graph_retained_virtual_bytes=0,frontend_memory_budget_peak_bytes=20,
        reference_budget_peak_bytes=200,direct_sample_budget_peak_bytes=200,direct_output_budget_peak_bytes=200)
    values.update({key:str(value) for key,value in integers.items()})
    values.update({key+"_seconds":"0.001" for key in campaign.COMMAND_PHASES})
    values.update(resident_command_attribution_seconds="0.006",direct_controls_seconds="0.002",proof_tsv_seconds="0.001",
        cleanup_seconds="0.001",paired_total_seconds="0.011")
    return {"returncode":0,"timed_out":False,"command":["synthetic-only"],"stdout":"","stderr":"","metrics":values,
        "native_measurements":{"process_wall_seconds":"0.012","peak_rss_kib":"100","user_seconds":"0.008","system_seconds":"0.001"}}


def audit_all(record=None,input_rows=None,life_rows=None):
    record = packet() if record is None else record
    input_rows = inputs() if input_rows is None else input_rows
    life_rows = lifecycle() if life_rows is None else life_rows
    campaign.check_packet(record,CONFIG,BINDING)
    for key,value in campaign.audit_lifecycle(life_rows,BINDING).items():
        campaign.required(record["metrics"],key,value)
    return campaign.audit_inputs(input_rows,life_rows,record["metrics"],BINDING)


class SyntheticNamedMergeCheckerTests(unittest.TestCase):
    def test_frozen_two_children_three_occurrences_not_diverse_topologies(self):
        recipe = campaign.fixed_recipe()
        self.assertEqual(len(campaign.CONFIGURATIONS),2)
        self.assertEqual({(c["storage"],c["workers"]) for c in campaign.CONFIGURATIONS},{("chain",4),("cdra",4)})
        self.assertEqual((recipe["workspace_workers"],recipe["native_merge_workers"],recipe["resident_loads"],recipe["resident_samples"]),(4,1,1,1))
        self.assertEqual((recipe["input_occurrences"],recipe["distinct_input_handles"],recipe["distinct_input_topologies"],recipe["published_outputs"]),(3,2,1,1))
        self.assertEqual(recipe["ordered_input_names"],["source","tree","tree"])
        self.assertEqual((recipe["input_rows"],recipe["lifecycle_rows"],recipe["artifacts_per_child"]),(3,5,2))
        self.assertEqual((recipe["new_pb_exports"],recipe["new_state_exports"],recipe["warmups"],recipe["preparation_children"]),(0,0,0,0))
        self.assertEqual((recipe["transient_admission_bytes"],recipe["retained_reservation_bytes"]),(896*campaign.MIB,640*campaign.MIB))
        self.assertEqual((recipe["timeout_seconds"],recipe["address_space_bytes"]),(300,256 << 30))

    def test_actual_reports_owner_sums_and_zero_tracked_output_copy_are_valid(self):
        actual = audit_all()
        self.assertEqual((actual["count"],actual["graphs_added"],actual["workers_requested"],actual["workers_used"]),(3,3,4,1))
        self.assertEqual(campaign.audit_lifecycle(lifecycle(),BINDING)["cumulative_graph_allocations"],16)
        self.assertEqual(packet()["metrics"]["merge_output_tracked_copy_bytes"],"0")

    def test_input_order_handles_kinds_and_actual_prefix_are_exact(self):
        for key in ("index","source_slot","source_generation","attempted","added","problem","problem_offset","nodes","edges","kind"):
            with self.subTest(key=key):
                changed = inputs();changed[0][key] = str(int(changed[0][key])+1)
                with self.assertRaises(ValueError):
                    audit_all(input_rows=changed)
        for changed in (inputs()[:-1],inputs()[::-1],inputs()+[inputs()[0]]):
            with self.assertRaises(ValueError):
                audit_all(input_rows=changed)
        changed = inputs();changed[0]["add_ns"] = "10001"
        with self.assertRaises(ValueError):
            audit_all(input_rows=changed)

    def test_replay_exact_all_counters_and_copied_graph_rows(self):
        for key in ("objects","loads","inspections","main_current","main_peak","main_allocations","main_copies","private_current","private_reserved",
                "private_peak_sum","private_allocations","private_copies","owned","reserved","source_generation","tree_mutations","joined_private_current","joined_generation"):
            with self.subTest(key=key):
                changed = lifecycle();changed[2][key] = str(int(changed[2][key])+1)
                with self.assertRaises(ValueError):
                    audit_all(life_rows=changed)

    def test_all_actual_phase_identity_owner_and_drop_invariants(self):
        for index,key,value in ((0,"joined_slot",2),(0,"source_kind",1),(0,"tree_private_current",1),(1,"joined_kind",3),
                (1,"source_generation",2),(1,"joined_generation",2),(1,"main_current",130),(1,"owned",160),
                (1,"private_current",31),(1,"private_allocations",5),(1,"private_copies",1),(1,"main_allocations",10),(1,"main_copies",51),
                (1,"reserved",896*campaign.MIB),(1,"private_peak_sum",29),(1,"joined_private_limit",1),
                (3,"source_slot",0),(3,"tree_generation",1),(3,"joined_mutations",1),(3,"joined_private_allocations",5),
                (3,"main_current",100),(3,"main_allocations",13),(3,"main_copies",51),(3,"private_peak_sum",41),
                (4,"owned",1),(4,"main_current",1),(4,"main_peak",151),(4,"private_copies",1),(4,"joined_slot",2)):
            with self.subTest(index=index,key=key):
                changed = lifecycle();changed[index][key] = str(value)
                if index == 1:
                    changed[2][key] = str(value)
                with self.assertRaises(ValueError):
                    audit_all(life_rows=changed)
        for changed in (lifecycle()[:-1],lifecycle()[::-1]):
            with self.assertRaises(ValueError):
                audit_all(life_rows=changed)

    def test_actual_scalar_resource_and_output_count_corroboration(self):
        for key in ("workspace_owned_before_input_drop_bytes","workspace_owned_after_input_drop_bytes","workspace_reserved_bytes","workspace_peak_upper_bound_bytes",
                "main_budget_peak_bytes","cumulative_graph_allocations","cumulative_graph_tracked_copy_bytes","merge_output_nodes","merge_output_edges",
                "merge_output_mutations","merge_output_alleles","merge_output_current_bytes","merge_output_peak_bytes","merge_output_allocations","merge_output_tracked_copy_bytes",
                "merge_duplicate_nodes","merge_duplicate_edges","merge_validated_nodes","merge_validated_edges","merge_snapshot_clade_assignments","direct_nodes","direct_mutations"):
            with self.subTest(key=key):
                record = packet();record["metrics"][key] = str(int(record["metrics"][key])+1)
                with self.assertRaises(ValueError):
                    audit_all(record)

    def test_native_serial_attempt_prefix_bounds_work_and_timing(self):
        for key,value in (("merge_count",2),("merge_added",2),("merge_published",0),("merge_workers_used",4),("merge_workers_requested",1),
                ("merge_reserved_bytes",640*campaign.MIB),("merge_snapshot_attempted",0),("merge_snapshot_complete",0),("merge_validated",0),
                ("merge_cancelled",1),("merge_add_failures",1),("merge_source_nodes",1),("merge_projection_edges",1),("merge_alternative_checks",1),
                ("merge_projection_shared_updates",1),("merge_projection_alleles",0),("merge_merger_current_bytes",1),
                ("merge_merger_limit_bytes",1),("merge_merger_peak_bytes",0),("merge_merger_scratch_peak_bytes",61),("merge_merger_allocations",0),
                ("merge_output_limit_bytes",1),("merge_output_current_bytes",0),("merge_output_scratch_peak_bytes",41),
                ("merge_initialize_ns",10000),("merge_total_ns",2000000),("merge_add_attempt_ns",3400),("result_choice_groups",1)):
            with self.subTest(key=key,value=value):
                record = packet();record["metrics"][key] = str(value)
                with self.assertRaises(ValueError):
                    audit_all(record)

    def test_unsigned_schemas_flags_and_original_failure_status(self):
        for key in campaign.EXACT+("schema","storage"):
            record = packet();record["metrics"][key] = "wrong"
            with self.assertRaises(ValueError):
                audit_all(record)
        for bad in ("-1","1.0","1 ","NaN","",str(1 << 64),"１２"):
            changed = inputs();changed[0]["added"] = bad
            with self.assertRaises(ValueError):
                audit_all(input_rows=changed)
            record = packet();record["metrics"]["merge_count"] = bad
            with self.assertRaises(ValueError):
                audit_all(record)
        for extra in (True,False):
            changed = inputs()
            if extra:
                changed[0]["invented"] = "0"
            else:
                del changed[0]["nodes"]
            with self.assertRaises(ValueError):
                audit_all(input_rows=changed)
        for key,value in (("returncode",1),("timed_out",True)):
            record = packet();record[key] = value
            with self.assertRaises(RuntimeError):
                audit_all(record)

    def test_phase_attribution_includes_drop_api_and_is_finite_disjoint(self):
        self.assertIn("resident_drop_inputs",campaign.COMMAND_PHASES)
        for key in campaign.COMMAND_PHASES+("resident_command_attribution","direct_controls","proof_tsv","cleanup","paired_total"):
            for bad in ("nan","inf","-1"):
                record = packet();record["metrics"][key+"_seconds"] = bad
                with self.assertRaises(ValueError):
                    audit_all(record)
        for key,value in (("resident_drop_inputs_seconds","0.002"),("proof_tsv_seconds","0.010"),("paired_total_seconds","0.013")):
            record = packet();record["metrics"][key] = value
            with self.assertRaises(ValueError):
                audit_all(record)
        for key in ("process_wall_seconds","peak_rss_kib","user_seconds","system_seconds"):
            record = packet();record["native_measurements"][key] = "nan"
            with self.assertRaises(ValueError):
                audit_all(record)

    def test_direct_input_binding_only_no_historical_manifest(self):
        with tempfile.TemporaryDirectory() as temporary:
            source = Path(temporary)/"real-10k.native.pb";source.write_bytes(b"synthetic")
            actual = campaign.identity(source)
            with patch.object(campaign,"INPUT",source),patch.object(campaign,"INPUT_BYTES",actual["bytes"]),patch.object(campaign,"INPUT_SHA256",actual["sha256"]):
                binding = campaign.input_binding(source)
                self.assertEqual(binding["source"],actual)
                self.assertEqual((binding["ordered_source_occurrences"],binding["distinct_source_handles"],binding["distinct_source_topologies"]),(3,2,1))
                self.assertNotIn("repeated_source_jobs",binding)
                source.write_bytes(b"changed")
                with self.assertRaises(ValueError):
                    campaign.input_binding(source)

    def test_external_path_guard(self):
        self.assertTrue(campaign.archived(campaign.ARCHIVE/"synthetic").is_relative_to(campaign.ARCHIVE))
        for path in (campaign.ARCHIVE,campaign.ARCHIVE.parent,campaign.INPUT.parent):
            with self.assertRaises(ValueError):
                campaign.archived(path)

    def test_first_original_failed_child_retained_before_validation_no_retry(self):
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
