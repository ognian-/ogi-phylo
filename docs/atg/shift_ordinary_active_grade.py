"""Was the alternative used as the new active topology and did it change later gains?"""

import argparse
from pathlib import Path

from construct_panel_donors import seal
from frontier_actions import digest, ledger, read, require, table
from shift_ordinary import INTERVALS
from shift_ordinary_compare import arm
from survive_predict import read_rows


def main(q, check):
    root = q / "ordinary/matched"
    base = root / "active"
    files = [
        Path(__file__),
        Path(__file__).with_name("shift_ordinary_compare.py"),
        base / "start.json",
    ]
    for path, code in read(base / "start.json").items():
        require(digest(Path(path)) == code, "changed sensitivity")
    controls = {
        r["case"]: r for r in read_rows(root / "summary.tsv") if r["mode"] == "ordinary"
    }
    rows = []
    jobs = []
    for owner in read_rows(INTERVALS):
        case = owner["case"]
        c = controls[case]
        a, aj = arm(root, owner, "active")
        r = base / case / "run"
        source = ledger(root / "ordinary" / case / "run")[0]
        switched = ledger(r)
        require(
            switched[0]["kind"] == source["kind"] == "founder"
            and switched[1]["kind"] == "checked",
            "missing profile",
        )
        require(
            digest(r / "source.pb")
            == digest(root / "neutral" / case / "run/construct-000000.pb"),
            "changed donor",
        )
        a.update(
            {
                "distinct_start": int(
                    switched[0]["topology_sha256"] != source["topology_sha256"]
                ),
                "preserved_topology": int(
                    switched[0]["topology_sha256"] == switched[1]["topology_sha256"]
                ),
                "producer_delta": a["producer_work"] - int(c["producer_work"]),
                "vs_control": int(c["total"]) - a["total"],
                "floor_delta": a["floor"] - int(c["floor"])
                if a["floor"] is not None and c["floor"]
                else None,
                "retained": max(int(owner["lower"]), a["floor"] or int(owner["lower"])),
            }
        )
        require(a["retained"] <= a["total"], "crossed bracket")
        rows.append(a)
        jobs.extend(aj)
        print(
            case,
            a["distinct_start"],
            a["preserved_topology"],
            a["vs_control"],
            a["floor_delta"],
            a["producer_delta"],
        )
    for name, data in (("summary", rows), ("jobs", jobs)):
        path = base / (name + ".tsv")
        table(path, data, check=check or path.exists())
        files.append(path)
    seal(base / "grade.json", files, check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    main(args.archive.resolve(), args.check)
