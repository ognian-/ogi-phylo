"""Summarize strict paths by input family, keeping work and predictions separate."""

import argparse
import csv
import hashlib
import subprocess
from collections import defaultdict
from pathlib import Path
from tempfile import TemporaryDirectory

from construct_temporal import POLICIES, cases, compile_driver, table
from directed_geometry import check


def group(source):
    grouped = defaultdict(list)
    for row in csv.DictReader(source.read_text().splitlines(), delimiter="\t"):
        key = row["case"].split("/", 1)[0]
        if key == "stars" and int(row.get("index", "0")) >= 945:
            key = "mirrored"
        grouped[key].append(row)
        if key not in ("stars", "mirrored"):
            grouped["history"].append(row)
    return grouped


def replay(folder, build):
    """Rebuild the driver and compare every emitted tree and move by hash."""
    data = csv.DictReader(
        (folder / "calls.tsv").read_text().splitlines(), delimiter="\t"
    )
    saved = {(r["case"], r["policy"]): r for r in data}
    with TemporaryDirectory() as h:
        executable = Path(h) / "run"
        compile_driver(build, executable)
        for key, raw, deeper in cases(folder.parent.parent / "atg-directed.LnrCh2No"):
            for i, method in enumerate(POLICIES):
                row = saved.pop((key, method))
                check(hashlib.sha256(raw).hexdigest() == row["input"], "wrong input")
                output = subprocess.check_output(
                    [executable, str(i), str(int(deeper))], input=raw
                )
                check(hashlib.sha256(output).hexdigest() == row["output"], "drift")
    check(not saved, "missing calls")


def reversals(rows):
    """Partition strict terminal wins by the sign of the first-price change."""
    for sign, label in enumerate(["better", "equal", "worse"], start=-1):
        hits = []
        for r in rows:
            gap = int(r["wide_sixth"]) - int(r["lookahead_sixth"])
            gain = int(r["lookahead_terminal"]) - int(r["wide_terminal"])
            if gain > 0 and ((gap > 0) - (gap < 0)) == sign:
                hits.append((gain, gap, r["case"], int(r["index"])))
        if hits:
            print(
                "history-first",
                label,
                "wins",
                len(hits),
                "batches",
                len({h[2] for h in hits}),
                "terminal-gain",
                sum(h[0] for h in hits),
                "first-gain",
                -sum(h[1] for h in hits),
                "largest",
                max(hits, key=lambda h: h[0]),
            )


def audit(folder, verify):
    words = group(folder / "words.tsv")
    calls = group(folder / "calls.tsv")
    report = []
    for key, rows in words.items():
        starts = sum(int(r["start"]) for r in rows)
        prior = ["start", "ordered_terminal", "lookahead_terminal"]
        for policy, base in zip(POLICIES, prior, strict=True):
            charges = [
                r
                for r in calls["stars" if key == "mirrored" else key]
                if r["policy"] == policy
            ]
            name = policy + "_terminal"
            gain = [int(r[base]) - int(r[name]) for r in rows]
            check(min(gain) >= 0, "lost a feasible continuation")
            benefits = {r["case"] for r, g in zip(rows, gain, strict=True) if g > 0}
            beyond = [
                r
                for r, g in zip(rows, gain, strict=True)
                if g > 0 and int(r["wide_sixth"]) > int(r["lookahead_sixth"])
            ]
            report.append(
                {
                    "panel": key,
                    "policy": policy,
                    "batches": len(charges),
                    "cases": len(rows),
                    "start": starts,
                    "terminal": sum(int(r[name]) for r in rows),
                    "changed_words": sum(g > 0 for g in gain),
                    "changed_batches": len(benefits),
                    "increment": sum(gain),
                    "largest": max(gain),
                    "worse_first": len(beyond) if policy == "wide" else 0,
                    "two_moves": sum(int(r[policy + "_count"]) == 2 for r in rows),
                    "path_work": sum(int(r[policy + "_work"]) for r in rows),
                    "batch_work": sum(int(r["work"]) for r in charges),
                    "peak_bytes": max(int(r["peak"]) for r in charges),
                }
            )
    table(folder / "summary.tsv", report, verify)
    for r in report:
        print(*r.values())
    reversals(words["history"])


if __name__ == "__main__":
    cli = argparse.ArgumentParser()
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--rebuild", type=Path, help="public CMake build directory")
    args = cli.parse_args()
    target = args.archive.resolve() / "temporal"
    if args.rebuild:
        replay(target, args.rebuild.resolve())
    audit(target, args.check)
