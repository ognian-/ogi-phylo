"""Cross-check native published trees and compare reply scans, work and prices."""

import argparse
import csv
import subprocess
from collections import defaultdict
from pathlib import Path
from tempfile import TemporaryDirectory

from construct_panel_snapshots import tree
from construct_temporal import table
from directed_geometry import check
from shift_temporal import MODES, sha


def read(path):
    return list(csv.DictReader(path.read_text().splitlines(), delimiter="\t"))


def publish(q, exe, rows, verify):
    path = q / "temporal"
    fresh = {r["case"]: r for r in read(q / "panel/snapshots.tsv")}
    actual = []
    for r in rows:
        sample, _, case = r["case"].partition("/")
        if sample != "fresh":
            continue
        row = fresh[case]
        source = Path(row["snapshot"]) / "witness.pb"
        check(sha(source.read_bytes()) == row["sha256"], "changed checkpoint")
        mode = r["policy"]
        folder = path / "donors" / case
        folder.mkdir(parents=True, exist_ok=True)
        saved = folder / (mode + ".pb")
        with TemporaryDirectory() as temp:
            dest = (Path(temp) / (mode + ".pb")) if verify else saved
            cmd = [
                exe,
                "joint",
                "--construct-donor",
                source,
                mode,
                dest,
                "500000000",
                "536870912",
                "60000",
            ]
            tag, *tokens = subprocess.check_output(cmd).decode().split()
            x = dict(t.split("=", 1) for t in tokens)
            check(tag == "construct" and len(x) == len(tokens), "bad output")
            fields = (
                "start",
                "sixth",
                "terminal",
                "count",
                "offers",
                "second_offers",
                "ties",
                "selected",
                "low",
                "high",
                "scans",
                "reserved",
                "local_checks",
            )
            check(all(r[f] == x[f] for f in fields), f"physical drift {mode} {case}")
            check(x["literal"] == x["start"] == row["job4"], "price at admission")
            strict = int(x["terminal"]) < int(row["job4"])
            check(
                (x["status"] == "offered") == dest.exists() == strict == saved.exists(),
                "publication",
            )
            digest = ""
            if strict:
                _, basis, score, _, kind = tree(dest)
                check(
                    (basis, score, kind)
                    == (tree(source)[1], int(r["terminal"]), "binary"),
                    "observation or total mismatch",
                )
                digest = sha(dest.read_bytes())
                check(sha(saved.read_bytes()) == digest, "donor drift")
            # The later window CLI also prints window telemetry. Keep
            # exactly the deterministic fields of the registered band CLI.
            keys = [
                "status",
                "reason",
                "literal",
                "start",
                "sixth",
                "terminal",
                "count",
                "offers",
                "second_offers",
                "ties",
                "selected",
                "low",
                "high",
                "refinements",
                "refinement",
                "crossings",
                "crossed",
                "scans",
                "reserved",
                "local_checks",
                "hits",
                "misses",
                "debit",
                "work",
                "peak_bytes",
            ]
            actual.append(
                {
                    "case": r["case"],
                    "policy": mode,
                    "sha256": digest,
                    **{k: x[k] for k in keys},
                }
            )
    check(len(actual) == 320, "physical roster")
    table(path / "physical.tsv", actual, verify)


def group(rows):
    by = defaultdict(list)
    for r in rows:
        p = "fresh" if r["case"].startswith("fresh/") else "history"
        by[p, r["policy"]].append(r)
    return by


def total(rows, k):
    return sum(int(r[k]) for r in rows)


def main(args):
    q = args.archive.resolve()
    folder = q / "temporal"
    rows = read(folder / "words.tsv")
    if args.engine:
        publish(q, args.engine.resolve(), rows, args.check)
    words, calls, physical = map(
        group, (rows, read(folder / "calls.tsv"), read(folder / "physical.tsv"))
    )
    report = []
    for p in ("history", "fresh"):
        base = words[p, "wide"]
        best = words[p, "band"]
        for mode in MODES:
            w, c, v = words[p, mode], calls[p, mode], physical[p, mode]
            compare = list(zip(base, best, w, strict=True))
            check(
                len(w) == total(c, "trees")
                and all(
                    (a["case"], a["index"])
                    == (b["case"], b["index"])
                    == (d["case"], d["index"])
                    for a, b, d in compare
                ),
                "roster drift",
            )
            loss = [int(d["terminal"]) - int(a["terminal"]) for a, _, d in compare]
            check(min(loss) >= 0, "lost exhaustive optimum")
            wins = [int(d["terminal"]) - int(b["terminal"]) for _, b, d in compare]
            report.append(
                {
                    "panel": p,
                    "mode": mode,
                    "words": len(w),
                    "batches": len(c),
                    "start": total(w, "start"),
                    "terminal": total(w, "terminal"),
                    "loss": sum(loss),
                    "misses": sum(z > 0 for z in loss),
                    "max_loss": max(loss),
                    "band_wins": sum(z > 0 for z in wins),
                    "band_losses": sum(z < 0 for z in wins),
                    "scans": total(w, "scans"),
                    "reserve": total(w, "reserved"),
                    "rescues": total(w, "reserve_win"),
                    "local_checks": total(w, "local_checks"),
                    "work": total(c, "work"),
                    "peak": max(int(x["peak"]) for x in c),
                    "physical_work": total(v, "work") if v else "",
                    "physical_peak": max(int(x["peak_bytes"]) for x in v) if v else "",
                    "published": sum(bool(x["sha256"]) for x in v) if v else "",
                    "changed_bytes": sum(
                        x["sha256"] != y["sha256"]
                        for x, y in zip(v, physical[p, "wide"], strict=True)
                    )
                    if v
                    else "",
                }
            )
    table(folder / "summary.tsv", report, args.check)
    print((folder / "summary.tsv").read_text())


if __name__ == "__main__":
    cli = argparse.ArgumentParser()
    cli.add_argument("archive", type=Path)
    cli.add_argument("--engine", type=Path)
    cli.add_argument("--check", action="store_true")
    main(cli.parse_args())
