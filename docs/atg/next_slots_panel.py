"""Offline cross-check for the native slot observation on a frozen action panel."""

import argparse
import re
import subprocess
from pathlib import Path

from frontier_actions import digest, read, require


def extract(q, exe):
    plan = q / "fresh/actions/held/PLAN.json"
    freeze = read(q / "policy/freeze.json")
    require(digest(plan) == freeze["inputs"][str(plan)], "plan changed")
    jobs = read(plan)["jobs"]
    rows = ["case\tcandidate_id\tslot_signal\twork"]
    for case in freeze["cases"]:
        for name in freeze["actions"]:
            job = jobs[f"{case}/{name}"]
            paths = [*job["prefix"], *job["actions"], job["next"]]
            result = subprocess.run(
                [exe, "joint", "--slot-signal", *paths],
                capture_output=True,
                text=True,
                timeout=10,
                check=True,
            )
            match = re.search(r"slot_signal=(\d+) work=(\d+)", result.stdout)
            require(match and int(match[1]) and int(match[2]), "invalid signal")
            rows.append(f"{case}\t{name}\t{match[1]}\t{match[2]}")
    return "\n".join(rows) + "\n"


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("exe", type=Path)
    args = cli.parse_args()
    print(extract(args.archive.resolve(), args.exe.resolve()), end="")
