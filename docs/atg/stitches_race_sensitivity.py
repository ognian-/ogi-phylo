"""Measure concentration in paired error and replay owner-preserving exploratory orders."""

from collections import defaultdict
from pathlib import Path

from alternatives_race_model import CASES
from frontier_actions import digest, read, require
from stitches_race_grade import CAP, run
from survive_predict import read_rows


def concentration(rows):
    for h in ("6", "8"):
        allrows = [r for r in rows if r["horizon"] == h]
        for m in ("residual", "quarter", "placebo", "spectral", "shuffle"):

            def effects(q, m=m):
                error = float(q["gap"]) - float(q["dynamic"])
                return error**2 - (float(q["gap"]) - float(q[m])) ** 2

            largest = max(allrows, key=lambda r: abs(effects(r)))
            yield {
                "horizon": h,
                "method": m,
                "pairs": len(allrows),
                "shift": sum(map(effects, allrows)),
                "most": largest["case"],
                "influence": effects(largest),
                "without": sum(effects(r) for r in allrows if r != largest),
                "hidden": sum(effects(r) for r in allrows if int(r["utility"]) == 0),
                "disagreements": sum(effects(r) for r in allrows if int(r["disagree"])),
                "flips": sum(
                    (float(r[m]) >= 0) != (float(r["dynamic"]) >= 0) for r in allrows
                ),
                "winner_flips": sum(
                    (float(r[m]) >= 0) != (float(r["dynamic"]) >= 0)
                    and int(r["utility"]) != 0
                    for r in allrows
                ),
            }


def receipts(w):
    calls = {q["folder"]: q for q in read_rows(w / "panel/live/calls.tsv")}
    double = {
        r["case"]: r
        for r in read_rows(w / "panel/live/results.tsv")
        if r["method"] == "double"
    }
    summaries = {
        (r["policy"], r["timing"]): r for r in read_rows(w / "race/expanded.tsv")
    }
    groups = defaultdict(dict)
    for r in read_rows(w / "race/owners.tsv"):
        c = r["case"]
        total = int(r["fee"])
        possible = set()
        programme = []
        rows = []
        for pay in r["orders"].split("|"):
            call = calls[pay]
            rows.append(call)
            require(
                total + int(call["limit"]) <= CAP
                and int(call["work"]) <= int(call["limit"])
                and call["case"] == c,
                "unfunded call",
            )
            if call["step"] == "terminal":
                request = read(Path(pay) / "request.json")
                index = request["owner"], call["arm"], digest(Path(call["source"]))
                require(
                    index in possible and index[0] not in programme,
                    "unbought or duplicate terminal",
                )
                programme.append(index[0])
            else:
                require(not programme, "late search")
                possible.add(
                    (call["commit"], call["arm"], digest(Path(call["witness"])))
                )
            total += int(call["work"])
        old, new = r["old_owner"], r["new_owner"]
        requested = {
            "old": [old],
            "new": [new],
            "both": [old, new] if old != new else [old],
        }
        require(programme == requested[r["proofs"]], "lost verifier")
        require(
            total == int(r["used"])
            and int(r["score"]) == min(int(v["score"]) for v in rows)
            and int(r["lower"]) == max(int(v["lower"]) for v in rows),
            "invoice totals",
        )
        require(
            any(v["score"] == r["score"] and v["witness"] == r["witness"] for v in rows)
            and any(
                v["lower"] == r["lower"] and v["proof"] == r["proof"] for v in rows
            ),
            "unowned evidence",
        )
        key = r["policy"], r["proofs"]
        require(c not in groups[key], "duplicate purchase")
        groups[key][c] = r
    require(summaries.keys() == groups.keys(), "missing policy")
    for key, batch in groups.items():
        total = summaries[key]
        full = {**double, **batch}
        require(
            len(full) == len(CASES)
            and all(
                sum(int(p[k]) for p in full.values()) == int(total[k])
                for k in ("score", "lower", "jobs", "used", "terminal", "final_work")
            ),
            "aggregate",
        )
        yield {
            "policy": key[0],
            "timing": key[1],
            "bought": len(batch),
            "inherit": len(double) - len(batch),
            "repeated": sum(int(z["terminal"]) > 1 for z in batch.values()),
            "full": len(full),
        }


def details(s):
    return {
        "concentration": concentration(read_rows(s / "race/contrasts.tsv")),
        "verified": receipts(s),
    }


if __name__ == "__main__":
    run(details)
