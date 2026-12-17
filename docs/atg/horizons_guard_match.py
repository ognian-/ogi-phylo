"""Audit cumulative work and compare endpoints at each pair's smaller realized charge."""

import argparse
from pathlib import Path

import numpy as np
from alternatives_rights import read_rows, verify_pins
from frontier_actions import ledger, require
from horizons_guard_open import SEED
from horizons_panel_live import schedule
from reversals_panel_grade import endpoint, frontier, interval
from stitches_rights import collection, owner, save


def append(trail, run, end):
    baseline, score, floor = trail[-1]
    require(int(end["over"]) == 0, "extra planning payment")
    if end["proposal"]:
        used = baseline
        for e in ledger(run):
            if e["event"] == "commit":
                used = baseline + e["online_used"]
                score = min(score, e["total"])
            elif e["event"] == "proof":
                used += e["work"] + e["verify_work"] + e["guide_work"]
                if e["verified"]:
                    floor = max(floor, e["lower_bound"])
            else:
                continue
            require(used >= trail[-1][0] and floor <= score, "settlement")
            trail.append((used, score, floor))
    require(
        trail[-1] == tuple(int(end[k]) for k in ("total", "price", "floor")), "endpoint"
    )
    return trail


def run(root, check):
    verify_pins(root / "export.json")
    plans, (starts, tbr, labels) = schedule(root)
    plans = {(owner(p), p["policy"]): p for p in plans}
    paths = {}
    for method in ("half", "review", "tbr24"):
        for k, r in collection(root, method).items():
            info = {
                "start_floor": int(starts[k]["lower"] or 0),
                "tbr_floor": max(
                    int(tbr[k]["lower"] or 0),
                    int(labels[k]["lower"] or 0) if method != "tbr24" else 0,
                ),
            }
            plan = plans[k, "tbr24" if method == "tbr24" else "0100"]
            paths[k, method] = frontier(plan, r, info)
    for r in read_rows(root / "exports.tsv"):
        g, c = k = owner(r)
        mode = r["mode"]
        original = "half" if mode == "positions" else mode
        folder = root / "export" / mode / g / c / "run"
        paths[k, mode + "+"] = append(paths[k, original].copy(), folder, r)
    effects = []
    for group, n in (("base", 64), ("multi", 16)):
        draws = np.random.default_rng(SEED).integers(0, n, (5000, n))
        keys = sorted(k for k in starts if k[0] == group)
        require(len(keys) == n, "roster")
        for a, b in (
            ("half", "review"),
            ("review", "tbr24"),
            ("positions+", "review"),
            ("review+", "tbr24+"),
            ("half+", "tbr24+"),
            ("half+", "review+"),
            ("review+", "review"),
            ("tbr24+", "tbr24"),
            ("half+", "half"),
        ):
            pairs = [(paths[k, a], paths[k, b]) for k in keys]
            for at in ("cap", "matched"):
                ends = [
                    (x[-1], y[-1])
                    if at == "cap"
                    else tuple(endpoint(t, min(x[-1][0], y[-1][0])) for t in (x, y))
                    for x, y in pairs
                ]
                result = interval([y[1] - x[1] for x, y in ends], draws)
                effects.append(
                    {
                        "group": group,
                        "method": a,
                        "vs": b,
                        "at": at,
                        **result,
                        "lower_delta": sum(x[2] - y[2] for x, y in ends),
                        "extra_work": sum(x[0] - y[0] for x, y in ends),
                    }
                )
    save(root / "matched.tsv", effects, check)
    print((root / "matched.tsv").read_text())


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve() / "guard", args.check)
