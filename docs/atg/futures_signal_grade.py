"""Reconcile local search receipts and residual passes, retaining explicit partial ranges."""

import json
from argparse import ArgumentParser
from collections import Counter
from itertools import pairwise
from pathlib import Path

from futures_signal_panel import REMAINING, J, cases
from repairs_signal import digest, require, table


def fields(line):
    return [int(t) for t in line.strip().split()[1:]]


def save(path, rows, check):
    table(path, rows, check=check or path.exists())


def upper(rows):
    for line in rows:
        if line.startswith("paid "):
            p, n, r, c, t, profiling, success, pay = fields(line)
            yield {
                "price": p,
                "moves": n,
                "distinct": r,
                "possible": c,
                "checked": t,
                "insertions": profiling,
                "successful": success,
                "best": pay,
            }


def broad(folder, check):
    rows = []
    bounds = {
        "630": (0, 22000),
        "suffix": (22000, 30000),
        "mid": (30000, 31000),
        "mid1": (31000, 32000),
        "mid2": (32000, 33000),
        "tail": (33000, 38000),
        "end": (38000, 40638),
    }
    for label in ["629", *bounds, "631", "632"]:
        price = 630 if label in bounds else int(label)
        begin, end = bounds.get(label, (0, 0))
        f = folder / f"{label}.log"
        txt = f.read_text().splitlines()
        require(not any(x.startswith("record") for x in txt), "new tree to verify")
        if not any(x.startswith("third") for x in txt):
            require(label in bounds, "unfinished stratum")
            prefix = (folder / f"{label}.stderr").read_text().splitlines()
            at = min(len(prefix), (end - begin) // 1000)
            require(at > 0, "missing progress")
            for i, line in enumerate(prefix[:at], 1):
                j, total, known, reuse, costs, ok = map(int, line.split())
                require(
                    j == i * 1000 and total == known + reuse + costs and not ok,
                    "progress",
                )
            n, p, seen, again, count, wins = map(int, prefix[at - 1].split())
            require(seen + again + count == p and wins == 0, "bad prefix")
            require(n == end - begin, "uncompleted first parents")
            rows.append(
                {
                    "price": price,
                    "begin": begin,
                    "end": begin + n,
                    "complete": 0,
                    "first": n,
                    "second_legal": p,
                    "eligible": p,
                    "old": seen,
                    "repeated": again,
                    "queries": count,
                    "cleared": "",
                    "third_moves": "",
                    "third_tested": "",
                    "success": wins,
                }
            )
            continue
        x, y, z = map(fields, txt[1:4])
        require(x[4] == 629 and x[2] > 0 and y[4] == sum(y[5:8]) and z[2] == 0, "trace")
        if price == 629:
            require(y[4] == y[2] - y[3] and x[3] == x[2], "dynamic")
        else:
            require(y[4] == y[2] and y[3] == 0, "recovery")
        if label in bounds:
            require(x[2] == end - begin, "overlap")
        rows.append(
            {
                "price": price,
                "begin": begin,
                "end": begin + x[2],
                "complete": 1,
                "first": x[2],
                "second_legal": y[2],
                "eligible": y[4],
                "old": y[5],
                "repeated": y[6],
                "queries": y[7],
                "cleared": y[8],
                "third_moves": z[0],
                "third_tested": z[1],
                "success": z[2],
            }
        )
    for r in rows:
        print("intermediate", *r.values())
    c = [r for r in rows if r["price"] == 630]
    require(
        sum(r["first"] for r in c) == 40638
        and all(r["end"] == q["begin"] for r, q in pairwise(c)),
        "first parent coverage",
    )
    print(
        "first=630",
        {
            k: sum(x[k] for x in c)
            for k in ["first", "eligible", "old", "repeated", "queries"]
        },
    )
    save(folder / "broad.tsv", rows, check)


def finish(root, check):
    folder = root / "signal"
    lines = (folder / "d2.log").read_text().splitlines()
    counts = Counter()
    for line in lines:
        if line.startswith("hit "):
            counts[int(line.split()[3])] += 1
    result = next(fields(line) for line in lines if line.startswith("tested "))
    cats = [fields(line) for line in lines if line.startswith("class ")]
    hits = [fields(line) for line in lines if line.startswith("goal ")]
    require(
        sum(counts.values()) == result[5] == sum(x[2] for x in cats)
        and sum(x[1] for x in cats) == result[4],
        "funnel",
    )
    require(
        all(
            sum(n for mask, n in counts.items() if mask & (1 << i)) == n
            for i, n in hits
        ),
        "target",
    )
    text = (folder / "d2.audit").read_text()
    require(text.startswith("audit "), "incomplete or witness to verify")
    raw = fields(text)
    require(raw[1] == result[5] and raw[-1] == 0, "audit")
    print("screen", result)
    print("class", cats)
    print("project", raw)
    print("goals", len(hits), sum(v > 0 for _, v in hits), sum(v for _, v in hits))
    panel = json.loads((root / "branch/d2.json").read_text())
    path, sha = panel["panels"][0]
    require(digest(root / "branch" / path) == sha, "changed input")
    g, base, goals, sites, payload = cases(root)
    require(
        (folder / "d2-0.in").read_text() == payload
        and len(sites) == 28
        and len(goals) == 55,
        "target order",
    )
    idx = list(g.active)
    rows = []
    for i, n in hits:
        rises = []
        falls = []
        for j, diff in enumerate(goals[i] - base):
            rises.extend([idx[j] + 1] * int(diff))
            falls.extend([idx[j] + 1] * int(-diff))
        require(len(rises) == 2 and len(falls) == 3, "target distance")
        rows.append(
            {
                "index": i,
                "candidates": n,
                "before": result[4],
                "increase": ",".join(map(str, rises)),
                "decrease": ",".join(map(str, falls)),
            }
        )
    save(folder / "goals.tsv", rows, check)
    split = [
        {
            "first_changed": i // 2,
            "second_changed": i % 2,
            "transitions": n,
            "qualified": ok,
        }
        for i, n, ok in cats
    ]
    save(folder / "classes.tsv", split, check)
    cold = (folder / "cold.log").read_text().splitlines()
    warm = (folder / "pilot.log").read_text().splitlines()
    require(
        [r for r in cold if not r.startswith("tested ")]
        == [r for r in warm if not r.startswith("tested ")],
        "cache disagreement",
    )
    w, c = (
        next(fields(r) for r in lines if r.startswith("tested "))
        for lines in (warm, cold)
    )
    require(w[:6] == c[:6] and w[7] > 0 and c[7] == 0, "cache scope")
    print("cache", w, c)


def remaining(root, check):
    folder = root / "signal"
    _, base, target, sites, text = cases(root, "d3rest")
    require(len(sites) == 12 and len(target) == 3, "panel")
    require((folder / "d3rest-0.in").read_text() == text, "D3 input")
    rows = []
    for shard, start, end in [(0, 0, 5000), (1, 5000, 9866)]:
        log = (folder / f"d3rest.{shard}.log").read_text().splitlines()
        totals = next(fields(r) for r in log if r.startswith("tested "))
        hit = [fields(r) for r in log if r.startswith("hit ")]
        activity = [fields(r) for r in log if r.startswith("goal ")]
        require(totals[0] == end - start and totals[5] == len(hit), "shard")
        require(len(activity) == len(REMAINING), "labels")
        if hit:
            raw = (folder / f"d3rest.{shard}.audit").read_text()
            require(raw.startswith("audit ") and fields(raw)[-1] == 0, "D3 receipt")
            require(fields(raw)[1] == len(hit), "shard audited")
        for i, count in activity:
            require(
                count == sum(1 for p, _, m in hit if start <= p < end and m & (1 << i)),
                "labels",
            )
            require(sum(max(0, v) for v in target[i] - base) == 3, "D3 distance")
            rows.append(
                {
                    "start": start,
                    "end": end,
                    "id": REMAINING[i],
                    "tested": totals[4],
                    "compatible": count,
                    "passed": len(hit),
                    "replies": fields(raw)[4] if hit else 0,
                }
            )
    require(sum(r["tested"] for r in rows[::3]) == 107035869, "second transitions")
    print("D3", rows)
    save(folder / "d3rest.tsv", rows, check)


def grade(root, check):
    folder = root / "signal"
    previous = root.parent / J / "signal"
    for line in (folder / "pins.txt").read_text().splitlines():
        sha, name = line.split()
        require(digest(Path(name)) == sha, "input")
    old = list(upper((previous / "pair.log").read_text().splitlines()))
    new = list(upper((folder / "pair.log").read_text().splitlines()))
    rows = old + new
    require(
        [r["price"] for r in rows] == list(range(629, 633))
        and all(r["successful"] == 0 and r["best"] == 629 for r in rows),
        "coverage",
    )
    require(sum(r["moves"] for r in rows) == 243158, "extension")
    print(
        "two",
        {
            k: sum(r[k] for r in rows)
            for k in ["moves", "distinct", "possible", "checked"]
        },
    )
    save(folder / "two.tsv", rows, check)
    broad(folder, check)
    finish(root, check)
    remaining(root, check)


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    a = cli.parse_args()
    grade(a.archive.resolve(), a.check)
