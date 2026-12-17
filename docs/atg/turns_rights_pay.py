"""Preserve the original search position across a strict relabeling admission."""

import argparse
from collections import defaultdict
from pathlib import Path

from cursors_rights_bridge_run import (
    command,
    digest,
    invoke,
    publications,
    read_rows,
    require,
    seal,
    sources,
    table,
    verify_pins,
    workers,
)
from turns_rights import previous


def run(archive, cpus, check):
    root = archive / "rights/bridge"
    lock = root / "menu.json"
    verify_pins(lock)
    pre = archive / "release/cursor"
    exe = pre / "bin/larch3"
    files = [
        Path(__file__).resolve(),
        lock,
        exe,
        pre / "share/larch3/larch3_joint_replay.py",
    ]
    seal(root / "launch.json", files, check)
    index = sources(previous(archive))
    groups = defaultdict(list)
    for r in read_rows(root / "donors.tsv"):
        groups[r["id"]].append(r)
    tasks = []
    for key, records in sorted(groups.items()):
        arms = ["plain", "original", "repair"]
        if int(records[0]["jobs"]) < 8:
            arms.extend(["pinned", "hold"])
        tasks.extend((key, arm) for arm in arms)

    def pay(task, cpu):
        key, arm = task
        records = groups[key]
        first = records[0]
        group, c, m, n = [first[k] for k in ("group", "case", "method", "jobs")]
        base, broad = index[group, c]
        folder = root / "runs" / key / arm
        rounds = (8 - int(n)) // 2
        cmd = command(exe, broad, first["checkpoint"], folder, rounds)
        cmd[cmd.index("--verify-work") + 1] = 59_000_000
        cmd += ["--verify-total-work", 60_000_000]
        with_cursor = arm in ("pinned", "hold")
        with_repair = arm in ("repair", "hold")
        field = "donor" if with_repair else "original" if arm == "original" else ""
        if field:
            for entry in records:
                cmd += ["--donor", entry[field]]
        start = Path(first["checkpoint"]) / "witness.pb"
        if with_cursor:
            cmd += ["--cursor", start]
        stats, steps = invoke(pre, folder, cmd, base, cpu, check)
        donor_count = len(records) if field else 0
        require(
            steps[0]["total"] == int(first["before"])
            and len(steps) == 1 + rounds + donor_count
            and steps[-1]["jobs"] == 2 * rounds,
            "truncated",
        )
        if with_cursor:
            require(
                digest(start) == digest(folder / "run/cursor-000000.pb"),
                "changed cursor",
            )
        expected = int(first["forecast"] if with_repair else first["before"])
        accepted = 0
        for i in range(donor_count):
            require(
                digest(folder / f"run/donor-{i:06d}.pb")
                == digest(Path(records[i][field])),
                "donor",
            )
            accepted += steps[i + 1]["accepted"]
            if with_repair:
                require(
                    steps[i + 1]["offered_total"] == int(records[i]["literal"]),
                    "literal",
                )
        require(steps[donor_count]["total"] == expected, "incorrect price")
        publications(folder, stats["receipt"], stats["work"])
        print(key, arm, expected, steps[-1]["total"], flush=True)
        return {
            "id": key,
            "group": group,
            "case": c,
            "method": m,
            "jobs": n,
            "arm": arm,
            "before": first["before"],
            "accepted": accepted,
            "delivery": expected,
            "final": steps[-1]["total"],
            **stats,
        }

    output = root / "receipts.tsv"
    table(output, workers(tasks, cpus, pay), check=check or output.exists())
    seal(root / "finished.json", [root / "launch.json", output], check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--cpus", default="12,13")
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), [int(x) for x in args.cpus.split(",")], args.check)
