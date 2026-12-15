"""Enumerate the planned geometry comparisons, without executing any fits.

Each row denotes a feature extraction and readout configuration. One row can
be scored on several outcomes and transferred to more than one cohort.
"""

import argparse
import csv
import sys
from itertools import combinations, product

CHANNELS = ("site", "grammar", "physical", "proof")
# Each carrier exposes two compatible mappings to functions on proposals.
# A directed square or an interval in a zigzag has its own interpretation.
CARRIERS = {
    "response": ("svd", "ridge"),
    "lift": ("svd", "ridge"),
    "metric": ("heat", "resolvent"),
    "sheaf": ("heat", "resolvent"),
    "star": ("local", "glued"),
    "witness": ("hodge", "resolvent"),
}
CLOCKS = ("current", "lags", "lag_svd", "outcome_svd")
READOUTS = ("local", "transfer")
SPECIAL = {
    "hull": (("isotropic", "conditional"), ("exposure", "margin"), ("current", "lags")),
    "flow": (("squares", "causal"), ("transport", "defect"), ("prefix",)),
    "zigzag": (("inclusion",), ("age", "deletion"), ("prefix",)),
    "residue": (
        ("prime", "prime_power"),
        ("bottleneck", "deficit"),
        ("current", "lags"),
    ),
}
HEADER = ("views", "carrier", "operator", "readout", "clock")


def rows():
    for k in range(1, len(CHANNELS) + 1):
        for views in combinations(CHANNELS, k):
            label = "+".join(views)
            for carrier, ops in CARRIERS.items():
                for config in product(ops, READOUTS, CLOCKS):
                    yield (label, carrier, *config)
            for carrier, axes in SPECIAL.items():
                if carrier == "residue" and "proof" not in views:
                    continue
                if carrier == "hull" and "physical" not in views:
                    continue
                for config in product(*axes):
                    yield (label, carrier, *config)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--counts", action="store_true")
    args = parser.parse_args()
    plans = list(rows())
    if len(plans) != len(set(plans)) or not all(len(p) == len(HEADER) for p in plans):
        raise ValueError("ambiguous configurations")
    if args.counts:
        for name in (*CARRIERS, *SPECIAL):
            print(name, sum(row[1] == name for row in plans))
        print("total", len(plans))
    else:
        writer = csv.writer(sys.stdout, delimiter="\t", lineterminator="\n")
        writer.writerow(HEADER)
        writer.writerows(plans)


if __name__ == "__main__":
    main()
