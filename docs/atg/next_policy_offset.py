"""Exploratory second choices after the same purchased pilot.

Compare actual-incumbent pricing with predicted gaps. The latter is invariant
to adding a constant to all terminal forecasts within the same donor.
"""

import argparse
from pathlib import Path

import numpy as np

from frontier_actions import require, table
from next_policy import ALL, TAGS
from next_policy_choice import parse, posterior
from next_policy_feedback import lookup
from next_policy_grade import contrast, outcome, summarize
from survive_predict import read_rows


def next_action(prices, weight, first, actual, relative):
    baseline = prices[:, first, None] if relative else actual
    savings = weight @ np.maximum(0, baseline - prices)
    savings[first] = 0
    return (first, int(savings.argmax())) if savings.any() else (first,)


def evaluate(q, check):
    root = q / "policy"
    ledger = lookup(q / "schedule/producer/actions/held.tsv")
    raw = lookup(q / "slots/native.tsv")
    observed = {
        (r["case"], r["policy"]): r for r in read_rows(root / "allocations.tsv")
    }
    refs = {}
    variants = {}
    details = []
    for pilot in read_rows(root / "pilot.tsv"):
        case, name = pilot["case"], pilot["menu"]
        tag, sense = name.split("-")
        require(tag in TAGS, "unexpected model")
        model = parse(root / name / (case + ".model"))
        rows = [ledger[case, a] for a in ALL]
        data = np.array(
            [
                [
                    int(r[k])
                    for k in ("arrival", "search1", "search2", "search3", "search4")
                ]
                for r in rows
            ]
        )
        slots = np.array(
            [int(raw[case, a]["slot_signal"]) for a in ALL], dtype=np.uint64
        )
        slot_work = (
            np.array([int(raw[case, a]["work"]) for a in ALL])
            if sense == "slot"
            else None
        )
        first = ALL.index(pilot["first"])
        mask, depth, stall = posterior(model, data, slots, [first])
        prices = model.prices[:, :, -1]
        weight = model.weight * mask
        total = int(data[first, model.prices.shape[2] - 1])
        actual = next_action(prices, weight, first, total, False)
        relative = next_action(prices, weight, first, total, True)
        policy = name + "-bellman2"
        receipt = observed[case, policy]
        reference = outcome(case, name, actual, rows, slot_work)
        require(
            receipt["actions"] == reference["actions"]
            and int(receipt["score"]) == reference["score"],
            "unmatched Bellman",
        )
        replacement = outcome(case, name + "-relative", relative, rows, slot_work)
        refs.setdefault(name, []).append(reference)
        variants.setdefault(name + "-relative", []).append(replacement)
        details.append(
            {
                "case": case,
                "menu": name,
                "matching": depth,
                "stall": stall,
                "actual": reference["actions"],
                "relative": replacement["actions"],
                "actual_loss": reference["loss"],
                "relative_loss": replacement["loss"],
                "pilot_minus_forecast": total
                - int(prices[int(pilot["actual_donor"]), first]),
            }
        )
    data = {**refs, **variants}
    results = [summarize(k, v) for k, v in data.items()]
    rng = np.random.default_rng(27092).integers(64, size=(5000, 64))
    pairs = [contrast(data, rng, k, k + "-relative") for k in refs]
    for filename, rows in (
        ("offset", details),
        ("offset_summary", results),
        ("offset_pairs", pairs),
    ):
        file = root / "offset" / (filename + ".tsv")
        if not check:
            file.parent.mkdir(exist_ok=True)
        table(file, rows, check=check or file.exists())
    for row in pairs:
        if row["base"].startswith("direct"):
            print(row)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    evaluate(args.archive.resolve(), args.check)
