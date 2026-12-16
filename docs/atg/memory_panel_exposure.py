"""Exploratory accounting for repeated path access and verification at the work checkpoint."""

import argparse
from collections import Counter, defaultdict
from pathlib import Path

from construct_panel_donors import seal
from frontier_actions import digest, ledger, require, table
from memory_panel_grade import checkpoint
from memory_panel_runs import location
from reach_panel_runs import pin
from survive_predict import read_rows


def exposure(r, steps, events):
    raw, _, original = checkpoint(r, 64_000_000)
    r = {**r, "cap64": raw, "cap64_stage": original}
    checks = []
    for e in events:
        if e["event"] == "commit":
            checks.append(checks[-1] if checks else 0)
        if e["event"] == "proof":
            checks[-1] += e["verify_work"]
    require(checks[-1] == int(r["verify_work"]), "verification charge")
    w = {f"work{i}": int(r[f"work{i}"]) - units for i, units in enumerate(checks[-5:])}
    require(w["work0"] >= 0 and list(w.values()) == sorted(w.values()), "charge order")
    alt, cost, stage = checkpoint({**r, **w}, 64_000_000)
    require(
        alt <= int(r["cap64"]) and stage >= int(r["cap64_stage"]), "charge inversion"
    )
    j = [x for x in steps if x["kind"] == "paths"]
    require(len(j) == int(r["path_jobs"]) and len(steps) == 8, "job count")
    result = {
        "case": r["case"],
        "parent": r["parent"],
        "schedule": r["schedule"],
        "arrival": int(r["before"]) - int(r["arrival"]),
        "first_path_gain": int(j[0]["gain"]) if j else 0,
        "repeat_gain": sum(int(x["gain"]) for x in j[1:]),
        "other_gain": sum(int(x["gain"]) for x in steps if x["kind"] != "paths"),
        "visits": len(j),
        "repeats": max(0, len(j) - 1),
        "gain": int(r["before"]) - int(r["score"]),
        "cap64": int(r["before"]) - int(r["cap64"]),
        "verify_cost": checks[-1],
        "rest_cost": w["work4"],
        "zero_verify_spent": cost,
        "zero_verify_gain": int(r["before"]) - alt,
        "blocked_gain": int(r["cap64"]) - alt,
        "blocked_founder": int(stage > int(r["cap64_stage"])),
        "completion": int(stage == 4),
    }
    require(
        sum(
            result[k]
            for k in ("arrival", "first_path_gain", "repeat_gain", "other_gain")
        )
        == result["gain"],
        "gain decomposition",
    )
    return result


def main(m, check):
    root = m / "panel"
    files = [
        root / "grade.json",
        root / "jobs.tsv",
        root / "history.tsv",
        root / "selections.tsv",
        Path(__file__),
    ]
    pin(files[0])

    def key(r):
        return r["case"], r["parent"], r["schedule"]

    jobs = defaultdict(list)
    for r in read_rows(files[1]):
        jobs[key(r)].append(r)
    results = {}
    for r in read_rows(files[2]):
        d = location(m, *key(r)) / "run"
        require(digest(d / "LEDGER.jsonl") == r["ledger"], "ledger drift")
        results[key(r)] = exposure(r, jobs[key(r)], ledger(d))
    totals = defaultdict(Counter)
    for r in read_rows(files[3]):
        totals[r["selector"], r["schedule"]].update(
            {k: v for k, v in results[key(r)].items() if isinstance(v, int)}
        )
    rows = [{"selector": s, "schedule": k, **v} for (s, k), v in totals.items()]
    for name, batch in (("effects", list(results.values())), ("exposure", rows)):
        f = root / (name + ".tsv")
        table(f, batch, check=check or f.exists())
        files.append(f)
    seal(root / "exposure.json", files, check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    main(args.archive.resolve(), args.check)
