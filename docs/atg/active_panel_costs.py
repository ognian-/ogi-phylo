"""Actual paid work with full physical proposal acquisition and shared model fitting kept separate."""

import argparse
from collections import defaultdict
from pathlib import Path

import memory_panel_costs as previous
from construct_panel_donors import seal
from frontier_actions import digest, read, require, table
from memory_panel_grade import COSTS
from reach_panel_runs import pin
from survive_predict import read_rows


def main(u, check):
    root, t = u / "panel", u / "temporal"
    files = [
        root / "grade.json",
        root / "history.tsv",
        root / "selections.tsv",
        root / "snapshots.tsv",
        u / "policy/roster.tsv",
        t / "fresh/cost.json",
        t / "fresh.log",
        t / "lock.log",
        Path(__file__),
        Path(previous.__file__),
    ]
    pin(files[0])
    rows = read_rows(files[1])
    require(
        all(int(r["work"]) == sum(int(r[k]) for k in COSTS[2:]) for r in rows),
        "work decomposition",
    )
    chosen = defaultdict(list)
    for r in read_rows(files[2]):
        chosen[r["selector"], r["schedule"]].append(r)
    hold, wide = [list(previous.prefixes(read_rows(f))) for f in files[3:5]]
    common = hold + wide
    require(len(hold) == len(wide) == 64, "common ownership")
    cost = read(files[5])
    fit = files[7].read_text().split()
    require(fit[-2] == digest(t / "lock.json"), "fit log differs")
    research = [
        cost["compute_ns"] / 1e9,
        cost["delivery_ns"] / 1e9,
        float(files[6].read_text().split()[-1]),
        float(fit[-1]),
    ]
    free = [0] * 4
    quote = research[:2] + [0] * 2
    data = [
        previous.measure(batch, "actual", k, "", free)
        for k, batch in (("hold", hold), ("wide", wide))
    ]
    data.append(previous.measure(rows, "actual", "branches", "", free))
    data.append(previous.measure(common + rows, "actual", "combined", "", research))
    for (name, clock), batch in chosen.items():
        charge = quote if name == "price" else free if name == "ordinary" else research
        data.append(previous.measure(common + batch, "one_policy", name, clock, charge))
    file = root / "costs.tsv"
    table(file, data, check=check or file.exists())
    seal(root / "costs.json", files + [file], check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    main(args.archive.resolve(), args.check)
