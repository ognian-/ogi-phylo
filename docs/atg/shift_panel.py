"""Generate and independently replay four ordinary jobs per registered hold founder."""

import argparse
import hashlib
import json
import sys
from pathlib import Path

import response_work
from construct_panel_donors import call, lanes, seal
from construct_panel_snapshots import tree
from frontier_actions import command, digest, ledger, read, require, table
from geo_actions import affinity
from geo_actions_grade import replay
from next_fresh import CASES
from shift_panel_fresh import SEED


def validate(plan):
    require(
        plan["seed"] == SEED and set(plan["jobs"]) == {c + "/hold" for c in CASES},
        "roster",
    )
    for path, code in plan["pins"].items():
        require(digest(Path(path)) == code, ("pin", path))
    for key, job in plan["jobs"].items():
        require(
            job["case"] + "/hold" == key
            and not job["actions"]
            and job["candidate_id"] == "hold"
            and len(job["prefix"]) == 4,
            "hold only",
        )


def acquire(base, plan, case, cpu, check):
    job = plan["jobs"][case + "/hold"]
    arm = base / "runs" / case / "hold"
    run = arm / "run"
    solve = call(
        arm,
        [
            *command(arm, plan, job),
            "--proof-total-work",
            response_work.PRODUCTION,
            "--verify-total-work",
            response_work.VERIFICATION,
        ],
        cpu,
        "solve",
        (0, 3),
        check,
    )
    external = call(
        arm,
        [sys.executable, "-B", plan["helper"], run, "--larch3", plan["exe"]],
        cpu,
        "check",
        (0,),
        check,
    )
    events = ledger(run)
    result, receipt = read(run / "RESULT.json"), read(arm / "check.stdout")
    commits = [e for e in events if e["event"] == "commit"]
    proofs = replay(run, events, commits, result, receipt)
    snap = run / "search-000001"
    require(
        [c["reason"] for c in commits] == ["bootstrap"] + ["donor"] * 4 + ["search"] * 2
        and not result["pending"]
        and not result["deferred_donors"]
        and commits[-1]["snapshot"] == snap.name
        and [c["jobs"] for c in commits[-3:]] == [0, 2, 4],
        "shared trajectory",
    )
    for i, src in enumerate([*job["prefix"], job["next"]]):
        path = run / (f"donor-{i - 1:06}.pb" if i else "source.pb")
        require(digest(path) == plan["pins"][src], "wrong admitted tree")
    root = run / "source.pb"
    witness = snap / "witness.pb"
    shape, basis, score, ua, kind = tree(witness)
    require(
        basis == tree(root)[1]
        and score == commits[-1]["total"] == receipt["best_checked"]["TOTAL"]
        and ua == commits[-1]["ua"]
        and digest(witness) == commits[-1]["witness_sha256"]
        and (snap / "COMMIT.txt").read_text().splitlines()[-1]
        == commits[-1]["commit_sha256"]
        and result["profile_work"] == response_work.intake(run, events, commits),
        "unchecked input",
    )
    producers = [
        row["kind"]
        for c in commits[-2:]
        for row in ledger(run / c["snapshot"])
        if row["event"] == "enrichment-job"
    ]
    require(len(producers) == 4, "unmatched job count")
    return {
        "case": case,
        "candidate_id": "hold",
        "job4": score,
        "snapshot": str(snap),
        "source": str(root),
        "shape": hashlib.sha256(
            json.dumps(shape, separators=(",", ":")).encode()
        ).hexdigest(),
        "kind": kind,
        "representative": "hold",
        "sha256": digest(witness),
        "commit_sha256": commits[-1]["commit_sha256"],
        "ua": ua,
        "score": score,
        "ledger": str(run / "LEDGER.jsonl"),
        "receipt": digest(arm / "check.stdout"),
        "floor": receipt["lower_bound"],
        "upper": receipt["upper_bound"],
        "producers": ",".join(producers),
        "job0": commits[-3]["total"],
        "job2": commits[-2]["total"],
        **response_work.account(events, commits, result, proofs, response_work.CAP),
        "solve_cpu": solve["cpu_s"],
        "check_cpu": external["cpu_s"],
    }


def main(q, cpus, check):
    base = q / "panel"
    file = base / "fresh/actions/held/PLAN.json"
    plan = read(file)
    validate(plan)
    plans = [q / folder / "plan.json" for folder in ("policy", "temporal", "spectral")]
    seal(
        base / "start.json",
        [file, *plans, Path(__file__), Path(response_work.__file__)],
        check,
    )
    rows = lanes(CASES, cpus, lambda case, cpu: acquire(base, plan, case, cpu, check))
    path = base / "snapshots.tsv"
    table(path, rows, check=check or path.exists())
    print(path, len(rows), digest(path))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--cpus", required=True)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    main(args.archive.resolve(), affinity(args.cpus), args.check)
