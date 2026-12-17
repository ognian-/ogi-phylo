"""Seal historical estimators, then issue only from the first two paid search directories."""

import argparse
from pathlib import Path
from time import process_time_ns

from alternatives_rights import read_rows, verify_pins
from frontier_actions import read, table, write
from preserve_race_lock import seal
from reversals_race_fit import fit, history, issue
from reversals_race_geometry import SEED, make
from reversals_race_history import OLD, members, sources, store
from stitches_rights import fee


def train(r, check):
    root = r / "race"
    train = root / "training.json"
    verify_pins(train)
    tokenfile = r.parent / OLD / "tail/models.tsv"
    files = [
        root / "plan.json",
        train,
        tokenfile,
        Path(__file__).resolve(),
        *sources(
            "reversals_race_fit",
            "futures_tail_grade",
            "reversals_race_geometry",
            "reversals_race_history",
        ),
    ]
    start = process_time_ns()
    rows = read(root / "train.json")
    token = {q["name"]: q["token"] for q in read_rows(tokenfile)}["local"]
    stack, cv = history(rows, token)
    params = {"fit": fit(rows), "stack": stack, "token": token}
    model = root / "model.json"
    path = root / "history.tsv"
    store(model, params, check)
    table(path, cv, check=check or path.exists())
    fees = root / "fit_cpu.json"
    if not check and not fees.exists():
        write(fees, {"ns": process_time_ns() - start})
    seal(root, [*files, model, path, fees], "opening", check)


def lock(r, check):
    root = r / "race"
    verify_pins(root / "opening.json")
    verify_pins(root / "training.json")
    files = [root / "opening.json", root / "model.json", r / "panel/registered.json"]
    verify_pins(r / "panel/registered.json")
    params = read(root / "model.json")
    detail = []
    forecasts = []
    costs = []
    for group, case in members():
        tic = process_time_ns()
        folder = r / "panel/live" / group / case / "0100"
        q = make(folder, SEED, group, case, files)
        split = process_time_ns()
        forecasts.extend(issue([q], params))
        end = process_time_ns()
        costs.append(
            {
                "group": group,
                "case": case,
                "trace_ns": split - tic,
                "inference_ns": end - split,
                "work": fee(end - tic),
            }
        )
        detail.append(q)
    costs_path = root / "cost.tsv"
    if not check and not costs_path.exists():
        table(costs_path, costs)
    path = root / "decisions.tsv"
    table(path, forecasts, check=check or path.exists())
    store(root / "design.json", detail, check)
    seal(root, [*files, costs_path, path, root / "design.json"], "lock", check)
    print(
        "issued",
        len(forecasts),
        "fees",
        max(int(p["work"]) for p in read_rows(costs_path)),
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("r", type=Path)
    cli.add_argument("phase", choices=["train", "lock"])
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    (train if args.phase == "train" else lock)(args.r.resolve(), args.check)
