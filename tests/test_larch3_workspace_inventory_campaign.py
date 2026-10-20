"""Synthetic checker regressions only; not native science/biology oracles."""
import copy
import json
from pathlib import Path
import struct
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1]/"tools"))
import benchmark_larch3_workspace_inventory as campaign

BINDING = {"roots": campaign.ROOTS, "source_and_sample_nodes": 772581, "source_and_sample_edges": 772580, "leaves": 588825}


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


def inventory():
    objects, states = [], []
    main_owned = (0, 100, 180, 200, 210, 110, 120, 100, 0)
    run_owned = (0, 0, 0, 60, 70, 70, 80, 0, 0)
    main_allocations = (0, 1, 2, 3, 4, 4, 5, 6, 6)
    main_copies = (0, 10, 20, 20, 20, 20, 30, 30, 30)
    for i, (name, count, phase, private_quota, run_quota) in enumerate(campaign.CHECKPOINTS):
        private_owned = 30 if private_quota else 0
        science = phase in (2, 4)
        actual = dict(owned=main_owned[i]+run_owned[i]+private_owned, reserved=4*campaign.GIB+private_quota+run_quota,
            main_current=main_owned[i], main_allocations=main_allocations[i], main_copies=main_copies[i],
            loads=int(name != "empty"), inspections=0, objects=count,
            session_allocations=10 if phase == 0 else 20 if phase == 2 else 25 if phase == 4 else 0,
            session_copies=20 if phase in (0, 2) else 30 if phase == 4 else 0,
            trials=4 if science else 0, queries=8 if science else 0, publications=4 if science else 0,
            accepted=1 if science else 0, ties=1 if science else 0, worse=2 if science else 0, exhausted=0,
            private_current=private_owned, private_allocations=3 if private_quota else 0, private_copies=5 if private_quota else 0)
        state = dict(phase=name, graph_count=count, has_run=int(phase is not None), main_owned_bytes=main_owned[i],
            main_reserved_bytes=4*campaign.GIB, private_owned_bytes=private_owned, private_reserved_bytes=private_quota,
            run_owned_bytes=run_owned[i], run_reserved_bytes=run_quota, owned_bytes=actual["owned"],
            reserved_bytes=actual["reserved"], aggregate_limit_bytes=12*campaign.GIB, load_count=int(name != "empty"), inspection_count=0)
        state.update({"before_"+key: value for key, value in actual.items()})
        state.update({"after_"+key: value for key, value in actual.items()})
        states.append({key: str(value) for key, value in state.items()})
        names = [] if count == 0 else ["source"] if name == "loaded" else ["tree"] if name == "parent-dropped" else ["source", "tree"]
        for graph_name in names:
            result = graph_name == "source" and name in ("finalized", "retired")
            row = dict(phase=name, type="graph", name=graph_name, slot=0 if graph_name == "source" else 1,
                generation=2 if result else 1, kind=2 if result else 0 if graph_name == "source" else 1,
                nodes=772600 if result else 772581, edges=772610 if result else 772580,
                mutations=60 if result else 50 if graph_name == "source" else 51, load_number=int(graph_name == "source" and not result),
                private_budget=int(result), private_owned_bytes=30 if result else 0, private_reserved_bytes=2*campaign.GIB if result else 0,
                run_phase=255, source_slot=campaign.NO_SLOT, source_generation=0)
            objects.append({key: str(value) for key, value in row.items()})
        if phase is not None:
            row = dict(phase=name, type="run", name="search", slot=campaign.NO_SLOT, generation=1, kind=3,
                nodes=0, edges=0, mutations=0, load_number=0, private_budget=0, private_owned_bytes=0,
                private_reserved_bytes=0, run_phase=phase, source_slot=1, source_generation=1)
            objects.append({key: str(value) for key, value in row.items()})
    return objects, states


class SyntheticWorkspaceInventoryCheckerTests(unittest.TestCase):
    def test_finite_two_child_no_pb_state_recipe(self):
        recipe = campaign.fixed_recipe()
        self.assertEqual(len(campaign.CONFIGURATIONS), 2)
        self.assertEqual({r["dataset"] for r in campaign.CONFIGURATIONS}, {"full20b"})
        self.assertEqual({r["workers"] for r in campaign.CONFIGURATIONS}, {4})
        self.assertEqual((recipe["valid_trials"], recipe["search_queries"], recipe["publications"], recipe["occurrences_per_result"]), (4, 8, 4, 5))
        self.assertEqual((recipe["new_pb_exports"], recipe["new_state_exports"], recipe["warmups"], recipe["preparation_children"]), (0, 0, 0, 0))
        self.assertEqual((recipe["snapshot_checkpoints"], recipe["graph_rows"], recipe["run_rows"], len(campaign.ARTIFACTS)), (9, 12, 4, 4))

    def test_actual_initial_dp_prior_zero_and_rng_all_proposals(self):
        trials, jobs = transcripts()
        self.assertGreater(int(jobs[0]["original_score"]), int(jobs[0]["initial_score"]))
        self.assertEqual(jobs[0]["prior_score"], "0")
        self.assertEqual(trials[-1]["invalid"], "1")
        campaign.audit_transcripts(trials, jobs, campaign.ROOTS)

    def test_corrupt_trial_rng_score_ua_seed_decision_or_counts(self):
        trials, jobs = transcripts()
        for kind, index, key in (("trial", 0, "state_before"), ("trial", 0, "state_after"), ("trial", 0, "incumbent"),
                ("trial", 0, "candidate_ua"), ("trial", 0, "accepted"), ("trial", 3, "invalid"), ("job", 0, "initial_rng"),
                ("job", 0, "prior_score"), ("job", 0, "final_ua"), ("job", 1, "final_ua"), ("job", 2, "queries"), ("job", 0, "seed")):
            with self.subTest(kind=kind, index=index, key=key):
                a, b = copy.deepcopy(trials), copy.deepcopy(jobs)
                (a if kind == "trial" else b)[index][key] = "99"
                with self.assertRaises(ValueError):
                    campaign.audit_transcripts(a, b, campaign.ROOTS)
        with self.assertRaises(ValueError):
            campaign.audit_transcripts(trials+[trials[-1]], jobs, campaign.ROOTS)

    def test_nine_copied_snapshots_parent_drop_kind_generation_reuse(self):
        objects, states = inventory()
        observed = campaign.audit_inventory(objects, states, BINDING)
        self.assertEqual((observed["old_source_slot"], observed["new_result_slot"]), (0, 0))
        self.assertEqual((observed["old_source_generation"], observed["new_result_generation"]), (1, 2))
        self.assertEqual(observed["workspace_reserved_bytes"], 6*campaign.GIB)

    def test_mutating_read_only_counter_or_owned_summary_rejected(self):
        for index, key in ((0, "after_main_allocations"), (3, "after_main_copies"), (4, "after_session_copies"),
                (4, "after_trials"), (5, "after_queries"), (6, "after_inspections"), (7, "after_owned"),
                (8, "owned_bytes"), (4, "owned_bytes"), (5, "run_owned_bytes"), (6, "private_reserved_bytes"),
                (6, "after_private_current"), (7, "after_private_allocations"), (7, "after_private_copies")):
            with self.subTest(index=index, key=key):
                objects, states = inventory()
                states[index][key] = str(int(states[index][key])+1)
                with self.assertRaises(ValueError):
                    campaign.audit_inventory(objects, states, BINDING)

    def test_private_result_budget_counters_survive_run_retirement(self):
        for key in ("private_current", "private_allocations", "private_copies"):
            objects, states = inventory()
            states[7]["before_"+key] = states[7]["after_"+key] = str(int(states[7]["before_"+key])+1)
            with self.assertRaises(ValueError):
                campaign.audit_inventory(objects, states, BINDING)

    def test_corrupt_copied_names_slots_generations_kinds_sources_or_attribution(self):
        objects, states = inventory()
        for index, key, value in ((0, "name", "wrong"), (0, "load_number", "0"), (2, "kind", "0"),
                (4, "private_owned_bytes", "10"), (5, "source_slot", "0"), (8, "run_phase", "1"),
                (11, "generation", "1"), (11, "slot", "3"), (12, "generation", "2"), (14, "kind", "0")):
            with self.subTest(index=index, key=key):
                changed = copy.deepcopy(objects)
                changed[index][key] = value
                with self.assertRaises(ValueError):
                    campaign.audit_inventory(changed, states, BINDING)
        with self.assertRaises(ValueError):
            campaign.audit_inventory(objects[:-1], states, BINDING)
        with self.assertRaises(ValueError):
            campaign.audit_inventory(objects, states[::-1], BINDING)

    def test_corroborate_scalar_actual_jobs_and_retired_inventory(self):
        objects, states = inventory(); _, jobs = transcripts()
        observed = campaign.audit_inventory(objects, states, BINDING)
        metrics = {key: str(value) for key, value in observed.items()} | {"accepted": "1", "ties": "1", "worse": "2"}
        campaign.corroborate_metrics(metrics, jobs, states, observed)
        for key in ("accepted", "ties", "worse", "new_result_generation", "workspace_owned_live_bytes", "workspace_reserved_bytes",
                "owned_allocations", "owned_tracked_copy_bytes"):
            changed = dict(metrics); changed[key] = str(int(changed[key])+1)
            with self.assertRaises(ValueError):
                campaign.corroborate_metrics(changed, jobs, states, observed)
        states[5]["before_ties"] = "2"
        with self.assertRaises(ValueError):
            campaign.corroborate_metrics(metrics, jobs, states, observed)

    def test_backing_normalization_drops_only_private_resource_amounts(self):
        objects, _ = inventory()
        changed = copy.deepcopy(objects)
        changed[-2]["private_owned_bytes"] = "500"
        self.assertEqual(campaign.normalized_objects(objects), campaign.normalized_objects(changed))
        changed[-2]["generation"] = "3"
        self.assertNotEqual(campaign.normalized_objects(objects), campaign.normalized_objects(changed))

    def test_nonfinite_negative_overlapping_attribution_and_git_bulk_rejected(self):
        for value in ("nan", "inf", "-1"):
            with self.assertRaises(ValueError):
                campaign.phase({"test_seconds": value}, "test")
        values = {"resident_command_attribution_seconds": "4", "direct_controls_seconds": "3",
            "proof_export_seconds": "2", "cleanup_seconds": "1", "paired_total_seconds": "11"}
        campaign.audit_disjoint_attribution(values)
        values["paired_total_seconds"] = "9"
        with self.assertRaises(ValueError):
            campaign.audit_disjoint_attribution(values)
        with self.assertRaises(ValueError):
            campaign.archived(Path(__file__).resolve().parents[1]/"results/wrong.tsv")
        for value in ("-1", "18446744073709551616", "１２"):
            with self.assertRaises(ValueError):
                campaign.numeric_rows([{"value": value}])

    def test_immediate_c36_only_binding_no_history_or_old_exports(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory); archive = root/"archive"; archive.mkdir()
            native = root/"actual.pb"; native.write_bytes(b"synthetic identity only")
            state = archive/"read-only.state"
            header = bytearray(96); struct.pack_into("<Q", header, 0, 0x314554415453334C)
            struct.pack_into("<QQ", header, 80, 772581, 772580); state.write_bytes(header)
            native_identity, state_identity = campaign.identity(native), campaign.identity(state)
            summary = {"campaign": 36, "recipe": {"sample_seed": 1979, "sample_id": 12},
                "immediate_c35_summary": {"path": "must-not-open-old-history.json"}, "observations": [{"artifacts": "must-not-open-old-C.pb"}],
                "input": {"path": "actual.pb", "bytes": native_identity["bytes"], "sha256": native_identity["sha256"],
                    "nodes": 772581, "edges": 772580, "roots": campaign.ROOTS, "leaves": 588825,
                    "unique_covered_leaves": 374, "root_leaf_counts": [211, 68, 95, 204],
                    "read_only_state": {"path": "read-only.state", "bytes": state_identity["bytes"], "sha256": state_identity["sha256"]}}}
            path = root/"summary.json"; path.write_text(json.dumps(summary))
            with patch.object(campaign, "ARCHIVE", archive):
                binding = campaign.immediate_binding(path, root)
                self.assertEqual(binding["source"], native_identity)
                self.assertEqual(binding["canonical_state"], state_identity)
                native.write_bytes(b"changed")
                with self.assertRaises(ValueError):
                    campaign.immediate_binding(path, root)


if __name__ == "__main__":
    unittest.main()

