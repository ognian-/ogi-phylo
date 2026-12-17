"""Reconstruct delay until each paid gain and freeze all scorers without new outcomes."""

import argparse
from pathlib import Path

from alternatives_rights import read_rows, verify_pins
from construct_panel_donors import seal
from frontier_actions import require
from horizons_value_fit import LAST, OLD, history
from horizons_value_policy import BUDGET
from stitches_rights import save


def cost_curve(states, i, j):
    """Only improvements that were actually published by each work cutoff count."""
    start = states[i - 1]
    return {
        str(b): start.total
        - min(a.total for a in states[i - 1 : j] if a.used <= start.used + b * 10**6)
        for b in BUDGET
    }


def lock(root, check):
    q = root / "value"
    verify_pins(q / "training.json")
    records = read_rows(q / "training.tsv")
    trials = {}
    for cohort, archive, rel in (
        ("T", OLD, "tail"),
        ("H", OLD, "hold"),
        ("R", LAST, "panel"),
        ("L", LAST, "panel/long"),
    ):
        for r in read_rows(root.parent / archive / rel / "live.tsv"):
            if not r["policy"].startswith("01"):
                continue
            k = cohort, r["group"], r["case"]
            trials.setdefault(k, []).append(
                (r["policy"], history(r["folder"], r["policy"]))
            )
    targets = []
    for r in records:
        i = len(r["prefix"])
        j = i + int(r["jobs"]) // 2
        order = r["prefix"] + r["side"] * (j - i)
        curves = []
        for path, seq in trials[r["cohort"], r["group"], r["case"]]:
            if path.startswith(order):
                curves.append(cost_curve(seq, i, j))
        require(
            curves
            and all(c == curves[0] for c in curves)
            and max(curves[0].values()) <= int(r["gain"]),
            "clock mismatch",
        )
        targets.append(curves[0])
    save(q / "curves.tsv", targets, check)
    seal(
        q / "lock.json",
        [
            Path(__file__).resolve(),
            q / "training.json",
            q / "curves.tsv",
            root.parent / OLD / "tail/models.tsv",
            *(
                Path(__file__).resolve().with_name(m + ".py")
                for m in (
                    "horizons_value_policy",
                    "horizons_value_open",
                    "horizons_panel_start",
                    "futures_tail_grade",
                    "futures_hold_grade",
                    "futures_tail_paths",
                )
            ),
        ],
        check,
    )


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("archive", type=Path)
    p.add_argument("--check", action="store_true")
    args = p.parse_args()
    lock(args.archive.resolve(), args.check)
