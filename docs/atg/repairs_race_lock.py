"""Reproduce the two prospective seals on paid founder data only."""

import argparse
import time
from pathlib import Path

import frontier_trials as ft
from alternatives_race_model import CASES
from bundles_clock_data import Physical, state
from cursors_race_model import coefficients, previous
from frontier_actions import digest, read, require, table, write
from preserve_race_lock import seal
from repairs_race_model import (
    ARMS,
    METHODS,
    SEED,
    fallback,
    forecast,
    load,
    opening,
    prior,
)
from survive_predict import read_rows


class Recorded(Physical):
    """Reuse the split enumeration already paid for by state()."""

    def swaps(self, tree):
        self.last = super().swaps(tree)
        return self.last


def run(w, stage, check):
    root = w / "race"
    old = previous(w)
    profile = coefficients(w)
    files = [
        root / "plan.json",
        w / "panel/plan.json",
        w / "panel/roster.tsv",
        w / "panel/registration.json",
        w / "panel/fees.json",
        w / "panel/fees.tsv",
        w / "panel/paired/lock.json",
        *[
            prior(w) / name
            for name in (
                "race/features.tsv",
                "race/forecasts.tsv",
                "race/probes.tsv",
                "race/follow.tsv",
                "panel/prefix.tsv",
                "panel/live/calls.tsv",
                "panel/control/calls.tsv",
                "compact/results.tsv",
            )
        ],
        old / "panel/roster.tsv",
        old / "panel/prefix.tsv",
        old / "race/timing.tsv",
        old / "race/opening.json",
        profile,
        profile.with_name("audit.json"),
        Path(__file__).resolve(),
        *[
            Path(__file__).with_name(k + ".py").resolve()
            for k in (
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
    start = time.process_time()
    require(
        digest(profile) == read(profile.with_name("audit.json"))["model"],
        "coefficient identity",
    )
    require(
        tuple(read(root / "plan.json")["methods"]) == METHODS
        and int(read(root / "plan.json")["seed"]) == SEED,
        "registration",
    )
    models, bank = load(w)
    specs = {r["case"]: r for r in read_rows(w / "panel/roster.tsv")}
    require(tuple(specs) == CASES, "roster")
    if stage == "opening":
        entries = [
            {"case": c, "arm": a, "opening": k}
            for c, r in specs.items()
            for a, k in opening(w, r).items()
        ]
        file = root / "entries.tsv"
        table(file, entries, check=check or file.exists())
        cost = root / "training.json"
        if not check and not cost.exists():
            write(
                cost, {"cpu_s": time.process_time() - start, "timing_bank": len(bank)}
            )
        seal(root, [*files, file, cost], stage, check)
        return
    for p, sha in read(root / "opening.json").items():
        require(digest(Path(p)) == sha, "changed model")
    files.extend(
        [
            root / "opening.json",
            w / "panel/paired/lock.json",
            w / "panel/prefix.tsv",
            w / "panel/fees.tsv",
        ]
    )
    fees = {r["case"]: int(r["fee"]) for r in read_rows(w / "panel/fees.tsv")}
    rows = read_rows(w / "panel/prefix.tsv")
    source = {(r["case"], r["arm"]): r for r in rows}
    require(
        len(source) == len(rows) and all(c in specs and a in ARMS for c, a in source),
        "invalid paid arms",
    )
    records = {"features": [], "expenses": [], "forecasts": [], "decisions": []}
    normal = 0
    for c, r in specs.items():
        starts = {a: source[c, a] for a in ARMS if (c, a) in source}
        require(tuple(starts) == ARMS[: len(starts)], "skipped arm")
        trigger = int(r["trigger"])
        complete = len(starts) == 3 and all(int(x["complete"]) for x in starts.values())
        for x in starts.values():
            path = Path(x["folder"])
            files.extend([path / "check.stdout", path / "run/LEDGER.jsonl"])
            require(
                x["receipt"] == digest(files[-2]) and x["ledger"] == digest(files[-1]),
                "unverified prefix",
            )
        if trigger or not complete:
            batches = fallback(c, starts, trigger)
        else:
            normal += 1
            g = Recorded(ft.data(f"literal-{SEED}/{c}"))
            paid = {}
            for a, x in starts.items():
                require(
                    x["start"] == r["admission"] and x["jobs"] == "2", "wrong prefix"
                )
                paid[a] = {
                    **state(x, g, files),
                    "strict_keys": ",".join(map(str, sorted(g.last))),
                    "owner": int(bool(r["floor"]) or int(x["lower"]) > 0),
                    "deferred": int(x["deferred"]),
                    "coordinate": int(x["coordinate"]),
                    "bootstrap": int(r["work"]),
                }
                records["features"].append(paid[a])
            batches = forecast(models, bank, c, paid, int(r["work"]), fees[c])
        for name, batch in zip(
            ("expenses", "forecasts", "decisions"), batches, strict=True
        ):
            records[name].extend(batch)
    require(
        len(records["decisions"]) == len(METHODS) * len(CASES) + 2 * normal, "lost rows"
    )
    records["modes"] = [
        {
            k: v
            for k, v in q.items()
            if k
            in (
                "case",
                "parent",
                "leader",
                "horizon",
                "terminal",
                "projected",
                "owner",
                "room",
            )
            or k.startswith(("step2_", "tail4_"))
        }
        for q in records["forecasts"]
    ]
    for name, batch in records.items():
        path = root / f"{name}.tsv"
        table(path, batch, check=check or path.exists())
        files.append(path)
    price = root / "cost.json"
    if not check and not price.exists():
        elapsed = read(root / "training.json")["cpu_s"]
        total = time.process_time() - start
        write(
            price,
            {
                "prior": elapsed,
                "quotes": total,
                "cpu_s": total + elapsed,
                "normal": normal,
            },
        )
    seal(root, [*files, price], stage, check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("w", type=Path)
    cli.add_argument("stage", choices=("opening", "lock"))
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--watch", action="store_true")
    args = cli.parse_args()
    path = (
        args.w / "panel" / ("roster.tsv" if args.stage == "opening" else "prefix.tsv")
    )
    start = time.monotonic()
    while args.watch and not path.exists():
        require(time.monotonic() - start < 1800, "input timeout")
        time.sleep(1)
    run(args.w.resolve(), args.stage, args.check)
