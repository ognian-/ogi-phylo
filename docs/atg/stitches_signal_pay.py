"""Publish selected physical profiles in the original shared grammar and replay."""

import argparse
from pathlib import Path

from frontier_actions import read
from preserve_rights_open import invoke
from repairs_signal_native import opening
from stitches_signal import PREVIOUS, digest, require, table
from survive_predict import read_rows


def pay(root, check, dense=False):
    prev = root.parent / PREVIOUS
    pre = prev / "release/install"
    original, snapshot = opening(prev, "d10")
    meta = read(original / "RESULT.json")
    owner = {
        "reference": meta["reference_sha256"],
        "alignment": meta["observations_sha256"],
    }
    folders = root / "signal"
    plan = [
        ("near19", "joint", "pay"),
        ("one", "joint", "repair"),
        ("last", "hard", "repair"),
        ("nearest", "joint", "target"),
        ("extent", "joint", "pay"),
        ("fixed", "joint", "target"),
    ]
    choices = []
    for group, policy, kind in plan:
        (file,) = (folders / group).glob(f"{policy}-891903-*/choices.tsv")
        (row,) = [r for r in read_rows(file) if r["kind"] == kind]
        require(digest(Path(row["path"])) == row["sha256"], "donor")
        choices.append((group, row))
    if dense:
        choices = [
            (
                r["method"],
                {
                    "path": str(folders / "chart/dense" / (r["method"] + ".pb")),
                    "price": r["best"],
                },
            )
            for r in read_rows(folders / "chart/dense/summary.tsv")
        ]
    dest = "paid-dense" if dense else "paid"
    records = []
    for mode, specs in [("forward", choices), ("reverse", choices[::-1])]:
        folder = folders / dest / mode
        cmd = [
            pre / "bin/larch3",
            "joint",
            "--source",
            original / "source.pb",
            "--shared-grammar",
            "--grammar-snapshot",
            snapshot,
            "--out",
            folder / "run",
            "--unguided",
            "--rounds",
            0,
            "--proof-work",
            128000,
            "--proof-total-work",
            128000,
            "--proof-candidates",
            0,
            "--proof-preflight",
            "--verify-work",
            1000000,
            "--seed",
            788039,
        ]
        for _, r in specs:
            cmd.extend(["--donor", r["path"]])
        audit, steps = invoke(pre, folder, cmd, owner, 13, check)
        require(
            steps[0]["total"] == 629 and len(steps) == len(specs) + 1, "wrong prefix"
        )
        for i, (group, row) in enumerate(specs):
            step = steps[i + 1]
            require(step["offered_total"] == int(row["price"]), "diverged")
            records.append(
                {
                    "run": mode,
                    "step": i,
                    "group": group,
                    "donor": row["path"],
                    "literal": step["offered_total"],
                    "accepted": int(step["accepted"]),
                    "edges": step["edges"] - steps[i]["edges"],
                    "total": step["total"],
                    "run_work": audit["work"],
                    "receipt": audit["receipt"],
                }
            )
            print(mode, group, records[-1]["literal"], records[-1]["total"], flush=True)
    file = folders / (dest + ".tsv")
    table(file, records, check=check or file.exists())


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--dense", action="store_true")
    a = cli.parse_args()
    pay(a.archive.resolve(), a.check, a.dense)
