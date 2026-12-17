"""Pay paired trajectory checks after the same admitted grammar."""

import argparse
from pathlib import Path

from construct_panel_donors import lanes, seal
from cursors_signal import BASE, require
from foundry_schedule import request
from frontier_actions import digest, read, table
from preserve_rights_open import invoke
from survive_predict import read_rows


def pay(root, r, cpu, check):
    case, arm = r["case"], r["arm"]
    base = root / "signal" / "paid" / case / arm
    origin = root.parent / BASE
    install = origin / "release/final"
    exe = install / "bin/larch3"
    initial = origin / "integrated" / case / "run"
    prior = initial / "grammar-000002"
    src = root.parent / "atg-foundry.uqqJNBeF/history/inputs" / (case + ".pb")
    outcome = read(initial / "RESULT.json")
    owner = {
        "reference": outcome["reference_sha256"],
        "alignment": outcome["observations_sha256"],
    }
    cmd = request(exe, src, base, "early5", prior)
    cmd[cmd.index("--seed") + 1] = 788039
    cmd[cmd.index("--rounds") + 1] = 4
    cmd.extend(["--donor", r["donor"]])
    require(digest(Path(r["donor"])) == r["sha256"], "changed proposal")
    audit, steps = invoke(install, base, cmd, owner, cpu, check)
    require(
        len(steps) == 6
        and steps[1]["accepted"]
        and steps[1]["offered_total"] == int(r["price"]),
        "offer",
    )
    require(
        digest(base / "run/donor-000000.pb") == r["sha256"] and steps[-1]["jobs"] == 8,
        "paid trajectory",
    )
    result = dict(
        case=case,
        arm=arm,
        literal=steps[0]["total"],
        offer=int(r["price"]),
        admission=steps[1]["total"],
        **{f"job{e['jobs']}": e["total"] for e in steps[2:]},
        **audit,
    )
    print(case, arm, *[s["total"] for s in steps], audit["work"], flush=True)
    return result


def run(root, check):
    base = root / "signal"
    origin = root.parent / BASE
    inputs = read_rows(base / "native.tsv")
    active = {
        r["case"]
        for r in inputs
        if any(z["case"] == r["case"] and z["price"] != r["price"] for z in inputs)
    }
    cases = sorted(active, key=lambda c: (c in ["d3", "d4"], c))
    tasks = [r for c in cases for r in inputs if r["case"] == c]
    pins = [
        Path(__file__).resolve(),
        base / "native.json",
        base / "native.tsv",
        origin / "release/final/bin/larch3",
        origin / "release/final/share/larch3/larch3_joint_replay.py",
    ]
    for c in cases:
        for name in ("source.pb", "witness.pb", "COMMIT.txt"):
            pins.append(origin / "integrated" / c / "run/grammar-000002" / name)
    seal(base / "trials.json", pins, check or (base / "trials.json").exists())
    rows = lanes(tasks, [7, 8], lambda r, cpu: pay(root, r, cpu, check))
    path = base / "paid.tsv"
    table(path, rows, check=check or path.exists())


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.check)
