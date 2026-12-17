"""Fit sources gated to previous cohorts with measured, separately paid histories."""

import argparse
import gzip
import json
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
from time import process_time_ns

from alternatives_rights import read_rows
from frontier_actions import require, write
from horizons_race_events import PRIOR, REVERSE, paths, resolve
from horizons_race_graph import extract
from preserve_race_lock import seal
from reversals_race_history import sources
from stitches_rights import owner


def compress(path, items, check):
    payload = json.dumps(
        items, separators=(",", ":"), sort_keys=True, allow_nan=False
    ).encode()
    if not check and not path.exists():
        path.write_bytes(gzip.compress(payload, compresslevel=2, mtime=0))
    require(gzip.decompress(path.read_bytes()) == payload, "changed extraction")


def decode(path):
    return json.loads(gzip.decompress(path.read_bytes()))


def generate(job):
    seed, period, g, c, a, b = job
    tic = process_time_ns()
    files = []
    row = extract(Path(a["folder"]), seed, g, c, period, files)
    split = process_time_ns()
    labels = [resolve(row, t, files) for t in (a, b)]
    return row | {"outcomes": labels}, files, split - tic, process_time_ns() - split


def old(root):
    f = root.parent / PRIOR
    r = root.parent / REVERSE
    return (
        (7719464, 1, f / "tail"),
        (7719465, 1, f / "hold"),
        (7719466, 1, r / "panel"),
        (7719466, 3, r / "panel/long"),
    )


def run(root, check):
    study = root / "race"
    files = [
        study / "plan.json",
        Path(__file__).resolve(),
        *sources(
            "horizons_race_events",
            "horizons_race_graph",
            "horizons_panel_start",
            "reversals_race_geometry",
            "reversals_panel_start",
            "preserve_rights_nni",
            "repairs_rights",
            "phase_tie_repair",
            "futures_tail_paths",
        ),
    ]
    jobs = []
    for seed, period, directory in old(root):
        path = directory / "live.tsv"
        files.append(path)
        owners = {(*owner(p), p["policy"]): p for p in read_rows(path)}
        for g, c in sorted({(g, c) for g, c, _ in owners}):
            a, b = (owners[g, c, p] for p in paths(period))
            require(
                a["alignment"] == b["alignment"] and a["spent"] == b["spent"],
                "training source mismatch",
            )
            jobs.append((seed, period, g, c, a, b))
    require(len(jobs) == 272, "training size")
    rows = []
    paid = annotate = 0
    with ProcessPoolExecutor(2) as pool:
        for record, sources_, x, y in pool.map(generate, jobs):
            rows.append(record)
            files.extend(sources_)
            paid += x
            annotate += y
            if len(rows) % 20 == 0:
                print(
                    len(rows),
                    round(paid / 1e9, 3),
                    round(annotate / 1e9, 3),
                    flush=True,
                )
    data = study / "history.json.gz"
    compress(data, rows, check)
    clock = study / "history_cost.json"
    if not check and not clock.exists():
        write(clock, {"extract_ns": paid, "labels_ns": annotate, "rows": len(rows)})
    seal(study, [*files, data, clock], "training", check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("h", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.h.resolve(), args.check)
