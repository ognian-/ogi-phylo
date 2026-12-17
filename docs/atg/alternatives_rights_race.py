"""Pay the last two jobs of a branch race using only the two-job decision."""

import argparse
from pathlib import Path

from alternatives_rights_dual import (
    choose,
    command,
    invoke,
    read_rows,
    require,
    seal,
    table,
    validate_owner,
    verify_pins,
    workers,
)
from alternatives_rights_pay import STAGES


def setup(archive):
    root = archive / "rights"
    base = {
        r["case"]: {**r, "folder": str(Path(r["snapshot"]).parent.parent)}
        for r in read_rows(archive / "panel/roster.tsv")
    }
    broad = {r["case"]: r for r in read_rows(root / "roster.tsv")}
    stages = {
        n: {(r["case"], r["branch"]): r for r in read_rows(root / v[2])}
        for n, v in STAGES.items()
    }
    mapping = read_rows(root / "mapping.tsv")
    candidates = {c: {r["method"]: r for r in mapping if r["case"] == c} for c in broad}
    return base, broad, stages, candidates


def decide(pair, two, case):
    # Buy best first. Keep it on a tie after the second two-job purchase.
    if not choose(pair):
        require(
            pair["incumbent"]["branch"] == pair["all4"]["branch"],
            "different tied donors",
        )
        return ""
    return min(
        ("all4", "incumbent"), key=lambda m: int(two[case, pair[m]["branch"]]["score"])
    )


def run(archive, cpus, check):
    root = archive / "rights"
    base = root / "dual"
    pre = archive / "release/install"
    exe = pre / "bin/larch3"
    files = [
        root / "purchases.json",
        root / "grade/audit.json",
        root / "quotes/dispatch.json",
        root / "ready.json",
        base / "dispatch.json",
    ]
    for path in files:
        verify_pins(path)
    owners, broad, stages, candidates = setup(archive)
    plan = [
        {"case": c, "winner": decide(pair, stages[2], c)}
        for c, pair in candidates.items()
        if choose(pair)
    ]
    require(len(plan) == 14, "trigger")
    policy = base / "decision.tsv"
    table(policy, plan, check=check or policy.exists())
    seal(
        base / "race.json",
        [
            *files,
            policy,
            Path(__file__).resolve(),
            exe,
            pre / "share/larch3/larch3_joint_replay.py",
        ],
        check,
    )

    def pay(job, cpu):
        c = job["case"]
        branch = candidates[c][job["winner"]]["branch"]
        before = stages[4][c, branch]
        validate_owner(before)
        folder = base / "runs" / c / "race" / "tail2"
        cmd = command(exe, broad[c], before["snapshot"], folder, 1)
        stats, steps = invoke(pre, folder, cmd, owners[c], cpu, check)
        require(
            len(steps) == 2
            and steps[0]["total"] == int(before["score"])
            and steps[1]["jobs"] == 2,
            "interrupted",
        )
        return {
            **job,
            "branch": branch,
            "score": steps[-1]["total"],
            "same_as_job6": int(
                steps[-1]["total"] == int(stages[8][c, branch]["job6"])
            ),
            **stats,
        }

    path = base / "race.tsv"
    table(path, workers(plan, cpus, pay), check=check or path.exists())
    seal(base / "race-ready.json", [base / "race.json", path], check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--cpus", default="13,14")
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), [int(x) for x in args.cpus.split(",")], args.check)
