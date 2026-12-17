"""Price candidates *above* the violation of the underlying projection."""

import json
from argparse import ArgumentParser
from pathlib import Path
from time import monotonic

import numpy as np
from active_parity_project import incidence
from futures_growth import audit
from stitches_growth_grade import chunks


def margins(menu, points):
    A = incidence([s for s, b, I, w in menu], 667)
    B = incidence([I for s, b, I, w in menu], 667)
    w = np.array([w for s, b, I, w in menu])
    base = np.array([b for s, b, I, w in menu])
    x = points[:, :667]
    slack = A @ x.T - base[:, None]
    bonus = w[:, None] - (B @ x.T)
    violation = bonus - w[:, None] * slack
    return slack, violation


def run(a):
    t = monotonic()
    data = np.load(a.data)
    rows = json.loads(a.source.with_suffix(".raw").read_bytes())
    points = np.load(a.source.with_suffix(".panel.npz"))["points"]
    live = np.vstack([chunks(a.branch / "d2"), chunks(a.branch / "d3")])
    keep = []
    top = np.zeros((len(rows), len(points)), np.float32)
    active = np.zeros(len(live), bool)
    total = 0
    for i in range(0, len(rows), 1024):
        menu = rows[i : i + 1024]
        slack, net = margins(menu, points)
        valid = (slack >= -1.0e-7) & (net > 1.0e-6)
        total += int(valid.any(axis=1).sum())
        scores = net / np.array([w + 2 for s, b, I, w in menu])[:, None]
        top[i : i + len(menu)] = np.where(valid, scores, 0)
        _, integer = margins(menu, live)
        active |= (integer > 0).any(axis=0)
        keep.extend(i + int(j) for j in np.flatnonzero((integer > 0).any(axis=1)))
    print(
        "nonnegative",
        total,
        int(np.any(top, axis=0).sum()),
        float(top.max()),
        "discrete",
        len(keep),
        int(active.sum()),
        np.flatnonzero(active[:55]).tolist(),
        round(monotonic() - t, 2),
        flush=True,
    )
    for col in top.T:
        jj = np.flatnonzero(col > 0)
        keep.extend(jj[np.argsort(-col[jj], kind="stable")[: a.limit]].tolist())
    rows = [rows[j] for j in sorted(set(keep))]
    print("selected", len(rows), round(monotonic() - t, 2), flush=True)
    hits, best = audit(rows, data["raw"], data["costs"], points)
    print(
        "replay",
        len(rows),
        int(np.sum(hits > 0)),
        float(best.max(initial=0)),
        round(monotonic() - t, 2),
        flush=True,
    )
    a.out.with_suffix(".cuts").write_text(json.dumps(rows))


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    for name in ["data", "source", "branch", "out"]:
        cli.add_argument(name, type=Path)
    cli.add_argument("--limit", type=int, default=10)
    run(cli.parse_args())
