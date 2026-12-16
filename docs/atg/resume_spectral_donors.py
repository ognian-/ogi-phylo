"""Price literal alternatives on committed prefixes without opening suffixes."""

import argparse
from pathlib import Path
from tempfile import TemporaryDirectory

from construct_panel_donors import lanes
from frontier_actions import digest, require, table
from geo_actions import affinity
from resume_spectral_data import ACTIVE, ALL
from shift_windows import run
from survive_predict import read_rows


def propose(q, entry, check):
    root = q / "spectral"
    case = entry["case"]
    exe = q / "active-build/install/bin/larch3"
    witness = Path(entry["snapshot"]) / "witness.pb"
    require(digest(witness) == entry["literal"], "prefix mismatch")
    folder = root / "offers" / case
    if not check:
        folder.mkdir(parents=True)
    records = []
    neutral = None
    for m in ALL:
        mode = ACTIVE.get(m, m)
        source = neutral if m in ACTIVE else witness
        file = folder / (m + ".pb")
        with TemporaryDirectory() as temp:
            path = Path(temp) / file.name if check else file
            r = run(q, source, mode, path, exe)
            require(
                (digest(file) if file.exists() else "") == r["donor"], "proposal drift"
            )
        donor = file if r["donor"] else source
        if m == "neutral":
            neutral = donor
        paid = int(r["work"]) + (records[0]["work"] if m in ACTIVE else 0)
        records.append(
            {
                "case": case,
                "method": m,
                "status": r["status"],
                "price": int(r["terminal"]),
                "donor": str(donor),
                "sha": digest(donor),
                "work": paid,
                "single": int(r["work"]),
                "scans": r["scans"],
                "source": str(source),
                "mode": mode,
                "exe": digest(exe),
            }
        )
    return records


def collect(q, cpus, check):
    rows = read_rows(q / "policy/roster.tsv")
    groups = lanes(rows, cpus, lambda row, cpu: propose(q, row, check))
    path = q / "spectral/donors.tsv"
    table(path, [r for group in groups for r in group], check=check)
    print(digest(path))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--cpus", required=True)
    args = cli.parse_args()
    collect(args.archive.resolve(), affinity(args.cpus), args.check)
