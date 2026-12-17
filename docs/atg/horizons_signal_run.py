"""Run split generation, menus, laminar completion checks and soft bounds."""

import json
from argparse import ArgumentParser
from pathlib import Path
from subprocess import run

import numpy as np
from horizons_signal_closure import run as reconcile
from horizons_signal_covers import run as generate


def evaluate(root, idx, quick=False):
    rows = np.loadtxt(root / f"{idx}.in", dtype=int)
    impossible = [s + 1 for s, row in enumerate(rows) if len(set(row[1:299])) <= row[0]]
    if impossible:
        print(idx, "regions", impossible, flush=True)
        (root / f"{idx}.sol.json").write_text(
            json.dumps({"status": "regions", "sites": impossible})
        )
        return
    with (root / f"{idx}.in").open("rb") as fp, (root / f"{idx}.out").open("wb") as out:
        run(
            [
                root / "split",
                *(
                    [
                        "372",
                        "612",
                        "495",
                        "305",
                        "621",
                        "498",
                        "162",
                        "9",
                        "661",
                        "588",
                        "384",
                        "70",
                        "385",
                        "171",
                        "411",
                        "543",
                        "459",
                    ]
                    if quick
                    else []
                ),
            ],
            stdin=fp,
            stdout=out,
            check=True,
        )
    if quick:
        for line in (root / f"{idx}.out").read_text().splitlines():
            if line.startswith("result "):
                values = list(map(int, line.split()[1:]))
                if values[-2] and values[-1] > values[1]:
                    print(idx, "cut", values[0], flush=True)
                    (root / f"{idx}.sol.json").write_text(
                        json.dumps({"status": "cut", "site": values[0]})
                    )
                    return
    generate(root, idx)
    if json.loads((root / f"{idx}.sol.json").read_text())["status"] != "unsat":
        reconcile(root, idx, 30)


if __name__ == "__main__":
    cli = ArgumentParser()
    cli.add_argument("root", type=Path)
    cli.add_argument("ids", nargs="+", type=str)
    cli.add_argument("--quick", action="store_true")
    a = cli.parse_args()
    for i in a.ids:
        evaluate(a.root, i, a.quick)
