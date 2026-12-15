"""Audit four-job transfer, keeping the withheld donor as the paired control."""

import argparse
import json
from pathlib import Path

import numpy as np
from directed_report import write
from directed_trials import read
from qualify_joint import require
from realize_actions import SESSION
from realize_joint_grade import grade, records
from survive_joint import design


def job(folder, plan, key, initial):
    row = grade(folder, plan, key, initial)
    dest = folder / "runs" / key
    result = read(dest / "RESULT.json")
    events = list(map(json.loads, (dest / "LEDGER.jsonl").read_text().splitlines()))
    proof = [e for e in events if e["event"] == "proof"]
    discovery = [e for e in proof if e["reason"] == "discovery"]
    previous = [e for e in proof if e["reason"] != "discovery" and e["verified"]]
    require(previous and row["searches"] == 4 and len(proof) == row["attempts"], key)
    before = max(e["lower_bound"] for e in previous)
    before_upper = min(e["upper_bound"] for e in previous)
    require(before + result["discovery_gain"] == result["lower_bound"], key)
    require(result["best_checked"]["TOTAL"] == result["upper_bound"], key)
    commits = [e for e in events if e["event"] == "commit"]
    require(commits[-1]["jobs"] == 4 and not result["deferred_donors"], key)
    require(all(e["epoch"] == 0 for e in commits), key)
    search = sum(commits[-1][f] for f in SESSION)
    # Access, conditionals and requests are components of the route meter.
    optimize = search + sum(
        result[f] for f in ("route_work", "profile_work", "recovery_work", "price_work")
    )
    return {
        **row,
        "before": before,
        "before_upper": before_upper,
        "immediate": int(initial["prefix"]) - row["action"],
        "two_jobs": int(initial["literal"]),
        "discoveries": len(discovery),
        "discovery_verified": result["verified_discoveries"],
        "discovery_gain": result["discovery_gain"],
        "lifted": int(result["discovery_gain"] > 0),
        "discovery_charge": sum(
            e["work"] + e["verify_work"] + e["guide_work"] for e in discovery
        ),
        "selection": result["discovery_work"],
        "session": search,
        "optimize": optimize,
        "total_work": optimize + row["fresh_proof_work"] + row["fresh_verify_work"],
        "cpu": read(dest / "solve.json")["cpu_s"],
        "check_cpu": read(dest / "check.json")["cpu_s"],
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("out", type=Path)
    args = parser.parse_args()
    q, out = args.archive.resolve(), args.out.resolve()
    plan = read(out / "PLAN.json")
    require(
        plan
        == design(q, *(Path(plan[k]["exe"]).parents[1] for k in ("install", "legacy"))),
        "changed plan",
    )
    initial = {
        r["case"] + "/" + r["candidate_id"]: r for r in records(q / "actions/held.tsv")
    }
    require(set(plan["jobs"]) == initial.keys(), "incomplete menu")
    rows = {k: job(out, plan, k, initial[k]) for k in plan["jobs"]}
    fields = list(next(iter(rows.values())))[1:]
    options = {}
    regret = []
    for case, models in sorted(plan["choices"].items()):
        cohort = [r for k, r in rows.items() if k.startswith(case + "/")]
        top = min(r["checked"] for r in cohort)
        base = rows[case + "/hold"]
        for model, tag in models.items():
            r = rows[case + "/" + tag]
            options.setdefault(model, []).append(r)
            regret.append(
                {
                    "case": case,
                    "model": model,
                    "tag": tag,
                    "foregone": r["checked"] - top,
                    "missed": int(tag == "hold" and top < base["checked"]),
                    "saved": base["checked"] - r["checked"],
                    "two_saved": base["two_jobs"] - r["two_jobs"],
                }
            )

    def total(arm, entries):
        policy = [r for r in regret if r["model"] == arm]
        return {
            "arm": arm,
            "n": len(entries),
            **{k: sum(r[k] for r in entries) for k in fields},
            "takes": sum(r["tag"] != "hold" for r in policy),
            "foregone": sum(r["foregone"] for r in policy),
            "missed": sum(r["missed"] for r in policy),
            "reversals": sum(r["two_saved"] > 0 and r["saved"] < 0 for r in policy),
        }

    totals = [
        total("unique", rows.values()),
        *(total(k, v) for k, v in options.items()),
    ]
    choices = np.random.default_rng(413019).integers(60, size=(4000, 60))
    contrasts = []
    for arm, base in [(a, "hold") for a in options if a != "hold"] + [
        ("survive", b) for b in ("greedy", "direct", "now", "forced", "fixed")
    ]:
        for f in (
            "action",
            "arrival",
            "two_jobs",
            "checked",
            "gap",
            "route_work",
            "optimize",
            "total_work",
        ):
            delta = np.array(
                [b[f] - a[f] for a, b in zip(options[arm], options[base], strict=True)]
            )
            low, high = np.quantile(delta[choices].sum(axis=1), [0.025, 0.975])
            contrasts.append(
                {
                    "arm": arm,
                    "base": base,
                    "metric": f,
                    "saved": sum(delta),
                    "low": low,
                    "high": high,
                    "wins": sum(delta > 0),
                    "ties": sum(delta == 0),
                    "losses": sum(delta < 0),
                }
            )
    for name, data in (
        ("totals", totals),
        ("jobs", list(rows.values())),
        ("regret", regret),
        ("contrasts", contrasts),
    ):
        write(out / (name + ".tsv"), data)
    print(totals[0])


if __name__ == "__main__":
    main()
