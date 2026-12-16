"""Offer a physical neutral and continue from that exact tree on historical owners."""

import argparse
from pathlib import Path

from construct_panel_donors import lanes
from construct_panel_snapshots import tree
from frontier_actions import digest, ledger, read, require, table
from geo_actions import affinity
from shift_ordinary import SETTINGS, run_one
from survive_predict import read_rows


def measure(q, cpus, check, long=False):
    root = q / ("natural-long" if long else "natural")
    install = q / ("final/install" if long else "online/install")

    def trial(row, cpu):
        case = row["case"]
        source = Path(row["source"])
        require(digest(source) == row["source_sha"], "unidentified input")
        run_one(
            root,
            install,
            source,
            {
                **row,
                "observations_sha256": row["alignment"],
                "reference_sha256": row["reference"],
            },
            cpu,
            check,
        )
        folder = root / case
        run = folder / "run"
        events = ledger(run)
        receipts = read(folder / "check.stdout")
        result = read(run / "RESULT.json")
        commits = [e for e in events if e["event"] == "commit"]
        actions = [e for e in events if e["event"] == "construct"]
        _, basis, start, _, _ = tree(source)
        require(
            start == int(row["arrival"]) and start == commits[0]["total"],
            "changed start",
        )
        for idx, a in enumerate(actions):
            if a["status"] == "offered":
                path = run / f"construct-{idx:06d}.pb"
                require(tree(path)[1:3] == (basis, a["terminal"]), "donor mismatch")
        if len(actions) > 1:
            require(
                actions[0]["reason"] == "neutral"
                and actions[1]["active"]
                and actions[1]["literal"] == start,
                "inactive branch",
            )
        final = commits[-1]
        score = receipts["best_checked"]["TOTAL"]
        require(
            tree(run / "witness.pb")[1:3] == (basis, score) and score <= start,
            "invalid final",
        )
        extra = sum(e["work"] for e in actions)
        total = (
            extra
            + result["profile_work"]
            + sum(
                final[x + "_work"]
                for x in ("chart", "membership", "trace", "producer", "publication")
            )
            + sum(
                e["work"] + e["guide_work"] + e["verify_work"]
                for e in events
                if e["event"] == "proof"
            )
        )
        return {
            "case": case,
            "start": start,
            "first": actions[0]["reason"],
            "second": actions[1]["reason"] if len(actions) > 1 else "none",
            "score": score,
            "jobs": final["jobs"],
            "fresh_lower": receipts["lower_bound"],
            "construct_work": extra,
            "total_work": total,
            "check": digest(folder / "check.stdout"),
        }

    options = SETTINGS.copy()
    try:
        for option, n in (
            ("--rounds", 4),
            ("--seconds", 300),
            ("--search-seconds", 180 if long else 60),
        ):
            SETTINGS[SETTINGS.index(option) + 1] = str(n)
        SETTINGS.extend(
            [
                "--construct",
                "active",
                "--construct-work",
                "2000000000",
                "--proof-total-work",
                "3000000",
                "--proof-preflight",
            ]
        )
        rows = lanes(read_rows(q / "policy/historical/owners.tsv"), cpus, trial)
    finally:
        SETTINGS[:] = options
    table(root / "history.tsv", rows, check=check or (root / "history.tsv").exists())


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--cpus", required=True)
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--long", action="store_true")
    args = cli.parse_args()
    measure(args.archive.resolve(), affinity(args.cpus), args.check, args.long)
