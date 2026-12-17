"""Cross adaptive and fixed native schedules from unoptimized sources."""

import argparse
import sys
from pathlib import Path

from construct_panel_donors import call, lanes, seal
from frontier_actions import digest, read, require, table
from geo_actions import affinity
from response_schedule import save
from survive_predict import read_rows

HISTORY = Path(__file__).with_name("active_intervals.tsv")
REPLAY = Path(__file__).resolve().parents[2] / "tools/larch3_joint_replay.py"
ARMS = {
    "early5": ["0", 5000000],
    "adaptive": ["adaptive", 5000000],
    "late5": ["5", 5000000],
    "early1": ["0", 1000000],
}
SEED = 788039


def sources(u, group):
    if group == "history":
        return {
            r["case"]: u / group / "inputs" / (r["case"] + ".pb")
            for r in read_rows(HISTORY)
        }
    return {r["case"]: Path(r["source"]) for r in read_rows(u / "panel/roster.tsv")}


def request(exe, source, folder, arm, snapshot):
    position, cap = ARMS[arm if snapshot is None else "early5"]
    return [
        exe,
        "joint",
        "--source",
        source,
        "--out",
        folder / "run",
        "--shared-grammar",
        "--unguided",
        "--rounds",
        2,
        "--slice-jobs",
        2,
        "--paths-after",
        position,
        "--path-work",
        cap,
        "--seed",
        SEED if snapshot is None else SEED + 2,
        "--proof-candidates",
        0,
        "--proof-work",
        3000000,
        "--proof-total-work",
        3000000,
        "--proof-preflight",
        "--verify-work",
        120000000,
        "--seconds",
        300,
        "--search-seconds",
        90,
        *(["--grammar-snapshot", snapshot] if snapshot else []),
    ]


def conduct(u, group, cpus, check):
    src = sources(u, group)
    exe = u / "schedule/larch3"
    base = u / "schedule" / group
    base.mkdir(exist_ok=True)
    require(len(src) == (10 if group == "history" else 64), "invalid roster")
    save(
        base / "plan.json",
        {
            "arms": ARMS,
            "cases": list(src),
            "binary": digest(exe),
            "entry": "Original named d1–d10 DAGs or fresh synthetic 0.pb with no prior grammar. No donor. Four jobs on one live grammar followed by four identical jobs on a fresh restoration of its final snapshot.",
            "comparison": "Score saved at four and eight jobs, pairs of jobs, matched fully settled native work and integrated anytime gains. Costs include both imports and all paid proofs and native verification. External validation CPU separate.",
            "pilot": "One two-job early5 diagnostic each on d1, d4 and d10 before dispatch. Treat historical schedules as exploratory. No fresh search used to set rules.",
        },
        check,
    )
    seal(
        base / "inputs.json",
        [Path(__file__), exe, REPLAY, HISTORY, base / "plan.json", *src.values()],
        check,
    )

    def pay(task, cpu):
        name, arm = task
        snapshot = None
        records = []
        for step in (0, 4):
            path = base / name / arm / str(step)
            z = call(
                path,
                request(exe, src[name], path, arm, snapshot),
                cpu,
                "solve",
                (0, 2, 3, 124),
                check,
            )
            item = {
                "case": name,
                "arm": arm,
                "step": step,
                "code": z["returncode"],
                "cpu_s": z["cpu_s"],
            }
            records.append(item)
            if z["returncode"] not in (0, 3):
                break
            c = call(
                path,
                [sys.executable, "-B", REPLAY, path / "run", "--larch3", exe],
                cpu,
                "check",
                (0,),
                check,
            )
            receipt = read(path / "check.stdout")
            require(receipt["source_file_sha256"] == digest(src[name]), "wrong founder")
            item.update(replay_cpu_s=c["cpu_s"], sha256=digest(path / "check.stdout"))
            snapshot = path / "run" / receipt["grammar"]["snapshot"]
        print(name, arm, [i["code"] for i in records], flush=True)
        return records

    tasks = [(name, arm) for arm in ARMS for name in src]
    calls = lanes(tasks, cpus, pay)
    path = base / "calls.tsv"
    table(path, [r for batch in calls for r in batch], check=check or path.exists())


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("group", choices=("history", "fresh"))
    cli.add_argument("--cpus", default="14,15")
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    conduct(args.archive.resolve(), args.group, affinity(args.cpus), args.check)
