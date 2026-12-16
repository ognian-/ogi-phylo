"""Prepare the independent hold-and-wide checkpoint and retain both acquisition charges."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from construct_policy_audit import audit
from construct_policy_run import files
from frontier_actions import digest, read, require, table, write
from geo_actions import affinity
from shift_confirm_plan import PLAN, seal
from shift_policy_prefix import dispatch, previous
from survive_predict import read_rows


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
    calls = dispatch(
        root, previous(q.parent), spec, cpu, check, ["--construct", "wide"], 0
    )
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
        "acquisition_work": row["work"],
        "seed": PLAN["seed"],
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
        previous(q.parent) / "bin/larch3",
        previous(q.parent) / "share/larch3/larch3_joint_replay.py",
        Path(__file__).resolve(),
        Path(__file__).with_name("shift_policy_prefix.py").resolve(),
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
