"""Reconstruct the structural rejection ledger for the declared comparison panels."""

import json
from argparse import ArgumentParser
from collections import Counter
from pathlib import Path

import numpy as np
from repairs_signal import digest, require


def summarize(root, partial=False, allrows=False):
    d = root / "signal"
    source = root / "branch/nearest5.json"
    panel = json.loads(source.read_text())
    require(panel["anchors"] == digest(d / "anchors.json"), "anchors")
    gate = np.loadtxt(d / "all.gate", dtype=int)
    require(gate.shape == (3576, 7), "gate shape")
    ledger = {}
    if allrows:
        panel["all"] = list(range(3576))
    for i in panel["all" if allrows else "broad"]:
        if gate[i, 0]:
            reason = "count" if gate[i, 1] == 1 else "single"
        else:
            p = d / f"defer-{i}.sol.json"
            if not p.exists() and partial:
                ledger[i] = "running"
                continue
            record = json.loads(p.read_text())
            reason = record["status"]
            if reason == "unsat":
                menus = json.loads((d / f"defer-{i}.menus.json").read_text())
                reason = "laminar" if all(menus.values()) else "empty"
            elif reason in ("sat", "limit"):
                close = d / f"defer-{i}.closed.json"
                if not close.exists() and partial:
                    ledger[i] = "running"
                    continue
                q = json.loads(close.read_text())
                reason = "fan" if q["status"] == "unsat" else q["status"]
        ledger[i] = reason
    unresolved = ["running", "sat", "limit"]
    for k in ["all", "broad", "eligible"] if allrows else ["broad", "eligible"]:
        require(set(panel[k]) <= set(ledger), "cohort mismatch")
        ctr = Counter(ledger[i] for i in panel[k])
        left = [i for i in panel[k] if ledger[i] in unresolved]
        print(k, len(panel[k]), ctr, "left", len(left), left[:15])
    if not partial:
        (d / ("full.json" if allrows else "deferred.json")).write_text(
            json.dumps(
                {
                    "nearest5": digest(source),
                    "gate": digest(d / "all.gate"),
                    "outcomes": ledger,
                },
                indent=2,
            )
        )


if __name__ == "__main__":
    cli = ArgumentParser()
    cli.add_argument("root", type=Path)
    cli.add_argument("--partial", action="store_true")
    cli.add_argument("--all", action="store_true")
    a = cli.parse_args()
    summarize(a.root, a.partial, a.all)
