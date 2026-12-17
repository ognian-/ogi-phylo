"""Log cost vectors of repriced winners against the historical d10 witness."""

import json
from argparse import ArgumentParser
from pathlib import Path

import numpy as np
from cursors_signal import Forest
from repairs_signal import digest, forest, require
from stitches_signal import PREVIOUS
from stitches_signal_check import counter


def record(g):
    v = np.zeros(667, dtype=int)
    v[list(g.active)] = counter(g)(g.witness)
    return v


def run(root):
    h = root / "signal"
    g = forest(root.parent / PREVIOUS, "d10", True)
    baseline = record(g)
    entries = []
    for p in sorted((h / "refined").glob("*/paid.json")):
        r = json.loads(p.read_text())[-1]
        q = p.parent / f"{r['step']:02}"
        t = Forest(q)
        require(t.obs == g.obs and t.reference == g.reference, "inputs")
        costs = record(t)
        winner = q / "witness.pb"
        shifts = {
            str(i + 1): int(costs[i] - baseline[i])
            for i in np.flatnonzero(baseline != costs)
        }
        entries.append(
            {
                "name": p.parent.name,
                "witness": str(winner.relative_to(root)),
                "sha256": digest(winner),
                "score": int(costs.sum()),
                "changes": shifts,
                "absolute": list(map(int, costs)),
            }
        )
        print(p.parent.name, int(costs.sum()), shifts, flush=True)
    (h / "anchors.json").write_text(json.dumps(entries))


if __name__ == "__main__":
    cli = ArgumentParser()
    cli.add_argument("root", type=Path)
    a = cli.parse_args()
    run(a.root)
