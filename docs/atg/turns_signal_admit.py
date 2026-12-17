"""Replay a strict TBR proposal against its previous historical source."""

import argparse
from pathlib import Path

from frontier_actions import digest, require, table
from preserve_rights_open import invoke
from survive_predict import read_rows


def replay(root, case, name, cpu, check):
    parent = next(
        r
        for r in read_rows(Path(__file__).with_name("cursors_intervals.tsv"))
        if r["case"] == case
    )
    owner = {
        "reference": parent["reference_sha256"],
        "alignment": parent["observations_sha256"],
    }
    src = root.parent / parent["tree_owner"] / "source.pb"
    path = root / "signal" / name / case / "winner.pb"
    folder = root / "signal" / name / case / "admission"
    pre = root / "release/cursor"
    cmd = [
        pre / "bin/larch3",
        "joint",
        "--shared-grammar",
        "--source",
        src,
        "--out",
        folder / "run",
        "--donor",
        path,
        "--unguided",
        "--rounds",
        0,
        "--proof-candidates",
        0,
        "--proof-work",
        128000,
        "--proof-total-work",
        128000,
        "--proof-preflight",
        "--verify-work",
        1000000,
        "--seed",
        788039,
    ]
    audit, steps = invoke(pre, folder, cmd, owner, cpu, check)
    require(
        steps[0]["total"] == int(parent["upper"])
        and steps[1]["accepted"]
        and digest(path) == digest(folder / "run/donor-000000.pb"),
        "admission",
    )
    row = dict(
        case=case,
        opening=steps[0]["total"],
        offer=steps[1]["offered_total"],
        total=steps[1]["total"],
        ua=steps[1]["ua"],
        owner=digest(path),
        **audit,
    )
    dest = folder / "transfer.tsv"
    table(dest, [row], check=check or dest.exists())
    print(row, flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("case")
    cli.add_argument("--label", default="tbr-trials")
    cli.add_argument("--cpu", type=int, default=15)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    replay(args.archive.resolve(), args.case, args.label, args.cpu, args.check)
