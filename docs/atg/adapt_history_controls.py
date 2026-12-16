"""Exploratory sensitivity to wider root discounts and direct support counts."""

import argparse
from pathlib import Path

import numpy as np
from adapt_history import prices
from adapt_history_fit import load
from adapt_history_frames import SEQUENCES
from adapt_history_quota import gate
from qualify_joint import require, table


def controls(root, arms):
    costs, observed = prices(root, root, arms)
    require(observed.all(), "unknown current contact")
    hold = np.minimum(costs[:, :, 0], costs[:, :, 1])
    take = costs[:, :, 2]
    baseline = hold.min(1, keepdims=True)
    enabled = take.min(1, keepdims=True)
    votes = hold > take
    degree = np.array([root.degree[i] + root.degree[j] for i, j in arms])
    yield "votes", votes.sum(1)
    yield "votes_then_sparse", votes.sum(1) - degree / (1 + degree.max())
    yield "closest_cost", -np.min(np.where(votes, take - baseline, np.inf), axis=1)
    yield "local", (hold - take).sum(1)
    total = np.zeros(len(arms))
    for d in range(1, 25):
        total += (np.minimum(baseline, hold - d) - np.minimum(enabled, take - d)).sum(1)
        if d in (1, 2, 3, 4, 5, 6, 8, 12, 16, 24):
            yield f"width_{d}", np.round(total / (d * take.shape[1]), 9)


def run(base, out):
    out.mkdir()
    details = []
    for lane, seq in SEQUENCES.items():
        for t in range(1, len(seq) - 1):
            tag = f"{lane}{t}"
            with np.load(base / "forecasts" / f"{tag}.npz") as r:
                anchors = r["arms"]
                pulse = r["action"][2, :, 1]
            rules = dict(controls(load(base, lane, t), anchors))
            require(np.array_equal(rules["width_3"], pulse), "baseline controls")
            for h in (1, 2):
                if t + h >= len(seq):
                    continue
                with np.load(base / "report" / f"{tag}-{h}.npz") as f:
                    label = f["labels"][:, 1]
                for method, score in rules.items():
                    k, v = gate(anchors[:, 0], score, pulse, label, False)
                    _, z = gate(anchors[:, 0], score, pulse, label, True)
                    details.append(
                        {
                            "step": tag,
                            "horizon": h,
                            "method": method,
                            "quota": k,
                            "full": v,
                            "secondary": z,
                        }
                    )
    table(out / "details.tsv", details)
    summary = []
    for h in (1, 2):
        for method in dict.fromkeys(r["method"] for r in details):
            chosen = [r for r in details if r["horizon"] == h and r["method"] == method]
            summary.append(
                dict(
                    horizon=h,
                    method=method,
                    **{
                        k: sum(r[k] for r in chosen)
                        for k in ("quota", "full", "secondary")
                    },
                )
            )
    table(out / "summary.tsv", summary)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--out", type=Path)
    args = cli.parse_args()
    run(args.archive, args.out or args.archive / "controls")
