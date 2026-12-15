"""Reconcile the integrated jobs against the original physical charts and prior replay."""

import argparse
import csv
import json
import tempfile
from pathlib import Path

import numpy as np
from directed_report import write
from directed_trials import digest, read
from qualify_joint import require
from realize_joint import command, design
from temporal_lineage import export


def records(path):
    with path.open() as stream:
        return list(csv.DictReader(stream, delimiter="\t"))


def grade(folder, plan, key, initial):
    dest, cmd, check = command(folder, plan, key)
    stats, audit = (read(dest / x) for x in ("solve.json", "check.json"))
    require(
        stats["argv"] == cmd
        and audit["argv"][1:] == check[1:]
        and audit["returncode"] == 0,
        key,
    )
    result, replay = (read(dest / x) for x in ("RESULT.json", "replay.json"))
    for name in (
        "lower_bound",
        "upper_bound",
        "gap",
        "observations_sha256",
        "reference_sha256",
        "status",
    ):
        require(result[name] == replay[name], (key, name))
    for name in ("TOTAL", "actual_UA", "literal_sha256"):
        require(
            result["best_checked"][name] == replay["best_checked"][name], (key, name)
        )
    require(replay["proofs"] == len(result["proofs"]), key)
    for proof in replay["evidence"]:
        require(digest(dest / proof["dir"] / "proof.txt") == proof["proof_sha256"], key)
    with tempfile.TemporaryDirectory() as temp:
        export(dest, Path(temp) / "rows")
    with (dest / "LEDGER.jsonl").open() as stream:
        events = list(map(json.loads, stream))
    donors = [e for e in events if e["event"] == "commit" and e["reason"] == "donor"]
    require(
        len(donors) == len(plan["jobs"][key]) - 1
        and donors[-2]["total"] == int(initial["action"])
        and donors[-1]["total"] == int(initial["arrival"]),
        ("donor", key),
    )
    measures = [e for e in events if e["event"] == "access"]
    require(sum(e["work"] for e in measures) == result["access_work"], key)
    return {
        "key": key,
        "action": int(initial["action"]),
        "arrival": int(initial["arrival"]),
        "checked": result["best_checked"]["TOTAL"],
        "proofs": replay["proofs"],
        "incomplete": sum(not e["complete"] for e in measures),
        "reused": sum(e["reused_rows"] for e in measures),
        "guided": sum(e["event"] == "search" and e["guided"] for e in events),
        **{
            k: result[k]
            for k in (
                "lower_bound",
                "upper_bound",
                "gap",
                "searches",
                "attempts",
                "proof_refreshes",
                "verified_refreshes",
                "refreshed_guides",
                "access_calls",
                "post_repairs",
                "access_work",
                "route_work",
                "fresh_proof_work",
                "fresh_verify_work",
            )
        },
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
        r["case"] + "/" + r["candidate_id"]: r
        for table in (q / "actions/held.tsv", q / "phase/held.tsv")
        for r in records(table)
    }
    rows = {k: grade(out, plan, k, initial[k]) for k in plan["jobs"]}
    fields = list(next(iter(rows.values())))[1:]

    def total(arm, entries):
        return {
            "arm": arm,
            "n": len(entries),
            **{k: sum(r[k] for r in entries) for k in fields},
        }

    options = {}
    for case, models in sorted(plan["choices"].items()):
        for model, tag in models.items():
            options.setdefault(model, []).append(rows[case + "/" + tag])
    totals = [
        total("unique", rows.values()),
        *(total(k, v) for k, v in options.items()),
    ]
    choices = np.random.default_rng(411023).integers(60, size=(4000, 60))
    contrasts = []
    for arm, base in (
        ("spectral", "first"),
        ("greedy", "carry"),
        ("phase", "graft"),
        ("phase", "packed"),
        ("phase", "hold"),
        ("graft", "packed"),
    ):
        for field in (
            "action",
            "arrival",
            "checked",
            "gap",
            "route_work",
            "fresh_verify_work",
        ):
            delta = np.array(
                [
                    b[field] - a[field]
                    for a, b in zip(options[arm], options[base], strict=True)
                ]
            )
            low, high = np.quantile(delta[choices].sum(axis=1), [0.025, 0.975])
            contrasts.append(
                {
                    "arm": arm,
                    "base": base,
                    "metric": field,
                    "saved": sum(delta),
                    "low": low,
                    "high": high,
                    "wins": sum(delta > 0),
                    "ties": sum(delta == 0),
                    "losses": sum(delta < 0),
                }
            )
    for name, data in (
        ("jobs", list(rows.values())),
        ("totals", totals),
        ("contrasts", contrasts),
    ):
        write(out / (name + ".tsv"), data)
    print(totals[0])


if __name__ == "__main__":
    main()
