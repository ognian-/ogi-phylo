"""Reissue the longer proof schedule on the same paid winner with its own hard allowance."""

import argparse
from collections import defaultdict
from pathlib import Path

from construct_panel_donors import seal
from frontier_actions import digest, ledger, require, table
from geo_actions import affinity
from preserve_panel_owners import credential
from reach_panel_runs import pin
from repairs_panel_final import final, steps
from repairs_panel_native import Cashier
from repairs_panel_plan import CAP, CHAMPION, LONG, SHORT
from survive_predict import read_rows
from turns_panel_audit import itemize
from turns_panel_native import workers

MIN_LONG = 2 * sum(p + v for p, v in LONG)


def grade(d, root, result, paid, spec, cpu, check):
    c = spec["case"]
    short = paid[-1]
    require(short["step"] == "terminal" and int(result["terminal"]), "missing terminal")
    owner = min(paid[:-1], key=lambda r: int(r["score"]))
    prior = max(paid[:-1], key=lambda r: int(r["lower"]))
    pre = int(result["used"]) - int(short["work"])
    require(
        result["witness"] == short["source"] == owner["witness"]
        and pre == int(result["fee"]) + sum(int(x["work"]) for x in paid[:-1]),
        "unpaid prefix",
    )
    base = {
        "case": c,
        "trigger": int(spec["trigger"]),
        "score": int(result["score"]),
        "winner": owner["witness"],
        "before": pre,
        "prior_lower": int(prior["lower"]),
        "prior_proof": prior["proof"],
        "tested": int(pre + MIN_LONG <= CAP),
    }
    rows = []

    def record(label, r, seq):
        req, _ = itemize(r, spec, {})
        require(
            req["owner"] == owner["commit"] and pre + int(r["work"]) <= CAP,
            "purchase drift",
        )
        run = Path(r["folder"]) / "run"
        lower = int(prior["lower"])
        strongest = prior["proof"]
        spent = int(r["work"]) - int(r["proof_work"]) - int(r["verify_work"])
        for j, t in enumerate(steps(ledger(run), seq)):
            value = t["lower_bound"] or 0
            spent += t["work"] + t["verify_work"]
            if value > lower:
                strongest = str(run / t["dir"] / "proof.txt")
                lower = value
            rows.append(
                {
                    "case": c,
                    "trigger": base["trigger"],
                    "program": label,
                    "stage": j + 1,
                    "cap": t["proof_allowance"],
                    "purse": t["verify_allowance"],
                    "work": t["work"],
                    "verify_work": t["verify_work"],
                    "cost": spent,
                    "total": spent + pre,
                    "verified": int(t["verified"]),
                    "lower": value,
                    "retained": lower,
                    "owner": strongest,
                    "stop": t["stop"],
                }
            )
        if strongest:
            n, _ = credential(Path(strongest), spec["alignment"], spec["reference"])
            require(n == lower, "different receipt")
        require(
            spent == int(r["work"])
            and lower == max(int(r["lower"]), int(prior["lower"])),
            "bad final invoice",
        )
        base.update(
            {
                label + "_lower": int(r["lower"]),
                label + "_retained": lower,
                label + "_owner": strongest,
                label + "_cost": spent,
                label + "_total": pre + spent,
            }
        )

    record("short", short, SHORT)
    require(
        base["short_retained"] == int(result["lower"])
        and base["short_owner"] == result["proof"],
        "short retention",
    )
    if pre + MIN_LONG <= CAP:
        buyer = Cashier(d, spec, {}, cpu, check, "ladder")
        long = final(buyer, root / c, owner, CAP - pre, LONG)
        record("long", long, LONG)
    return base, rows


def run(d, stage, cpus, check):
    src = d / "panel" / stage
    root = d / "panel/ladder" / stage
    root.mkdir(exist_ok=True, parents=True)
    lock = src / "summary.json"
    pin(lock)
    seal(
        root / "lock.json",
        [
            lock,
            Path(__file__),
            Path(__file__).with_name("repairs_panel_final.py"),
            Path(__file__).with_name("turns_panel_audit.py"),
        ],
        check,
    )
    specs = {r["case"]: r for r in read_rows(d / "panel/roster.tsv")}
    mode = CHAMPION if stage == "live" else "full"
    results = [
        r
        for r in read_rows(src / "results.tsv")
        if r["method"] == mode and int(r["terminal"])
    ]
    require(
        {c for c, r in specs.items() if int(r["trigger"])}
        == {r["case"] for r in results if int(r["defer"])},
        "lost unresolved cases",
    )
    calls = {r["folder"]: r for r in read_rows(src / "calls.tsv")}
    paid = defaultdict(list)
    for charge in read_rows(src / "usages.tsv"):
        if charge["method"] == mode:
            paid[charge["case"]].append(calls[charge["folder"]])
    batches = workers(
        results,
        cpus,
        lambda r, cpu: grade(d, root, r, paid[r["case"]], specs[r["case"]], cpu, check),
    )
    outputs = []
    for name, batch in (
        ("results", [x for x, _ in batches]),
        ("attempts", [x for _, b in batches for x in b]),
    ):
        path = root / (name + ".tsv")
        table(path, batch, check=check or path.exists())
        outputs.append(path)
        print(name, len(batch), digest(path))
    seal(root / "summary.json", [root / "lock.json", *outputs], check)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("q", type=Path)
    p.add_argument("stage", choices=["live", "control"])
    p.add_argument("--check", action="store_true")
    p.add_argument("--cpus", default="0,1")
    args = p.parse_args()
    run(args.q.resolve(), args.stage, affinity(args.cpus), args.check)
