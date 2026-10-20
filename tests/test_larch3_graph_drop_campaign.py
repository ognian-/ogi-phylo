"""Synthetic host-checker regressions; not independent native biology proofs."""
import copy
import json
from pathlib import Path
import struct
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import benchmark_larch3_graph_drop as campaign


def transcripts():
    trials, jobs = [], []
    for run in range(3):
        for logical in range(12, 16):
            state = campaign.keyed_seed(campaign.SEEDS[run], logical)
            score, ua = 20 + logical, 2
            job = {"run": str(run), "id": str(logical), "root": str(campaign.ROOTS[logical - 12]), "seed": str(campaign.SEEDS[run]),
                "initial_rng": str(state), "original_score": "100", "prior_score": "0", "prior_ua": "0", "initial_score": str(score), "initial_ua": str(ua),
                "trials": "2", "queries": "3", "accepted": "1", "ties": "1", "worse": "0", "exhausted": "0", "publication_requested": "1", "publication_phase": "2", "committed": "1"}
            for trial in range(2):
                candidate, candidate_ua = (score - 1, ua + 1) if trial == 0 else (score, 999)
                decision = int(candidate < score)
                trials.append({"run": str(run), "id": str(logical), "trial": str(trial), "state_before": str(state), "state_after": str(state + 7 + trial),
                    "attempts": "1", "invalid": "0", "incumbent": str(score), "incumbent_ua": str(ua), "candidate": str(candidate), "candidate_ua": str(candidate_ua), "accepted": str(decision)})
                state += 7 + trial
                if decision:
                    score, ua = candidate, candidate_ua
            job.update(final_rng=str(state), final_score=str(score), final_ua=str(ua))
            jobs.append(job)
    return trials, jobs


def lifecycle():
    owned = (100, 150, 180, 130, 190, 230, 170, 170, 170, 180, 145, 210, 260, 195, 195, 195)
    main = (100, 100, 100, 100, 100, 100, 100, 100, 100, 110, 105, 105, 105, 105, 105, 105)
    generation = (0, 1, 1, 1, 2, 2, 2, 0, 0, 0, 0, 3, 3, 3, 0, 0)
    allocations = (10, 20, 30, 40, 50, 60, 70, 80, 80, 90, 90, 100, 110, 120, 130, 130)
    rows = []
    for i, ((name, quota, objects), live, current, run_generation, count) in enumerate(zip(campaign.LIFECYCLE, owned, main, generation, allocations)):
        a_slot, a_gen = (campaign.NO_SLOT, 0) if i < 2 or i in (10, 11) else (2, 1 if i < 10 else 2)
        b_slot, b_gen = (campaign.NO_SLOT, 0) if i < 5 else (3, 1)
        rows.append({"phase": name, "reserved_bytes": str(quota), "owned_bytes": str(live), "main_current": str(current),
            "main_allocations": str(count), "main_copies": "17", "objects": str(objects), "loads": "1", "run_generation": str(run_generation),
            "a_slot": str(a_slot), "a_generation": str(a_gen), "b_slot": str(b_slot), "b_generation": str(b_gen)})
    return rows


def inventory():
    leaves = [211, 68, 95, 204]
    binding = {"roots": campaign.ROOTS, "root_leaf_counts": leaves}
    rows = []
    for page in range(2):
        for node, count in zip(campaign.ROOTS, leaves):
            nodes = count * 2 - 1
            rows.append({"page": str(page), "node": str(node), "parent": "1", "edge": str(node - 1), "source_id": "-17", "preorder_begin": str(node * 100),
                "preorder_end": str(node * 100 + nodes), "subtree_nodes": str(nodes), "subtree_leaves": str(count), "fragment_nodes": str(nodes + 1)})
    return rows, binding


class SyntheticGraphDropCheckerTests(unittest.TestCase):
    def test_fixed_two_child_three_result_recipe(self):
        recipe = campaign.fixed_recipe()
        self.assertEqual(len(campaign.CONFIGURATIONS), 2)
        self.assertEqual({row["dataset"] for row in campaign.CONFIGURATIONS}, {"full20b"})
        self.assertEqual({row["workers"] for row in campaign.CONFIGURATIONS}, {4})
        self.assertEqual((recipe["valid_trials"], recipe["search_queries"], recipe["publications"], recipe["occurrences_per_result"]), (24, 36, 12, 5))
        self.assertEqual((recipe["preparation_children"], recipe["warmups"], len(campaign.ARTIFACTS)), (0, 0, 5))
        self.assertEqual(recipe["search_seeds"], [2718, 31415, 161803])

    def test_fresh_keyed_streams_and_nonzero_initial_dp_prior_zero(self):
        trials, jobs = transcripts()
        self.assertEqual(jobs[0]["prior_score"], "0")
        self.assertGreater(int(jobs[0]["original_score"]), int(jobs[0]["initial_score"]))
        campaign.audit_transcripts(trials, jobs, campaign.ROOTS)

    def test_corrupt_score_ua_rng_restart_decisions_or_extra_rejected_work(self):
        trials, jobs = transcripts()
        for kind, index, key in (("trial", 0, "state_before"), ("trial", 0, "incumbent"), ("trial", 0, "candidate_ua"),
                ("job", 0, "final_ua"), ("job", 0, "accepted"), ("job", 8, "seed"), ("job", 8, "initial_rng")):
            with self.subTest(kind=kind, index=index, key=key):
                bad_trials, bad_jobs = copy.deepcopy(trials), copy.deepcopy(jobs)
                (bad_trials if kind == "trial" else bad_jobs)[index][key] = "99"
                with self.assertRaises(ValueError):
                    campaign.audit_transcripts(bad_trials, bad_jobs, campaign.ROOTS)
        with self.assertRaises(ValueError):
            campaign.audit_transcripts(trials + [trials[-1]], jobs, campaign.ROOTS)

    def test_actual_drop_charge_recovery_and_fresh_slot_generation(self):
        observed = campaign.audit_lifecycle(lifecycle())
        self.assertEqual(observed["drop_owned_released_bytes"], 35)
        self.assertEqual(observed["drop_main_released_bytes"], 5)
        self.assertEqual(observed["drop_private_released_bytes"], 30)
        self.assertEqual((observed["old_a_slot"], observed["new_c_slot"]), (2, 2))
        self.assertEqual((observed["old_a_generation"], observed["new_c_generation"]), (1, 2))

    def test_scalar_summary_must_match_actual_job_and_final_owner_records(self):
        _, jobs = transcripts()
        rows = lifecycle()
        observed = campaign.audit_lifecycle(rows)
        metrics = {key: str(value) for key, value in observed.items()}
        metrics.update(accepted="12", ties="12", worse="0", workspace_owned_live_bytes="195", workspace_reserved_bytes=str(8*campaign.GIB))
        campaign.corroborate_metrics(metrics, jobs, rows, observed)
        for key in ("accepted", "ties", "worse", "workspace_owned_live_bytes", "workspace_reserved_bytes"):
            with self.subTest(key=key):
                changed = dict(metrics)
                changed[key] = str(int(changed[key]) + 1)
                if key == "accepted":
                    changed["ties"] = "11"  # Still balanced at24; actual records disagree.
                with self.assertRaises(ValueError):
                    campaign.corroborate_metrics(changed, jobs, rows, observed)

    def test_disjoint_attributions_cannot_exceed_paired_wall(self):
        values = {"resident_command_attribution_seconds": "4", "direct_controls_seconds": "3",
            "proof_export_seconds": "2", "cleanup_seconds": "1", "paired_total_seconds": "11"}
        campaign.audit_disjoint_attribution(values)
        values["paired_total_seconds"] = "9"
        with self.assertRaises(ValueError):
            campaign.audit_disjoint_attribution(values)

    def test_rejected_begin_or_old_drop_replay_mutation_rejected(self):
        for index, key in ((8, "main_allocations"), (8, "main_copies"), (8, "owned_bytes"), (8, "main_current"),
                (8, "a_generation"), (15, "owned_bytes"), (15, "main_allocations"), (15, "a_generation")):
            with self.subTest(index=index, key=key):
                rows = lifecycle()
                rows[index][key] = str(int(rows[index][key]) + 1)
                with self.assertRaises(ValueError):
                    campaign.audit_lifecycle(rows)

    def test_wrong_quota_drop_charge_generation_b_identity_or_no_release_rejected(self):
        for index, key, value in ((10, "reserved_bytes", str(8*campaign.GIB)), (10, "owned_bytes", "180"),
                (10, "main_allocations", "91"), (10, "a_slot", "2"), (12, "a_generation", "1"),
                (12, "a_slot", "5"), (11, "run_generation", "4"), (10, "b_generation", "2"), (13, "owned_bytes", "260")):
            with self.subTest(index=index, key=key):
                rows = lifecycle()
                rows[index][key] = value
                with self.assertRaises(ValueError):
                    campaign.audit_lifecycle(rows)

    def test_cold_and_reused_inventory_and_corrupt_metadata(self):
        rows, binding = inventory()
        campaign.audit_inventory(rows, binding)
        for index, key in ((0, "node"), (0, "fragment_nodes"), (4, "source_id")):
            changed = copy.deepcopy(rows)
            changed[index][key] = "99"
            with self.assertRaises(ValueError):
                campaign.audit_inventory(changed, binding)

    def test_nonfinite_negative_phase_and_git_bulk_path_rejected(self):
        for value in ("nan", "inf", "-1"):
            with self.assertRaises(ValueError):
                campaign.phase({"test_seconds": value}, "test")
        with self.assertRaises(ValueError):
            campaign.archived(Path(__file__).resolve().parents[1]/"results/wrong.tsv")

    def test_immediate_binding_selects_only_full20b_no_history_walk(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            archive = root/"archive"; archive.mkdir()
            native = root/"actual.pb"; native.write_bytes(b"synthetic source identity only")
            state = archive/"read-only.state"
            header = bytearray(96)
            struct.pack_into("<Q", header, 0, 0x314554415453334C)
            struct.pack_into("<QQ", header, 80, 772581, 772580)
            state.write_bytes(header)
            source_identity, state_identity = campaign.identity(native), campaign.identity(state)
            summary = {"campaign": 35, "recipe": {"sample_seed": 1979, "sample_id": 12},
                "immediate_c34_summary": {"path": "must-not-open-missing-history.json"}, "inputs": {
                    "real10k": {"path": "must-not-open-missing-real10k.pb"}, "full20b": {
                        "path": "actual.pb", "bytes": source_identity["bytes"], "sha256": source_identity["sha256"],
                        "roots": campaign.ROOTS, "leaves": 588825, "unique_covered_leaves": 374,
                        "read_only_state": {"path": "read-only.state", "bytes": state_identity["bytes"], "sha256": state_identity["sha256"]}}}}
            path = root/"summary.json"; path.write_text(json.dumps(summary))
            with patch.object(campaign, "ARCHIVE", archive):
                binding = campaign.immediate_binding(path, root)
                self.assertEqual(binding["source"], source_identity)
                self.assertEqual(binding["canonical_state"], state_identity)
                native.write_bytes(b"changed")
                with self.assertRaises(ValueError):
                    campaign.immediate_binding(path, root)


if __name__ == "__main__":
    unittest.main()
