"""Small adversarial controls for the online experiment driver."""

import unittest
from itertools import product
from pathlib import Path

from resume_policy_audit import allocation, frontier
from resume_policy_grade import contrast, first_steps, group
from resume_policy_plan import PLAN
from resume_policy_roster import keep
from resume_policy_run import command


class PolicyTest(unittest.TestCase):
    def test_partition(self):
        result = {
            "profile_work": 0,
            "settings": {
                "intake_reserve": 10_666_666,
                "chart_reserve": 5_333_333,
                "membership_reserve": 2_666_666,
                "publication_reserve": 1_333_333,
                "trace_reserve": 666_666,
                "producer_limit": 33_333_336,
            },
        }
        last = {
            "chart_work": 0,
            "producer_work": 33_333_336,
            "membership_work": 0,
            "publication_work": 0,
            "trace_work": 0,
        }
        allocation(result, last, 64_000_000)
        with self.assertRaises((ValueError, RuntimeError, AssertionError)):
            allocation(result, {**last, "producer_work": 33_333_337}, 64_000_000)

    def test_owner(self):
        earlier = 0, "prior", "hash"
        later = 1, "new", "hash"
        self.assertIs(keep(None, earlier), earlier)
        self.assertIs(keep(earlier, None), earlier)
        self.assertIs(keep(earlier, (0, "other", "hash")), earlier)
        self.assertIs(keep(earlier, later), later)

    def test_step(self):
        job = {
            "work": 10,
            "step_work": 5,
            "step_saved": True,
            "step_resumed": True,
            "publication_work": 3,
            "step_publication": 2,
        }
        self.assertEqual(frontier(job)["resumed_work"], 5)
        self.assertEqual(frontier({**job, "step_resumed": False})["resumed_work"], 0)
        for k in ("step_work", "step_publication"):
            with self.assertRaises((ValueError, RuntimeError, AssertionError)):
                frontier({**job, k: 11})

    def test_matched(self):
        rows = [
            {"method": m, "slice": k, "case": "c", "arrival": 12, "previous_lower": "7"}
            for m, k in product(PLAN["schedules"], PLAN["slices"])
        ]
        self.assertEqual(len(group(rows)["c"]), 8)
        for damaged in (
            rows[:-1],
            rows + [rows[0]],
            rows[:-1] + [{**rows[-1], "arrival": 5}],
        ):
            with self.assertRaises((ValueError, RuntimeError, AssertionError)):
                group(damaged)

    def test_contrasts(self):
        result = contrast([4, 0, -1])
        self.assertEqual(result["mean"], 1)
        self.assertEqual(result["wins"], 1)
        self.assertEqual(result["ties"], 1)
        self.assertEqual(contrast([7])["lo"], 7.0)

    def test_first_offer(self):
        records = [
            {
                "case": "c",
                "method": m,
                "slice": 1,
                "kind": "paths",
                "input": 12,
                "verified": True,
                "offered": o,
                "work": 20,
                "job": 1,
                "step_saved": 1,
                "step_gain": 1,
                "step_resumed": True,
            }
            for m, o in zip(("one", "five", "resume"), (11, 7, 9), strict=True)
        ]
        groups = {"c": {(r["method"], 1): {"score": r["offered"]} for r in records}}
        first = first_steps(groups, records)[0]
        self.assertEqual((first["five_extra"], first["resume_extra"]), (2, 2))
        self.assertFalse(first_steps(groups, records[1:]))

    def test_budget(self):
        info = {"scope": "fresh", "source": "src", "snapshot": "snap"}
        for m, k in product(PLAN["schedules"], PLAN["slices"]):
            line = command(Path("/install"), Path("/root"), info, m, k)
            self.assertEqual(line[line.index("--online-work") + 1], "64000000")
            self.assertEqual(int(line[line.index("--rounds") + 1]) * k, PLAN["jobs"])
            self.assertEqual("--path-step" in line, m == "resume")
            self.assertEqual(
                line[line.index("--paths-after") + 1], "5" if m == "ordinary" else "0"
            )


if __name__ == "__main__":
    unittest.main()
