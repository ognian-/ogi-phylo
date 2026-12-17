"""Repeat the full reserve panel with the locked release and current challenger controls."""

import argparse
from pathlib import Path
from unittest.mock import patch

import alternatives_panel_runs as prior
from construct_panel_donors import seal
from cursors_panel_generate import OLD
from cursors_panel_plan import ARMS, CAPS, CASES, METHODS
from frontier_actions import require
from geo_actions import affinity
from survive_predict import read_rows


def choices(q):
    prices = {
        (r["case"], r["arm"]): int(r["score"])
        for r in read_rows(q / "panel/prefix.tsv")
    }
    selected = {}
    for r in read_rows(q / "race/decisions.tsv"):
        c, m, k = r["case"], r["method"], int(r["cap"])
        key = c, m, k
        prefix = tuple(r["prefix"].split(","))
        pair = tuple(r["continuation"].split(","))
        require(prefix == (ARMS[:1] if m == "single" else ARMS), "incorrect opening")
        rank = tuple(sorted(prefix, key=lambda a: (prices[c, a], a)))
        require(
            key not in selected
            and pair[0] == r["incumbent"] == rank[0]
            and 1 <= len(set(pair)) == len(pair) <= 2
            and set(pair).issubset(prefix)
            and r["parent"] == (pair[1] if len(pair) == 2 else ""),
            "invalid survivors",
        )
        if m in ("single", "leader"):
            require(len(pair) == 1, "wrong single control")
        selected[key] = prefix, pair
    require(
        set(selected) == {(c, m, k) for c in CASES for m in METHODS for k in CAPS},
        "decision coverage",
    )
    return selected


def launch(q, label, cpus, check):
    root = q.parent / OLD / "release"
    original = prior.reserve.reserve

    def release(folder, args, cpu, name, codes, check):
        cmd = [
            root / "final" / p.relative_to(root / "install")
            if isinstance(p, Path) and p.is_relative_to(root / "install")
            else p
            for p in args
        ]
        return original(folder, cmd, cpu, name, codes, check)

    def lock(path, files, check):
        seal(path, [*files, Path(__file__)], check)

    with (
        patch.object(prior, "OLD", OLD),
        patch.object(prior, "choices", choices),
        patch.object(prior, "seal", lock),
        patch.object(prior.reserve, "reserve", release),
    ):
        prior.launch(q, label, cpus, check)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("q", type=Path)
    p.add_argument("label", choices=["prefix", "suffix"])
    p.add_argument("--cpus", default="0,1,2,3")
    p.add_argument("--check", action="store_true")
    args = p.parse_args()
    launch(args.q.resolve(), args.label, affinity(args.cpus), args.check)
