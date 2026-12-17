"""Reprice d1–d10 openings with and without alternative derivations."""

import argparse
import csv
import subprocess
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
from pathlib import Path
from tempfile import TemporaryDirectory

from frontier_actions import require, table

MODES = [
    ("refine-incumbent", 2, 128),
    ("refine", 2, 128),
    ("refine", 2, 4096),
    ("refine", 4, 4096),
]


def quote(root, task):
    row, (mode, slack, limit) = task
    name = row["case"]
    path = root / "integrated" / name / "run"
    start = path / "grammar-000002"
    with TemporaryDirectory() as tmp:
        donor = Path(tmp) / "tree.pb"
        cmd = [
            root / "release/final/bin/larch3",
            "joint",
            "--alternative-nni",
            start / "source.pb",
            start / "witness.pb",
            donor,
            mode,
            str(slack),
            "4",
            str(limit),
            "788039",
            "500000000",
            "536870912",
            "120000",
        ]
        raw = subprocess.check_output(cmd, text=True, timeout=150)
        info = dict(pair.split("=") for pair in raw.split()[1:])
        require(info.pop("status") == "complete", (name, mode))
        info.pop("elapsed_ns")
        digest = sha256(donor.read_bytes()).hexdigest()
    require(info["literal"] == row["literal"] and info["start"] == row["start"], name)
    strict = path / "construct-000000.pb"
    if mode == "refine" and limit == 128:
        require(info["best"] == row["best"] and info["moves"] == row["offers"], name)
        if int(info["best"]) < int(info["literal"]):
            require(digest == sha256(strict.read_bytes()).hexdigest(), name)
    return {
        "case": name,
        "mode": mode,
        "slack": slack,
        "limit": limit,
        **info,
        "sha256": digest,
    }


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("study", type=Path)
    cli.add_argument("--jobs", type=int, default=3)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    base = args.study.resolve()
    out = base / "integrated"
    with (out / "history.tsv").open() as f:
        rows = list(csv.DictReader(f, delimiter="\t"))
    require([r["case"] for r in rows] == [f"d{i}" for i in range(1, 11)], "coverage")
    with ThreadPoolExecutor(args.jobs) as pool:
        results = list(
            pool.map(lambda x: quote(base, x), [(r, m) for m in MODES for r in rows])
        )
    table(out / "limits.tsv", results, check=args.check)
    for i, setting in enumerate(MODES):
        sample = results[10 * i : 10 * i + 10]
        print(
            setting,
            {
                k: sum(int(r[k]) for r in sample)
                for k in (
                    "best",
                    "scanned",
                    "eligible",
                    "moves",
                    "novel",
                    "work",
                    "truncated",
                )
            },
        )
