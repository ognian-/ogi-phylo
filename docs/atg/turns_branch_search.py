"""Branch on integer site costs with a compact persistent separation cache.

Uncached inequalities may be omitted at fractional nodes because the only
accepted exclusion is a complete tree of exact leaf certificates. Every
integer proposal is checked against the entire projected and original bank.
"""

import argparse
from pathlib import Path
from unittest.mock import patch

import cursors_branch_search as runner
import numpy as np
import preserve_branch as br
from construct_records import require


class Cache(br.Solver):
    def __init__(self, bank, d, seed, args):
        super().__init__(bank, d, seed, args)
        root = np.load(args.prefix.with_suffix(".npz"))["x"][:667]
        gap = self.costs @ root - bank.rhs
        # Working rows include paid root rows and the tightest constraints on
        # fractional and integral reference points. Later full scans contribute
        # their highest violations permanently.
        sg = bank.rows @ seed - bank.rhs
        ids = np.lexsort((np.arange(len(sg)), -bank.rhs, np.round(gap, 7), sg))
        best = np.argsort(np.round(gap, 7), kind="stable")
        self.rows = np.unique(
            np.r_[self.ids, ids[: args.cache // 2], best[: args.cache // 2]]
        )
        self.mesh = self.costs[self.rows]

    def fit(self):
        for step in range(300):
            v, x, y = self.solve()
            self.stamp[self.ids[y > 1e-9]] += 1
            if v > self.target + 1e-5:
                return v, x, br.pay(self.ids, y), step
            integral = np.max(np.abs(x - np.round(x))) <= 1e-6
            if step >= self.a.rounds and not integral:
                return v, x, None, step
            if integral or step == 0 and self.count["nodes"] % self.a.refresh == 0:
                g = self.b.rhs - self.costs @ x
                self.count["scans"] += 1
                ids = np.flatnonzero(g > 1e-6)
                batch = ids[np.argsort(-g[ids], kind="stable")[: self.a.batch]]
                if len(batch):
                    self.rows = np.union1d(self.rows, batch)
                    self.mesh = self.costs[self.rows]
            else:
                g = self.b.rhs[self.rows] - self.mesh @ x
                self.count["local"] += 1
                cand = np.flatnonzero(g > 1e-6)
                batch = self.rows[
                    cand[np.argsort(-g[cand], kind="stable")[: self.a.batch]]
                ]
            if not len(batch):
                return v, x, None, step
            self.prune(x, y)
            self.ids = np.r_[self.ids, batch]
            self.count["peak_rows"] = max(self.count["peak_rows"], len(self.ids))
            br.ap.add(self.h, self.b.rows[batch], self.b.rhs[batch])
        raise br.Limit


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("root", type=Path)
    cli.add_argument("prefix", type=Path)
    cli.add_argument("seed", type=Path)
    cli.add_argument("name")
    cli.add_argument("--near", action="store_true")
    cli.add_argument("--target", type=int, default=627)
    cli.add_argument("--seconds", type=int, default=480)
    cli.add_argument("--probes", type=int, default=4)
    cli.add_argument("--pivots", type=int, default=0)
    cli.add_argument("--batch", type=int, default=40)
    cli.add_argument("--keep", type=int, default=1300)
    cli.add_argument("--rounds", type=int, default=3)
    cli.add_argument("--refresh", type=int, default=18)
    cli.add_argument("--cache", type=int, default=28000)
    cli.set_defaults(check=False, transfers=False, start=None)
    a = cli.parse_args()
    require(
        a.refresh > 0 and a.cache > 0 and a.probes > 0 and a.name != a.prefix.name,
        "invalid settings",
    )
    with patch.object(br, "Solver", Cache):
        runner.run(a)
