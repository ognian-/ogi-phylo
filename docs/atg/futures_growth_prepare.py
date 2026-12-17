"""Build the d10 candidate bank from unit supports before branch-specific price searches."""

from argparse import ArgumentParser
from pathlib import Path
from time import monotonic

import numpy as np
from construct_records import require
from cursors_dual_reprice import clean_rows, pack
from turns_branch import load


def run(a):
    t = monotonic()
    b, d = load(a.start)
    raw = np.load(a.raw)["raw"]
    require(
        raw.shape == (667, 298)
        and np.array_equal(raw.max(1), [len(set(k)) - 1 for k in raw]),
        "canonical symbols",
    )
    ids = clean_rows(b, 876707)
    x = d["x"][:667]
    slack = b.rows[ids, :667] @ x - b.rhs[ids]
    print("bank", len(ids), slack.min(), slack.max(), x.min(), x.max(), flush=True)
    mask = pack(b.rows, ids)
    words = np.empty(len(ids), int)
    for k in range(0, len(ids), 2048):
        q = mask[k : k + 2048]
        y = np.zeros((len(q), 298), np.uint64)
        for j in range(32):
            idx = np.flatnonzero(q[:, 0] > j)
            y[idx] |= raw[q[idx, j + 1]].astype(np.uint64) << (2 * j)
        y.sort(axis=1)
        words[k : k + len(y)] = 1 + (y[:, :-1] != y[:, 1:]).sum(axis=1)
    single = raw.max(axis=1).astype(int)
    absolute = b.rows[ids, :667] @ single + b.rhs[ids]
    h = absolute + 1 - words
    use = (h >= 0) & (h <= 1)
    for height in range(3):
        print(
            "H",
            height,
            [
                (c, int(np.sum((h == height) & (slack < c))))
                for c in [1.0e-6, 0.1, 0.25, 0.5, 1, 1.999, 999]
            ],
            round(monotonic() - t, 1),
            flush=True,
        )
    np.savez(
        a.out,
        raw=raw,
        x=x,
        packed=mask[use],
        h=h[use],
        id=ids[use],
        debit=b.rhs[ids[use]],
        absolute=absolute[use],
        costs=single,
        slack=slack[use],
    )


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    for name in ["start", "raw", "out"]:
        cli.add_argument(name, type=Path)
    run(cli.parse_args())
