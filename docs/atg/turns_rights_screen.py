"""Screen bounded-width conditional charts on incremental, replayed physical offers."""

import argparse
import json
from pathlib import Path
from time import process_time_ns

from alternatives_rights import digest, ft, native
from alternatives_rights_pay import ledger
from bundles_probe import compressed
from cursors_rights import read_rows, require, seal, table, verify_pins
from cursors_rights_physical import OLD_SEED, SEED
from memory_temporal_physical import rights
from turns_rights import previous
from turns_rights_chart import WitnessChart

SETUPS = (
    (1, False),
    (1, True),
    (2, True),
    (4, False),
    (4, True),
    (8, False),
    (8, True),
)
PRIMARY = (8, True)


def jobs(root, step):
    for i in range(step):
        path = root / f"search-{i:06d}"
        for event in ledger(path):
            if event["event"] == "enrichment-offer" and (
                event["admitted"] or event["unchanged"]
            ):
                yield Path(event["path"])


def stream(folder):
    for n in (0, 2, 4, 6, 8):
        directory = folder / ("grammar-000002" if not n else f"search-{n // 2 - 1:06d}")
        additions = []
        if n:
            for e in ledger(directory):
                if e["event"] == "enrichment-offer" and (
                    e["admitted"] or e["unchanged"]
                ):
                    additions.append(Path(e["path"]))
        yield n, directory, additions


def scan(r, reference, adaptive, check=False):
    g, c, m = r["group"], r["case"], r["method"]
    seed = SEED if g == "fresh" else OLD_SEED
    tips, msg, weights = compressed(ft.data(f"literal-{seed}/{c}"))
    widths = SETUPS if not adaptive else [PRIMARY]
    cache = {(w, ctx): WitnessChart(msg, weights, w, ctx) for w, ctx in widths}
    folder = Path(r["folder"]) / "run"
    edges = set()
    for n, path, additions in stream(folder):
        current = rights(native(path / "source.pb"), tips)
        if not n:
            extra = current
        else:
            extra = set()
            for f in additions:
                extra.update(rights(native(f), tips))
        delta = extra - edges
        edges.update(extra)
        require(current == edges, "incorrect incremental graph")
        price = int(r["delivery"] if not n else r[f"job{n}"])
        if not adaptive and n == 6:
            # Combine the last four jobs into one delta at the archived checkpoint.
            previous_delta = delta
            continue
        if not adaptive and n == 8:
            delta |= previous_delta
        gold = reference.get((g, c, m, n))
        if gold:
            require(int(gold["baseline"]) == price, "baseline")
        for (width, ctx), chart in cache.items():
            shape, stats = chart.advance(delta)
            if gold:
                exact = price - int(gold["room"])
                require(stats["sitewise"] <= exact <= stats["price"], "bounds")
            if check and (width, ctx) == PRIMARY:
                cold = WitnessChart(msg, weights, width, ctx)
                new_shape, new_stats = cold.advance(edges)
                require(
                    new_shape == shape
                    and new_stats["price"] == stats["price"]
                    and new_stats["sitewise"] == stats["sitewise"],
                    "cold disagreement",
                )
            cpu = stats.pop("cpu_ns")
            row = {
                "group": g,
                "case": c,
                "method": m,
                "jobs": n,
                "baseline": price,
                "room": int(gold["room"]) if gold else "",
                "gain": max(0, price - stats["price"]),
                **stats,
                "checkpoint": str(path),
                "pin": digest(path / "COMMIT.txt"),
                "target": json.dumps(shape, separators=(",", ":"))
                if stats["price"] < price
                else "",
            }
            yield row, cpu


def run(archive, adaptive, check):
    root = archive / "rights"
    base = root / "dynamic" if adaptive else root / "historical"
    base.mkdir(exist_ok=True)
    source = previous(archive) / "rights"
    folder = root if adaptive else source
    verify_pins(folder / "finished.json")
    reference = {
        (r["group"], r["case"], r["method"], int(r["jobs"])): r
        for r in read_rows(source / "relax.tsv")
    }
    methods = (
        ("gain", "race", "gain_reverse", "race_reverse")
        if adaptive
        else ("alternate", "reverse", "merged")
    )
    records = []
    times = []
    start = process_time_ns()
    rows = [r for r in read_rows(folder / "native.tsv") if r["method"] in methods]
    for i, r in enumerate(rows):
        for row, cpu in scan(r, reference, adaptive, check):
            records.append(row)
            times.append({"index": len(records) - 1, "cpu_ns": cpu})
        if i % 20 == 0:
            print("screened", i, len(records), flush=True)
    script = Path(__file__).resolve()
    files = [
        root / "plan.json",
        script,
        script.with_name("turns_rights_chart.py"),
        folder / "finished.json",
        source / "relax.tsv",
    ]
    for name, data in [("screen", records), ("times", times)]:
        path = base / f"{name}.tsv"
        if name == "screen" or not path.exists():
            table(path, data, check=check or path.exists())
        files.append(path)
    seal(base / "screen.json", files, check)
    print("screen", len(records), process_time_ns() - start, flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--adaptive", action="store_true")
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.adaptive, args.check)
