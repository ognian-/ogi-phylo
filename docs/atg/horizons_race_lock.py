"""Fit offline once. Price fresh interventions solely from physically paid 01 probe folders."""

import argparse
import resource
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
from time import perf_counter_ns, process_time_ns

from alternatives_rights import read_rows, verify_pins
from frontier_actions import read, require, table, write
from horizons_race_events import CLOCKS, GROUPS, PRIOR, SEED, cohort
from horizons_race_fit import METHODS, fit, forecast
from horizons_race_graph import extract
from horizons_race_history import compress, decode
from preserve_race_lock import seal
from reversals_race_history import sources, store
from stitches_rights import fee


def train(h, check):
    root = h / "race"
    history = root / "training.json"
    verify_pins(history)
    tokenfile = h.parent / PRIOR / "tail/models.tsv"
    files = [
        root / "plan.json",
        history,
        root / "history.json.gz",
        tokenfile,
        Path(__file__).resolve(),
        *sources(
            "horizons_race_fit",
            "horizons_race_history",
            "horizons_race_graph",
            "horizons_race_events",
            "futures_tail_fit",
            "futures_tail_grade",
            "preserve_race_lock",
        ),
    ]
    tic = process_time_ns()
    rows = decode(root / "history.json.gz")
    model = fit(rows)
    model["token"] = next(
        q["token"] for q in read_rows(tokenfile) if q["name"] == "local"
    )
    dump = root / "model.json"
    store(dump, model, check)
    cost = root / "fit.json"
    if not check and not cost.exists():
        write(
            cost,
            {
                "ns": process_time_ns() - tic,
                "peak_kib": resource.getrusage(resource.RUSAGE_SELF).ru_maxrss,
            },
        )
    seal(root, [*files, dump, cost], "opening", check)


def cases(h):
    for period in CLOCKS:
        for group, n in GROUPS.items():
            for i in range(n):
                yield h, period, group, f"test-{i:03d}"


def vote(job):
    h, period, group, case = job
    root = h / "race"
    wall = perf_counter_ns()
    tic = process_time_ns()
    model = read(root / "model.json")
    files = []
    location = cohort(h, period) / "live" / group / case / "01"
    row = extract(location, SEED, group, case, period, files)
    split = process_time_ns()
    votes, scores = forecast(row, model)
    end = process_time_ns()
    return (
        row,
        votes,
        scores,
        files,
        {
            "period": period,
            "group": group,
            "case": case,
            "extract_ns": split - tic,
            "forecast_ns": end - split,
            "work": fee(end - tic),
            "wall_ns": perf_counter_ns() - wall,
            "peak_kib": resource.getrusage(resource.RUSAGE_SELF).ru_maxrss,
        },
    )


def lock(h, check):
    root = h / "race"
    files = [root / "opening.json", root / "model.json", h / "panel/registered.json"]
    verify_pins(root / "opening.json")
    verify_pins(h / "panel/registered.json")
    design = []
    decisions = []
    joins = []
    timing = []
    with ProcessPoolExecutor(2) as pool:
        for row, votes, scores, pins, cost in pool.map(vote, cases(h)):
            design.append(row)
            decisions.extend(votes)
            joins.extend(scores)
            files.extend(pins)
            timing.append(cost)
            if len(design) % 20 == 0:
                print(
                    len(design), len(joins), max(q["work"] for q in timing), flush=True
                )
    require(len(decisions) == len(design) * len(METHODS) == 2240, "missing choice")
    for label, items in (
        ("decisions", decisions),
        ("votes", [q for q in decisions if q["method"] == "directed"]),
        ("joins", joins),
    ):
        path = root / (label + ".tsv")
        table(path, items, check=check or path.exists())
        files.append(path)
    cost = root / "cost.tsv"
    if not check and not cost.exists():
        table(cost, timing)
    data = root / "design.json.gz"
    compress(data, design, check)
    seal(root, [*files, cost, data], "lock", check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("h", type=Path)
    cli.add_argument("phase", choices=["train", "lock"])
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    (train if args.phase == "train" else lock)(args.h.resolve(), args.check)
