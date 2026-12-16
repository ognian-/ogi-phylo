"""Measure selection time on preconstructed posterior menus only."""

import argparse
import csv
from pathlib import Path
from statistics import median
from time import process_time_ns

from adapt_value import Portfolio
from adapt_value_cover import screened
from adapt_value_grade import table
from adapt_value_lock import ACTIONS, inputs, publish, require


def benchmark(root, cohort, check):
    path = root / "value" / cohort / "timing.tsv"
    if check:
        with path.open() as fp:
            prior = list(csv.DictReader(fp, delimiter="\t"))
    predictions, w, v, _ = inputs(root, cohort)
    menus = []
    for i, f in enumerate(predictions):
        names = f["queue"]["full"]
        menus.append(Portfolio(w[i], v[i][:, [ACTIONS.index(x) for x in names], :]))
    rows = []
    for cap in (2, 3):
        for repeat in range(5):
            answers = {}
            order = ("plain", "screened")
            for method in order if repeat % 2 == 0 else reversed(order):
                selector = Portfolio.adaptive if method == "plain" else screened
                start = process_time_ns()
                results = [selector(m, cap) for m in menus]
                elapsed = process_time_ns() - start
                answers[method] = [p for p, _ in results]
                states = [s for _, s in results]
                if check:
                    elapsed = int(prior[len(rows)]["cpu_ns"])
                require(elapsed > 0, "invalid timing")
                rows.append(
                    {
                        "cap": cap,
                        "repeat": repeat,
                        "method": method,
                        "menus": len(menus),
                        "fallbacks": sum(bool(s) for s in states),
                        "states": sum(states),
                        "cpu_ns": elapsed,
                    }
                )
            require(answers["plain"] == answers["screened"], "mismatched policy trees")
        for method in ("plain", "screened"):
            timings = [
                r["cpu_ns"] for r in rows if r["cap"] == cap and r["method"] == method
            ]
            print(cohort, cap, method, "median milliseconds", median(timings) / 1e6)
    publish(path, table(rows), check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("cohort", choices=("history", "fresh"))
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    benchmark(args.archive.resolve(), args.cohort, args.check)
