"""Reconcile the reserve controls on all budgets, prepaying measured planning fees."""

import argparse
from pathlib import Path
from unittest.mock import patch

import alternatives_panel_grade as grade
from alternatives_panel_pay import assemble
from construct_panel_donors import seal
from cursors_panel_plan import CASES, METHODS, SEED
from cursors_panel_runs import choices
from frontier_actions import read


def run(q, check):
    fit = round(read(q / "race/cost.json")["cpu_s"] * 1e9 / len(CASES))

    def prepay(spec, lookup, menu, ignored, prefix, suffix, initial):
        quote = fit if prefix != ("none",) else 0
        calls, bill = assemble(spec, lookup, menu + quote, 0, prefix, suffix, initial)
        return calls, {**bill, "menu_cpu": menu / 1e9, "model_cpu": quote / 1e9}

    def lock(path, files, check):
        seal(
            path,
            [*files, Path(__file__), Path(__file__).with_name("cursors_panel_runs.py")],
            check,
        )

    with patch.multiple(
        grade, SEED=SEED, METHODS=METHODS, assemble=prepay, seal=lock, choices=choices
    ):
        grade.run(q, check)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("q", type=Path)
    p.add_argument("--check", action="store_true")
    args = p.parse_args()
    run(args.q.resolve(), args.check)
