"""Reconcile targeted challenge records with scenario choices and paid jobs."""

import argparse
import json
from collections import defaultdict
from pathlib import Path

import geo_panel as ep
from directed_geometry import check
from frontier_actions import digest, read
from survive_predict import read_rows


def grade(base, verify):
    lock = read(base / "plan.json")
    ep.require_pins(base, lock["donors"])
    ep.require_pins(ep.SOURCE, lock["source"])
    ep.require_pins(base.parents[1], lock["inputs"])
    checked = read_rows(base / "checked.tsv")
    owner = read(base.parents[1] / "fresh/actions/held/PLAN.json")
    named = []
    groups = defaultdict(list)
    for i, (r, item) in enumerate(zip(checked, lock["shots"], strict=True)):
        check(
            all(
                str(item[k]) == r[k]
                for k in ("case", "row", "code", "donor", "quartet")
            ),
            "wrong target",
        )
        run = base / "runs" / f"{i:03}"
        receipt = read(run / "check.stdout")
        check(
            receipt["best_checked"]["literal_sha256"] == r["output_sha"]
            and receipt["best_checked"]["TOTAL"] == int(r["score"]),
            "unchecked target",
        )
        inputs = sorted((run / "run").glob("donor-*.pb"))
        check(digest(inputs[-1]) == lock["donors"][r["donor"]], "wrong intervention")
        # The response ledger's action field carries the pre-arrival score.
        # Recover the action name from the frozen recipe and verify every file.
        original = owner["jobs"][r["case"] + "/" + item["action"]]
        paths = [run / "run/source.pb", *inputs[:-1]]
        prior = [*original["prefix"], *original["actions"]]
        check(
            [digest(p) for p in paths] == [owner["pins"][k] for k in prior],
            "wrong intervention files",
        )
        named.append({"candidate_id": item["action"], **r})
        actual = [
            int(r[k]) for k in ("arrival", "search1", "search2", "search3", "search4")
        ]
        predicted = item["path"]
        jobs = [
            record
            for path in sorted((run / "run").glob("search-*/LEDGER.jsonl"))
            for line in path.read_text().splitlines()
            if (record := json.loads(line)).get("event") == "enrichment-job"
        ]
        check(
            len(jobs) == 8 and [j["input_TOTAL"] for j in jobs[::2]] == actual[:4],
            "job trace",
        )
        paid = [j for j in jobs if j["kind"] == "paid" and j["depth"] == 1]
        groups[(r["case"], r["code"])].append(
            {
                "scenario": r["row"],
                "miss": int(actual[:4] != predicted[:4]),
                "old": item["quartet"],
                "extended": predicted[-1],
                "actual": actual[-1],
                "fallback": int(bool(paid)),
                "debit": max((j["debit"] for j in paid), default=0),
            }
        )
    output = []
    for (case, code), values in sorted(groups.items()):

        def levels(k, values=values):
            return sorted({v[k] for v in values})

        def errors(k, values=values):
            return sum(abs(v[k] - v["actual"]) for v in values)

        output.append(
            {
                "case": case,
                "code": code,
                "rows": len(values),
                "scenarios": len(levels("scenario")),
                "misaligned": sum(v["miss"] for v in values),
                "fallback": sum(v["fallback"] for v in values),
                "debit": str(levels("debit")),
                "old": str(levels("old")),
                "depth": str(levels("extended")),
                "actual": str(levels("actual")),
                "old_error": errors("old"),
                "depth_error": errors("extended"),
            }
        )
    files = {"groups.tsv": ep.tsv(output), "named.tsv": ep.tsv(named)}
    files["summary.json"] = ep.encode(
        {
            "rows": len(checked),
            "words": len(output),
            "founders": len({k[0] for k in groups}),
            "inputs": ep.pins(base, ["plan.json", "checked.tsv"]),
            "source": ep.pins(ep.SOURCE, ["phase_temporal_challenge_grade.py"]),
            "files": {k: ep.sha(v) for k, v in files.items()},
        }
    )
    ep.publish(base, files, verify)
    print(files["groups.tsv"].decode())


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    grade(args.archive.resolve() / "temporal/forced", args.check)
