"""Restart the twelve paired five-arm interventions from their actual admissions."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from construct_policy_run import commands
from frontier_actions import digest, invoke, ledger, read, require, table
from geo_actions import affinity
from geo_actions_grade import checked_tree
from phase_tie_repair import snapshot
from response_work import SESSION, intake
from survive_predict import read_rows


def purchase(q, row, arm, cpu, check):
    case, action = row["case"], row["action"]
    root = q / "five/survival" / case / action / arm
    run = root / "run"
    old = (
        q / "five/admissions" / case / action
        if arm == "crossing"
        else q / "panel/admissions" / case / action / "wide"
    )
    arrival = read(old / "check.stdout")
    start = arrival["grammar"]
    price = int(row["score" if arm == "crossing" else "wide_score"])
    src = old / "run" / start["snapshot"]
    require(
        start["total"] == price
        and (src / "COMMIT.txt").read_text().splitlines()[-1] == start["commit_sha256"],
        "wrong starting snapshot",
    )
    spec = {"source": str(old / "run/source.pb"), "snapshot": str(src), "seed": 7719313}
    if not check:
        root.mkdir(exist_ok=True, parents=True)
    calls = []
    for name, args, ok in commands(q, root, spec, arm):
        if name == "solve":
            i = args.index("--construct")
            del args[i : i + 2]
        path = root / (name + ".json")
        if not check and not path.exists():
            invoke(root, args, cpu, name, ok)
        call = read(path)
        expected = list(map(str, args[1:] if name == "check" else args))
        require(
            call["returncode"] in ok and call["argv"][-len(expected) :] == expected,
            "wrong call",
        )
        calls.append(call)
    receipt = read(root / "check.stdout")
    result = read(run / "RESULT.json")
    events = ledger(run)
    commits = [e for e in events if e["event"] == "commit"]
    _, basis, total = snapshot(src / "witness.pb")
    require(
        digest(run / "import/COMMIT.txt") == digest(src / "COMMIT.txt")
        and digest(run / "import/witness.pb") == start["witness_sha256"]
        and digest(run / "source.pb") == digest(Path(spec["source"]))
        and total == price == commits[0]["total"],
        "wrong restoration",
    )
    require(
        receipt["scope"] == "all_topologies"
        and all(
            arrival[k] == receipt[k]
            for k in ("observations_sha256", "reference_sha256")
        )
        and receipt["grammar_commits"] == len(commits) == 5
        and commits[-1]["jobs"] == 8
        and receipt["best_checked"]["TOTAL"] == commits[-1]["total"]
        and digest(run / "witness.pb") == receipt["best_checked"]["file_sha256"],
        "invalid continuation",
    )
    for e in commits:
        checked_tree(run / e["snapshot"] / "witness.pb", basis, e["total"], e["ua"])
    require(
        result["profile_work"]
        == intake(run, events, commits)
        + sum(p.stat().st_size for p in (run / "import").iterdir()),
        "restoration charge",
    )
    work = sum(
        result[k]
        for k in (
            "fresh_proof_work",
            "fresh_verify_work",
            "profile_work",
            "price_work",
            "recovery_work",
        )
    ) + sum(commits[-1][k] for k in SESSION)
    return {
        "case": case,
        "action": action,
        "arm": arm,
        "start": price,
        **{f"round{i}": e["total"] for i, e in enumerate(commits[1:], 1)},
        "jobs": commits[-1]["jobs"],
        "work": work,
        "lower": receipt["lower_bound"],
        "upper": receipt["upper_bound"],
        "commit": start["commit_sha256"],
        "input_replay": digest(old / "check.stdout"),
        "terminal": receipt["best_checked"]["file_sha256"],
        "replay": digest(root / "check.stdout"),
        "solve_cpu": calls[0]["cpu_s"],
        "check_cpu": calls[1]["cpu_s"],
        "rss_kib": max(c["rss_kib"] for c in calls),
    }


def execute(q, cpus, check):
    jobs = [
        (row, a)
        for row in read_rows(q / "five/compared.tsv")
        for a in ("wide", "crossing")
    ]

    def lane(i):
        return [purchase(q, *job, cpus[i], check) for job in jobs[i :: len(cpus)]]

    with ThreadPoolExecutor(max_workers=len(cpus)) as pool:
        rows = [r for group in pool.map(lane, range(len(cpus))) for r in group]
    rows.sort(key=lambda r: (r["case"], r["action"], r["arm"]))
    path = q / "five/survival/results.tsv"
    table(path, rows, check=check or path.exists())
    for k in ("start", "round1", "round2", "round3", "round4"):
        gains = [w[k] - c[k] for c, w in zip(rows[::2], rows[1::2])]
        print(
            k,
            sum(gains),
            sum(x > 0 for x in gains),
            gains.count(0),
            sum(x < 0 for x in gains),
        )
    print(len(rows), digest(path))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--cpus", required=True)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    execute(args.archive.resolve(), affinity(args.cpus), args.check)
