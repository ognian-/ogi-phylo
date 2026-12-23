#!/usr/bin/env python3
"""Stage a three-mark chain on one physical junction and count its named resolutions."""
import argparse
from collections import Counter
import csv
from io import StringIO
import json
from pathlib import Path
import subprocess

from a21_joint_profiles import local
from a22_d2 import encode
from a23_joint_mixed import basis, check, geometry, marked_tips, setup


PALETTE = ((1,1,2), (1,2,2), (2,2,2), (2,2,1), (1,3,2),
           (3,2,2), (2,2,3), (3,3,2), (3,2,3), (3,3,3))


def inputs(data, box=107):
    row, stages = basis(data, box)
    owner = stages[0]["mark"][0]
    n = len(dict(row["parts"])[owner])
    check(box == 107 and len(row["parts"]) == 1, "unsupported chain")
    chosen = [stages[k-1] for k in (1, 2, 4)]
    check(all(r["mark"][0] == owner for r in chosen), "different owners")
    weights = tuple(len(r["remove"]) for r in chosen)
    sites = [s for item in chosen for s in item["remove"]]
    check(weights == (1, 1, 4) and len(set(sites)) == 6, "different groups")
    def profile(j):
        return tuple(local(*item["mark"][1:], j) for item in chosen)
    check(profile(5) == (2, 3, 2) and profile(11) == (3, 2, 1), "different releases")
    chosen[0]["mark"][2] &= ~(1 << 5)
    chosen[2]["mark"][1] &= ~(1 << 11)
    check(geometry(row, chosen) > 0, "missing incidence")
    marked_tips(row, chosen)
    values = [PALETTE.index(profile(j)) for j in range(n+1)]
    junction = setup(row)[owner]
    _, events = encode(junction, None)
    pivot = junction[1]
    values[pivot], values[n] = values[n], values[pivot]
    return row, values, events, weights


def text(labels, events, weights, budget, cap, prune=True, mib=3840, limit=500_000_000_000):
    data = [mib << 20, limit, len(labels)-1, len(events), *weights, budget, cap, int(prune), *labels]
    for cut, repeated, single in events:
        data.extend((cut >> 64, cut & ((1 << 64)-1), repeated, single))
    return " ".join(map(str, data))+"\n"


def invoke(tool, data):
    p = subprocess.run([tool, "--chart"], input=data, capture_output=True, text=True)
    check(p.returncode == 0, "native chain failed "+p.stderr)
    metrics = {k: int(v) for k, v in (s.split("=") for s in p.stderr.split())}
    counts = Counter()
    for r in csv.DictReader(StringIO(p.stdout), delimiter="\t"):
        key = tuple(int(r[q]) for q in ("credit", "first", "second", "third"))
        check(key not in counts and int(r["count"]) > 0, "bad output count")
        counts[key] = int(r["count"])
    return counts, metrics


def margin(labels):
    # The first two marks are constant. The same chain recurrence now
    # measures the third mark's two-change margin on exactly the same tree set.
    return [{1: 3, 2: 2, 3: 6}[PALETTE[t][2]] for t in labels]


def solve(tool, data, out, budget, source=None):
    row, labels, events, weights = source if source else inputs(data)
    if budget == -1:
        labels, budget, job = margin(labels), 0, "107-4-0"
    else:
        job = f"107-124-{budget}"
    request = text(labels, events, weights, budget, len(row["probes"]), mib=8832 if budget == 2 else 3840)
    (out/f"{job}.in").write_text(request)
    chart, metrics = invoke(tool, request)
    result = [[*k, v*row["factor"]] for k, v in sorted(chart.items())]
    print(job, len(result), metrics, flush=True)
    (out/f"{job}-work.json").write_text(json.dumps(metrics)+"\n")
    (out/f"{job}.json").write_text(json.dumps(result)+"\n")


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("tool", type=Path)
    p.add_argument("data", type=Path)
    p.add_argument("out", type=Path)
    p.add_argument("budgets", type=int, nargs="+")
    args = p.parse_args()
    args.out.mkdir(exist_ok=True, parents=True)
    source = inputs(args.data)
    for h in args.budgets:
        solve(args.tool.resolve(), args.data, args.out, h, source)
