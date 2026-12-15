"""Reproduce the panel comparisons after independent replay."""

import csv
import sys
from collections import Counter
from math import comb
from pathlib import Path


def report(out):
    with (out / "results.tsv").open() as stream:
        r = [
            {
                k: int(v) if not k.endswith("_row") and k != "reduced" else v
                for k, v in x.items()
            }
            for x in csv.DictReader(stream, delimiter="\t")
        ]
    if len(r) != 200:
        raise ValueError("incomplete panel")
    print(
        "method\talone_exact\tbeats_pair\tbeats_prior\tpoints_above_prior\twith_prior_exact"
    )
    for k in (
        "native",
        "g4",
        "pair",
        "five",
        "integral",
        "separate",
        "network",
        "hubs",
        "matching",
        "plain",
        "uniform",
        "pressure",
        "mixed_loose",
        "mixed",
        "optimum",
    ):
        print(
            k,
            sum(a[k] == a["optimum"] for a in r),
            sum(a[k] > a["pair"] for a in r),
            sum(a[k] > max(a["pair"], a["native"]) for a in r),
            sum(max(0, a[k] - max(a["pair"], a["native"])) for a in r),
            sum(max(a[k], a["native"], a["pair"]) == a["optimum"] for a in r),
            sep="\t",
        )
    for l, h in [
        ("plain", "pressure"),
        ("uniform", "pressure"),
        ("mixed_loose", "mixed"),
        ("network", "hubs"),
        ("five", "mixed"),
        ("integral", "separate"),
        ("separate", "network"),
        ("network", "mixed"),
        ("network", "pressure"),
        ("network", "plain"),
        ("network", "uniform"),
        ("matching", "mixed"),
    ]:
        print(h, "minus", l, sorted(Counter(a[h] - a[l] for a in r).items()))
    print(
        "positive pressure, integer lift",
        Counter((float(a["reduced"]) > 0, a["pressure"] > a["network"]) for a in r),
    )
    print("fractional payment", sum(a["fractional"] > 0 for a in r))
    print(
        "mixed-specific message lifts",
        [a["case"] for a in r if a["mixed"] > a["mixed_loose"]],
    )
    print(
        "above five and prior",
        sum(a["mixed"] > max(a["native"], a["five"], a["pair"]) for a in r),
    )
    print(
        "unresolved lower",
        [
            (a["case"], max(a["mixed"], a["native"], a["pair"]), a["optimum"])
            for a in r
            if max(a["mixed"], a["native"], a["pair"]) < a["optimum"]
        ],
    )
    print(
        "extra mixed cells", sum(15 * comb(a["n"], 4) * comb(a["blocks"], 2) for a in r)
    )


if __name__ == "__main__":
    report(Path(sys.argv[1]))
