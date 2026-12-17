"""Warm splitting with exact single-row pruning on monotone d10 restrictions."""

import argparse
from pathlib import Path
from unittest.mock import patch

import numpy as np
import preserve_branch as br
from construct_records import require
from cursors_branch_search import run


def impossible(rows, rhs, hi, limit):
    # All coefficients are nonnegative. Every infeasible box with no total
    # budget constraint has a row that fails at the top corner. The same
    # test at the finite cap also excludes every affordable integer point.
    top = np.minimum(hi, limit).astype(np.int64)
    require(min(top) >= 0 and min(rows.data, default=0) >= 0, "monotone box")
    bad = np.flatnonzero(rows @ top < rhs)
    return int(bad[0]) if len(bad) else None


class Monotone(br.Solver):
    def solve(self):
        try:
            return super().solve()
        except ValueError:
            if int(self.h.getModelStatus()) != 8:
                raise
            cap = self.target - self.b.base
            k = impossible(self.b.rows[self.ids], self.b.rhs[self.ids], self.hi, cap)
            if k is None:
                raise
            y = np.zeros(len(self.ids))
            y[k] = cap + 1
            self.count["corner"] += 1
            # One integer unit of shortfall priced at cap+1 proves the
            # desired strict floor. The full tree still needs exact replay.
            return self.target + 1, self.lo.copy(), y


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    for k in ("root", "prefix", "seed"):
        cli.add_argument(k, type=Path)
    cli.add_argument("name")
    cli.add_argument("--near", action="store_true")
    cli.add_argument("--seconds", type=int, default=300)
    cli.set_defaults(
        check=False,
        start=None,
        transfers=False,
        target=628,
        probes=4,
        pivots=0,
        batch=32,
        keep=1450,
        rounds=2,
    )
    with patch.object(br, "Solver", Monotone):
        run(cli.parse_args())
