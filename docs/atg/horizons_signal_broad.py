"""Cross-tabulate cut requirements and independent mutation-menu screening."""

import json
from argparse import ArgumentParser
from collections import Counter
from pathlib import Path

import numpy as np
from repairs_signal import digest, require


def run(root):
    d = root / "signal"
    wide = json.loads((d / "broad.json").read_text())
    gate = np.loadtxt(d / "all.gate", dtype=int)
    require(len(wide) == 8 and gate.shape == (3576, 7), "incomplete panel")
    paid = np.array([[rows[str(q)] for q in range(3576)] for rows in wide.values()])
    low = paid[:, :, 1]
    require((low > 0).all(), "truncated cut DP")
    basis = root / "branch/nearest5.json"
    panel = json.loads(basis.read_text())
    require(panel["anchors"] == digest(d / "anchors.json"), "cohort changed")
    restricted = panel["eligible"]
    stop = gate[:, 0] > 0
    print(
        "basis",
        digest(basis),
        "largest demand",
        paid[:, :, 0].max(),
        "max probes",
        paid[:, :, 2].max(),
    )
    print("reasons", sorted(Counter(map(int, gate[:, 1])).items()))
    print("sites", Counter(map(int, gate[:, 0])))
    overall = low.min(axis=0)
    for name, q in [
        ("all", np.arange(3576)),
        ("broad", np.array(panel["broad"])),
        ("eligible", np.array(restricted)),
        ("unhit", np.array([i for i in restricted if not stop[i]], dtype=int)),
    ]:
        print(
            name,
            len(q),
            "screened",
            stop[q].sum(),
            "original",
            Counter(map(int, low[0, q])),
            "best",
            Counter(map(int, overall[q])),
            "gain",
            int((overall[q] < low[0, q]).sum()),
        )
        if len(q):
            print(
                "minimum",
                int(overall[q].min()),
                "ids",
                [int(i) for i in q if overall[i] == overall[q].min()][:15],
            )


if __name__ == "__main__":
    cli = ArgumentParser()
    cli.add_argument("root", type=Path)
    run(cli.parse_args().root)
