"""Reissue fresh-process verification under the source replay helper at the original 1M ceiling."""

import argparse
import json
import subprocess
import sys
from pathlib import Path

from alternatives_rights import read_rows, verify_pins
from construct_panel_donors import lanes, seal
from frontier_actions import digest, ledger, read, require
from horizons_dispatch import METHODS, PERIOD
from stitches_rights import save

HELPER = Path(__file__).resolve().parents[2] / "tools/larch3_joint_replay.py"


def replay(h, horizon, method, cpus, check):
    pre = h / "release/candidate/bin/larch3"
    root = h / "dispatch"
    verify_pins(root / "native.json")
    table = root / horizon / (method + ".tsv")
    target = root / "audit" / horizon / method
    target.mkdir(exist_ok=True, parents=True)
    jobs = read_rows(table)
    require(len(jobs) == 80, "missing acquisition")
    lock = target / "lock.json"
    seal(
        lock,
        [Path(__file__).resolve(), HELPER, pre, root / "native.json", table],
        check or lock.exists(),
    )

    def grade(row, cpu):
        folder = Path(row["folder"])
        run = folder / "run"
        path = target / (row["group"] + "-" + row["case"] + ".json")
        if not check and not path.exists():
            command = [
                "taskset",
                "-c",
                str(cpu),
                sys.executable,
                "-B",
                str(HELPER),
                str(run),
                "--larch3",
                str(pre),
                "--work",
                "1000000",
            ]
            out = subprocess.run(command, capture_output=True, timeout=360)
            require(out.returncode == 0, (run, out.stderr))
            require(
                json.loads(out.stdout) == read(folder / "check.stdout"),
                ("fresh mismatch", run),
            )
            with path.open("xb") as stream:
                stream.write(out.stdout)
        data = read(path)
        require(data == read(folder / "check.stdout"), ("cached replay mismatch", run))
        log = ledger(run)
        summary = read(run / "RESULT.json")
        proofs = [r for r in log if r["event"] == "proof"]
        require(
            all(p["verify_work"] <= p["verify_allowance"] == 1000000 for p in proofs),
            "proof grant",
        )
        require(
            data["best_checked"]["TOTAL"] == int(row["price"])
            and data["proofs"]
            == int(row["proofs"])
            == sum(p["verified"] for p in proofs)
            and data["grammar_commits"] == sum(p["event"] == "commit" for p in log)
            and summary["online_used"] == int(row["work"]),
            "meter",
        )
        return {
            "horizon": horizon,
            "method": method,
            "group": row["group"],
            "case": row["case"],
            "commits": data["grammar_commits"],
            "attempts": len(proofs),
            "verified": data["proofs"],
            "helper": digest(HELPER),
            "ledger": str(run / "LEDGER.jsonl"),
            "ledger_sha": digest(run / "LEDGER.jsonl"),
            "result_sha": digest(run / "RESULT.json"),
            "audit": str(path),
            "audit_sha": digest(path),
        }

    rows = lanes(jobs, cpus, grade)
    save(target / "ledgers.tsv", rows, check)
    print("verified", horizon, method, len(rows), flush=True)


def combine(h, check):
    root = h / "dispatch"
    rows = []
    paths = []
    for horizon in PERIOD:
        for method in METHODS:
            d = root / "audit" / horizon / method
            verify_pins(d / "lock.json")
            paths.extend([d / "lock.json", d / "ledgers.tsv"])
            rows.extend(read_rows(d / "ledgers.tsv"))
    require(
        len(rows) == 640 and len({r["ledger"] for r in rows}) == 640,
        "missing independent replay",
    )
    save(root / "ledgers.tsv", rows, check)
    seal(
        root / "audit.json",
        [root / "ledgers.tsv", *paths],
        check or (root / "audit.json").exists(),
    )
    print(
        {k: sum(int(r[k]) for r in rows) for k in ("attempts", "commits", "verified")}
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--horizon", choices=PERIOD)
    cli.add_argument("--method", choices=METHODS)
    cli.add_argument("--cpus", default="8,9,5")
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--combine-only", action="store_true")
    a = cli.parse_args()
    base = a.archive.resolve()
    if not a.combine_only:
        for m in METHODS:
            for t in PERIOD:
                if (a.method in (None, m)) and (a.horizon in (None, t)):
                    replay(base, t, m, list(map(int, a.cpus.split(","))), a.check)
    if a.method is None and a.horizon is None:
        combine(base, a.check)
