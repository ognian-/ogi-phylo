#!/usr/bin/env python3
"""Stage named junctions, count weighted pair costs, assemble exact bins."""
import argparse
from collections import Counter
import csv
from io import StringIO
import json
from pathlib import Path
import subprocess

from a20_d2 import check, geometry
from a21_joint import setup
from a21_joint_run import marked_tips
from a22_d2 import encode


def text(labels, events, a, b, price, cap, prune, mib=6144, limit=500_000_000_000):
    data = [mib << 20, limit, len(labels)-1, len(events), a, b, price, cap, int(prune), *labels]
    for cut, repeated, single in events:
        data.extend((cut >> 64, cut & ((1 << 64)-1), repeated, single))
    return " ".join(map(str, data))+"\n"


def invoke(tool, data, full=False, forced=False):
    p = subprocess.run([tool, "--full" if full else "--forced" if forced else "--compressed"],
                       input=data, capture_output=True, text=True)
    check(p.returncode == 0, "native chart failed "+p.stderr)
    metrics = {k: int(v) for k, v in (s.split("=") for s in p.stderr.split())}
    counts = Counter()
    for r in csv.DictReader(StringIO(p.stdout), delimiter="\t"):
        key = tuple(int(r[q]) for q in ("credit", "first", "second", "paid"))
        check(key not in counts and int(r["count"]) > 0, "bad output count")
        counts[key] = int(r["count"])
    return counts, metrics


def inputs(data, box, mode):
    old = data/"larch3-A19-B19.eMcgLgLA/d2"
    row = json.loads((old/"anchors.json").read_text())[str(box)]
    stages = json.loads((old/f"oracle/{box}.json").read_text())["stages"][:-1]
    sites = [s for item in stages for s in item["remove"]]
    check(len(sites) == len(set(sites)), "overlapping marks")
    check(geometry(row, stages) > 0, "unmarked input")
    marked_tips(row, stages)
    x, y = map(int, mode)
    check(0 < x < y <= len(stages), "invalid marks")
    mx, my = stages[x-1], stages[y-1]
    owner, l, r = mx["mark"]
    other, q, z = my["mark"]
    check(owner and owner == other, "different junctions")
    return row, owner, ((l, r), (q, z)), (len(mx["remove"]), len(my["remove"]))


def solve(tool, data, out, job):
    full = job.endswith("-full")
    forced = job.endswith("-forced")
    box, mode, budget = job.removesuffix("-full").removesuffix("-forced").split("-")
    row, owner, marks, weights = inputs(data, box, mode)
    cap = len(row["probes"])
    counts = Counter({(0, 0, 0, 0): row["factor"]})
    metrics = []
    for j, (part, junction) in enumerate(setup(row).items()):
        marked = part == owner
        labels, grants = encode(junction, marks if marked else None)
        raw = text(labels, grants, *weights, int(budget) if marked else 0, cap, True)
        (out/f"{job}-{j}.in").write_text(raw)
        local, work = invoke(tool, raw, full, forced)
        work.update(junction=j, marked=int(marked), arity=len(labels)-1, grants=len(grants))
        metrics.append(work)
        print(job, j, work, flush=True)
        previous, counts = counts, Counter()
        for (c, a, b, p), v in previous.items():
            for (s, i, k, q), w in local.items():
                counts[min(cap, c+s), a+i, b+k, p+q] += v*w
    result = [[*k, v] for k, v in sorted(counts.items()) if v]
    (out/f"{job}.json").write_text(json.dumps(result)+"\n")
    (out/f"{job}-work.json").write_text(json.dumps(metrics)+"\n")


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("tool", type=Path)
    p.add_argument("data", type=Path)
    p.add_argument("out", type=Path)
    p.add_argument("jobs", nargs="+")
    args = p.parse_args()
    args.out.mkdir(exist_ok=True, parents=True)
    for job in args.jobs:
        solve(args.tool.resolve(), args.data, args.out, job)
