"""Compare the release joint cross donor with the frozen wide and crossing audit."""

import argparse
import subprocess
from pathlib import Path
from tempfile import TemporaryDirectory

import construct_five_radii as radii
import geo_panel as ep
import phase_refine as study
from construct_panel_donors import BYTES, MILLIS, WORK
from construct_panel_snapshots import tree
from directed_geometry import check
from frontier_actions import digest


def shape(t):
    return t if isinstance(t, str) else frozenset(map(shape, t))


def compare(q, row, proposal, executable, dest):
    case, action = row["case"], row["action"]
    source = Path(proposal["snapshot"]) / "witness.pb"
    check(digest(source) == proposal["sha256"], "snapshot changed")
    x = study.ft.data("literal-7719313/" + case)
    score = study.score_function(x)
    origin, basis, start, _, _ = tree(source)
    check(start == score(origin) == int(row["start"]), "start price")
    options = list(radii.crossings(origin))
    prices = list(map(score, options))
    check(min(prices) == int(row["cross"]), "crossing price")
    args = [
        executable,
        "joint",
        "--construct-donor",
        source,
        "cross",
        dest,
        str(WORK),
        str(BYTES),
        str(MILLIS),
    ]
    tag, *parts = subprocess.check_output(args).decode().split()
    data = dict(item.split("=", 1) for item in parts)
    check(tag == "construct" and len(data) == len(parts), "malformed quote")
    crossing = int(row["cross"]) < int(row["wide"])
    total = int(row["wide_plus"])
    check(
        int(data["terminal"]) == total
        and int(data["start"]) == start
        and int(data["crossed"]) == crossing
        and int(data["crossings"]) == len(options)
        and dest.exists() == (total < start),
        "unexpected native crossing",
    )
    if dest.exists():
        winner, new_basis, literal, _, kind = tree(dest)
        check(
            kind == "binary"
            and new_basis == basis
            and literal == total == score(winner),
            "native score",
        )
        if crossing:
            prior = q / "five/admissions" / case / action / "donor.pb"
            check(
                shape(winner)
                == shape(tree(prior)[0])
                == shape(options[prices.index(total)])
                and int(data["ties"]) == prices.count(total),
                "crossing traceback",
            )
        else:
            check(
                shape(winner) == shape(tree(Path(proposal["donor"]))[0]),
                "wide traceback",
            )
    return {
        "case": case,
        "action": action,
        "start": start,
        "wide": row["wide"],
        **{
            k: data[k]
            for k in (
                "terminal",
                "crossed",
                "crossings",
                "ties",
                "debit",
                "work",
                "peak_bytes",
            )
        },
        "wide_work": proposal["work"],
        "wide_peak_bytes": proposal["peak_bytes"],
        "sha256": digest(dest) if dest.exists() else "",
    }


def run(q, verify):
    exe = q / "release/install/bin/larch3"
    folder = q / "five"
    choices = radii.read(folder / "crossings.tsv")
    proposals = {
        (r["case"], r["candidate_id"]): r
        for r in radii.read(q / "panel/donors.tsv")
        if r["mode"] == "wide"
    }
    check(len(proposals) == len(choices), "missing origins")
    with TemporaryDirectory() as tmp:
        rows = [
            compare(
                q,
                row,
                proposals[row["case"], row["action"]],
                exe,
                Path(tmp) / f"{i}.pb",
            )
            for i, row in enumerate(choices)
        ]
    totals = {
        "count": len(rows),
        "wins": sum(int(r["crossed"]) for r in rows),
        **{
            k: sum(int(r[k]) for r in rows)
            for k in ("wide", "terminal", "work", "wide_work")
        },
        **{k: max(int(r[k]) for r in rows) for k in ("peak_bytes", "wide_peak_bytes")},
    }
    ep.publish(
        folder, {"release.tsv": ep.tsv(rows), "release.json": ep.encode(totals)}, verify
    )
    print(totals)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.check)
