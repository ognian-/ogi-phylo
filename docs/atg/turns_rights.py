"""Pay controlled two-position continuations on the fixed 23-founder challenge panel."""

import argparse
from pathlib import Path
from unittest.mock import patch

import cursors_rights_run as old
from cursors_rights import digest, read_rows, require, seal, table, verify_pins
from cursors_rights_plan import arguments as launch

PREVIOUS = "atg-cursors.dIplKHsI"
METHODS = {"merged": ("", "")}
for direction, cursors in [("", "ab"), ("_reverse", "ba")]:
    for policy in ("alternate", "race", "gain"):
        METHODS[policy + direction] = (cursors, policy)
EXTRA = {
    f"plan_{stem}": ("ab", stem)
    for stem in ("0100", "0110", "0111", "1000", "1001", "1011")
}


def arguments(exe, row, folder, rounds):
    cmd = launch(exe, row, folder, rounds)
    policy = row["policy"]
    if policy:
        cmd += ["--cursor-plan" if policy.isdigit() else "--cursor-policy", policy]
    return cmd


def choose(policy, i, prices, gains):
    if policy.isdigit():
        return int(policy[i])
    require(policy in ("alternate", "race", "gain"), "policy")
    if i < 2 or policy == "alternate":
        return i % 2
    return min(
        (0, 1), key=lambda j: max(0, prices[j] - (gains[j] if policy == "gain" else 0))
    )


def previous(archive):
    return archive.parent / PREVIOUS


def run(archive, cpus, pilot, extra, check):
    root = archive / "rights"
    base = root / "pilot" if pilot else root / "extra" if extra else root
    base.mkdir(exist_ok=True)
    source = previous(archive)
    prior = source / "rights"
    owners = old.sources(source)
    pre = archive / "release/cursor"
    locks = [
        prior / s for s in ("candidates.json", "cursor-lock.json", "grade/audit.json")
    ]
    for item in locks:
        verify_pins(item)
    files = [
        *locks,
        root / "plan.json",
        Path(__file__).resolve(),
        Path(old.__file__).resolve(),
        pre / "bin/larch3",
        pre / "share/larch3/larch3_joint_replay.py",
    ]
    rows = read_rows(prior / "active.tsv")
    if pilot:
        rows = [r for r in rows if r["case"] == "test-020" and r["group"] == "prior"]
    targets = EXTRA if extra else METHODS
    jobs = [
        {**r, "method": m, "cursors": cur, "admit": "ab", "policy": policy}
        for r in sorted(rows, key=lambda x: x["group"])
        for m, (cur, policy) in targets.items()
    ]
    schedule = base / "schedule.tsv"
    table(schedule, jobs, check=check or schedule.exists())
    seal(base / "dispatch.json", [*files, schedule], check)

    def pay(row, cpu):
        return old.simulate(
            pre, base, row, 4, owners[row["group"], row["case"]], cpu, check
        )

    with patch.object(old, "arguments", arguments):
        output = old.workers(jobs, cpus, pay)
    path = base / "native.tsv"
    table(path, output, check=check or path.exists())
    seal(base / "finished.json", [base / "dispatch.json", path], check)
    print("done", len(output), digest(path))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--cpus", default="12,13")
    switch = cli.add_mutually_exclusive_group()
    switch.add_argument("--pilot", action="store_true")
    switch.add_argument("--extra", action="store_true")
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(
        args.archive.resolve(),
        [int(x) for x in args.cpus.split(",")],
        args.pilot,
        args.extra,
        args.check,
    )
