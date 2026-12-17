"""Separate changes in DAG storage, chart evaluation and certificate replay."""

import argparse
from itertools import batched
from pathlib import Path

from bundles_paired_witness import ordered
from frontier_actions import read
from preserve_rights_continue import STAGES, ledger, read_rows, require, table


def summary(r):
    path = Path(r["folder"]) / "run"
    records = [e for e in ledger(path) if e["event"] == "commit"]
    result = read(path / "RESULT.json")
    data = {}
    for name, e in [("before", records[0]), ("after", records[-1])]:
        folder = path / e["snapshot"]
        data[name + "_bytes"] = (folder / "source.pb").stat().st_size
        data[name + "_nodes"] = e["nodes"]
        data[name + "_edges"] = e["edges"]
    data.update(
        {
            k: result[k]
            for k in (
                "profile_work",
                "fresh_proof_work",
                "fresh_verify_work",
                "price_work",
            )
        }
    )
    data.update(
        {
            k: records[-1][k]
            for k in (
                "producer_work",
                "chart_work",
                "trace_work",
                "publication_work",
                "membership_work",
            )
        }
    )
    require(
        sum(v for k, v in data.items() if k.endswith("_work")) == int(r["work"]),
        "meter",
    )
    return data


def run(archive, horizon, check):
    root = archive / "rights"
    rows = []
    for h in [0, *[j for j in STAGES if j <= horizon]]:
        path = root / ("roster.tsv" if not h else STAGES[h][2])
        for a, b in batched(read_rows(path), 2, strict=True):
            left = summary(a)
            right = summary(b)
            fa, fb = [
                Path(r["folder"]) / "run/grammar-000000/witness.pb" for r in [a, b]
            ]
            rows.append(
                {
                    "case": a["case"],
                    "horizon": h,
                    "restored_match": int(ordered(fa) == ordered(fb)),
                    "terminal_bytes_match": int(a["sha256"] == b["sha256"]),
                    **{k: right[k] - v for k, v in left.items()},
                }
            )
    for h in sorted({r["horizon"] for r in rows}):
        matched = [r for r in rows if r["horizon"] == h]
        print(h, {k: sum(r[k] for r in matched) for k in list(rows[0])[2:]})
    dest = root / f"costs-{horizon}.tsv"
    table(dest, rows, check=check or dest.exists())


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--horizon", type=int, choices=(2, 4, 8), default=8)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.horizon, args.check)
