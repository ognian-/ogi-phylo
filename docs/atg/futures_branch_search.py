"""Warm splitting over d10 with a compact, reusable separation queue."""

import argparse
from pathlib import Path
from unittest.mock import patch

import numpy as np
import preserve_branch as br
from construct_records import require
from cursors_branch_search import run
from stitches_branch import read
from stitches_branch_search import Monotone


class Warm(Monotone):
    """Only candidate discovery uses the smaller matrix. All results are replayed."""

    def __init__(self, bank, d, seed, args):
        super().__init__(bank, d, seed, args)
        first = read(args.old / "end.info")["rows"]
        past = sorted(br.bi.terms(read(args.old / "reprice.tree")))
        active = []
        for tag in ("d2", "d3"):
            active += read(args.root / (tag + ".json"))["active"]
        # The two artificial rectangle sums follow the ordinary rows, so
        # their old indices would have become new rows after extension.
        active = [i for i in active if i < first]
        self.hot = np.unique(
            np.r_[past, active, np.arange(first, len(bank.rhs)), self.ids]
        ).astype(np.int64)
        self.pool = self.costs[self.hot]
        self.nomore = np.zeros(len(bank.rhs), dtype=bool)
        self.nomore[self.hot] = True
        self.origin = len(self.hot)
        self.new = []
        print("warm", self.origin, flush=True)

    def separate(self, x, full):
        if full:
            gap = self.b.rhs - self.costs @ x
            cand = np.flatnonzero(gap > 1e-6)
            self.count["checks"] += 1
        else:
            gap = self.b.rhs[self.hot] - self.pool @ x
            cand = np.flatnonzero(gap > 1e-6)
            self.count["short"] += 1
        if not len(cand):
            return np.empty(0, dtype=np.int64)
        ids = cand[np.argsort(-gap[cand], kind="stable")[: self.a.batch]]
        if full:
            add = ids[~self.nomore[ids]]
            if len(add):
                self.nomore[add] = True
                self.hot = np.r_[self.hot, add]
                self.new.extend(add.tolist())
                self.pool = self.costs[self.hot]
                self.count["retained"] += len(add)
        return ids if full else self.hot[ids]

    def fit(self):
        for step in range(300):
            v, x, y = self.solve()
            self.stamp[self.ids[y > 1e-9]] += 1
            if v > self.target + 1e-5:
                return v, x, br.pay(self.ids, y), step
            integer = np.max(abs(x - np.round(x))) <= 1e-6
            if step >= self.a.rounds and not integer:
                return v, x, None, step
            full = step == 0 and self.count["nodes"] % self.a.interval == 0
            batch = self.separate(x, full)
            if not len(batch) and not full:
                # A non-integral LP vector is only a split proposal. Force
                # an audit on every integral vector even at an early exit.
                if not integer and step > 0:
                    return v, x, None, step
                batch = self.separate(x, True)
            if not len(batch):
                return v, x, None, step
            self.prune(x, y)
            require(not np.intersect1d(batch, self.ids).size, "duplicate active")
            self.ids = np.r_[self.ids, batch]
            self.count["peak_rows"] = max(self.count["peak_rows"], len(self.ids))
            br.ap.add(self.h, self.b.rows[batch], self.b.rhs[batch])
        raise br.Limit


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    for k in ("old", "root", "prefix", "seed"):
        cli.add_argument(k, type=Path)
    cli.add_argument("name")
    cli.add_argument("--near", action="store_true")
    cli.add_argument("--seconds", type=int, default=300)
    cli.add_argument("--interval", type=int, default=16)
    cli.set_defaults(
        check=False,
        start=None,
        transfers=False,
        target=628,
        probes=3,
        pivots=0,
        batch=64,
        keep=1600,
        rounds=3,
    )
    with patch.object(br, "Solver", Warm):
        run(cli.parse_args())
