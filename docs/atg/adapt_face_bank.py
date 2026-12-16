"""Reconstruct the archived C3 pools and their exact LP certificates."""

import csv
import json
from pathlib import Path

import flow_bank
import flow_bank_control
import hybrid_refine as refine
from flow_records import read, require
from response_records import HISTORY, prior
from response_records_pool import BANK, ROOT

PREVIOUS = ROOT / "atg-response.ipIBLdJA"
CASES = tuple(prior.COLD)


def spec_for(name):
    raw = read(Path(__file__).with_name("diverge_intervals.tsv"), HISTORY)
    return next(
        s
        for s in csv.DictReader(raw.decode().splitlines(), delimiter="\t")
        if s["case"] == name
    )


def load(name, path):
    control = name == "d1"
    pools = [BANK, BANK / "beam", BANK / "wide"]
    pools.extend([BANK / "all"] if control else [BANK / "deep", BANK / "final"])
    ledger, rows, _ = flow_bank.load(name, path, pools)
    for k in rows:
        if k[0] == "g":
            rows[k] = refine.cg(rows, *k[1])
    folder = BANK / ("control" if control else "cuts")
    old = json.loads((folder / f"{name}.0.json").read_text())[name]
    flow_bank_control.check(ledger, rows, old)
    return ledger, rows, old


def key(r):
    return "q", (tuple(r["ranks"]), tuple(map(tuple, r["factors"])))


def add(rows, proposals):
    for p in proposals:
        name = key(p)
        tips, factors = name[1]
        a = dict(factors)
        require(
            4 <= len(tips) <= 7
            and len(set(tips)) == len(tips)
            and all(type(t) is int and t >= 0 for t in tips),
            "invalid panel",
        )
        require(
            0 < len(factors) == len(a)
            and all(
                type(i) is int and type(c) is int and i > 0 and c > 0
                for i, c in factors
            ),
            "invalid site factors",
        )
        require(type(p["rhs"]) is int and p["rhs"] > 0, "invalid debit")
        row = a, p["rhs"]
        require(name not in rows or rows[name] == row, "conflicting debit")
        rows[name] = row
