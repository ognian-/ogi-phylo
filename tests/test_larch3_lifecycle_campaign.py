"""Synthetic host-checker regressions, not independent native science proofs."""
import copy
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import benchmark_larch3_lifecycle as campaign


def transcripts():
    trials, jobs = [], []
    roots = campaign.ROOTS["real10k"]
    for run in range(2):
        for logical in range(12, 16):
            state = campaign.keyed_seed(campaign.SEEDS[run], logical)
            score, ua = 20 + logical, 2
            job = {"run": str(run), "id": str(logical), "root": str(roots[logical - 12]), "seed": str(campaign.SEEDS[run]),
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
    owned = (100, 150, 180, 130, 190, 230, 170)
    generations = (0, 1, 1, 1, 2, 2, 2)
    return [{"phase": name, "reserved_bytes": str(quota), "owned_bytes": str(live), "main_current": "100", "objects": str(objects), "loads": "1", "run_generation": str(generation)}
        for (name, quota, objects), live, generation in zip(campaign.LIFECYCLE, owned, generations)]


def inventory():
    roots, leaves = campaign.ROOTS["real10k"], [40, 50, 60, 70]
    binding = {"roots": roots, "root_leaf_counts": leaves}
    rows = []
    for page in range(2):
        for node, count in zip(roots, leaves):
            nodes = count * 2 - 1
            rows.append({"page": str(page), "node": str(node), "parent": "1", "edge": str(node - 1), "source_id": "-17", "preorder_begin": str(node * 100),
                "preorder_end": str(node * 100 + nodes), "subtree_nodes": str(nodes), "subtree_leaves": str(count), "fragment_nodes": str(nodes + 1)})
    return rows, binding


class SyntheticLifecycleCheckerTests(unittest.TestCase):
    def test_fixed_four_child_two_run_recipe(self):
        recipe = campaign.fixed_recipe()
        self.assertEqual(len(campaign.CONFIGURATIONS), 4)
        self.assertEqual({row["workers"] for row in campaign.CONFIGURATIONS}, {4})
        self.assertEqual((recipe["valid_trials"], recipe["search_queries"], recipe["publications"], recipe["occurrences_per_result"]), (16, 24, 8, 5))
        self.assertEqual((recipe["preparation_children"], recipe["warmups"], len(campaign.ARTIFACTS)), (0, 0, 6))

    def test_actual_initial_dp_not_zero_prior_and_fresh_restarted_seed(self):
        trials, jobs = transcripts()
        self.assertEqual(jobs[0]["prior_score"], "0")
        self.assertGreater(int(jobs[0]["original_score"]), int(jobs[0]["initial_score"]))
        self.assertNotEqual(jobs[0]["final_rng"], jobs[4]["initial_rng"])
        campaign.audit_transcripts(trials, jobs, campaign.ROOTS["real10k"])

    def test_wrong_restart_seed_or_continued_old_rng_rejected(self):
        trials, jobs = transcripts()
        for key, value in (("seed", "2718"), ("initial_rng", jobs[0]["final_rng"])):
            with self.subTest(key=key):
                bad = copy.deepcopy(jobs)
                bad[4][key] = value
                with self.assertRaises(ValueError):
                    campaign.audit_transcripts(trials, bad, campaign.ROOTS["real10k"])

    def test_corrupt_trial_initial_rng_score_ua_final_or_decisions_rejected(self):
        trials, jobs = transcripts()
        for kind, key in (("trial", "state_before"), ("trial", "incumbent"), ("trial", "incumbent_ua"), ("trial", "candidate_ua"), ("job", "final_ua"), ("job", "accepted")):
            with self.subTest(kind=kind, key=key):
                bad_trials, bad_jobs = copy.deepcopy(trials), copy.deepcopy(jobs)
                (bad_trials if kind == "trial" else bad_jobs)[0][key] = "99"
                with self.assertRaises(ValueError):
                    campaign.audit_transcripts(bad_trials, bad_jobs, campaign.ROOTS["real10k"])

    def test_missing_or_duplicate_trial_rejected(self):
        trials, jobs = transcripts()
        for bad in (trials[:-1], trials[:-1] + [trials[0]]):
            with self.assertRaises(ValueError):
                campaign.audit_transcripts(bad, jobs, campaign.ROOTS["real10k"])

    def test_lifecycle_releases_runs_but_keeps_named_result_charges(self):
        campaign.audit_lifecycle(lifecycle())

    def test_wrong_quota_generation_release_or_held_result_rejected(self):
        for index, key, value in ((3, "reserved_bytes", "0"), (4, "run_generation", "1"), (3, "owned_bytes", "180"), (6, "owned_bytes", "130")):
            with self.subTest(index=index, key=key):
                rows = lifecycle()
                rows[index][key] = value
                with self.assertRaises(ValueError):
                    campaign.audit_lifecycle(rows)

    def test_cold_and_reused_inventory_metadata_identical(self):
        rows, binding = inventory()
        campaign.audit_inventory(rows, binding)

    def test_wrong_runtime_root_geometry_or_reused_payload_rejected(self):
        for index, key in ((0, "node"), (0, "fragment_nodes"), (4, "source_id")):
            with self.subTest(index=index, key=key):
                rows, binding = inventory()
                rows[index][key] = "99"
                with self.assertRaises(ValueError):
                    campaign.audit_inventory(rows, binding)

    def test_nonfinite_negative_phase_and_git_bulk_path_rejected(self):
        for value in ("nan", "inf", "-1"):
            with self.assertRaises(ValueError):
                campaign.phase({"test_seconds": value}, "test")
        with self.assertRaises(ValueError):
            campaign.archived(Path(__file__).resolve().parents[1] / "results/wrong.tsv")
        self.assertEqual(campaign.archived(campaign.ARCHIVE / "campaign35.tsv").parent, campaign.ARCHIVE)


if __name__ == "__main__":
    unittest.main()
