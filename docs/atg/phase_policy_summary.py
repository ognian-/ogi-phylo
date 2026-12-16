"""Descriptive calibration of the held proof forecasts."""

import argparse
from pathlib import Path

import numpy as np

from frontier_actions import digest, read, require, table
from phase_policy import ALL, CASES
from survive_predict import read_rows


def calibration(q, check):
    root = q / "policy"
    ledger = root / "proof_forecasts.tsv"
    require(
        digest(ledger) == read(root / "replay.json")["outputs"][ledger.name],
        "unverified forecast record",
    )
    rows = read_rows(ledger)

    def col(k):
        return np.array([float(r[k]) for r in rows]).reshape(len(CASES), len(ALL))

    y = col("present")
    gain = col("excess")
    metrics = []
    for name in (
        "coverage",
        "probability",
        "probability_conditional",
        "proof",
        "proof_conditional",
    ):
        x = col(name)
        target = gain if name.startswith("proof") else y
        selected = target[np.arange(len(y)), x.argmax(axis=1)]
        metrics.append(
            {
                "predictor": name,
                "actual_mean": target.mean(),
                "forecast_mean": x.mean(),
                "mse": np.mean((x - target) ** 2),
                "best_available": target.max(axis=1).sum(),
                "chosen": selected.sum(),
            }
        )
    output = root / "calibration.tsv"
    table(output, metrics, check=check or output.exists())


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    calibration(args.archive.resolve(), args.check)
