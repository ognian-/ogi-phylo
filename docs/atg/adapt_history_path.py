"""Measure turnover and disagreement on trajectories sharing a prefix."""

import argparse
from pathlib import Path

import numpy as np
from adapt_history_fit import MODELS
from adapt_history_frames import SEQUENCES
from d1_contacts import digest
from qualify_joint import require, table
from response_history import uniform_top


def motion(current, first, second):
    # Check the co-area identity for path lengths and reversals on a line.
    travel = np.abs(current - first) + np.abs(second - first)
    net = np.abs(current - second)
    require(
        np.all(travel >= net) and np.all((travel - net) % 2 == 0), "trajectory parity"
    )
    return travel, (travel - net) // 2


def diagnostics(base, out):
    predictions = base / "forecasts"
    labels = base / "report"
    out.mkdir()
    records = []
    for lane, seq in SEQUENCES.items():
        for t in range(1, len(seq) - 2):
            token = f"{lane}{t}"
            with (
                np.load(predictions / f"{token}.npz") as r,
                np.load(labels / f"{token}-1.npz") as x,
                np.load(labels / f"{token}-2.npz") as y,
            ):
                require(
                    np.array_equal(x["arms"], y["arms"])
                    and np.array_equal(x["arms"], r["arms"]),
                    "action drift",
                )
                a = r["action"]
                gate = a[0, :, 2]
                travel, reversal = motion(
                    a[0, :, 0], x["labels"][:, 0], y["labels"][:, 0]
                )
                quota = (len(gate) + 3) // 4
                for m, name in enumerate(MODELS):
                    p = a[m, :, 2]
                    expected_change = np.abs(p - gate)
                    pvar = p * (1 - p)
                    k = (
                        uniform_top(expected_change, quota),
                        uniform_top(pvar, quota),
                        uniform_top(abs(a[m, :, 0] - a[0, :, 0]), quota),
                    )
                    records.append(
                        {
                            "step": token,
                            "method": name,
                            "offers": len(gate),
                            "quota": quota,
                            "moves": np.sum(travel > 0),
                            "travel": travel.sum(),
                            "net": (travel - 2 * reversal).sum(),
                            "reversals": np.sum(reversal > 0),
                            "change": k[0] @ travel,
                            "uncertainty": k[1] @ travel,
                            "displacement": k[2] @ travel,
                        }
                    )
    table(out / "variation.tsv", records)
    sums = []
    for method in MODELS:
        sums.append(
            {
                "method": method,
                **{
                    k: sum(r[k] for r in records if r["method"] == method)
                    for k in list(records[0])[2:]
                },
            }
        )
    table(out / "summary.tsv", sums)
    branch = []
    for t, h in [(1, 1), (1, 2), (2, 1), (2, 2)]:
        require(
            digest(predictions / f"E{t}.npz") == digest(predictions / f"L{t}.npz"),
            "common prefix changed",
        )
        with (
            np.load(labels / f"E{t}-{h}.npz") as a,
            np.load(labels / f"L{t}-{h}.npz") as b,
        ):
            require(np.array_equal(a["arms"], b["arms"]), "identity changed")
            diff = a["labels"] - b["labels"]
            branch.append(
                {
                    "prefix": t,
                    "horizon": h,
                    "actions": len(diff),
                    "different": np.sum(diff[:, 0] != 0),
                    "different_sign": np.sum(diff[:, 2] != 0),
                    "different_strict": np.sum(diff[:, 3] != 0),
                    "floor_mse": np.square(diff[:, 0]).mean() / 4,
                    "floor_brier": np.square(diff[:, 2]).mean() / 4,
                }
            )
    table(out / "fork.tsv", branch)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--out", type=Path)
    args = cli.parse_args()
    diagnostics(args.archive, args.out or args.archive / "paths")
