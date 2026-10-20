"""Synthetic checker regressions, not an independent native science oracle."""
import copy
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from benchmark_larch3_science import audit_transcripts


def transcripts():
    trials, jobs, previous = [], [], {}
    for wave in range(2):
        for logical in range(12, 16):
            prior = previous.get(logical)
            state = int(prior["final_rng"]) if prior else 1000 + logical
            score = int(prior["final_score"]) if prior else 20 + logical
            ua = int(prior["final_ua"]) if prior else 2
            job = {"wave": str(wave), "id": str(logical), "root": str(logical + 5),
                "initial_rng": str(state), "original_score": "100", "prior_score": prior["final_score"] if prior else "0",
                "prior_ua": prior["final_ua"] if prior else "0", "initial_score": str(score), "initial_ua": str(ua),
                "trials": "4", "queries": "5", "accepted": "2", "ties": "1", "worse": "1", "exhausted": "0",
                "publication_requested": "1", "publication_phase": "2", "committed": "1"}
            for trial, delta in enumerate((-1, 0, 2, -2)):
                candidate = score + delta
                candidate_ua = ua + 1 if trial == 0 else ua - 1 if trial == 3 else 42
                next_state = state + 7 + trial
                trials.append({"wave": str(wave), "id": str(logical), "trial": str(trial),
                    "state_before": str(state), "state_after": str(next_state), "attempts": "1", "invalid": "0",
                    "incumbent": str(score), "incumbent_ua": str(ua), "candidate": str(candidate),
                    "candidate_ua": str(candidate_ua), "accepted": str(int(delta < 0))})
                state = next_state
                if delta < 0:
                    score, ua = candidate, candidate_ua
            job.update(final_rng=str(state), final_score=str(score), final_ua=str(ua))
            previous[logical] = job
            jobs.append(job)
    return trials, jobs


class SyntheticTranscriptCheckerTests(unittest.TestCase):
    def test_first_initial_query_is_not_prior_wave_sentinel(self):
        trials, jobs = transcripts()
        self.assertEqual(jobs[0]["prior_score"], "0")
        self.assertGreater(int(jobs[0]["original_score"]), int(jobs[0]["initial_score"]))
        self.assertGreater(int(jobs[0]["initial_score"]), 0)
        audit_transcripts(trials, jobs)

    def test_corrupt_first_incumbent_rejected(self):
        trials, jobs = transcripts()
        trials[0]["incumbent"] = "0"
        with self.assertRaises(ValueError):
            audit_transcripts(trials, jobs)

    def test_corrupt_initial_rng_rejected(self):
        trials, jobs = transcripts()
        jobs[0]["initial_rng"] = "1"
        with self.assertRaises(ValueError):
            audit_transcripts(trials, jobs)

    def test_corrupt_later_prior_rejected(self):
        trials, jobs = transcripts()
        jobs[4]["prior_score"] = "0"
        with self.assertRaises(ValueError):
            audit_transcripts(trials, jobs)

    def test_corrupt_ua_transitions_rejected(self):
        trials, jobs = transcripts()
        for kind, index, key in (("trials", 0, "incumbent_ua"), ("trials", 0, "candidate_ua"),
                ("jobs", 0, "final_ua"), ("jobs", 4, "initial_ua"), ("jobs", 4, "prior_ua")):
            with self.subTest(kind=kind, key=key):
                changed_trials, changed_jobs = copy.deepcopy(trials), copy.deepcopy(jobs)
                (changed_trials if kind == "trials" else changed_jobs)[index][key] = "99"
                with self.assertRaises(ValueError):
                    audit_transcripts(changed_trials, changed_jobs)

    def test_initial_minimum_and_strict_acceptance_checked(self):
        trials, jobs = transcripts()
        jobs[0]["original_score"] = "0"
        with self.assertRaises(ValueError):
            audit_transcripts(trials, jobs)
        trials, jobs = transcripts()
        trials[1]["accepted"] = "1"  # Equal primary score must not commit.
        with self.assertRaises(ValueError):
            audit_transcripts(trials, jobs)


if __name__ == "__main__":
    unittest.main()
