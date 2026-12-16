"""Audit the plateau cursor, including neutral publications between jobs of a slice."""

import argparse
from pathlib import Path
from unittest.mock import patch

import active_panel_audit as audit
from construct_panel_donors import seal
from frontier_actions import require
from shift_policy_audit import menu

ORIGINAL = audit.inspect


def clock(arm, steps):
    order = menu(arm)
    index = 0
    for i, job in enumerate(steps):
        if i:
            before = steps[i - 1]
            changed = before["generation"] != job["generation"]
            improved = before["input_TOTAL"] > job["input_TOTAL"]
            require(not improved or changed, "strict change without new generation")
            if changed and (improved or i % 2 == 0):
                index = 0
            elif changed:
                # The native inner loop advances after a tied admission in
                # job one. Generation is rechecked on re-entry to that loop.
                require(
                    before["offers"] and before["input_TOTAL"] == job["input_TOTAL"],
                    "unmatched neutral continuation",
                )
        require(
            index < len(order) and order[index] == job["kind"] + str(job["depth"]),
            "wrong plateau cursor",
        )
        index += 1


def inspect(packet):
    with patch.object(audit.audit, "check_clock", clock):
        entry, rows = ORIGINAL(packet)
    for a, b in zip(rows[::2], rows[1::2], strict=True):
        if a["generation"] != b["generation"]:
            require(
                a["accepted"] and a["end"] == b["before"],
                "unmatched settlement during slice",
            )
    return entry, rows


def main(u, workers, check):
    def commit(file, paths, flag):
        if file.name == "audit.json":
            paths = [*paths, Path(__file__)]
        seal(file, paths, flag)

    with patch.multiple(audit, inspect=inspect, seal=commit):
        audit.main(u, workers, check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--workers", type=int, default=4)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    main(args.archive.resolve(), args.workers, args.check)
