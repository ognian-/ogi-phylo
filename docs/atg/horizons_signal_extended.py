"""Reopen the bounded-menu residues with larger domains and branch budget."""

import json
from argparse import ArgumentParser
from pathlib import Path

from horizons_signal_closure import run as reconcile
from horizons_signal_run import evaluate


def extend(d, offset, stride):
    data = json.loads((d / "full.json").read_text())["outcomes"]
    eligible = [i for i in data if data[i] in ("limit", "sat")]
    out = d / "extended"
    out.mkdir(exist_ok=True)
    for name in ["split", "soft.so"]:
        dest = out / name
        if not dest.exists():
            try:
                dest.symlink_to(d / name)
            except FileExistsError:
                pass
    for i in eligible[offset::stride]:
        label = f"defer-{i}"
        dest = out / (label + ".in")
        if not dest.exists():
            dest.symlink_to(d / dest.name)
        evaluate(out, label)
        result = out / f"{label}.closed.json"
        if result.exists() and json.loads(result.read_text())["status"] == "limit":
            reconcile(out, label, 300)


if __name__ == "__main__":
    cli = ArgumentParser()
    cli.add_argument("d", type=Path)
    cli.add_argument("--offset", type=int, default=0)
    cli.add_argument("--stride", type=int, default=1)
    args = cli.parse_args()
    extend(args.d.resolve(), args.offset, args.stride)
