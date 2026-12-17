"""Initialize every new founder with just its first physical tree. No optimizer jobs."""

import argparse
import sys
from pathlib import Path

from construct_panel_donors import call, lanes, seal
from frontier_actions import digest, ledger, read, require, table
from futures_panel_plan import BOOT, SEED, cases, install
from geo_actions import affinity
from geo_actions_grade import replay
from realize_actions import SESSION
from response_work import intake


def run(q, cpus, check):
    root = q / "panel"
    fresh = root / "fresh"
    exe = install(q) / "bin/larch3"
    helper = install(q) / "share/larch3/larch3_joint_replay.py"
    sources = {case: fresh / "physical/inputs" / case / "0.pb" for case in cases(q)}
    require(
        read(root / "generator.json")["script"]
        == digest(Path(__file__).with_name("futures_panel_plan.py")),
        "generator changed",
    )
    seal(
        root / "initial.json",
        [
            Path(__file__),
            exe,
            helper,
            root / "generator.json",
            root / "registration.json",
            q / "race/plan.json",
            fresh / "actions/held/founders.json",
            fresh / "actions/held/PLAN.json",
            *sources.values(),
        ],
        check,
    )

    def initialize(case, cpu):
        folder = root / "initial" / case
        folder_run = folder / "run"
        src = sources[case]
        args = [
            exe,
            "joint",
            "--shared-grammar",
            "--source",
            src,
            "--out",
            folder_run,
            "--unguided",
            "--rounds",
            0,
            "--slice-jobs",
            2,
            "--seed",
            788039,
            "--proof-candidates",
            0,
            "--seconds",
            300,
            "--search-seconds",
            60,
            "--proof-work",
            3000000,
            "--proof-total-work",
            3000000,
            "--verify-work",
            59000000,
            "--verify-total-work",
            60000000,
            "--proof-preflight",
            "--online-work",
            BOOT,
            "--online-release",
        ]
        solve = call(folder, args, cpu, "solve", (0, 3), check)
        checked = call(
            folder,
            [sys.executable, "-B", helper, folder_run, "--larch3", exe],
            cpu,
            "check",
            (0,),
            check,
        )
        result = read(folder_run / "RESULT.json")
        receipt = read(folder / "check.stdout")
        events = ledger(folder_run)
        commits = [e for e in events if e["event"] == "commit"]
        attempts = replay(folder_run, events, commits, result, receipt)
        require(
            result["settings"]["verify_work"] == 59000000
            and result["settings"]["verify_total_work"] == 60000000
            and result["fresh_verify_work"] <= 60000000
            and all(a["verify_work"] <= 59000000 for a in attempts),
            "verification reserve",
        )
        require(
            len(commits) == 1
            and result["searches"] == 0
            and intake(folder_run, events, commits) == result["profile_work"],
            "not initial",
        )
        snap = folder_run / commits[0]["snapshot"]
        total = commits[0]["total"]
        require(
            receipt["best_checked"]["TOTAL"] == total
            and digest(folder_run / "source.pb") == digest(src),
            "wrong source",
        )
        work = sum(commits[0][k] for k in SESSION) + sum(
            result[k] for k in ("fresh_proof_work", "fresh_verify_work", "profile_work")
        )
        require(
            result["online_used"] == work <= BOOT == result["online_work"],
            "unbounded initial",
        )
        require(result["settings"]["online_release"], "no native work cap")
        return {
            "trigger": int(
                receipt["lower_bound"] is None
                and any(p["stop"] == "verification_unresolved" for p in attempts)
            ),
            "case": case,
            "candidate_id": "initial",
            "snapshot": str(snap),
            "ledger": str(folder_run / "LEDGER.jsonl"),
            "source": str(src),
            "admission": total,
            "donor": "",
            "floor": receipt["lower_bound"],
            "commit": digest(snap / "COMMIT.txt"),
            "source_sha": digest(src),
            "literal": digest(snap / "witness.pb"),
            "job4": total,
            "status": "initial",
            "alignment": receipt["observations_sha256"],
            "reference": receipt["reference_sha256"],
            "receipt": digest(folder / "check.stdout"),
            "work": work,
            "acquisition_work": 0,
            "seed": SEED,
            "solve_cpu": solve["cpu_s"],
            "check_cpu": checked["cpu_s"],
            "rss_kib": max(checked["rss_kib"], solve["rss_kib"]),
        }

    out = lanes(cases(q), cpus, initialize)
    path = root / "roster.tsv"
    table(path, out, check=check or path.exists())
    print(len(out), digest(path))


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("q", type=Path)
    p.add_argument("--cpus", default="12,13,14")
    p.add_argument("--check", action="store_true")
    a = p.parse_args()
    run(a.q.resolve(), affinity(a.cpus), a.check)
