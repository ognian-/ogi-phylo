"""Retrospective check of depth escalation in stalled first paid releases.

The main and confirmation predictors are frozen independently of this file.
Restrict to the observed suffix after grading. Estimate the deeper quote
when no first-depth move was predicted and the pure tree was binary.
"""

import argparse
import json
from pathlib import Path

import numpy as np

import frontier_trials as ft
import geo_panel as ep
import next_paid_quartet as tree
import response_intervene_bits as packed
import survive_predict as sp
from directed_geometry import check


def quote(x, code):
    calc = packed.packed(x)
    top = tree.binary(ft.tree(x, *divmod(int(code), 256)), calc)
    check(top is not None, "unresolved star")
    gains = [0]

    def visit(t, outside):
        if isinstance(t, str):
            return
        for arm, c in (t, t[::-1]):
            if isinstance(arm, str):
                continue
            left, right = arm
            a, b, d = calc(left), calc(right), calc(c)
            debit = tree.support(a, b, d, outside).bit_count()
            if 1 <= debit <= 5:
                first = tree.support(a, d, b, outside)
                second = tree.support(b, d, a, outside)
                # With two strict votes per original-column pair, both
                # conflicting resolutions have a minimum product state set.
                # The wider three-backtrace policy can propose both.
                keep = sum(tree.indices(first | second)[:25])
                for vote in (first, second):
                    if vote & keep:
                        gains.append(vote.bit_count() - debit)
            visit(arm, tree.join(outside, d))

    visit(top, ((1 << len(x["reference"])) - 1, 0))
    return max(gains)


def run(q, verify):
    folder = q / "paid"
    grade = json.loads((folder / "grade/report.json").read_bytes())
    ep.require_pins(folder / "grade", grade["files"])
    cases = sp.read_rows(folder / "held/cases.tsv")
    audit = sp.read_rows(folder / "grade/audit.tsv")
    with np.load(folder / "quartet/prices.npz", allow_pickle=False) as prices:
        codes = prices["codes"]
    rows = []
    cache = {}
    for row in audit:
        i = int(row["case"].split("-")[1])
        a = sp.ALL.index(row["candidate_id"])
        j = int(row["scenarios"].split(",")[0])
        predicted = int(float(row["probe4"]))
        actual = int(row["search4"])
        if float(row["probe3"]) != float(row["probe2"]):
            continue
        key = i, int(codes[i, j, a])
        if key not in cache:
            x = ft.data(f"literal-{cases[i]['seed']}/{row['case']}")
            cache[key] = quote(x, key[1])
        gain = cache[key]
        branch = (
            q
            / "schedule/producer/actions/held/runs"
            / row["case"]
            / row["candidate_id"]
            / "run"
        )
        jobs = [
            e
            for path in branch.glob("*/LEDGER.jsonl")
            for line in path.read_text().splitlines()
            if (e := json.loads(line)).get("kind") == "paid" and e["depth"] == 1
        ]
        rows.append(
            {
                "case": row["case"],
                "action": row["candidate_id"],
                "word": key[1],
                "depth1": len(jobs),
                "debit": max((t["debit"] for t in jobs), default=0),
                "predicted": predicted,
                "actual": actual,
                "quote": gain,
                "extended": predicted - gain,
            }
        )
    total = ep.tsv(rows)
    info = {
        "cases": len({r["case"] for r in rows}),
        "stalled": len(rows),
        "distinct_words": len(cache),
        "before": sum(r["predicted"] != r["actual"] for r in rows),
        "after": sum(r["extended"] != r["actual"] for r in rows),
        "source": ep.pins(ep.SOURCE, ["next_paid_depth.py", "next_paid_quartet.py"]),
        "inputs": ep.pins(
            folder, ["quartet/prices.npz", "held/cases.tsv", "grade/report.json"]
        ),
        "files": {"stalled.tsv": ep.sha(total)},
    }
    ep.publish(
        folder / "depth", {"report.json": ep.encode(info), "stalled.tsv": total}, verify
    )
    print(info)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("q", type=Path)
    cli.add_argument("--verify", action="store_true")
    args = cli.parse_args()
    run(args.q.resolve(), args.verify)
