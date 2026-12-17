"""Price outcomes and proof increments separately at fixed plans and whole-founder draws."""

import argparse
from itertools import permutations
from pathlib import Path

import numpy as np

from construct_panel_donors import seal
from frontier_actions import digest, read, require, table
from reach_panel_runs import pin
from repairs_panel_plan import CAP, CASES, CHAMPION, METHODS, MODES, PREDICT_NS, SEED
from survive_predict import read_rows
from turns_panel_report import contrast, rows, summary


def proof_table(panel, stage, lookup, method):
    ladder = panel / "ladder" / stage
    attempts = read_rows(ladder / "attempts.tsv")
    matched = {r["case"]: r for r in read_rows(ladder / "results.tsv")}
    require(
        set(matched) == {c for c in CASES if int(lookup[c, method]["terminal"])},
        "lost terminal",
    )
    for trigger in (1, 0):
        for test in ("all", "matched"):
            group = [
                c
                for c, r in matched.items()
                if int(r["trigger"]) == trigger and (test == "all" or int(r["tested"]))
            ]
            if not group:
                continue
            for key, steps in [("short", 2), ("long", 3)]:
                if key == "long" and test == "all":
                    continue
                previous = {c: int(matched[c]["prior_lower"]) for c in group}
                for j in range(1, steps + 1):
                    sample = {
                        r["case"]: r
                        for r in attempts
                        if r["case"] in group
                        and r["program"] == key
                        and int(r["stage"]) == j
                    }
                    require(
                        sample.keys() == previous.keys()
                        and all(
                            previous[c]
                            <= int(r["retained"])
                            <= int(matched[c]["score"])
                            and int(r["total"]) <= CAP
                            for c, r in sample.items()
                        ),
                        "unpaid attempt",
                    )
                    yield {
                        "case_group": stage,
                        "trigger": trigger,
                        "scope": test,
                        "program": key,
                        "step": j,
                        "count": len(group),
                        "verified": sum(int(r["verified"]) for r in sample.values()),
                        "work": sum(int(r["work"]) for r in sample.values()),
                        "verify_work": sum(
                            int(r["verify_work"]) for r in sample.values()
                        ),
                        "through_step": sum(int(r["cost"]) for r in sample.values()),
                        "stronger": sum(
                            int(r["retained"]) > previous[c] for c, r in sample.items()
                        ),
                        "gain": sum(
                            int(r["retained"]) - previous[c] for c, r in sample.items()
                        ),
                        "raw": sum(int(r["lower"]) for r in sample.values()),
                        "retained": sum(int(r["retained"]) for r in sample.values()),
                    }
                    previous = {c: int(r["retained"]) for c, r in sample.items()}


def run(d, check, triple):
    root = d / "panel"
    order = [("live", METHODS), ("control", MODES)]
    if triple:
        order += [("triple", ("double", "triple"))]
    stages = ["live", "control"]
    pins = [
        root / x / tag for x in stages for tag in ("audit.json", "summary.json")
    ] + [root / "ladder" / x / "summary.json" for x in stages]
    if triple:
        pins.append(root / "triple/summary.json")
    pins.append(root / "control/matched.json")
    for src in pins:
        pin(src)
    require(read(d / "race/cost.json")["cpu_s"] <= PREDICT_NS / 1e9, "unpaid planning")
    draw = np.random.default_rng(SEED).integers(0, len(CASES), size=(5000, len(CASES)))
    results = {}
    paid = {}
    for stage, methods in order:
        labels = rows(root / stage, "results")
        paid[stage] = labels
        owners = rows(root / stage, "owners")
        results[stage + "-totals"] = [
            summary(m, [labels[c, m] for c in CASES], [owners[c, m] for c in CASES])
            for m in methods
        ]
        results[stage + "-contrasts"] = [
            contrast(a, b, [(labels[c, a], labels[c, b]) for c in CASES], draw)
            for a, b in permutations(methods, 2)
        ]
    live = paid["live"]
    control = paid["control"]
    require(
        all(
            live[c, CHAMPION] == {**control[c, "combined"], "method": CHAMPION}
            for c in CASES
        ),
        "baseline mismatch",
    )
    if triple:
        require(
            all(
                paid["triple"][c, "double"]
                == {
                    **live[
                        c,
                        "candidate-"
                        + paid["triple"][c, "double"]["continuation"].split(",")[1],
                    ],
                    "method": "double",
                }
                for c in CASES
                if not int(live[c, CHAMPION]["defer"])
            ),
            "double differs from forced route",
        )
    results["proof-totals"] = [
        r
        for stage, method in [("live", CHAMPION), ("control", "full")]
        for r in proof_table(root, stage, paid[stage], method)
    ]
    results["interventions"] = [
        {
            key: control[c, m][key]
            for key in (
                "case",
                "method",
                "score",
                "lower",
                "veto",
                "retry",
                "terminal",
                "used",
                "jobs",
                "proof_work",
                "verify_work",
                "stop",
                "witness",
                "proof",
            )
        }
        for c in CASES
        if any(
            control[c, j]["veto"]
            or control[c, j]["stop"]
            or control[c, j]["lower"] != control[c, "combined"]["lower"]
            or control[c, j]["score"] != control[c, "combined"]["score"]
            for j in MODES
        )
        for m in MODES
    ]
    for tag, batch in results.items():
        path = root / (tag + ".tsv")
        table(path, batch, check=check or path.exists())
        pins.append(path)
        print(tag, len(batch), digest(path))
    seal(
        root / ("supplement.json" if triple else "report.json"),
        [Path(__file__), Path(__file__).with_name("turns_panel_report.py"), *pins],
        check,
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("q", type=Path)
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--triple", action="store_true")
    args = cli.parse_args()
    run(args.q.resolve(), args.check, args.triple)
