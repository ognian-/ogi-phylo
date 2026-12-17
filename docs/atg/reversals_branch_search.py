"""Warm branch separation using the last verified proof without an edit radius."""

import argparse
from pathlib import Path
from unittest.mock import patch

import numpy as np
import preserve_branch as br
from cursors_branch_search import run
from futures_branch_search import Warm
from stitches_branch import read
from stitches_branch_search import Monotone


class Support(Warm):
    def __init__(self, bank, d, seed, args):
        # Keep the new root LP; prioritize all 467 paid leaves of its predecessor.
        Monotone.__init__(self, bank, d, seed, args)
        old = args.old / "branch"
        terms = br.bi.terms(read(args.old / "split" / "joined.tree"))
        cover = read(args.old / "split" / "final.json")["selected"]
        first = read(old / "nine.info")["rows"]
        previous = [
            i
            for tag in ("d2", "d3", "d4")
            for i in read(old / (tag + ".json"))["active"]
            if i < 1_211_872
        ]
        self.hot = np.unique(
            np.r_[
                sorted(terms),
                cover,
                previous,
                np.arange(first, len(bank.rhs)),
                self.ids,
            ]
        ).astype(np.int64)
        self.pool = self.costs[self.hot]
        self.nomore = np.zeros(len(bank.rhs), dtype=bool)
        self.nomore[self.hot] = True
        self.origin = len(self.hot)
        self.new = []
        print("warm", self.origin, flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    for k in ("old", "root", "prefix", "seed"):
        cli.add_argument(k, type=Path)
    cli.add_argument("name")
    cli.add_argument("--near", action="store_true")
    cli.add_argument("--seconds", type=int, default=180)
    cli.add_argument("--interval", type=int, default=24)
    cli.add_argument("--probes", type=int, default=2)
    cli.add_argument("--rounds", type=int, default=2)
    cli.set_defaults(
        check=False,
        start=None,
        transfers=False,
        target=628,
        pivots=0,
        batch=64,
        keep=1200,
    )
    with patch.object(br, "Solver", Support):
        run(cli.parse_args())
