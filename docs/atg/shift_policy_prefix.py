"""Install one wide intervention and seal its complete grammar before shifting the clock."""

import argparse
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from construct_policy_audit import audit
from construct_policy_run import files
from frontier_actions import digest, invoke, read, require, table, write
from geo_actions import affinity
from shift_policy_plan import PLAN, seal
from survive_predict import read_rows


def previous(q):
    return q.parent / "atg-construct.Ds7nvgQZ/sparse/install"


def dispatch(root, install, spec, cpu, check, extra, rounds):
    src = spec["source"]
    snap = Path(spec["snapshot"])
    require(
        digest(snap / "COMMIT.txt") == spec["commit"]
        and digest(snap / "witness.pb") == spec["literal"]
        and digest(Path(src)) == spec["source_sha"],
        "snapshot mismatch",
    )
    if not check:
        root.mkdir(parents=True, exist_ok=True)
    exe = install / "bin/larch3"
    replay = install / "share/larch3/larch3_joint_replay.py"
    run = root / "run"
    settings = PLAN["settings"]
    args = [
        exe,
        "joint",
        "--shared-grammar",
        "--source",
        src,
        "--grammar-snapshot",
        snap,
        "--out",
        run,
        "--unguided",
        "--rounds",
        str(rounds),
        "--slice-jobs",
        str(settings["slice_jobs"]),
        "--seed",
        str(settings["seed"]),
        "--proof-candidates",
        "0",
        "--seconds",
        "300",
        "--search-seconds",
        "60",
        "--proof-work",
        str(settings["production"]),
        "--proof-total-work",
        str(settings["production"]),
        "--verify-work",
        str(settings["verification"]),
        "--proof-preflight",
        *extra,
    ]
    calls = []
    for name, cmd, ok in (
        ("solve", args, (0, 3)),
        ("check", [sys.executable, "-B", replay, run, "--larch3", exe], (0,)),
    ):
        file = root / (name + ".json")
        if not check and not file.exists():
            invoke(root, cmd, cpu, name, ok)
        call = read(file)
        expected = list(map(str, cmd[1:] if name == "check" else cmd))
        require(
            call["returncode"] in ok and call["argv"][-len(expected) :] == expected,
            "wrong call",
        )
        calls.append(call)
    return calls


def obtain(q, row, cpu, check):
    snap = Path(row["snapshot"])
    spec = {
        "case": row["case"],
        "candidate_id": row["candidate_id"],
        "seed": str(PLAN["seed"]),
        "source": row["source"],
        "snapshot": str(snap),
        "commit": digest(snap / "COMMIT.txt"),
        "literal": digest(snap / "witness.pb"),
        "source_sha": digest(Path(row["source"])),
        "four": row["job4"],
        "spread": "",
    }
    require(
        spec["literal"] == row["sha256"]
        and (snap / "COMMIT.txt").read_text().splitlines()[-1] == row["commit_sha256"],
        "invalid checkpoint",
    )
    root = files(q, spec, "wide")
    calls = dispatch(root, previous(q), spec, cpu, check, ["--construct", "wide"], 0)
    item = audit(q, spec, "wide", calls)
    run = root / "run"
    checkpoint = run / item["admission"]
    donor = (
        run / "construct-000000.pb"
        if item["status"] == "offered"
        else snap / "witness.pb"
    )
    return {
        "case": row["case"],
        "candidate_id": row["candidate_id"],
        "snapshot": str(checkpoint),
        "ledger": str(run / "LEDGER.jsonl"),
        "source": str(run / "source.pb"),
        "admission": item["arrival"],
        "donor": str(donor),
        "floor": item["floor"],
        "commit": digest(checkpoint / "COMMIT.txt"),
        "source_sha": spec["source_sha"],
        "literal": item["witness_sha"],
        "job4": item["four"],
        "status": item["status"],
        "alignment": item["alignment"],
        "reference": item["reference"],
        "receipt": item["receipt"],
        "work": item["work"],
        "solve_cpu": item["solve_cpu"],
        "check_cpu": item["check_cpu"],
        "rss_kib": item["rss_kib"],
    }


def execute(q, cpus, check):
    seal(q)
    path = q / "panel/snapshots.tsv"
    rows = read_rows(path)
    require(
        len(rows) == len({r["case"] for r in rows}) == 64
        and all(r["candidate_id"] == "hold" for r in rows),
        "incomplete panel",
    )
    root = q / "policy"
    files = [
        root / "plan.json",
        path,
        previous(q) / "bin/larch3",
        previous(q) / "share/larch3/larch3_joint_replay.py",
        Path(__file__).resolve(),
    ]
    start = q / "panel/start.json"
    files.append(start)
    require(
        read(start)[str(root / "plan.json")] == digest(root / "plan.json"),
        "unregistered design",
    )
    lock = root / "prefix.json"
    rec = {str(p): digest(p) for p in files}
    if not check and not lock.exists():
        write(lock, rec)
    require(read(lock) == rec, "prefix drift")

    def lane(i):
        return [obtain(q, r, cpus[i], check) for r in rows[i :: len(cpus)]]

    with ThreadPoolExecutor(max_workers=len(cpus)) as pool:
        out = [r for group in pool.map(lane, range(len(cpus))) for r in group]
    out.sort(key=lambda r: r["case"])
    path = root / "roster.tsv"
    table(path, out, check=check or path.exists())
    print(len(out), digest(path), flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--cpus", required=True)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    execute(args.archive.resolve(), affinity(args.cpus), args.check)
