"""Reconcile held outcomes, paired policy scores, conditional retrieval and value attribution."""

import argparse
from itertools import product
from pathlib import Path

from alternatives_rights import read_rows, verify_pins
from frontier_actions import require, table
from horizons_race_events import CLOCKS, GROUPS, key
from horizons_race_fit import DECOMPOSE, METHODS
from horizons_race_history import decode
from horizons_race_metrics import effect, explain, summaries, totals


def enroll(root):
    for name in ("lock", "outcomes"):
        verify_pins(root / (name + ".json"))
    rows = {key(q): {**q, "votes": {}} for q in decode(root / "truth.json.gz")}
    for d in read_rows(root / "decisions.tsv"):
        q = rows[key(d)]
        require(int(d["chart"]) == q["prices"][-1], "probe chart")
        q["votes"][d["method"]] = d
    joins = {
        (*key(r), int(r["arm"]), r["join"]): r for r in read_rows(root / "joins.tsv")
    }
    require(
        len(joins) == sum(2 * len(q["names"]) for q in rows.values()) == 9092,
        "joined size",
    )
    for k, q in rows.items():
        require(set(q["votes"]) == set(METHODS), "missing vote")
        for arm, o in enumerate(q["outcomes"]):
            require(o["price"] + o["saving"] == q["prices"][-1], "price mismatch")
            require(o["total"] >= q["start"], "unbilled probe")
            for p, label in zip(q["names"], q["kinds"], strict=True):
                require(joins[(*k, arm, p)]["kind"] == label, "class mismatch")
    return rows, joins


def chronology(data, group):
    out = []
    for i in range(GROUPS[group]):
        case = f"test-{i:03d}"
        a, b = (data[group, case, p] for p in CLOCKS)
        require(
            a["prices"] == b["prices"] and a["names"] == b["names"], "horizon mismatch"
        )
        ea, eb = (explain(q, "directed") for q in (a, b))
        out.append(
            {
                "group": group,
                "case": case,
                "gap": ea["gap"],
                "greedy": ea["greedy"],
                **{
                    name + suffix: e[name]
                    for name in (
                        "actual",
                        "estimated",
                        "credit",
                        "credit_hat",
                        "unassigned",
                        "unassigned_hat",
                        "price",
                        "greedy_price",
                    )
                    for e, suffix in ((ea, "_s"), (eb, "_l"))
                },
                "flipped": int(ea["actual"] * eb["actual"] < 0),
                "directed_switch": int(
                    a["votes"]["directed"]["first"] != b["votes"]["directed"]["first"]
                ),
            }
        )
    return out


def grade(h, check):
    root = h / "race"
    rows, joins = enroll(root)
    outputs = {
        k: []
        for k in (
            "effects",
            "totals",
            "retrieval",
            "temporal",
            "explanation",
            "chronology",
        )
    }
    for g in GROUPS:
        outputs["chronology"].extend(chronology(rows, g))
    for group, period in product(GROUPS, CLOCKS):
        cohort = [q for (g, c, t), q in rows.items() if g == group and t == period]
        require(len(cohort) == GROUPS[group], "incomplete cluster")
        header = {"group": group, "period": period}
        access, tempo = summaries(cohort, joins)
        for k, r in (("retrieval", access), ("temporal", tempo)):
            outputs[k].extend([{**header, **q} for q in r])
        outputs["explanation"].extend(explain(q, m) for q in cohort for m in DECOMPOSE)
        for name, part in (
            ("all", cohort),
            ("close", [q for q in cohort if abs(int(q["votes"]["price"]["gap"])) < 2]),
            ("wide", [q for q in cohort if abs(int(q["votes"]["price"]["gap"])) >= 2]),
        ):
            if not part:
                continue
            block = {**header, "gap": name}
            for m in METHODS:
                outputs["totals"].append({**block, **totals(part, m)})
                for b in (
                    "price",
                    "greedy4",
                    "direct",
                    "return",
                    "shuffle",
                    "reverse",
                    "count",
                ):
                    outputs["effects"].append({**block, **effect(part, m, b)})
    for name, values in outputs.items():
        path = root / (name + ".tsv")
        table(path, values, check=check or path.exists())
        print(name, len(values), flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("h", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    grade(args.h.resolve(), args.check)
