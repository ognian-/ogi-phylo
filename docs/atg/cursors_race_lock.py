"""Seal historical coefficients before prefixes and realized plans before suffix dispatch."""

import argparse
import time
from pathlib import Path

import frontier_trials as ft
from bundles_clock_data import Physical, state
from cursors_race_model import (
    ARMS,
    CAPS,
    CASES,
    METHODS,
    SEED,
    fit,
    forecast,
    load,
    previous,
)
from cursors_race_model import opening as quotes
from frontier_actions import digest, read, require, table, write
from preserve_race_lock import seal
from survive_predict import read_rows


def run(v, opening, check):
    root = v / "race"
    last = v.parent / "atg-preserve.NpNf9xFy"
    profile = last / "fit/coefficients.npz"
    audit = last / "fit/audit.json"
    old = previous(v)
    files = [
        old / "race/lock.json",
        old / "race/timing.tsv",
        old / "race/features.tsv",
        old / "race/candidates.tsv",
        old / "panel/roster.tsv",
        old / "panel/prefix.tsv",
        root / "plan.json",
        v / "panel/roster.tsv",
        v / "paired/lock.json",
        v / "panel/plan.json",
        profile,
        audit,
        Path(__file__).resolve(),
        *[
            Path(__file__).with_name(k + ".py").resolve()
            for k in (
                "cursors_race_model",
                "alternatives_race_model",
                "alternatives_race_contrast",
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
    begin = time.process_time()
    require(digest(profile) == read(audit)["model"], "coefficient provenance")
    if opening:
        fit_path = root / "paired.json"
        pair = fit(v)
        if check or fit_path.exists():
            require(read(fit_path) == pair, "contrast mismatch")
        else:
            write(fit_path, pair)
        files.append(fit_path)
        entries = []
        specs = read_rows(v / "panel/roster.tsv")
        require([r["case"] for r in specs] == list(CASES), "roster mismatch")
        for r in specs:
            for a, x in quotes(v, r).items():
                entries.append({"case": r["case"], "arm": a, "opening": x})
        quote_path = root / "entries.tsv"
        table(quote_path, entries, check=check or quote_path.exists())
        files.append(quote_path)
        path = root / "training.json"
        if not check and not path.exists():
            write(
                path,
                {"cpu_s": time.process_time() - begin, "founders": pair["founders"]},
            )
        files.append(path)
        seal(root, files, "opening", check)
        return
    files.extend([root / "opening.json", v / "panel/prefix.tsv"])
    for f, sha in read(files[-2]).items():
        require(digest(Path(f)) == sha, "changed opening file")
    models, samples = load(v)
    specs = {r["case"]: r for r in read_rows(v / "panel/roster.tsv")}
    source = {(r["case"], r["arm"]): r for r in read_rows(v / "panel/prefix.tsv")}
    require(set(source) == {(c, a) for c in CASES for a in ARMS}, "arm support")
    records = {"features": [], "expenses": [], "forecasts": [], "decisions": []}
    for c in CASES:
        g = Physical(ft.data(f"literal-{SEED}/{c}"))
        paid = {}
        for a in ARMS:
            r = source[c, a]
            require(
                r["start"] == specs[c]["admission"]
                and r["count"] == "2"
                and r["cap"] == "5000000"
                and r["after"] == "0",
                "prefix clock",
            )
            paid[a] = {
                **state(r, g, files),
                "coordinate": int(r["coordinate"]),
                "bootstrap": int(specs[c]["work"]),
            }
            records["features"].append(paid[a])
        batches = forecast(models, samples, c, paid, int(specs[c]["work"]))
        for key, batch in zip(
            ("expenses", "forecasts", "decisions"), batches, strict=True
        ):
            records[key].extend(batch)
    require(
        len(records["decisions"]) == len(METHODS) * len(CASES) * len(CAPS),
        "decision coverage",
    )
    for k, batch in records.items():
        path = root / f"{k}.tsv"
        table(path, batch, check=check or path.exists())
        files.append(path)
    price = root / "cost.json"
    if not check and not price.exists():
        old = read(root / "training.json")["cpu_s"]
        total = time.process_time() - begin
        write(price, {"prior": old, "quotes": total, "cpu_s": total + old})
    files.append(price)
    seal(root, files, "lock", check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("v", type=Path)
    cli.add_argument("stage", choices=("opening", "lock"))
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--watch", action="store_true")
    args = cli.parse_args()
    start = time.monotonic()
    while args.watch and not (args.v / "panel/prefix.tsv").exists():
        require(time.monotonic() - start < 1800, "missing prefixes")
        time.sleep(1)
    run(args.v.resolve(), args.stage == "opening", args.check)
