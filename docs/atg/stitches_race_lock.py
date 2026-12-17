"""Three sequential seals. No future branch is consulted before its purchase."""

import argparse
import time
from pathlib import Path

import frontier_trials as ft
from alternatives_race_model import CASES
from bundles_clock_data import Physical, state
from cursors_race_model import coefficients, previous
from frontier_actions import digest, read, require, table, write
from preserve_race_lock import seal
from reach_panel_runs import pin
from stitches_race_model import ARMS, BASE, METHODS, SEED, choices, prepare, quotes
from stitches_race_train import load as fitted
from stitches_race_train import witness
from survive_predict import read_rows
from turns_race_model import load, opening


def validate(row, files):
    path = Path(row["folder"])
    files.extend([path / "check.stdout", path / "run/LEDGER.jsonl"])
    require(
        row["receipt"] == digest(files[-2]) and row["ledger"] == digest(files[-1]),
        "unverified receipt",
    )


def enroll(w, specs, files):
    old = previous(w)
    profile = coefficients(w)
    files.extend(
        [
            w / "panel" / k
            for k in (
                "registration.json",
                "plan.json",
                "fees.json",
                "fees.tsv",
                "paired/lock.json",
            )
        ]
    )
    files.extend(
        [
            old / k
            for k in (
                "panel/roster.tsv",
                "panel/prefix.tsv",
                "race/timing.tsv",
                "race/opening.json",
            )
        ]
    )
    files.extend([profile, profile.with_name("audit.json")])
    require(
        digest(profile) == read(profile.with_name("audit.json"))["model"],
        "old baseline",
    )
    return {
        "entries": [
            {"case": c, "arm": a, "opening": k}
            for c, r in specs.items()
            for a, k in opening(w, r).items()
        ]
    }


def start(w, specs, files):
    models, bank = load(w)
    panel = w / "panel"
    files.append(panel / "prefix.tsv")
    fees = {r["case"]: int(r["fee"]) for r in read_rows(panel / "fees.tsv")}
    prefix = read_rows(panel / "prefix.tsv")
    rows = {(r["case"], r["arm"]): r for r in prefix}
    require(
        len(rows) == len(prefix) and all(c in specs and a in ARMS for c, a in rows),
        "wrong market",
    )
    records = {"features": [], "expenses": [], "forecasts": [], "decisions": []}
    for c, r in specs.items():
        starts = {a: rows[c, a] for a in ARMS if (c, a) in rows}
        require(tuple(starts) == ARMS[: len(starts)], "skipped opening")
        for x in starts.values():
            validate(x, files)
        trigger = int(r["trigger"])
        paid = {}
        if (
            not trigger
            and len(starts) == 3
            and all(int(x["complete"]) for x in starts.values())
        ):
            g = Physical(ft.data(f"literal-{SEED}/{c}"))
            for a, x in starts.items():
                require(
                    x["start"] == r["admission"] and x["jobs"] == "2",
                    "incorrect opening",
                )
                paid[a] = {
                    **state(x, g, files),
                    "coordinate": int(x["coordinate"]),
                    "bootstrap": int(r["work"]),
                }
                records["features"].append(paid[a])
        batches = prepare(
            c, starts, trigger, models, bank, paid, int(r["work"]), fees[c]
        )
        for name, batch in zip(
            ("expenses", "forecasts", "decisions"), batches, strict=True
        ):
            records[name].extend(batch)
    return records


def update(w, specs, files):
    panel = w / "panel"
    files.extend([panel / "four.tsv", panel / "probe.tsv"])
    trials = {(r["case"], r["arm"]): r for r in read_rows(panel / "prefix.tsv")}
    paid = read_rows(panel / "four.tsv")
    by = {(r["case"], r["arm"]): r for r in paid}
    require(len(by) == len(paid), "duplicate purchase")
    for x in paid:
        validate(x, files)
    summaries = {r["case"]: r for r in read_rows(panel / "probe.tsv")}
    root = w / "race"
    plans = {
        r["case"]: r
        for r in read_rows(root / "decisions.tsv")
        if r["method"] == "triple"
    }
    models = fitted(root)
    records = {"quotes": [], "tails": []}
    for c in specs:
        paid_summary = summaries[c]
        require(paid_summary["trigger"] == specs[c]["trigger"], "mixed trigger")
        seq = plans[c]["continuation"]
        order = seq.split(",") if seq else []
        present = {a: by[c, a] for a in ARMS if (c, a) in by}
        if paid_summary["stop"] not in ("", "0", "False"):
            votes = dict.fromkeys(METHODS, "")
        elif int(specs[c]["trigger"]):
            votes = dict.fromkeys(METHODS, seq)
        else:
            require(
                len(order) == len(present) == 3
                and set(order) == set(present)
                and all(
                    x["complete"] == "1" and x["jobs"] == "2" for x in present.values()
                ),
                "unpaid predictor",
            )
            g = Physical(ft.data(f"literal-{SEED}/{c}"))
            cache = {}
            old = {a: witness(g, trials[c, a], files, cache) for a in order}
            now = {a: witness(g, present[a], files, cache) for a in order}
            bids = list(quotes(models, c, order, old, now))
            records["quotes"].extend(bids)
            votes = {m: order[0] + "," + v for m, v in choices(c, bids).items()}
        records["tails"].extend(
            {"case": c, "method": m, "continuation": votes[m]} for m in METHODS
        )
    return records


def run(w, stage, check):
    root = w / "race"
    old = {"opening": "train", "lock": "opening", "probe": "lock"}[stage]
    start_file = root / (old + ".json")
    pin(start_file)
    if old != "train":
        pin(root / "train.json")
    if old == "lock":
        pin(root / "opening.json")
    plan = read(root / "plan.json")
    require(
        tuple(plan["initial"]) == BASE
        and tuple(plan["methods"]) == METHODS
        and plan["seed"] == SEED,
        "changed experiment",
    )
    files = [
        root / "plan.json",
        start_file,
        w / "panel/roster.tsv",
        Path(__file__).resolve(),
        *[
            Path(__file__).with_name(k + ".py").resolve()
            for k in (
                "stitches_race_model",
                "stitches_race_train",
                "repairs_race_late",
                "repairs_race_model",
                "turns_race_model",
                "cursors_race_model",
                "alternatives_race_model",
                "preserve_fit",
                "preserve_race_model",
                "preserve_race_lock",
                "foundry_time_data",
                "bundles_clock_data",
                "frontier_trials",
                "phase_tie_repair",
                "active_temporal_compact",
                "memory_shared",
            )
        ],
    ]
    start_clock = time.process_time()
    specs = {r["case"]: r for r in read_rows(w / "panel/roster.tsv")}
    require(tuple(specs) == CASES, "different roster")
    handler = {"opening": enroll, "lock": start, "probe": update}
    records = handler[stage](w, specs, files)
    for name, batch in records.items():
        path = root / (name + ".tsv")
        table(path, batch, check=check or path.exists())
        files.append(path)
    cost = root / (
        {"opening": "opening_cpu", "lock": "prefix_cpu", "probe": "cost"}[stage]
        + ".json"
    )
    if not check and not cost.exists():
        elapsed = time.process_time() - start_clock
        prev = read(
            root
            / (
                {"train": "training", "opening": "opening_cpu", "lock": "prefix_cpu"}[
                    old
                ]
                + ".json"
            )
        )["cpu_s"]
        write(cost, {"stage": stage, "cpu_s": prev + elapsed, "current": elapsed})
    print(read(cost), flush=True)
    seal(root, [*files, cost], stage, check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("w", type=Path)
    cli.add_argument("stage", choices=("opening", "lock", "probe"))
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--watch", action="store_true")
    args = cli.parse_args()
    path = (
        args.w
        / "panel"
        / {"opening": "fees.tsv", "lock": "prefix.tsv", "probe": "four.tsv"}[args.stage]
    )
    tic = time.monotonic()
    while args.watch and not path.exists():
        require(time.monotonic() - tic < 1800, "unavailable")
        time.sleep(1)
    run(args.w.resolve(), args.stage, args.check)
