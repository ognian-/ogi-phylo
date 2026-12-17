"""Admit simultaneous d10 endpoints into the literal post-search grammars."""

import argparse
from pathlib import Path

from construct_panel_donors import lanes
from cursors_signal import BASE, require
from frontier_actions import digest, read, table
from preserve_rights_open import invoke


def admit(root, arm, cpu, check):
    pre = root.parent / BASE / "release/final"
    base = root / "signal"
    branch = base / "paid/d10" / arm / "run"
    admission = base / "spr/admit" / arm
    origin = read(branch / "RESULT.json")
    owner = {
        "reference": origin["reference_sha256"],
        "alignment": origin["observations_sha256"],
    }
    src = root.parent / "atg-foundry.uqqJNBeF/history/inputs/d10.pb"
    names = list(dict.fromkeys([arm, "prefix", "direct", "size", "near"]))
    cmd = [
        pre / "bin/larch3",
        "joint",
        "--shared-grammar",
        "--source",
        src,
        "--grammar-snapshot",
        branch / "search-000003",
        "--out",
        admission / "run",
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
    for name in names:
        cmd.extend(["--donor", base / "spr" / (name + ".pb")])
    audit, steps = invoke(pre, admission, cmd, owner, cpu, check)
    require(
        steps[0]["total"] == origin["grammar"]["total"] and len(steps) == 5, "receipt"
    )
    rows = []
    for i, name in enumerate(names):
        e = steps[i + 1]
        sha = digest(base / "spr" / (name + ".pb"))
        require(
            e["offered_total"] == 629
            and sha == digest(admission / "run" / f"donor-{i:06d}.pb"),
            "wrong transfer",
        )
        rows.append(
            dict(
                arm=arm,
                order=i,
                name=name,
                opening=steps[0]["total"],
                offer=e["offered_total"],
                accepted=int(e["accepted"]),
                chart=e["total"],
                sha256=sha,
                **audit,
            )
        )
    return rows


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    root = args.archive.resolve()
    rows = lanes(
        ["prefix", "direct", "size"],
        [7, 8],
        lambda arm, cpu: admit(root, arm, cpu, args.check),
    )
    path = root / "signal/spr/admit.tsv"
    table(path, [r for group in rows for r in group], check=args.check or path.exists())
