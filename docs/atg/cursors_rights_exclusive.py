"""Attribute each distinct donor absent from the eight-job merged language."""

import argparse
from pathlib import Path

from cursors_rights import read_rows, require, table, verify_pins
from cursors_rights_physical import Panel


def run(archive, check):
    root = archive / "rights"
    verify_pins(root / "grade/audit.json")
    offers = read_rows(root / "grade/offers.tsv")
    jobs = {
        (r["group"], r["case"], r["job"]): r
        for r in read_rows(root / "grade/jobs.tsv")
        if r["method"] == "alternate"
    }
    output = []
    for r in read_rows(root / "grade/effects.tsv"):
        if r["method"] != "alternate" or r["jobs"] != "8":
            continue
        g, c = r["group"], r["case"]
        panel = Panel(g, c)
        path = root / "runs" / g / c / "merged/run/search-000003/source.pb"
        merged = panel.names(panel.structural(path))
        seen = set()
        for event in offers:
            if (
                event["group"] != g
                or event["case"] != c
                or event["method"] != "alternate"
            ):
                continue
            (t,) = panel.names(panel.structural(event["path"]))
            if t in seen or t in merged:
                continue
            seen.add(t)
            job = jobs[g, c, event["job"]]
            diff = int(event["literal"]) - int(event["chart_before"])
            output.append(
                {
                    "group": g,
                    "case": c,
                    "job": event["job"],
                    "lane": event["lane"],
                    "lower_than_local": int(int(event["literal"]) < int(job["before"])),
                    "relative_to_shared": "better"
                    if diff < 0
                    else "tie"
                    if diff == 0
                    else "worse",
                    "outside4": int(diff > 4),
                    "chart_gain": int(event["chart_before"]) - int(event["settled"]),
                }
            )
        require(len(seen) == int(r["exclusive"]), "incorrect exclusivity")
    path = root / "grade/exclusive.tsv"
    table(path, output, check=check or path.exists())


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.check)
