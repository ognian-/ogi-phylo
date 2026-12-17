"""Pay repeated exhaustive native TBR prices, independently reprice each winner."""

import json
from argparse import ArgumentParser
from pathlib import Path
from subprocess import run

import numpy as np
from cursors_signal import Forest
from horizons_signal_setup import BEFORE
from incidence import native, parse_tree
from repairs_signal import digest, require
from reversals_growth import observations
from stitches_signal_check import counter


def pay(root, name, check=False):
    a = root / "signal"
    binary = root.parent / BEFORE / "release/final/bin/larch3"
    source = root.parent / BEFORE / "branch/issued/source.pb"
    cur = a / f"{name}.pb"
    out = a / "refined" / name
    out.mkdir(parents=True, exist_ok=True)
    records = []
    raw = observations(source)
    goal = np.loadtxt(a / f"{name.rsplit('-', 1)[0]}.in", dtype=int)[:, 0]
    ancestor = native(source)
    tips = parse_tree(ancestor)[0]
    for step in range(24):
        d = out / f"{step:02d}"
        d.mkdir(exist_ok=True)
        witness = d / "witness.pb"
        status = d / "quote.txt"
        if not check and not status.exists():
            cmd = [
                binary,
                "joint",
                "--tbr-donor",
                cur,
                witness,
                "0",
                "5000000000",
                "536870912",
                "30000",
            ]
            p = run(cmd, text=True, capture_output=True, check=True)
            status.write_text(p.stdout)
            (d / "source.pb").symlink_to(witness)
        fields = dict(t.split("=") for t in status.read_text().split()[1:])
        before = int(fields["start"])
        best = int(fields["best"])
        require(
            fields["status"] == "complete"
            and int(fields["skipped"]) == 0
            and before == int(fields["literal"]),
            "native status",
        )
        g = Forest(d)
        costs = counter(g)(g.witness)
        require(
            g.obs == tips
            and g.reference == ancestor.reference
            and best == g.literal == g.start == int(costs.sum()),
            "physical",
        )
        require(np.array_equal(raw, observations(witness)), "terminal order")
        rec = {
            "step": step,
            "name": name,
            "binary": digest(binary),
            "input": digest(cur),
            "witness": digest(witness),
            "before": before,
            "best": best,
            "work": int(fields["work"]),
            "excess": int(np.maximum(costs - goal[list(g.active)], 0).sum()),
        }
        if records:
            require(before == records[-1]["best"], "discontinuous trajectory")
        records.append(rec)
        if best == before:
            break
        cur = witness
    require(best == before, "early exit")
    output = out / "paid.json"
    if check:
        require(json.loads(output.read_text()) == records, "record")
    else:
        output.write_text(json.dumps(records, indent=2))
    print(
        name,
        records[0]["before"],
        best,
        len(records),
        sum(r["work"] for r in records),
        records[-1]["excess"],
        flush=True,
    )


if __name__ == "__main__":
    cli = ArgumentParser()
    cli.add_argument("root", type=Path)
    cli.add_argument("names", nargs="+", type=str)
    cli.add_argument("--check", action="store_true")
    a = cli.parse_args()
    for i in a.names:
        pay(a.root.resolve(), i, a.check)
