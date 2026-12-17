"""Paired branch pricing including the final 83 leaves unseen by the search."""

import json
from argparse import ArgumentParser
from pathlib import Path

from construct_records import require


def compare(before, after):
    require(len(before) == len(after) == 467, "fixed slate")
    for s, t in [(0, 384), (384, 467), (0, 467)]:
        delta = []
        for a, b in zip(before[s:t], after[s:t]):
            require(
                (a["route"], a["prior"]) == (b["route"], b["prior"]),
                "different parents",
            )
            delta.append((b["trial"] - a["trial"]) / 10**11)
        print(
            s,
            t,
            sum(d > 1.0e-6 for d in delta),
            sum(d < -1.0e-6 for d in delta),
            sum(delta) / len(delta),
            min(delta),
            max(delta),
        )


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    cli.add_argument("path", type=Path)
    p = cli.parse_args().path
    ctrl, full = [
        json.loads((p / f"{name}.info").read_bytes()) for name in ["ctrl", "full"]
    ]
    require(full["report"]["rows"] == ctrl["report"]["rows"] + 1941, "candidate rows")
    compare(ctrl["scores"], full["scores"])
