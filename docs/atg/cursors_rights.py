"""Acquire fixed-winner broad grammars and trigger the active-cursor experiment."""

import argparse
from pathlib import Path
from unittest.mock import patch

import alternatives_rights as opening
from alternatives_rights import digest, read_rows, require, seal, table, verify_pins
from alternatives_rights_price import (
    LIMITS,
    format_command,
    read_quote,
    validate_owner,
    workers,
)
from bundles_paired import assign, snapshot
from construct_panel_donors import call
from cursors_panel_prefix import OLD, SEED, install

POLICIES = ("all4", "incumbent")


def propose(job):
    # The native child processes may start under forkserver.
    with patch.object(opening.old, "SEED", SEED):
        return opening.old.worker(job)


def trigger(incumbent, alternative):
    require(
        incumbent["case"] == alternative["case"]
        and incumbent["start"] == alternative["start"],
        "owner",
    )
    start, primary, second = map(
        int, [incumbent["start"], incumbent["best"], alternative["best"]]
    )
    require(second <= primary <= start, "invalid nested price")
    return second < primary


def grade_roster(archive, check):
    root = archive / "rights"
    old = archive.parent / OLD / "rights"
    files = [
        root / "ready.json",
        root / "produce.json",
        root / "price.tsv",
        old / "ready.json",
        old / "purchases.json",
        old / "price.tsv",
    ]
    proposals = []
    active = []
    for group, base in [("prior", old), ("fresh", root)]:
        verify_pins(base / "ready.json")
        quotes = {(r["case"], r["method"]): r for r in read_rows(base / "price.tsv")}
        roster = read_rows(base / "roster.tsv")
        require(len(roster) == 64, "incomplete roster")
        files.extend([base / "roster.tsv", base.parent / "panel/roster.tsv"])
        for row in roster:
            c = row["case"]
            validate_owner(row)
            a, b = [quotes[c, k] for k in POLICIES]
            for q in (a, b):
                require(
                    digest(Path(q["donor"])) == q["sha256"]
                    and q["start"] == row["admission"]
                    and q["snapshot"] == row["snapshot"],
                    "stale quote",
                )
            entry = {
                "group": group,
                "case": c,
                "admission": row["admission"],
                "all4": a["best"],
                "incumbent": b["best"],
                "strict": int(trigger(b, a)),
                "quote_work": int(a["work"]) + int(b["work"]),
                "quote_cpu": float(a["cpu_s"]) + float(b["cpu_s"]),
            }
            proposals.append(entry)
            if entry["strict"]:
                files.extend([Path(a["donor"]), Path(b["donor"])])
                active.append(
                    {
                        **entry,
                        "a": a["donor"],
                        "b": b["donor"],
                        "source": row["source"],
                        "snapshot": row["snapshot"],
                    }
                )
    require(sum(r["group"] == "prior" for r in active) == 14, "historical population")
    for name, rows in [("triggers", proposals), ("active", active)]:
        dest = root / f"{name}.tsv"
        table(dest, rows, check=check or dest.exists())
        files.append(dest)
    seal(root / "candidates.json", files, check)
    print("counts", len(proposals), len(active), flush=True)


def run(archive, cpus, check):
    root = archive / "rights"
    scanner = archive.parent / OLD / "release/install/bin/larch3"
    files = [
        Path(__file__).resolve(),
        Path(opening.__file__).resolve(),
        root / "plan.json",
        archive / "panel/roster.tsv",
        archive / "paired/lock.json",
        install(archive) / "bin/larch3",
        scanner,
        Path(__file__).with_name("alternatives_rights_price.py"),
    ]
    seal(root / "produce.json", files, check)
    with patch.multiple(opening, SEED=SEED, install=install, propose=propose):
        opening.generate(archive, check)
        opening.run(archive, cpus, check)
    rows = read_rows(root / "roster.tsv")

    def pay(job, cpu):
        row, method = job
        c = row["case"]
        validate_owner(row)
        folder = root / "quotes" / c / method
        path = folder / "winner.pb"
        cmd = format_command(row, scanner, path, method)
        record = call(folder, cmd, cpu, "price", (0,), check)
        q = read_quote(folder / "price.stdout")
        shape, obs, price = snapshot(path)
        _, basis, start = snapshot(Path(row["witness"]))
        require(
            start == int(q["start"]) == int(row["admission"]) and obs == basis,
            "different owner",
        )
        require(
            price == int(q["best"]) <= start
            and assign(opening.ft.data(f"literal-{SEED}/{c}"), shape)[1] == price,
            "literal",
        )
        require(
            0 < int(q["work"]) <= LIMITS[2]
            and 0 < int(q["peak_bytes"]) <= LIMITS[3]
            and not int(q["truncated"]),
            "limit",
        )
        require(
            int(q["scanned"]) == (int(row["paths"]) - 1 if method == "all4" else 0),
            "scan",
        )
        return {
            "case": c,
            "method": method,
            "snapshot": row["snapshot"],
            "donor": str(path),
            "sha256": digest(path),
            "cpu_s": record["cpu_s"],
            **q,
        }

    output = workers([(row, method) for row in rows for method in POLICIES], cpus, pay)
    path = root / "price.tsv"
    table(path, output, check=check or path.exists())
    grade_roster(archive, check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--cpus", default="5,6")
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), [int(x) for x in args.cpus.split(",")], args.check)
