"""Reprice alternative proof checkpoints without consulting the unpaid attempt."""

import argparse
from pathlib import Path

from construct_panel_donors import seal
from frontier_actions import digest, read, require, table
from reach_panel_runs import pin
from stitches_panel_plan import CAP, CASES
from stitches_panel_runs import EXTRA
from survive_predict import read_rows

RULES = ("winner", "job2", "job4", "predecessor", "both", "restored")


def run(d, check):
    root = d / "panel/portfolio"
    primary = d / "panel/live"
    files = [root / "summary.json", primary / "summary.json", d / "panel/report.json"]
    for path in files:
        pin(path)
    base = {
        x["case"]: x
        for x in read_rows(primary / "results.tsv")
        if x["method"] == "guarded"
    }
    old = {
        x["case"]: x
        for x in read_rows(d / "panel/control/results.tsv")
        if x["method"] == "guarded" and x["mode"] == "combined"
    }
    calls = {x["folder"]: x for x in read_rows(primary / "calls.tsv")}
    paid = {c: [] for c in CASES}
    for b in read_rows(primary / "usages.tsv"):
        if b["method"] == "guarded":
            paid[b["case"]].append(calls[b["folder"]])
    attempts = {
        (x["case"], x["mode"], x["step"]): x for x in read_rows(root / "attempts.tsv")
    }
    records = []
    for c in CASES:
        case = base[c]
        stage = next(x["step"] for x in paid[c] if x["witness"] == case["witness"])
        # Select the checkpoint from which the winning call started. A
        # retained opening is paired to the opening on the other branch.
        alternate = "step2" if stage == "tail4" else "step0"
        route = set(case["continuation"].split(",")) - {case["owner"], ""}
        eligible = (
            not int(case["defer"])
            and case["program"] == "finish"
            and bool(route)
            and CAP - int(case["used"]) >= EXTRA
        )
        for rule in RULES:
            requests = {
                "winner": (),
                "job2": ("step0",),
                "job4": ("step2",),
                "predecessor": (alternate,),
                "both": ("step2", "step0"),
                "restored": ("step2", "step0"),
            }[rule]
            variant = "restored" if rule == "restored" else "literal"
            used = int(case["used"])
            lower = int(case["lower"])
            proof = case["proof"]
            count = 0
            for trigger in requests:
                if not eligible or used + EXTRA > CAP:
                    break
                x = attempts[c, variant, trigger]
                require(
                    any(
                        r["step"] == trigger
                        and x["arm"] == r["arm"]
                        and r["commit"] == x["commit"]
                        and r["arm"] in route
                        for r in paid[c]
                    ),
                    "unowned alternate",
                )
                req = read(Path(x["folder"]) / "solve.json")
                require(
                    int(x["work"]) <= EXTRA
                    and digest(Path(x["folder"]) / "check.stdout") == x["receipt"]
                    and req["cpu_s"] >= 0,
                    "unpaid call",
                )
                other = attempts[c, "literal", trigger]
                require(
                    other["lower"] == x["lower"] and other["commit"] == x["commit"],
                    "different restored proof",
                )
                used += int(x["work"])
                if int(x["lower"]) > lower:
                    lower = int(x["lower"])
                    proof = x["proof"]
                count += 1
            require(
                used <= CAP and int(case["score"]) == int(old[c]["score"]),
                "cap or upper",
            )
            records.append(
                {
                    "case": c,
                    "policy": rule,
                    "stage": stage,
                    "orders": ",".join(requests[:count]),
                    "attempts": count,
                    "score": case["score"],
                    "lower": lower,
                    "owner": proof,
                    "used": used,
                    "original_lower": case["lower"],
                    "combined_lower": old[c]["lower"],
                    "winner_gain": lower - int(case["lower"]),
                    "combined_gain": lower - int(old[c]["lower"]),
                    "saved": int(old[c]["used"]) - used,
                }
            )
    rows = []
    for rule in RULES:
        group = [x for x in records if x["policy"] == rule]
        rows.append(
            {
                "policy": rule,
                **{
                    k: sum(int(r[k]) for r in group)
                    for k in (
                        "attempts",
                        "score",
                        "lower",
                        "used",
                        "winner_gain",
                        "combined_gain",
                        "saved",
                    )
                },
                "peak": max(r["used"] for r in group),
                "stronger": sum(r["combined_gain"] > 0 for r in group),
                "weaker": sum(r["combined_gain"] < 0 for r in group),
            }
        )
    for tag, batch in (("policies", records), ("totals", rows)):
        path = root / (tag + ".tsv")
        table(path, batch, check=check or path.exists())
        files.append(path)
        print(tag, digest(path))
    seal(root / "policies.json", [Path(__file__), *files], check)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("q", type=Path)
    p.add_argument("--check", action="store_true")
    a = p.parse_args()
    run(a.q.resolve(), a.check)
