"""Exploratory equal-check selection for directed and strict future gains."""

import argparse
import itertools
from pathlib import Path

import numpy as np
from adapt_history_fit import MODELS
from adapt_history_frames import SEQUENCES
from qualify_joint import require, table
from response_history import uniform_top


def refine(base, score):
    # All values already rounded. Keep the primary ordering exact.
    _, code = np.unique(base, return_inverse=True)
    lo, hi = score.min(), score.max()
    return code + (score - lo) / (2 * max(1.0, hi - lo))


def gate(anchors, x, pulse, y, preserve):
    starts = np.r_[0, np.flatnonzero(np.diff(anchors)) + 1, len(y)]
    groups = [slice(i, j) for i, j in itertools.pairwise(starts)]
    require(len(np.unique(anchors)) == len(groups), "non-contiguous anchor")
    first = []
    predicted = []
    outcome = []
    for group in groups:
        keys = x[group]
        if preserve:
            keys = refine(pulse[group], keys)
        chosen = uniform_top(keys, 1)
        first.append(pulse[group].max())
        predicted.append(np.round(chosen @ x[group], 9))
        outcome.append(chosen @ y[group])
    priority = (
        refine(np.array(first), np.array(predicted))
        if preserve
        else np.array(predicted)
    )
    k = (len(groups) + 3) // 4
    top = uniform_top(priority, k)
    return k, top @ outcome


def quota(base, out):
    out.mkdir()
    details = []
    for lane, seq in SEQUENCES.items():
        for t in range(1, len(seq) - 1):
            tag = f"{lane}{t}"
            with np.load(base / "forecasts" / f"{tag}.npz") as r:
                anchors = r["arms"][:, 0]
                forecasts = r["action"]
            for horizon in (1, 2):
                if t + horizon >= len(seq):
                    continue
                with np.load(base / "report" / f"{tag}-{horizon}.npz") as source:
                    y = source["labels"]
                for j, name in enumerate((*MODELS, "ceiling")):
                    x = forecasts[j] if j < len(forecasts) else y
                    values = {}
                    for key, u in zip(
                        ["gain", "strict", "hit", "strict_hit"], range(4), strict=True
                    ):
                        for mode in ("full", "tie"):
                            quota, score = gate(
                                anchors,
                                x[:, u],
                                forecasts[2, :, u],
                                y[:, u],
                                mode == "tie",
                            )
                            values[mode + "_" + key] = score
                    details.append(
                        dict(
                            step=tag,
                            horizon=horizon,
                            method=name,
                            quota=quota,
                            **values,
                        )
                    )
    table(out / "details.tsv", details)
    summary = []
    for horizon in (1, 2):
        for method in (*MODELS, "ceiling"):
            rows = [
                r for r in details if r["horizon"] == horizon and r["method"] == method
            ]
            summary.append(
                dict(
                    horizon=horizon,
                    method=method,
                    **{k: sum(r[k] for r in rows) for k in list(rows[0])[3:]},
                )
            )
    table(out / "summary.tsv", summary)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--out", type=Path)
    args = cli.parse_args()
    quota(args.archive, args.out or args.archive / "quota")
