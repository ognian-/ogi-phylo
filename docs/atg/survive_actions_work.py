"""Reprice recorded search prefixes at historical job cost quartiles.

The caps are fixed on the previous 140 founder slates. Count completed
search jobs only, with their actual post-arrival changes in three session
meters. These retrospective ceilings restrict completed prefixes only.
"""

import argparse
import csv
from collections import Counter
from pathlib import Path

from directed_oracle import native, parse_tree
from frontier_actions import digest, ledger, read, require, table, write
from realize_actions import SESSION

LOCAL = ("chart_work", "membership_work", "producer_work")


def rows(path):
    with path.open() as f:
        yield from csv.DictReader(f, delimiter="\t")


def ladders(folder, verify=False):
    """Arrival and two subsequent commits. All counters are cumulative."""
    path = folder.with_suffix(".tsv")
    require(digest(path) == read(folder / "SUMMARY.json")["table"], "altered table")
    for row in rows(path):
        require(row["ok"] == "1", "missing action")
        run = folder / "runs" / row["case"] / row["candidate_id"] / "run"
        commits = [e for e in ledger(run) if e["event"] == "commit"]
        start, mid, end = commits[-3:]
        require(
            [x["reason"] for x in (start, mid, end)] == ["donor", "search", "search"]
            and [x["jobs"] for x in (start, mid, end)] == [0, 1, 2]
            and all(end[k] == int(row[k]) for k in SESSION),
            "unexpected schedule",
        )
        stamps = []
        for x, k in zip(
            (start, mid, end), ("arrival", "search1", "literal"), strict=True
        ):
            require(x["total"] == int(row[k]), "inconsistent commit")
            if verify:
                pb = run / x["snapshot"] / "witness.pb"
                require(digest(pb) == x["witness_sha256"], "changed witness")
                _, _, _, total, ua = parse_tree(native(pb), literal=True)
                require((total, ua) == (x["total"], x["ua"]), "wrong commit score")
            stamps.append(
                {
                    "score": x["total"],
                    "jobs": x["jobs"],
                    "search_work": sum(x[k] - start[k] for k in LOCAL),
                    "search_session": sum(x[k] - start[k] for k in SESSION),
                }
            )
        a, b, c = [x["search_work"] for x in stamps]
        require(a == 0 < b < c, "nonincreasing meter")
        yield row, stamps


def thresholds(prior):
    path = prior / "actions"
    costs = sorted(
        point["search_work"]
        for stage in ("train", "held")
        for _, stamps in ladders(path / stage)
        for point in stamps[1:]
    )
    require(len(costs) == 3360, "historical coverage")
    return {
        "tables": {s: digest(path / (s + ".tsv")) for s in ("train", "held")},
        "samples": len(costs),
        "meter": list(LOCAL),
        "caps": [costs[i * len(costs) // 4 - 1] for i in (1, 2, 3)],
    }


def budgets(folder, caps, check):
    path = folder.parent
    require(
        digest(folder / "choices.tsv") == read(folder / "SUMMARY.json")["choices"],
        "forecast pin",
    )
    search = {(r["case"], r["candidate_id"]): r for r in rows(path / "search.tsv")}
    data = []
    trajectories = {}
    for row, stamps in ladders(folder, verify=True):
        case, cid = row["case"], row["candidate_id"]
        series = trajectories[case, cid] = {
            "action": {"score": int(row["action"]), "jobs": 0, "search_work": 0},
            **dict(zip(("arrival", "job1", "job2"), stamps, strict=True)),
        }
        full = search[case, cid]
        require(
            all(
                stamps[-1][f] == int(full[f])
                for f in ("jobs", "search_work", "search_session")
            ),
            "meter mismatch",
        )
        for cap in caps:
            point = next(x for x in reversed(stamps) if x["search_work"] <= cap)
            series[str(cap)] = point
            data.append(dict(case=case, candidate_id=cid, cap=cap, **point))
    require(len(data) == 720 * len(caps), "fresh coverage")
    table(path / "budgets.tsv", data, check)
    table(path / "paths.tsv", list(contrasts(trajectories)), check)
    for cap in caps:
        print(cap, dict(Counter(r["jobs"] for r in data if r["cap"] == cap)))


def contrasts(paths):
    """Same contact pair, different packaging. Group all three within founder."""
    for mode in ("graft", "split"):
        pairs = [
            (case, paths[case, f"{i}-{mode}"], paths[case, f"{i}-packed"])
            for case in sorted({c for c, _ in paths})
            for i in range(3)
        ]
        for stage in pairs[0][1]:
            delta, grouped = [], Counter()
            lost = different = boundary = 0
            for case, lhs, rhs in pairs:
                a, b = lhs[stage], rhs[stage]
                d = b["score"] - a["score"]
                delta.append(d)
                grouped[case] += d
                lost += d < 0 and lhs["arrival"]["score"] < rhs["arrival"]["score"]
                if a["jobs"] != b["jobs"]:
                    different += 1
                    boundary += d
            yield {
                "vs_packed": mode,
                "stage": stage,
                "saved": sum(delta),
                "wins": sum(d > 0 for d in delta),
                "losses": sum(d < 0 for d in delta),
                "founder_wins": sum(d > 0 for d in grouped.values()),
                "founder_losses": sum(d < 0 for d in grouped.values()),
                "reversals_from_arrival": lost if stage != "action" else "",
                "different_jobs": different,
                "saved_at_different_jobs": boundary,
                "search_saved": sum(
                    b[stage]["search_work"] - a[stage]["search_work"]
                    for _, a, b in pairs
                ),
            }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    op = parser.add_mutually_exclusive_group(required=True)
    for f in ("calibrate", "grade", "check"):
        op.add_argument("--" + f, action="store_true")
    args = parser.parse_args()
    folder = args.archive.resolve() / "actions/held"
    spec = thresholds(Path(read(folder / "PLAN.json")["prior"]))
    path = folder.parent / "caps.json"
    if args.calibrate:
        require(not path.exists(), "caps already fixed")
        write(path, spec)
        print(spec)
        return
    require(spec == read(path), "changed caps")
    budgets(folder, spec["caps"], args.check)


if __name__ == "__main__":
    main()
