"""Exploratory paired contrast of arm-specific exposure before and after projection."""

import argparse
from pathlib import Path

import numpy as np
from alternatives_rights import read_rows
from frontier_actions import require, table
from horizons_race_events import CLOCKS, GROUPS
from horizons_race_metrics import bounds


def run(h, check):
    root = h / "race"
    records = read_rows(root / "births.tsv")
    catalog = read_rows(root / "expanded.tsv")
    outputs = []
    for group, n in GROUPS.items():
        current = [r for r in catalog if r["group"] == group]
        require(len(current) == 2 * n, "unpaired")
        for period in CLOCKS:
            cases = {f"test-{i:03d}": i for i in range(n)}
            sample = [
                r for r in records if r["group"] == group and int(r["period"]) == period
            ]
            for field in ("now", "end"):
                for strict in (True, False):
                    for late in (False, True):
                        mass = np.zeros((n, 4))
                        for r in sample:
                            if late and int(r["tick"]) <= 2:
                                continue
                            present = []
                            for name in (field, "other_" + field):
                                present.append(
                                    int(
                                        r[name] != ""
                                        and (not strict or int(r[name]) < 0)
                                    )
                                )
                            mass[cases[r["case"]], present[0] + 2 * present[1]] += (
                                float(r["share"])
                            )
                        if mass.sum() == 0:
                            continue
                        delta = mass[:, 1] - mass[:, 2]
                        lo, hi = bounds(delta)
                        status = field + ("_strict" if strict else "_size")
                        outputs.append(
                            {
                                "group": group,
                                "period": period,
                                "position": field,
                                "strict": int(strict),
                                "late": int(late),
                                "inventory": sum(int(r[status]) for r in current),
                                "mass": mass.sum(),
                                "none": mass[:, 0].sum(),
                                "same_only": mass[:, 1].sum(),
                                "other_only": mass[:, 2].sum(),
                                "both": mass[:, 3].sum(),
                                "net": delta.sum(),
                                "lo": lo,
                                "hi": hi,
                            }
                        )
    path = root / "target.tsv"
    table(path, outputs, check=check or path.exists())


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("h", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.h.resolve(), args.check)
