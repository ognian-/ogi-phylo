"""Synthetic save/reload checker regressions, not native biology/wire oracles."""
import copy
import json
from pathlib import Path
import struct
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools"))
import benchmark_larch3_save_reload as campaign

BINDING = {"roots":campaign.ROOTS,"source_and_sample_nodes":772581,"source_and_sample_edges":772580,"leaves":588825}


def transcripts():
    trials, jobs = [], []
    for logical in range(12, 16):
        state = campaign.keyed_seed(campaign.SEED, logical)
        initial, ua = 20+logical, 2
        candidate = initial-1 if logical == 12 else initial if logical == 13 else initial+1
        decision = int(candidate < initial)
        attempts = 2 if logical == 15 else 1
        end = state
        for _ in range(2*attempts):
            end = campaign.rng_step(end)
        trials.append({"run": "0", "id": str(logical), "trial": "0", "state_before": str(state), "state_after": str(end),
            "attempts": str(attempts), "invalid": str(attempts-1), "incumbent": str(initial), "incumbent_ua": str(ua),
            "candidate": str(candidate), "candidate_ua": "3", "accepted": str(decision)})
        jobs.append({"run": "0", "id": str(logical), "root": str(campaign.ROOTS[logical-12]), "seed": str(campaign.SEED),
            "initial_rng": str(state), "final_rng": str(end), "original_score": "100", "prior_score": "0", "prior_ua": "0",
            "initial_score": str(initial), "initial_ua": str(ua), "final_score": str(candidate if decision else initial),
            "final_ua": "3" if decision else str(ua), "trials": "1", "queries": "2", "accepted": str(decision),
            "ties": str(int(candidate == initial)), "worse": str(int(candidate > initial)), "exhausted": "0",
            "publication_requested": "1", "publication_phase": "2", "committed": "1"})
    return trials, jobs



def lifecycle():
    rows = []
    for i,name in enumerate(campaign.PHASES):
        run = i < 3
        clear = i == 5
        main = 0 if clear else 199 if i == 4 else 99 if i == 3 else 100
        private = 0 if clear else 30
        run_owned = 50 if run else 0
        row = dict(phase=name,owned=main+private+run_owned,reserved=77*(campaign.GIB//8) if run else 4*campaign.GIB if clear else 6*campaign.GIB,
            main_current=main,main_allocations=20 if i >= 4 else 10,main_copies=70 if i >= 4 else 50,
            loads=2 if i >= 4 else 1,inspections=0,objects=0 if clear else 4 if i == 4 else 3,
            session_allocations=15 if run else 0,session_copies=70 if run else 0,
            trials=4 if run else 0,queries=8 if run else 0,publications=4 if run else 0,
            accepted=1 if run else 0,ties=1 if run else 0,worse=2 if run else 0,exhausted=0,
            private_current=private,private_allocations=0 if clear else 3,private_copies=0 if clear else 5,
            main_reserved=4*campaign.GIB,private_reserved=0 if clear else 2*campaign.GIB,
            run_owned=run_owned,run_reserved=29*(campaign.GIB//8) if run else 0,
            has_run=int(run),run_phase=4 if run else 255,run_generation=1 if run else 0,
            run_source_slot=1 if run else campaign.NO_SLOT,run_source_generation=int(run))
        for graph,slot,kind,load in (("source",0,0,1),("tree",1,1,0),("result",2,2,0),("reloaded",3,0,2)):
            present = not clear and (graph != "reloaded" or i == 4)
            identity = (slot,1,kind,772600 if graph in ("result","reloaded") else 772581,
                772610 if graph in ("result","reloaded") else 772580,13 if graph == "reloaded" else 100 if graph == "result" else 10,load) if present else (campaign.NO_SLOT,0,255,0,0,0,0)
            row.update({graph+"_"+key:value for key,value in zip(campaign.GRAPH_FIELDS,identity)})
        rows.append({key:str(value) for key,value in row.items()})
    return rows


def save_values():
    row = dict(nodes=772600,edges=772610,mutations=13,alleles=16,encoded_bytes=70000,bytes_written=70000,write_calls=2,
        buffer_bytes=65536,scratch_charge_bytes=65552,allocations=1,tracked_copy_bytes=0,total_ns=500)
    response = "saved result handle=2:1"+"".join(" "+key+"="+str(row[key]) for key in campaign.SAVE_FIELDS)
    values = {"save_response":response,"resident_pb_bytes":"70000","resident_save_dispatch_seconds":"0.000001"}
    values.update({"save_"+key:str(value) for key,value in row.items()})
    values.update({"reloaded_"+key:str(row[key]) for key in ("nodes","edges","mutations","alleles")})
    return values


class SyntheticSaveReloadCheckerTests(unittest.TestCase):
    def test_frozen_two_children_one_pb_four_artifacts_six_rows(self):
        recipe = campaign.fixed_recipe()
        self.assertEqual(len(campaign.CONFIGURATIONS),2)
        self.assertEqual({r["workers"] for r in campaign.CONFIGURATIONS},{4})
        self.assertEqual({r["dataset"] for r in campaign.CONFIGURATIONS},{"full20b"})
        self.assertEqual((recipe["valid_trials"],recipe["search_queries"],recipe["publications"],recipe["occurrences_per_result"]),(4,8,4,5))
        self.assertEqual((recipe["typed_saves"],recipe["resident_reloads"],recipe["final_load_count"]),(1,1,2))
        self.assertEqual((recipe["new_pb_exports"],recipe["new_state_exports"],recipe["lifecycle_rows"],len(campaign.ARTIFACTS)),(1,0,6,4))
        self.assertEqual((recipe["warmups"],recipe["preparation_children"]),(0,0))

    def test_exact_rng_dp_ua_decisions_and_invalid_proposal_draws(self):
        trials,jobs = transcripts()
        campaign.audit_transcripts(trials,jobs,campaign.ROOTS)
        self.assertEqual(jobs[0]["prior_score"],"0")
        self.assertEqual(trials[-1]["invalid"],"1")
        for kind,index,key in (("trial",0,"state_before"),("trial",0,"state_after"),("trial",0,"incumbent"),("trial",0,"candidate_ua"),
                ("trial",3,"invalid"),("job",0,"seed"),("job",0,"prior_score"),("job",0,"final_ua"),("job",1,"final_ua")):
            with self.subTest(kind=kind,index=index,key=key):
                a,b = copy.deepcopy(trials),copy.deepcopy(jobs)
                (a if kind == "trial" else b)[index][key] = "99"
                with self.assertRaises(ValueError):
                    campaign.audit_transcripts(a,b,campaign.ROOTS)

    def test_six_actual_lifecycle_rows_and_projected_not_archival_pool_counts(self):
        rows = lifecycle()
        actual = campaign.audit_lifecycle(rows,BINDING)
        self.assertEqual((actual["final_mutations"],actual["reloaded_mutations"]),(100,13))
        self.assertEqual((actual["owned_allocations"],actual["owned_tracked_copy_bytes"]),(28,95))
        self.assertEqual(actual["workspace_reserved_bytes"],6*campaign.GIB)

    def test_save_or_replay_actual_mutation_rejected(self):
        for index,key in ((1,"main_current"),(1,"main_allocations"),(1,"main_copies"),(1,"session_copies"),(1,"private_allocations"),
                (2,"private_copies"),(2,"queries"),(2,"result_generation"),(2,"loads")):
            with self.subTest(index=index,key=key):
                rows = lifecycle(); rows[index][key] = str(int(rows[index][key])+1)
                with self.assertRaises(ValueError):
                    campaign.audit_lifecycle(rows,BINDING)

    def test_lifecycle_requires_retirement_reload_and_stable_existing_graphs(self):
        for index,key,value in ((3,"run_owned","1"),(3,"owned","180"),(3,"private_current","31"),(3,"main_allocations","11"),
                (4,"loads","1"),(4,"objects","3"),(4,"source_generation","2"),(4,"tree_nodes","1"),(4,"result_kind","0"),
                (4,"reloaded_slot","2"),(4,"reloaded_load","1"),(4,"reloaded_nodes","123"),(4,"main_allocations","10"),
                (5,"owned","1"),(5,"main_copies","71")):
            with self.subTest(index=index,key=key):
                rows = lifecycle(); rows[index][key] = value
                with self.assertRaises(ValueError):
                    campaign.audit_lifecycle(rows,BINDING)
        with self.assertRaises(ValueError):
            campaign.audit_lifecycle(lifecycle()[:-1],BINDING)
        with self.assertRaises(ValueError):
            campaign.audit_lifecycle(lifecycle()[::-1],BINDING)

    def test_single_committed_writer_response_corroborates_file_and_projection(self):
        values = save_values()
        actual = campaign.audit_save_response(values,70000)
        self.assertEqual((actual["buffer_bytes"],actual["scratch_charge_bytes"],actual["allocations"],actual["tracked_copy_bytes"]),(65536,65552,1,0))
        for key in ("save_nodes","save_mutations","save_encoded_bytes","save_write_calls","resident_pb_bytes","reloaded_alleles"):
            changed = dict(values);changed[key] = str(int(changed[key])+1)
            with self.assertRaises(ValueError):
                campaign.audit_save_response(changed,70000)
        with self.assertRaises(ValueError):
            campaign.audit_save_response(values,69999)
        with self.assertRaises(ValueError):
            campaign.audit_save_response(values,70000,(1,1))

    def test_writer_response_rejects_partial_staging_work_or_bad_fixed_contract(self):
        for field,value in (("encoded_bytes",69999),("bytes_written",69999),("write_calls",1),("buffer_bytes",0),
                ("scratch_charge_bytes",65536),("allocations",2),("tracked_copy_bytes",1),("total_ns",2000)):
            with self.subTest(field=field):
                values = save_values()
                values["save_response"] = values["save_response"].replace(field+"="+values["save_"+field],field+"="+str(value))
                values["save_"+field] = str(value)
                with self.assertRaises(ValueError):
                    campaign.audit_save_response(values,70000)
        for bad in ("","saved result handle=2:1","prefix "+save_values()["save_response"],save_values()["save_response"]+"\n",
                save_values()["save_response"].replace("nodes=772600","nodes=-1")):
            values = save_values();values["save_response"] = bad
            with self.assertRaises(ValueError):
                campaign.audit_save_response(values,70000)

    def test_scalar_totals_match_actual_jobs_and_owner_budget_records(self):
        rows = lifecycle(); _,jobs = transcripts()
        observed = campaign.audit_lifecycle(rows,BINDING)
        values = {key:str(value) for key,value in observed.items()}|{"accepted":"1","ties":"1","worse":"2"}
        campaign.corroborate_metrics(values,jobs,rows,observed)
        for key in ("accepted","ties","worse","workspace_owned_live_bytes","workspace_reserved_bytes","owned_allocations","owned_tracked_copy_bytes"):
            changed = dict(values);changed[key] = str(int(changed[key])+1)
            with self.assertRaises(ValueError):
                campaign.corroborate_metrics(changed,jobs,rows,observed)

    def test_nonfinite_overlap_unsigned_and_git_bulk_guard(self):
        for value in ("nan","inf","-1"):
            with self.assertRaises(ValueError):
                campaign.phase({"test_seconds":value},"test")
        values = {"resident_command_attribution_seconds":"4","direct_controls_seconds":"3","proof_tsv_seconds":"2","cleanup_seconds":"1","paired_total_seconds":"11"}
        campaign.audit_disjoint_attribution(values)
        values["paired_total_seconds"] = "9"
        with self.assertRaises(ValueError):
            campaign.audit_disjoint_attribution(values)
        with self.assertRaises(ValueError):
            campaign.archived(Path(__file__).resolve().parents[1]/"results/wrong.pb")
        for value in ("-1","18446744073709551616","１２"):
            with self.assertRaises(ValueError):
                campaign.numeric_rows([{"value":value}])

    def test_immediate_c37_input_only_no_history_or_export_walk(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory); archive = root/"archive";archive.mkdir()
            native = root/"actual.pb";native.write_bytes(b"synthetic identity only")
            state = archive/"read-only.state";header = bytearray(96)
            struct.pack_into("<Q",header,0,0x314554415453334C);struct.pack_into("<QQ",header,80,772581,772580);state.write_bytes(header)
            ni,si = campaign.identity(native),campaign.identity(state)
            summary = {"campaign":37,"recipe":{"sample_seed":1979,"sample_id":12},
                "immediate_c36_summary":{"path":"must-not-open-history.json"},"observations":[{"artifacts":"must-not-open-old-outputs"}],
                "input":{"path":"actual.pb","bytes":ni["bytes"],"sha256":ni["sha256"],"nodes":772581,"edges":772580,
                    "leaves":588825,"roots":campaign.ROOTS,"root_leaf_counts":[211,68,95,204],"unique_covered_leaves":374,
                    "read_only_state":{"path":"read-only.state","bytes":si["bytes"],"sha256":si["sha256"]}}}
            path = root/"summary.json";path.write_text(json.dumps(summary))
            with patch.object(campaign,"ARCHIVE",archive):
                binding = campaign.immediate_binding(path,root)
                self.assertEqual(binding["source"],ni);self.assertEqual(binding["canonical_state"],si)
                native.write_bytes(b"changed")
                with self.assertRaises(ValueError):
                    campaign.immediate_binding(path,root)


if __name__ == "__main__":
    unittest.main()

