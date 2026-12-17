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


def run(archive, cpus, check):
    root = archive / "rights/bridge"
    lock = root / "finished.json"
    verify_pins(lock)
    verify_pins(root / "menu.json")
    pre = archive / "release/cursor"
    exe = pre / "bin/larch3"
    files = [
        Path(__file__).resolve(),
        lock,
        exe,
        pre / "share/larch3/larch3_joint_replay.py",
    ]
    seal(root / "hold.json", files, check)
    index = sources(archive)
    groups = defaultdict(list)
    for r in read_rows(root / "offers.tsv"):
        if int(r["jobs"]) < 8:
            groups[tuple(r[k] for k in ("group", "case", "method", "jobs"))].append(r)
    tasks = [(k, arm) for k in sorted(groups) for arm in ("donor", "none")]

    def pay(task, cpu):
        key, arm = task
        group, c, m, n = key
        records = groups[key]
        first = records[0]
        base, broad = index[group, c]
        folder = root / "hold" / group / c / m / n / arm
        rounds = (8 - int(n)) // 2
        cmd = command(exe, broad, first["checkpoint"], folder, rounds)
        cmd[cmd.index("--verify-work") + 1] = 59_000_000
        cmd += ["--verify-total-work", 60_000_000]
        if arm == "donor":
            for entry in records:
                cmd += ["--donor", entry[arm]]
        start = Path(first["checkpoint"]) / "witness.pb"
        cmd += ["--cursor", start]
        stats, steps = invoke(pre, folder, cmd, base, cpu, check)
        donor_count = len(records) if arm == "donor" else 0
        require(
            steps[0]["total"] == int(first["before"])
            and len(steps) == 1 + rounds + donor_count
            and steps[-1]["jobs"] == 2 * rounds,
            "truncated",
        )
        require(
            digest(start) == digest(folder / "run/cursor-000000.pb"), "changed cursor"
        )
        expected = int(first["goal"] if arm == "donor" else first["before"])
        accepted = 0
        for i in range(donor_count):
            require(
                digest(folder / f"run/donor-{i:06d}.pb")
                == digest(Path(records[i][arm])),
                "donor",
            )
            accepted += steps[i + 1]["accepted"]
        require(steps[donor_count]["total"] == expected, "incorrect price")
        publications(folder, stats["receipt"], stats["work"])
        print(*key, arm, expected, steps[-1]["total"], flush=True)
        return {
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

    output = root / "pinned.tsv"
    table(output, workers(tasks, cpus, pay), check=check or output.exists())
    seal(root / "hold-finished.json", [root / "hold.json", output], check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--cpus", default="5,6")
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), [int(x) for x in args.cpus.split(",")], args.check)
