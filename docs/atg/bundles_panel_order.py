"""Explore all 24 fixed prefix orders without changing any forecast or suffix."""

import argparse
from collections import defaultdict
from itertools import permutations
from pathlib import Path

from bundles_panel_starts import ARMS, CAPS, METHODS
from construct_panel_donors import seal
from frontier_actions import require, table
from reach_panel_runs import pin
from response_schedule_lock import tariff
from survive_predict import read_rows


def prefix_score(spec, arms, states, cap, fee):
    """Stop at a partial restart. Later prefixes can never become affordable."""
    cost = int(spec["work"]) + fee
    score = int(spec["admission"])
    jobs = 0
    for a in arms:
        current = states[spec["case"], a]
        for r in current:
            if cost + int(r["work"]) > cap:
                return score, jobs
            score = min(score, int(r["price"]))
        cost += int(current[-1]["work"])
        jobs += int(current[-1]["jobs"])
    return None


def run(q, check):
    root = q / "panel"
    pin(root / "grade.json")
    states = defaultdict(list)
    for r in read_rows(root / "checkpoints.tsv"):
        if r["segment"] == "step0":
            states[r["case"], r["arm"]].append(r)
    specs = read_rows(root / "roster.tsv")
    menu = {
        r["case"]: tariff(int(r["process_ns"]))
        for r in read_rows(q / "paired/cost.tsv")
    }
    results = {(r["case"], r["method"]): r for r in read_rows(root / "results.tsv")}
    out = []
    for arms in permutations(ARMS):
        for cap in CAPS:
            for clock in ("score", "planned"):
                label = clock + str(cap)
                values = {m: 0 for m in METHODS}
                partial = 0
                paid_jobs = 0
                for s in specs:
                    c = s["case"]
                    state = prefix_score(
                        s,
                        arms,
                        states,
                        cap * 1_000_000,
                        menu[c] if clock == "planned" else 0,
                    )
                    if state:
                        partial += 1
                        paid_jobs += state[1]
                    else:
                        paid_jobs += 8
                    for method in METHODS:
                        original = int(results[c, method][label])
                        value = state[0] if state else original
                        if arms == ARMS:
                            require(value == original, "reference order mismatch")
                        values[method] += value
                out.append(
                    {
                        "order": ",".join(arms),
                        "cap": cap,
                        "clock": clock,
                        "incomplete": partial,
                        "prefix_jobs": paid_jobs,
                        **values,
                    }
                )
    path = root / "order.tsv"
    table(path, out, check=check or path.exists())
    seal(
        root / "order.json",
        [root / "grade.json", q / "paired/cost.tsv", Path(__file__), path],
        check,
    )


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("q", type=Path)
    p.add_argument("--check", action="store_true")
    a = p.parse_args()
    run(a.q.resolve(), a.check)
