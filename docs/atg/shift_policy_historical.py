"""Restart one previously flat admission per historical founder as a selected control."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from frontier_actions import digest, require, table
from geo_actions import affinity
from shift_policy_audit import inspect
from shift_policy_prefix import dispatch
from shift_policy_run import POS, installation
from shift_policy_terminal import certify
from survive_predict import read_rows


def cohort(q):
    old = q.parent / "atg-construct.Ds7nvgQZ/policy"
    rows = []
    n = 0
    for seed in range(7719310, 7719314):
        base = old / str(seed)
        seen = set()
        for row in sorted(
            read_rows(base / "history.tsv"), key=lambda r: (r["case"], r["method"])
        ):
            if row["search2"] != row["arrival"]:
                continue
            n += 1
            if row["case"] in seen:
                continue
            seen.add(row["case"])
            root = base / row["case"] / row["method"]
            run = root / "run"
            snap = run / row["admission"]
            require(
                digest(root / "check.stdout") == row["receipt"]
                and (snap / "COMMIT.txt").read_text().splitlines()[-1] == row["commit"]
                and digest(snap / "source.pb") == row["source_sha"],
                "unmatched historical owner",
            )
            rows.append(
                {
                    "seed": seed,
                    "case": row["case"],
                    "candidate_id": row["candidate_id"],
                    "old_method": row["method"],
                    "old_search3": row["search3"],
                    "old_score": row["score"],
                    "source": str(run / "source.pb"),
                    "source_sha": digest(run / "source.pb"),
                    "snapshot": str(snap),
                    "commit": digest(snap / "COMMIT.txt"),
                    "literal": row["witness_sha"],
                    "admission": row["arrival"],
                    "alignment": row["alignment"],
                    "reference": row["reference"],
                    "floor": row["floor"],
                    "receipt": row["receipt"],
                }
            )
    require(n == 93 and len(rows) == 43, "changed historical sample")
    return rows


def execute(q, cpus, check, roster_only):
    base = q / "policy/historical"
    base.mkdir(exist_ok=True)
    roster = cohort(q)
    path = base / "roster.tsv"
    table(path, roster, check=check or path.exists())
    print(len(roster), digest(path), flush=True)
    if roster_only:
        return
    tasks = [(r, m) for r in roster for m in POS]

    def lane(i):
        rows = []
        for r, m in tasks[i :: len(cpus)]:
            root = base / str(r["seed"]) / r["case"] / m
            calls = dispatch(
                root, installation(q), r, cpus[i], check, ["--paths-after", POS[m]], 4
            )
            receipt = inspect(root, r, m, calls)
            rows.append(certify(q, root, r, receipt, check))
            if len(rows) % 12 == 0:
                print(i, len(rows), flush=True)
        return rows

    with ThreadPoolExecutor(max_workers=len(cpus)) as pool:
        out = [r for group in pool.map(lane, range(len(cpus))) for r in group]
    out.sort(key=lambda r: (r["seed"], r["case"], r["method"]))
    path = base / "history.tsv"
    table(path, out, check=check or path.exists())
    print(len(out), digest(path), flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--cpus", required=True)
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--roster-only", action="store_true")
    args = cli.parse_args()
    execute(args.archive.resolve(), affinity(args.cpus), args.check, args.roster_only)
