"""Prespecify the NNI cursor arms and common work policy before native trials."""

import argparse
from pathlib import Path

from alternatives_rights import command
from cursors_rights import OLD, read_rows, require, seal, table, verify_pins

# AB in the first component denotes common admission order. In the second
# component it denotes the alternating input positions, two jobs per turn.
ARMS = {
    "merged": ("ab", ""),
    "alternate": ("ab", "ab"),
    "reverse": ("ab", "ba"),
    "pinned_a": ("ab", "a"),
    "pinned_b": ("ab", "b"),
    "solo_a": ("a", "a"),
    "solo_b": ("b", "b"),
    "ordinary_a": ("a", ""),
    "ordinary_b": ("b", ""),
}
SPLIT = ("independent", "race")
HORIZONS = (2, 4, 8)
CAPS = (64, 128, 256, 512)


def arguments(exe, row, folder, rounds=4):
    cmd = command(exe, row, row["snapshot"], folder, rounds)
    cmd[cmd.index("--verify-work") + 1] = 59_000_000
    cmd += ["--verify-total-work", 60_000_000]
    for key in row["admit"]:
        cmd += ["--donor", row[key]]
    for key in row["cursors"]:
        cmd += ["--cursor", row[key]]
    return cmd


def race_policy(first, second):
    return "a" if first <= second else "b"


def owner(archive, group):
    require(group in ("prior", "fresh"), "unknown panel")
    return archive if group == "fresh" else archive.parent / OLD


def plan(archive, check):
    root = archive / "rights"
    verify_pins(root / "candidates.json")
    rows = read_rows(root / "active.tsv")
    assignments = [
        {**r, "method": m, "admit": a, "cursors": s}
        for r in rows
        for m, (a, s) in ARMS.items()
    ]
    output = root / "schedule.tsv"
    table(output, assignments, check=check or output.exists())
    script = Path(__file__).resolve()
    seal(
        root / "cursor-lock.json",
        [
            root / "candidates.json",
            root / "design.json",
            script,
            script.with_name("alternatives_rights.py"),
            output,
        ],
        check,
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    plan(args.archive.resolve(), args.check)
