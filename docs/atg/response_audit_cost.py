"""Compare complete simulated choices, with interleaved per-process CPU timing."""

import argparse
import json
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
from time import process_time_ns
from unittest.mock import patch

import diverge_exact as old
import geo_panel
import numpy as np
import response_audit_bank as new
from diverge_labels_lock import prior
from frontier_actions import digest, read, require, table, write
from response_audit_lock import ALL, EXTRA, SEED, triple


def records(root):
    earlier = root.parent / "atg-diverge.J37CS3H5"
    for r in prior(earlier):
        yield (r, None, None)
    for folder, seed in ((earlier, SEED - 1), (root, SEED)):
        directory = folder / "fresh/physical"
        for raw in (directory / "test.jsonl").read_bytes().splitlines():
            yield (json.loads(raw), directory, seed)


def trial(packet):
    i, (record, folder, seed) = packet
    if folder is not None:
        record = geo_panel.capture((folder, seed, record))
    result = []
    extra = seed == SEED and record["row"]["case"] in EXTRA
    for name, law in [("pair", old.scenarios)] + (
        [("triple", triple)] if extra else []
    ):
        with patch.object(old, "scenarios", law):
            for original in (i % 2 == 0, i % 2 == 1):
                if original:
                    start = process_time_ns()
                    _, reference = old.outcomes(record)
                    prior_ns = process_time_ns() - start
                else:
                    start = process_time_ns()
                    now, forecast, stats = new.outcomes(record, law)
                    bank_ns = process_time_ns() - start
        require(
            np.array_equal(reference, forecast),
            ("response disagreement", record["uid"]),
        )
        digest = geo_panel.sha(geo_panel.encode([now, forecast.tolist()]))
        result.append(
            (
                {
                    "uid": record["uid"],
                    "law": name,
                    "words": forecast.size,
                    "sha": digest,
                    **stats,
                },
                prior_ns,
                bank_ns,
            )
        )
    return result


def compare(root, workers, check):
    dest = root / "audit"
    with ProcessPoolExecutor(workers) as pool:
        rows = [
            item
            for group in pool.map(trial, enumerate(records(root)), chunksize=2)
            for item in group
        ]
    require(len(rows) == 572, "incomplete comparison")
    table(dest / "bank.tsv", [r[0] for r in rows], check)
    times = dest / "timing.tsv"
    if not check:
        table(
            times,
            [
                {"uid": d["uid"], "law": d["law"], "direct_ns": a, "bank_ns": b}
                for d, a, b in rows
            ],
        )
    locked = {x["case"]: x["codes"] for x in read(root / "schedule/forecast.json")}
    shift = read(dest / "forecast.json")["triple"]
    for row, _, _ in rows:
        cohort, case = row["uid"].split("/")
        if int(cohort) != SEED:
            continue
        direct = locked[case]
        current = [direct["current"][a][0] for a in ALL]
        predicted = direct["response"] if row["law"] == "pair" else shift[case]
        array = np.array([predicted[a] for a in ALL]).T
        require(
            geo_panel.sha(geo_panel.encode([current, array.tolist()])) == row["sha"],
            "lock changed",
        )
    files = [
        Path(__file__),
        Path(new.__file__),
        Path(old.__file__),
        dest / "bank.tsv",
        times,
    ]
    seal = {
        "hashes": {f.name: digest(f) for f in files},
        "summed": {
            k: sum(r[0][k] for r in rows)
            for k in ("words", "hits", "misses", "fresh", "already", "ambiguous")
        },
    }
    filename = dest / "bank.json"
    if check:
        require(seal == read(filename), "bank lock changed")
    else:
        write(filename, seal)
    for key in ("pair", "triple"):
        group = [r for r in rows if r[0]["law"] == key]
        print(
            key,
            len(group),
            sum(r[0]["words"] for r in group),
            sum(a for _, a, _ in group),
            sum(b for _, _, b in group),
        )
    print(seal)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--workers", type=int, default=3)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    compare(args.archive.resolve(), args.workers, args.check)
