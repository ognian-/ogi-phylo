"""Reissue fresh and historical proposals with reference-only columns omitted."""

import argparse
import subprocess
from pathlib import Path
from tempfile import TemporaryDirectory

from construct_panel_donors import BYTES, MILLIS, WORK
from frontier_actions import digest, require, table
from survive_predict import read_rows


def fields(line):
    tag, *items = line.split()
    row = dict(x.split("=", 1) for x in items)
    require(tag == "construct" and len(items) == len(row), "invalid report")
    return row


def compare(q, case, action, mode, source, expected, sha, dest):
    exe = q / "sparse/install/bin/larch3"
    args = [
        exe,
        "joint",
        "--construct-donor",
        source,
        mode,
        dest,
        str(WORK),
        str(BYTES),
        str(MILLIS),
    ]
    reply = fields(subprocess.check_output(args, text=True))
    for k in reply.keys() & expected.keys() - {"work", "peak_bytes", "elapsed_ns"}:
        require(reply[k] == expected[k], (case, action, mode, k, reply, expected))
    require((digest(dest) if dest.exists() else "") == sha, (case, action, mode, sha))
    return {
        "case": case,
        "action": action,
        "mode": mode,
        "terminal": reply["terminal"],
        "sha256": sha,
        "before": expected["work"],
        "after": reply["work"],
        "before_peak": expected["peak_bytes"],
        "after_peak": reply["peak_bytes"],
    }


def compare_all(q, tmp):
    choices = {(x["case"], x["action"]): x for x in read_rows(q / "five/release.tsv")}
    for i, row in enumerate(read_rows(q / "panel/donors.tsv")):
        case, action = row["case"], row["candidate_id"]
        src = Path(row["snapshot"]) / "witness.pb"
        require(digest(src) == row["sha256"], "snapshot changed")
        yield compare(
            q,
            case,
            action,
            row["mode"],
            src,
            row,
            row["donor_sha256"],
            tmp / f"donor-{i}.pb",
        )
        if row["mode"] == "wide":
            cross = choices.pop((case, action))
            yield compare(
                q,
                case,
                action,
                "cross",
                src,
                cross,
                cross["sha256"],
                tmp / f"cross-{i}.pb",
            )
    require(not choices, "untested crossing")
    for row in read_rows(q / "natural/results.tsv"):
        case = row["case"]
        d = q / "natural" / case
        src = d / "run/witness.pb"
        require(digest(src) == row["witness"], "historical tree changed")
        old = fields((d / "cross.log").read_text())
        yield compare(q, case, "historical", "cross", src, old, "", tmp / f"{case}.pb")


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    q = cli.parse_args().archive.resolve()
    with TemporaryDirectory() as temp:
        rows = list(compare_all(q, Path(temp)))
    output = q / "sparse/paired.tsv"
    table(output, rows, check=output.exists())
    for name in sorted({r["mode"] for r in rows} | {"historical"}):
        sample = [
            r
            for r in rows
            if (r["action"] if r["action"] == "historical" else r["mode"]) == name
        ]
        print(
            name,
            len(sample),
            *(
                fn(int(r[k]) for r in sample)
                for fn, k in [
                    (sum, "before"),
                    (sum, "after"),
                    (max, "before_peak"),
                    (max, "after_peak"),
                ]
            ),
        )
