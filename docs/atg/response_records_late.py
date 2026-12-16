"""One more short C3-only or C3/G4 pass after the matched older v2 starts."""

import argparse
import csv
from pathlib import Path

import flow_records as history
import response_records as paired
from flow_records import read, require, sha


def run(archive, out, binary):
    control = archive / Path(paired.prior.ROOT).parent / "final"
    raw = read(control / "repeated.tsv", paired.CONTROLS)
    pins = {
        row["case"]: row
        for row in csv.DictReader(raw.decode().splitlines(), delimiter="\t")
        if row["phase"] == "cold"
    }
    raw = read(Path(__file__).with_name("diverge_intervals.tsv"), paired.HISTORY)
    specs = list(csv.DictReader(raw.decode().splitlines(), delimiter="\t"))
    (out / "logs").mkdir(parents=True)
    pin = sha(binary.read_bytes())
    key = str(out.relative_to(archive)) if out.is_relative_to(archive) else "."
    baselines = {}
    evidence = []
    checks = []
    for spec in specs:
        case = spec["case"]
        if case not in pins:
            continue
        owner = str((control / "fresh/cold" / case).relative_to(archive))
        check = history.verify(
            archive,
            binary,
            out,
            spec,
            owner,
            spec["lower_source_file_sha256"],
            pins[case]["proof_sha256"],
        )
        require(check["lower"] == int(pins[case]["lower"]), owner)
        baselines[owner] = check
        for mode in ("control", "tips7"):
            row, receipt = paired.one(
                archive,
                binary,
                out,
                key,
                spec,
                "late",
                mode,
                None,
                baselines,
                restart=owner,
            )
            row["previous_work"] = int(pins[case]["incremental"])
            row["combined_work"] = row["previous_work"] + row["work"]
            evidence.append(row)
            if receipt:
                checks.append(receipt)
    fields = dict.fromkeys(k for row in evidence for k in row)
    paired.table(out / "trials.tsv", [{**fields, **r} for r in evidence])
    paired.table(out / "receipts.tsv", [*baselines.values(), *checks])
    read(binary, pin)
    (out / "run.json").write_bytes(
        paired.encode(
            {"binary": pin, "controls": paired.CONTROLS, "files": paired.inventory(out)}
        )
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("--binary", type=Path, required=True)
    args = cli.parse_args()
    args.out.mkdir(parents=True)
    run(args.archive.resolve(), args.out.resolve(), args.binary.resolve())
