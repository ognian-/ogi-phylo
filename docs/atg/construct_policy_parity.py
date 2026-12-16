"""Recompute the admission donor directly from each selected ordered witness."""

import argparse
import subprocess
import tempfile
from pathlib import Path

from construct_policy_freeze import PLAN
from construct_policy_run import installation
from frontier_actions import digest, ledger, require, table
from survive_predict import read_rows


def recompute(q, seed, row, method):
    src = Path(row["snapshot"]) / "witness.pb"
    run = q / "policy" / str(seed) / row["case"] / method / "run"
    (event,) = [e for e in ledger(run) if e["event"] == "construct"]
    require(digest(src) == row["literal"], "changed input")
    with tempfile.TemporaryDirectory() as tmp:
        donor = Path(tmp) / "standalone.pb"
        cmd = [
            installation(q, seed) / "bin/larch3",
            "joint",
            "--construct-donor",
            src,
            method,
            donor,
            "500000000",
            "2411598993",
            "60000",
        ]
        out = subprocess.run(
            cmd, capture_output=True, check=True, text=True, timeout=90
        ).stdout
        fields = dict(t.split("=", 1) for t in out.split()[1:])
        require(
            all(
                str(event[k]) == v
                for k, v in fields.items()
                if k not in ("elapsed_ns", "peak_bytes")
            ),
            "changed donor fields",
        )
        shared = run / "construct-000000.pb"
        require(
            shared.exists() == donor.exists() == (event["status"] == "offered"),
            "disagree on strict improvement",
        )
        if donor.exists():
            require(digest(donor) == digest(shared), "donor bytes")
        if method != "wide":
            require(
                row["ordered_quote" if method == "ordered" else "low"]
                == fields["terminal"],
                "changed binary forecast",
            )
        return {
            "case": row["case"],
            "method": method,
            "status": event["status"],
            "price": fields["terminal"],
            "work": event["work"],
            "sha256": digest(donor) if donor.exists() else "",
        }


def execute(q, seed, check):
    root = q / "policy" / str(seed)
    rows = [
        recompute(q, seed, row, m)
        for row in read_rows(root / "roster.tsv")
        for m in PLAN["arms"]
    ]
    file = root / "parity.tsv"
    table(file, rows, check=check or file.exists())
    print(seed, len(rows), digest(file), flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument(
        "--seeds", type=int, nargs="+", default=[*PLAN["train"], PLAN["held"]]
    )
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    for seed in args.seeds:
        execute(args.archive.resolve(), seed, args.check)
