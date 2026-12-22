#!/usr/bin/env python3
"""Stage named junctions, call the native shared-score chart, assemble exact bins."""
import argparse
from collections import Counter
import csv
from io import StringIO
import json
from pathlib import Path
import subprocess

from a20_d2 import check, geometry
from a21_joint import colors, orient, setup
from a21_joint_run import marked_tips


def encode(junction, marks):
    n, pivot, grants = junction
    labels = colors(n, marks) if marks else [0]*(n+1)
    labels[pivot], labels[n] = labels[n], labels[pivot]
    events = []
    uses = Counter(i for v in grants.values() for i in range(v.bit_length()) if v >> i & 1)
    repeated = {i: k for k, i in enumerate(sorted(i for i, t in uses.items() if t > 1))}
    check(len(repeated) <= 32, "too many repeated grants")
    for x, v in grants.items():
        cut = orient(x, n, pivot)
        if cut >> n:
            cut ^= (1 << (n+1))-1
        sites = sum(1 << j for i, j in repeated.items() if v >> i & 1)
        events.append((cut, sites, v.bit_count()-sites.bit_count()))
    events.sort(key=lambda x: (x[0].bit_count(), x[0]))
    return labels, events


def text(labels, events, hi, hj, cap, prune, mib=8192, limit=500_000_000_000):
    data = [mib << 20, limit, len(labels)-1, len(events), hi, hj, cap, int(prune), *labels]
    for cut, repeated, single in events:
        data.extend((cut >> 64, cut & ((1 << 64)-1), repeated, single))
    return " ".join(map(str, data))+"\n"


def invoke(tool, data):
    p = subprocess.run([tool, "--chart"], input=data, capture_output=True, text=True)
    check(p.returncode == 0, "native chart failed "+p.stderr)
    metrics = {k: int(v) for k, v in (s.split("=") for s in p.stderr.split())}
    counts = Counter()
    for r in csv.DictReader(StringIO(p.stdout), delimiter="\t"):
        key = tuple(int(r[q]) for q in ("credit", "first", "second"))
        check(key not in counts and int(r["count"]) > 0, "bad output count")
        counts[key] = int(r["count"])
    return counts, metrics


def solve(tool, data, out, box, mode, prune=True):
    old = data/"larch3-A19-B19.eMcgLgLA/d2"
    row = json.loads((old/"anchors.json").read_text())[str(box)]
    stages = json.loads((old/f"oracle/{box}.json").read_text())["stages"][:-1]
    check(geometry(row, stages) > 0, "unmarked input")
    marked_tips(row, stages)
    x, y, hi, hj = map(int, mode)
    owner, l, r = stages[x-1]["mark"]
    other, q, z = stages[y-1]["mark"]
    check(0 < x < y <= len(stages) and owner and owner == other, "invalid target")
    name = f"{box}-{mode}"+("" if prune else "-full")
    cap = len(row["probes"])
    counts = Counter({(0, 0, 0): row["factor"]})
    metrics = []
    for j, (part, junction) in enumerate(setup(row).items()):
        marked = part == owner
        labels, grants = encode(junction, ((l, r), (q, z)) if marked else None)
        raw = text(labels, grants, hi if marked else 0, hj if marked else 0, cap, prune)
        (out/f"{name}-{j}.in").write_text(raw)
        local, work = invoke(tool, raw)
        work.update(junction=j, marked=int(marked), arity=len(labels)-1, grants=len(grants))
        metrics.append(work)
        print(name, j, work, flush=True)
        previous, counts = counts, Counter()
        for (c, a, b), v in previous.items():
            for (s, i, k), w in local.items():
                counts[min(cap, c+s), a+i, b+k] += v*w
    result = [[*k, v] for k, v in sorted(counts.items()) if v]
    (out/f"{name}.json").write_text(json.dumps(result)+"\n")
    (out/f"{name}-work.json").write_text(json.dumps(metrics)+"\n")


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("tool", type=Path)
    p.add_argument("data", type=Path)
    p.add_argument("out", type=Path)
    p.add_argument("jobs", nargs="+")
    p.add_argument("--full", action="store_true")
    args = p.parse_args()
    args.out.mkdir(exist_ok=True, parents=True)
    for job in args.jobs:
        b, mode = job.split("-")
        solve(args.tool.resolve(), args.data, args.out, int(b), mode, not args.full)
