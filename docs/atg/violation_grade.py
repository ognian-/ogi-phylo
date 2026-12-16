"""Refit each predicted batch on its own historical prefix. No cumulative claim."""

import argparse
import json
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

import numpy as np
import reach_records as rr
from violation_pilot import CASES, START


def refit(task):
    bank, subset, initial, full = task
    fitted = rr.extend(bank, subset)
    value, x, _ = rr.solve(fitted)
    rr.require(
        np.min(fitted.rows @ x - fitted.rhs) > -1e-6 and min(x) > -1e-6,
        "infeasible refit",
    )
    rr.require(initial - 1e-6 <= value <= full + 1e-6, "subset monotonicity")
    return max(0, value - initial) if value > initial + 1e-7 else 0.0


def grade(case, q, folder, executor):
    rounds, file, pin = CASES[case]
    path = (
        q / "records/replay/staged.txt"
        if case == "d8"
        else q.parent / rr.SHIFT / "records" / case / "expanded/bank.txt"
    )
    rr.read(path, START[case])
    bank = rr.banks.load(path)
    log = json.loads((folder / (case + ".json")).read_bytes())
    points = np.load(folder / (case + ".npy"), allow_pickle=False)
    pool = [
        (tuple(row), rhs) for row, rhs in json.loads(rr.read(q / "records" / file, pin))
    ]
    turns = log["turns"]
    rr.require(
        len(turns) == rounds
        and log["pool_sha256"] == pin
        and log["bank_sha256"] == START[case],
        "pilot",
    )
    offset = 0
    tasks = []
    plans = []
    for t, step in enumerate(turns):
        extra = dict(pool[offset : offset + step["added"]])
        offset += step["added"]
        rr.require(step["t"] == t and len(extra) == step["added"], "cohort")
        value = step["value"]
        full = turns[t + 1]["value"] if t + 1 < len(turns) else log["final"]
        expected = max(0, full - value) if full > value + 1e-7 else 0.0
        proposals = {int(g): tuple(s) for g, s in step["index"].items()}
        if t >= 4:
            rr.require(set(proposals.values()) == set(extra), "new anchors")
            rr.require(
                all(
                    rhs > points[t, list(row)].sum() + 1e-8
                    for row, rhs in extra.items()
                ),
                "not violated",
            )
            k = (step["anchors"] + 3) // 4
            batches = {}
            memo = {}
            for arm, ids in step["selected"].items():
                rr.require(
                    len(set(ids)) == len(ids) == k
                    and min(ids) >= 0
                    and max(ids) < step["anchors"],
                    "budget",
                )
                chosen = {proposals[g] for g in ids if g in proposals}
                subset = {s: rhs for s, rhs in extra.items() if s in chosen}
                key = tuple(subset)
                if key not in memo and subset:
                    memo[key] = len(tasks)
                    tasks.append(executor.submit(refit, (bank, subset, value, full)))
                batches[arm] = [len(subset), memo.get(key)]
            plans.append(
                {
                    "turn": t,
                    "value": value,
                    "full": expected,
                    "added": len(extra),
                    "k": k,
                    "batches": batches,
                }
            )
        bank = rr.extend(bank, extra)
    rr.require(offset == len(pool), "missing rows")
    for p in plans:
        for record in p["batches"].values():
            record[1] = 0.0 if record[1] is None else tasks[record[1]].result()
    return plans


def summary(plans):
    arms = sorted(plans[0]["batches"])
    result = {}
    full = sum(p["full"] for p in plans)
    result["full"] = {
        "rows": sum(p["added"] for p in plans),
        "gain": full,
        "positive": sum(p["full"] > 0 for p in plans),
    }
    for arm in arms:
        count, lift = zip(*(p["batches"][arm] for p in plans), strict=True)
        a = np.array(lift)
        delta = a - np.array([p["batches"]["direct"][1] for p in plans])
        result[arm] = {
            "rows": sum(count),
            "gain": sum(lift),
            "positive": int(sum(a > 0)),
            "wins": int(sum(delta > 1e-7)),
            "losses": int(sum(delta < -1e-7)),
        }
    return result


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("folder", type=Path)
    cli.add_argument("--jobs", type=int, default=4)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    with ProcessPoolExecutor(max_workers=args.jobs) as pool:
        for case in CASES:
            rows = grade(case, args.archive.resolve(), args.folder, pool)
            data = summary(rows)
            print(case, json.dumps(data), flush=True)
            blob = rr.encode({"plans": rows, "summary": data})
            output = args.folder / (case + "-grade.json")
            if args.check:
                rr.require(output.read_bytes() == blob, "changed refit")
            else:
                with output.open("xb") as f:
                    f.write(blob)
