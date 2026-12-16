"""Prespecify a conditional intervention after the fourth pure job."""

import argparse
from pathlib import Path

from frontier_actions import digest, read, require, write

PLAN = {
    "train": [7719310, 7719311, 7719312],
    "held": 7719313,
    "sample": "One action per founder per panel. Eligible if checkpoint four has an ordered binary word. Maximize range of second prices across immediately tied best first moves. Break ties by lower fourth score then lexical action name. Report no eligible founders separately. No funded continuation outcome enters selection.",
    "arms": ["ordered", "lookahead", "wide"],
    "history": "Begin at the same native fourth-job snapshot. Buy the named intervention at admission. Record admission score and four more rounds of two jobs or earlier native termination, retaining terminal receipts. Use the same search settings for all arms.",
    "budgets": [3000000, 12000000, 48000000],
    "proof": "Price the alternative admission source with its witness at identical nominal certification budgets. Retain the checked earlier owner as well as a proposed new owner. At matched total cap compare one larger allocation against two half-budget allocations. Include crossed witness pricing on divergent admissions. Never treat a prediction as evidence.",
    "targets": [
        "verified admission total minus terminal checked tree",
        "ordered terminal minus alternative terminal",
        "alternative verified admission lower minus ordered admission lower at each common budget",
    ],
    "primary": "Compare wide and ordered terminal scores on the fresh panel with paired whole-founder resampling. Other comparisons descriptive. Keep unmet budgets or unsupported cases visible.",
    "bootstrap": [5000, 2781],
}


def freeze(q):
    root = q / "policy"
    root.mkdir(exist_ok=True)
    seal = root / "freeze.json"
    files = (Path(__file__).resolve(), q / "fresh/actions/held/PLAN.json")
    record = {**PLAN, "pins": {str(p): digest(p) for p in files}}
    if not seal.exists():
        write(seal, record)
    require(read(seal) == record, "changed design")
    print(digest(seal))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    freeze(cli.parse_args().archive.resolve())
