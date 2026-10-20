"""Synthetic C44/C45/C46 checker regressions; native scientific oracle is tiny-test scope."""
import csv
import gzip
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools"))
import benchmark_fitch_journal as campaign
BINDING=dict(nodes=13299,edges=13298,leaves=9984,mutations=17054,alleles=17054,reference_bytes=29903,
    active_sites=7150,leaf_genome_entries=361853,endpoint_score=17054,endpoint_ua_score=35)
CONFIG=dict(dataset="real10k",storage="chain",workers=4)


def jobs(binding=BINDING,comparison="emission"):
    result=[];n,e,l,s=(binding[k] for k in ("nodes","edges","leaves","active_sites"));entries=binding["leaf_genome_entries"]
    for mode,strategy in enumerate(campaign.strategies(comparison)):
        passes=2-mode if comparison=="emission" else 1;journal=comparison!="emission" or mode==1
        for i in range(4):
            j={k:0 for k in campaign.columns(comparison)};j.update(strategy=strategy,id=i,status=2,nodes=n,edges=e,leaves=l,active_sites=s,
                source_score=binding["endpoint_score"],source_ua_score=binding["endpoint_ua_score"],score=17051,ua_score=32,mutations=17051,alleles=17051,
                dp_passes=passes,tiles=passes*((s+15)//16),node_site_cells=passes*n*s,edge_site_cells=passes*e*s,leaf_lookups=passes*l*s,
                workspace_bytes=4000000+mode*500000,payload_copied_bytes=200,leaf_cells=passes*l*s,leaf_cursor_initializations=passes*l,
                leaf_cursor_advances=passes*(entries+l),leaf_cursor_entries=passes*entries,leaf_cursor_record_bytes=304,
                leaf_cursor_capacity=l,leaf_cursor_workspace_bytes=l*304,
                journal_limit=1000000 if journal else 0,journal_capacity=min(binding["endpoint_score"],1000000) if journal else 0,
                journal_record_bytes=16 if journal else 0,journal_workspace_bytes=16*min(binding["endpoint_score"],1000000) if journal else 0,
                journal_entries=17051 if journal else 0,journal_scattered_records=17051 if journal else 0,
                validation_score=17051,validation_ua_score=32,validation_tiles=(s+15)//16,validation_node_site_cells=n*s,
                validation_edge_site_cells=e*s,validation_workspace_bytes=8000000,validation_leaf_cells=l*s,
                validation_leaf_cursor_initializations=l,validation_leaf_cursor_entries=entries,candidate_cells=n*s,
                candidate_cursor_initializations=n,candidate_cursor_entries=500000,candidate_cursor_workspace_bytes=n*304,
                projection_point_lookups=0,output_genome_entries=500000,owned_live_bytes=1000+i,
                owned_peak_bytes=10000000+mode*1000000,scratch_peak_bytes=9000000,allocations=4+mode,tracked_copy_bytes=200+40*mode,
                discovery_ns=100,count_ns=100,emit_ns=100,finalize_ns=100,reassignment_ns=1000,
                validation_semantics_ns=100,validation_policy_ns=100,validation_ns=1000)
            if comparison!="emission":j["candidate_event_comparisons"]=j["output_genome_entries"] if comparison=="bulk-leaves" or mode else 0
            if comparison=="bulk-leaves":
                for prefix in ("leaf","validation_leaf"):
                    j.update({prefix+"_"+key:value for key,value in dict(reference_fill_cells=l*s if mode else 0,
                        reference_fill_bytes=l*s if mode else 0,sparse_overrides=entries if mode else 0,
                        reference_template_bytes=min(s,16) if mode and l and s else 0,tile_projection_ns=50).items()})
            result.append({k:str(v) for k,v in j.items()})
    return result


def packet(binding=BINDING,comparison="emission"):
    rows=[{k:int(v) for k,v in r.items() if k!="strategy"} for r in jobs(binding,comparison)]
    values={"schema":campaign.native_schema(comparison),"storage":"chain"};values.update({k:"pass" for k in campaign.EXACT})
    if comparison!="emission":values["comparison"]=comparison
    ints=dict(workers=4,source_nodes=binding["nodes"],source_edges=binding["edges"],source_leaves=binding["leaves"],source_mutations=binding["mutations"],
        source_alleles=binding["alleles"],reference_bytes=binding["reference_bytes"],source_genome_entries=500000,
        source_leaf_genome_entries=binding["leaf_genome_entries"],aggregate_limit_bytes=2048*campaign.MIB,experiment_limit_sum_bytes=1344*campaign.MIB,
        source_current_bytes=1000,source_peak_bytes=3000,source_allocations=10,source_tracked_copy_bytes=50,
        proof_current_bytes=1000,proof_peak_bytes=3000,proof_allocations=10,proof_tracked_copy_bytes=50,
        outputs_current_bytes=sum(j["owned_live_bytes"] for j in rows),outputs_peak_sum_bytes=sum(j["owned_peak_bytes"] for j in rows),
        outputs_allocations=sum(j["allocations"] for j in rows),outputs_tracked_copy_bytes=sum(j["tracked_copy_bytes"] for j in rows),
        experiment_owned_live_bytes=2000+sum(j["owned_live_bytes"] for j in rows),
        experiment_owner_peak_upper_bound_bytes=16000+sum(j["owned_peak_bytes"] for j in rows),retained_output_virtual_bytes=0)
    for mode,strategy in enumerate(campaign.strategies(comparison)):
        part=rows[mode*4:mode*4+4]
        ints.update({strategy+"_"+key:value for key,value in dict(workers_requested=4,workers_used=4,submitted=4,succeeded=4,failed=0,cancelled=0,
            peak_active_job_lifetimes=2,prepare_ns=100,batch_ns=5000,dispatch_ns=6000,control_bytes=4000,controller_current_bytes=0,
            controller_peak_bytes=5000,controller_allocations=3,controller_tracked_copy_bytes=0,native_reserved_bytes=1000+512*campaign.MIB+4000,
            native_owned_live_bytes=1000+sum(j["owned_live_bytes"] for j in part),
            native_owned_peak_upper_bound_bytes=8000+sum(j["owned_peak_bytes"] for j in part),
            native_allocations=13+sum(j["allocations"] for j in part),native_tracked_copy_bytes=50+sum(j["tracked_copy_bytes"] for j in part)).items()})
    values.update({k:str(v) for k,v in ints.items()});values.update(input_seconds="0.001",proof_transcript_seconds="0.001",cleanup_seconds="0.001",paired_total_seconds="0.004")
    return dict(returncode=0,timed_out=False,command=["synthetic-only"],stdout="",stderr="",metrics=values,
        native_measurements=dict(process_wall_seconds="0.005",peak_rss_kib="100",user_seconds="0.003",system_seconds="0.001"))


def audit(record=None,rows=None,binding=BINDING,comparison="emission"):
    record=packet(binding,comparison) if record is None else record
    campaign.check_packet(record,CONFIG,binding,comparison)
    return campaign.audit_jobs(jobs(binding,comparison) if rows is None else rows,record["metrics"],binding,comparison)


class SyntheticJournalCheckerTests(unittest.TestCase):
    def test_small_frozen_four_paired_native_children(self):
        recipe=campaign.fixed_recipe()
        self.assertEqual(len(campaign.CONFIGURATIONS),4)
        self.assertEqual({(c["storage"],c["workers"]) for c in campaign.CONFIGURATIONS},{("chain",1),("chain",4),("cdra",1),("cdra",4)})
        self.assertEqual((recipe["source_imports"],recipe["proof_imports"],recipe["tree_fitch_owners"],recipe["jobs_per_child"]),(1,1,1,8))
        self.assertEqual((recipe["artifacts_per_child"],recipe["job_rows"],recipe["experiment_limit_sum_bytes"]),(1,8,1344*campaign.MIB))
        self.assertEqual((recipe["access"],recipe["strategy_order"]),("stream",["two_pass","journal"]))
        self.assertEqual((recipe["SPR"],recipe["sampling"],recipe["serial_point_controls"],recipe["warmups"],recipe["new_pb_exports"]),(0,0,0,0,0))
        self.assertEqual(len(campaign.COLUMNS),61);self.assertEqual((recipe["timeout_seconds"],recipe["address_space_bytes"]),(300,256<<30))

    def test_pair_science_unchanged_actual_one_vs_two_pass_work(self):
        self.assertEqual(len(audit()),4);rows=jobs()
        self.assertEqual((rows[0]["dp_passes"],rows[4]["dp_passes"]),("2","1"))
        self.assertEqual(int(rows[0]["node_site_cells"]),2*int(rows[4]["node_site_cells"]))
        self.assertNotEqual(rows[0]["owned_peak_bytes"],rows[4]["owned_peak_bytes"]) # No win/resource-equality gate.

    def test_source_endpoint_witness_not_source_record_count(self):
        binding=BINDING|{"endpoint_score":18000}
        self.assertNotEqual(binding["endpoint_score"],binding["mutations"]);audit(binding=binding)
        rows=jobs(binding);rows[4]["journal_capacity"]=str(binding["mutations"])
        rows[4]["journal_workspace_bytes"]=str(binding["mutations"]*16)
        with self.assertRaises(ValueError):audit(rows=rows,binding=binding)

    def test_journal_limit_capacity_record_payload_entry_scatter_corruption(self):
        for key in ("journal_limit","journal_capacity","journal_record_bytes","journal_workspace_bytes","journal_entries","journal_scattered_records"):
            rows=jobs();rows[4][key]=str(int(rows[4][key])+1)
            with self.subTest(key=key),self.assertRaises(ValueError):audit(rows=rows)
            rows=jobs();rows[0][key]="1"
            with self.subTest(control=key),self.assertRaises(ValueError):audit(rows=rows)

    def test_real_dp_projection_cursor_and_exact_verification_work(self):
        for key in ("dp_passes","tiles","node_site_cells","edge_site_cells","leaf_lookups","leaf_cells","leaf_cursor_initializations",
                "leaf_cursor_advances","leaf_cursor_entries","leaf_cursor_capacity","leaf_cursor_workspace_bytes",
                "validation_score","validation_ua_score","validation_tiles","validation_node_site_cells","validation_edge_site_cells",
                "validation_leaf_cells","validation_leaf_cursor_initializations","validation_leaf_cursor_entries","candidate_cells",
                "candidate_cursor_initializations","candidate_cursor_entries","projection_point_lookups"):
            rows=jobs();rows[4][key]=str(int(rows[4][key])+1)
            with self.subTest(key=key),self.assertRaises(ValueError):audit(rows=rows)
        for key in ("candidate_cursor_workspace_bytes","validation_workspace_bytes","workspace_bytes"):
            rows=jobs();rows[4][key]="0"
            with self.subTest(key=key),self.assertRaises(ValueError):audit(rows=rows)

    def test_source_and_full_pair_science_and_fixed_row_order(self):
        for key in ("score","ua_score","source_score","source_ua_score","mutations","alleles","nodes","edges","leaves","active_sites","output_genome_entries"):
            rows=jobs();rows[4][key]=str(int(rows[4][key])+1)
            with self.subTest(key=key),self.assertRaises(ValueError):audit(rows=rows)
        for rows in (jobs()[:-1],jobs()[::-1],jobs()+[jobs()[0]]):
            with self.assertRaises(ValueError):audit(rows=rows)

    def test_actual_phase_vs_whole_experiment_budget_copy_reservation_sums(self):
        for key in ("outputs_current_bytes","outputs_peak_sum_bytes","outputs_allocations","outputs_tracked_copy_bytes","experiment_owned_live_bytes",
                "experiment_owner_peak_upper_bound_bytes","two_pass_native_owned_live_bytes","journal_native_owned_peak_upper_bound_bytes",
                "two_pass_native_allocations","journal_native_tracked_copy_bytes","journal_native_reserved_bytes"):
            record=packet();record["metrics"][key]=str(int(record["metrics"][key])+1)
            with self.subTest(key=key),self.assertRaises(ValueError):audit(record)
        for key,value in (("owned_peak_bytes",str(129*campaign.MIB)),("owned_live_bytes","0"),("allocations","0"),("scratch_peak_bytes","1")):
            rows=jobs();rows[4][key]=value
            with self.subTest(key=key),self.assertRaises(ValueError):audit(rows=rows)
        record=packet();record["metrics"]["journal_peak_active_job_lifetimes"]="1";audit(record) # P4 does not require overlap4.

    def test_schema_uint_native_failure_and_nonfinite_or_disjoint_time(self):
        for key in campaign.EXACT+("schema","storage"):
            record=packet();record["metrics"][key]="bad"
            with self.subTest(key=key),self.assertRaises(ValueError):audit(record)
        for bad in ("-1","1.0","NaN","１２",str(1<<64)):
            rows=jobs();rows[4]["journal_entries"]=bad
            with self.subTest(bad=bad),self.assertRaises(ValueError):audit(rows=rows)
        for key in ("input","proof_transcript","cleanup","paired_total"):
            for bad in ("nan","inf","-1"):
                record=packet();record["metrics"][key+"_seconds"]=bad
                with self.subTest(key=key,bad=bad),self.assertRaises(ValueError):audit(record)
        record=packet();record["metrics"]["proof_transcript_seconds"]="0.005"
        with self.assertRaises(ValueError):audit(record)
        for key in ("returncode","timed_out"):
            record=packet();record[key]=1
            with self.assertRaises(RuntimeError):audit(record)

    def test_direct_input_and_external_only_binding_without_history(self):
        with tempfile.TemporaryDirectory() as tmp:
            path=Path(tmp)/"source.pb";path.write_bytes(b"synthetic");actual=campaign.identity(path)
            with patch.object(campaign,"INPUT",path),patch.object(campaign,"INPUT_BYTES",actual["bytes"]),patch.object(campaign,"INPUT_SHA256",actual["sha256"]):
                self.assertEqual(campaign.input_binding(path)["source"],actual)
                path.write_bytes(b"changed")
                with self.assertRaises(ValueError):campaign.input_binding(path)
        for path in (campaign.ARCHIVE,campaign.ARCHIVE.parent,campaign.INPUT.parent):
            with self.assertRaises(ValueError):campaign.archived(path)

    def test_candidate_events_explicit_small_recipe_and_old_schema_unchanged(self):
        old=campaign.fixed_recipe();new=campaign.fixed_recipe("candidate-events")
        self.assertNotIn("comparison",old);self.assertEqual(old["strategy_order"],["two_pass","journal"])
        self.assertEqual(new["comparison"],"candidate-events");self.assertEqual(new["strategy_order"],["stream","stream_events"])
        self.assertEqual((new["access"],new["emission"]),(["stream","stream_events"],"transition_journal"))
        self.assertEqual((new["children"],new["jobs_per_child"],new["job_rows"],new["artifacts_per_child"]),(4,8,8,1))
        self.assertEqual((len(campaign.columns()),len(campaign.columns("candidate-events"))),(61,62))
        self.assertEqual(campaign.columns("candidate-events"),campaign.COLUMNS+("candidate_event_comparisons",))
        self.assertEqual(campaign.native_schema(),"ogi-phylo-fitch-journal-v1")
        self.assertNotEqual(campaign.native_schema("candidate-events"),campaign.native_schema())
        for helper in (campaign.strategies,campaign.columns,campaign.native_schema,campaign.fixed_recipe):
            with self.assertRaises(ValueError):helper("unknown")

    def test_candidate_events_sparse_comparisons_not_dp_or_cursor_elimination(self):
        comparison="candidate-events";self.assertEqual(len(audit(comparison=comparison)),4);rows=jobs(comparison=comparison)
        for key in ("dp_passes","tiles","node_site_cells","edge_site_cells","leaf_lookups","leaf_cells","leaf_cursor_initializations",
                "leaf_cursor_advances","leaf_cursor_entries","journal_capacity","journal_entries","candidate_cells",
                "candidate_cursor_initializations","candidate_cursor_entries","candidate_cursor_workspace_bytes"):
            self.assertEqual(rows[0][key],rows[4][key])
        self.assertEqual((rows[0]["candidate_event_comparisons"],rows[4]["candidate_event_comparisons"]),("0",rows[4]["output_genome_entries"]))
        self.assertGreater(int(rows[4]["candidate_cells"]),int(rows[4]["candidate_event_comparisons"]))
        self.assertNotEqual(rows[0]["owned_peak_bytes"],rows[4]["owned_peak_bytes"]) # No resource equality or win gate.

    def test_candidate_events_actual_counter_excludes_eof_and_old_zero_unused(self):
        comparison="candidate-events"
        for index,value in ((0,"1"),(4,"0"),(4,"-1"),(4,"NaN"),(4,str(1<<64))):
            rows=jobs(comparison=comparison);rows[index]["candidate_event_comparisons"]=value
            with self.subTest(index=index,value=value),self.assertRaises(ValueError):audit(rows=rows,comparison=comparison)
        rows=jobs(comparison=comparison);rows[4]["candidate_event_comparisons"]=str(int(rows[4]["output_genome_entries"])+BINDING["nodes"])
        with self.assertRaises(ValueError):audit(rows=rows,comparison=comparison) # EOF guards are not event comparisons.
        for key in ("dp_passes","node_site_cells","candidate_cells","candidate_cursor_entries","journal_entries","validation_score"):
            rows=jobs(comparison=comparison);rows[0][key]=str(int(rows[0][key])+1)
            with self.subTest(key=key),self.assertRaises(ValueError):audit(rows=rows,comparison=comparison)

    def test_candidate_events_wrong_mode_schema_rows_and_missing_metadata_rejected(self):
        comparison="candidate-events"
        with self.assertRaises(ValueError):audit(packet(comparison=comparison))
        with self.assertRaises(ValueError):audit(packet(),comparison=comparison)
        for key,value in (("schema",campaign.native_schema()),("comparison","emission"),("comparison","stream-events")):
            record=packet(comparison=comparison);record["metrics"][key]=value
            with self.subTest(key=key,value=value),self.assertRaises(ValueError):audit(record,comparison=comparison)
        record=packet(comparison=comparison);del record["metrics"]["comparison"]
        with self.assertRaises(ValueError):audit(record,comparison=comparison)
        for rows in (jobs(),jobs(comparison=comparison)[::-1]):
            with self.assertRaises(ValueError):audit(rows=rows,comparison=comparison)
        rows=jobs(comparison=comparison);del rows[4]["candidate_event_comparisons"]
        with self.assertRaises(ValueError):audit(rows=rows,comparison=comparison)

    def test_candidate_events_exact_column_order_and_native_resource_sums(self):
        comparison="candidate-events"
        with tempfile.TemporaryDirectory() as tmp:
            path=Path(tmp)/"jobs.tsv"
            for mode in campaign.COMPARISONS:
                with path.open("w",newline="") as stream:
                    writer=csv.DictWriter(stream,fieldnames=campaign.columns(mode),delimiter="\t");writer.writeheader();writer.writerows(jobs(comparison=mode))
                self.assertEqual(campaign.read_jobs(path,mode),jobs(comparison=mode))
                with self.assertRaises(ValueError):campaign.read_jobs(path,"candidate-events" if mode=="emission" else "emission")
        for key in ("stream_native_owned_live_bytes","stream_events_native_owned_peak_upper_bound_bytes","stream_native_allocations",
                "stream_events_native_tracked_copy_bytes","stream_events_native_reserved_bytes","experiment_owner_peak_upper_bound_bytes"):
            record=packet(comparison=comparison);record["metrics"][key]=str(int(record["metrics"][key])+1)
            with self.subTest(key=key),self.assertRaises(ValueError):audit(record,comparison=comparison)

    def test_bulk_leaves_explicit_recipe_and_prior_schemas_unchanged(self):
        comparison="bulk-leaves";recipe=campaign.fixed_recipe(comparison)
        self.assertEqual((recipe["comparison"],recipe["strategy_order"],recipe["access"],recipe["emission"]),
            (comparison,["stream_events","stream_bulk"],["stream_events","stream_bulk"],"transition_journal"))
        self.assertEqual(tuple(len(campaign.columns(mode)) for mode in campaign.COMPARISONS),(61,62,72))
        self.assertEqual(campaign.columns(comparison),campaign.columns("candidate-events")+campaign.BULK_COLUMNS)
        self.assertEqual(len(campaign.BULK_COLUMNS),10)
        self.assertEqual(campaign.native_schema(comparison),"ogi-phylo-fitch-bulk-leaves-v1")
        self.assertEqual((recipe["children"],recipe["jobs_per_child"],recipe["job_rows"],recipe["experiment_limit_sum_bytes"]),
            (4,8,8,1344*campaign.MIB))
        self.assertEqual((recipe["SPR"],recipe["sampling"],recipe["warmups"],recipe["preparation_children"],recipe["new_pb_exports"],recipe["new_state_exports"]),(0,0,0,0,0,0))

    def test_bulk_fill_sparse_patch_template_and_same_logical_work(self):
        comparison="bulk-leaves";self.assertEqual(len(audit(comparison=comparison)),4);rows=jobs(comparison=comparison)
        for prefix in ("leaf","validation_leaf"):
            self.assertEqual(tuple(rows[0][prefix+"_"+k] for k in ("reference_fill_cells","reference_fill_bytes","sparse_overrides","reference_template_bytes")),("0","0","0","0"))
            self.assertEqual(tuple(rows[4][prefix+"_"+k] for k in ("reference_fill_cells","reference_fill_bytes","sparse_overrides","reference_template_bytes")),
                (str(BINDING["leaves"]*BINDING["active_sites"]),str(BINDING["leaves"]*BINDING["active_sites"]),str(BINDING["leaf_genome_entries"]),"16"))
        for key in ("dp_passes","tiles","node_site_cells","edge_site_cells","leaf_lookups","leaf_cells","leaf_cursor_initializations",
                "leaf_cursor_advances","leaf_cursor_entries","candidate_cells","candidate_cursor_initializations","candidate_cursor_entries",
                "candidate_event_comparisons","payload_copied_bytes"):
            self.assertEqual(rows[0][key],rows[4][key])
        self.assertGreater(int(rows[4]["leaf_reference_fill_bytes"]),int(rows[4]["payload_copied_bytes"])) # Not copied user payload/traffic.
        self.assertNotEqual(rows[0]["owned_peak_bytes"],rows[4]["owned_peak_bytes"]) # Additional allocation/peaks are legitimate.

    def test_bulk_role_counters_and_enclosing_tile_timers_corruption(self):
        comparison="bulk-leaves"
        for index in (0,4):
            for prefix in ("leaf","validation_leaf"):
                for field in ("reference_fill_cells","reference_fill_bytes","sparse_overrides","reference_template_bytes"):
                    rows=jobs(comparison=comparison);key=prefix+"_"+field;rows[index][key]=str(int(rows[index][key])+1)
                    with self.subTest(index=index,key=key),self.assertRaises(ValueError):audit(rows=rows,comparison=comparison)
                key=prefix+"_tile_projection_ns";rows=jobs(comparison=comparison)
                rows[index][key]=str(int(rows[index]["count_ns"])+int(rows[index]["emit_ns"])+1 if prefix=="leaf" else int(rows[index]["validation_policy_ns"])+1)
                with self.subTest(index=index,timer=key),self.assertRaises(ValueError):audit(rows=rows,comparison=comparison)
        rows=jobs(comparison=comparison)
        for row in rows:
            row["leaf_tile_projection_ns"]=row["validation_leaf_tile_projection_ns"]="0"
        audit(rows=rows,comparison=comparison) # Clock positivity is not a gate.
        for bad in ("-1","nan",str(1<<64)):
            rows=jobs(comparison=comparison);rows[4]["leaf_reference_fill_bytes"]=bad
            with self.subTest(bad=bad),self.assertRaises(ValueError):audit(rows=rows,comparison=comparison)

    def test_bulk_template_charged_without_resource_equality_or_copy_conflation(self):
        comparison="bulk-leaves"
        for key in ("workspace_bytes","validation_workspace_bytes","payload_copied_bytes","candidate_event_comparisons"):
            rows=jobs(comparison=comparison);j=rows[4]
            if key=="workspace_bytes":j[key]=str(int(j["leaf_cursor_workspace_bytes"])+int(j["journal_workspace_bytes"])+15)
            elif key=="validation_workspace_bytes":j[key]=str((BINDING["nodes"]+BINDING["leaves"])*int(j["leaf_cursor_record_bytes"])+15)
            else:j[key]=str(int(j[key])+1)
            with self.subTest(key=key),self.assertRaises(ValueError):audit(rows=rows,comparison=comparison)
        for key in ("stream_events_native_owned_live_bytes","stream_bulk_native_owned_peak_upper_bound_bytes","stream_events_native_allocations",
                "stream_bulk_native_tracked_copy_bytes","stream_bulk_native_reserved_bytes"):
            record=packet(comparison=comparison);record["metrics"][key]=str(int(record["metrics"][key])+1)
            with self.subTest(key=key),self.assertRaises(ValueError):audit(record,comparison=comparison)

    def test_bulk_wrong_mode_schema_missing_fields_and_prior_mode_controls(self):
        comparison="bulk-leaves"
        for old in ("emission","candidate-events"):
            with self.subTest(old=old),self.assertRaises(ValueError):audit(packet(comparison=old),comparison=comparison)
            with self.subTest(old=old),self.assertRaises(ValueError):audit(packet(comparison=comparison),comparison=old)
            with self.subTest(old_rows=old),self.assertRaises(ValueError):audit(rows=jobs(comparison=old),comparison=comparison)
        for key in ("comparison","schema"):
            record=packet(comparison=comparison);record["metrics"].pop(key)
            with self.subTest(key=key),self.assertRaises(ValueError):audit(record,comparison=comparison)
        rows=jobs(comparison=comparison);rows[0].pop("leaf_tile_projection_ns")
        with self.assertRaises(ValueError):audit(rows=rows,comparison=comparison)
        audit();audit(comparison="candidate-events") # Historical controls remain executable.

    def test_original_first_failed_child_retained_before_validation_no_retry(self):
      for comparison in campaign.COMPARISONS:
        with self.subTest(comparison=comparison),tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp);output=root/"epoch.tsv";directory=root/"evidence";workload,runner,source=root/"workload",root/"runner",root/"source.pb"
            for path in (workload,runner,source):path.write_bytes(b"synthetic")
            failed=packet(comparison=comparison);failed["returncode"]=7;failed["stderr"]="original synthetic failure"
            argv=["checker","--workload",str(workload),"--runner",str(runner),"--input",str(source),"--output",str(output),"--evidence-directory",str(directory)]
            if comparison!="emission":argv += ["--comparison",comparison]
            with patch.object(sys,"argv",argv),patch.object(campaign,"archived",side_effect=lambda p:Path(p).resolve()),\
                    patch.object(campaign,"build_identity",return_value={}),patch.object(campaign,"source_identity",return_value=dict(commit="synthetic",source_sha256={})),\
                    patch.object(campaign,"input_binding",return_value=BINDING|{"source":campaign.identity(source)}),patch.object(campaign,"run_command",return_value=failed) as run:
                self.assertEqual(campaign.main(),1);self.assertEqual(run.call_count,1)
                command=run.call_args.args[0]
                self.assertEqual("--comparison" in command,comparison!="emission")
                if comparison!="emission":self.assertEqual(command[-2:],["--comparison",comparison])
            with gzip.open(str(output)+".runs.jsonl.gz","rt") as stream:raw=[json.loads(line) for line in stream]
            self.assertEqual((len(raw),raw[0]["returncode"],raw[0]["stderr"]),(1,7,"original synthetic failure"))
            manifest=json.loads(Path(str(output)+".manifest.json").read_text());self.assertEqual((manifest["status"],manifest["raw_records"]),("failed",1))
            self.assertEqual(manifest.get("comparison","emission"),comparison)
            self.assertEqual(manifest["schema"],campaign.SCHEMA if comparison=="emission" else "ogi-phylo-fitch-"+comparison+"-measurement-v1")
            self.assertTrue(Path(str(output)+".failure.json").exists());self.assertFalse(output.exists())


if __name__=="__main__":unittest.main()
