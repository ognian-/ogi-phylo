"""Separate the shared-only opening seal from the all-prefix decision seal."""

import argparse
import time
from pathlib import Path

import frontier_trials as ft
from bundles_clock_data import Physical, state
from frontier_actions import digest, read, require, table, write
from preserve_race_model import ARMS, CASES, SEED, apply, decide, domains, examples
from survive_predict import read_rows


def extract(t, initial, files):
    path = t / "panel" / ("shared.tsv" if initial else "prefix.tsv")
    files.append(path)
    specs = {r["case"]: r for r in read_rows(t / "panel/roster.tsv")}
    arms = ARMS[:1] if initial else ARMS
    records = read_rows(path)
    source = {(r["case"], r["arm"]): r for r in records}
    require(
        len(records) == len(CASES) * len(arms)
        and set(source) == {(c, a) for c in CASES for a in arms},
        "prefix roster",
    )
    out = {}
    for c in CASES:
        g = Physical(ft.data(f"literal-{SEED}/{c}"))
        for a in arms:
            r = source[c, a]
            require(
                r["start"] == specs[c]["admission"]
                and r["count"] == "2"
                and r["after"] == "0"
                and r["cap"] == "5000000",
                "clock mismatch",
            )
            out[c, a] = {**state(r, g, files), "bootstrap": int(specs[c]["work"])}
    return out


def seal(root, files, name, check):
    path = root / (name + ".json")
    pins = {str(p): digest(p) for p in set(files)}
    if check or path.exists():
        require(read(path) == pins, "seal mismatch")
    else:
        tmp = path.with_suffix(".part")
        write(tmp, pins)
        tmp.rename(path)
    print(name, digest(path), flush=True)


def run(t, initial, check):
    tic = time.process_time()
    root = t / "race"
    old = t.parent / "atg-bundles.I7Sm4FPE"
    files = [
        root / "plan.json",
        t / "panel/roster.tsv",
        t / "panel/plan.json",
        t / "panel/shared.tsv",
        old / "panel/checkpoints.tsv",
        old / "clock/features.tsv",
        old / "panel/audit.json",
        old / "clock/lock.json",
        Path(__file__).resolve(),
        *[
            Path(__file__).with_name(k + ".py").resolve()
            for k in (
                "preserve_race_model",
                "bundles_clock_data",
                "foundry_time_data",
                "memory_shared",
                "frontier_trials",
                "phase_tie_repair",
                "active_temporal_compact",
            )
        ],
    ]
    if not initial:
        first = root / "opening.json"
        files.append(first)
        for f, sha in read(first).items():
            require(digest(Path(f)) == sha, "changed opening")
    train = examples(old)
    rows = extract(t, initial, files)
    prefix = time.process_time() - tic
    # Keep batches disjoint. The first decision must be identical at either seal.
    outputs = []
    items = list(domains(rows))
    label = "opening" if initial else "lock"
    for k in range(1, 2 if initial else 5):
        outputs.extend(apply(train, [r for r in items if r["depth"] == k]))
    first = root / "first.tsv"
    table(first, [r for r in outputs if r["depth"] == 1], check=check or first.exists())
    files.append(first)
    if not initial:
        decisions = list(decide(rows, outputs))
        require(len(decisions) == 1280, "choice count")
        for key, batch in (
            ("features", list(rows.values())),
            ("forecasts", outputs),
            ("decisions", decisions),
        ):
            path = root / f"{key}.tsv"
            table(path, batch, check=check or path.exists())
            files.append(path)
    price = root / ("opening-cost.json" if initial else "cost.json")
    if not check and not price.exists():
        total = time.process_time() - tic
        earlier = 0 if initial else read(root / "opening-cost.json")["cpu_s"]
        write(
            price,
            {
                "prior_fit_and_features": prefix,
                "scoring": total - prefix,
                "opening": earlier,
                "cpu_s": earlier + total,
            },
        )
    files.append(price)
    seal(root, files, label, check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("t", type=Path)
    cli.add_argument("phase", choices=("opening", "lock"))
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--watch", action="store_true")
    args = cli.parse_args()
    start = time.monotonic()
    target = (
        args.t / "panel" / ("shared.tsv" if args.phase == "opening" else "prefix.tsv")
    )
    while args.watch and not target.exists():
        require(time.monotonic() - start < 1800, "missing starts")
        time.sleep(1)
    run(args.t.resolve(), args.phase == "opening", args.check)
