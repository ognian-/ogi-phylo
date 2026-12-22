#!/usr/bin/env python3
"""Check all credit bins, independent score projections and historical rectangles."""
import argparse
from collections import Counter
import json
from pathlib import Path

from a15_d2_report import table
from a21_joint_profiles import colors, STATES, BITS, counts, join, trees
from a23_d2 import check, encode, inputs, setup, text
from a23_d2_small import project


JOBS = ("89-12-3", "89-34-3", "18-12-3", "18-34-3", "5-12-3", "5-35-3",
        "107-24-3", "96-14-3", "5-12-4", "3-12-4", "3-34-4")
ARMS = ("-full", "", "-forced")


def read(path):
    records = json.loads(path.read_text())
    values = Counter({tuple(r[:-1]): r[-1] for r in records})
    check(len(records) == len(values) and min(values.values()) > 0 and
          all(type(k) is int for r in records for k in r), "invalid count")
    return values


def marginal(pattern, factor, weights, budget):
    # Summing over credit cancels the optional events. Keep the original
    # exterior for an independent Python calculation on the raw junction.
    code = sum(BITS[k] for k in pattern[:-1])
    a, b = weights
    predicted = Counter()
    for i in range(3+budget//a):
        for j in range(3+budget//b):
            if a*max(0, i-2)+b*max(0, j-2) > budget:
                continue
            for state, v in counts(code, i, j):
                _, u, w = join(STATES[state], STATES[pattern[-1]])
                if a*max(0, i+u-2)+b*max(0, j+w-2) <= budget:
                    predicted[i+u, j+w] += factor*v
    return predicted


def historical(data, box, mode, budget, values):
    archive = data/"larch3-A22-B22.UlN4aieW"
    cases = {
        ("3", "12", 4): ["d2/3-1243", "d2/3-1224", "joint/3-1225", "joint/3-1234",
                         "joint/3-1244", "joint/3-1252", "joint/3-1253", "joint/3-1262"],
        ("3", "34", 4): ["joint/3-3432"], ("5", "12", 3): ["d2/5-1233"]}
    covered = set()
    for job in cases.get((box, mode, budget), []):
        hi, hj = map(int, job[-2:])
        subset = Counter({k: v for k, v in values.items() if k[1] <= hi and k[2] <= hj})
        reference = read(archive/(job+".json"))
        check(reference == subset, f"different credit bins for {job}")
        covered.update(reference)
    return len(covered)


def audit(data, run, tables):
    reports, work, panels = [], [], {}
    for job in JOBS:
        b, mode, price = job.split("-")
        budget = int(price)
        row, owner, marks, weights = inputs(data, b, mode)
        cap = len(row["probes"])
        charts = setup(row)
        factor = row["factor"]
        for part, source in charts.items():
            if part != owner:
                factor *= trees(source[0])
        full = read(run/f"{job}-full.json")
        raw = Counter({(t, i, j): v for (t, i, j, p), v in full.items()})
        check(all(0 <= t <= cap and i > 0 and j > 0 for t, i, j in raw),
              "outside marked support")
        check(full == project(raw, budget, *weights, cap, True), "invalid full bin")
        expected = project(raw, budget, *weights, cap)
        for arm in ARMS:
            name = job+arm
            if arm != "-full":
                check(expected == read(run/f"{name}.json"), f"price disagreement {name}")
            metrics = json.loads((run/f"{name}-work.json").read_text())
            check(len(metrics) == len(charts), "missing junction")
            for j, (part, junction) in enumerate(charts.items()):
                marked = owner == part
                labels, grants = encode(junction, marks if marked else None)
                request = text(labels, grants, *weights, budget if marked else 0, cap, True)
                check((run/f"{name}-{j}.in").read_text() == request, "different native input")
                r = metrics[j]
                check(r["marked"] == marked and r["junction"] == j and r["grants"] == len(grants)
                      and r["arity"] == len(labels)-1 and 0 < r["work"] <= 500_000_000_000
                      and 0 < r["peak"] <= 6144 << 20 and r["elapsed_ns"] > 0, "bad work report")
                work.append([job, arm[1:] or "compressed", *[r[k] for k in (
                    "junction", "marked", "arity", "grants", "top", "terms", "joins", "discarded",
                    "roots", "derivatives", "crisp", "combinations", "work", "peak")]])
        observed = Counter()
        for (c, i, j), v in raw.items():
            observed[i, j] += v
        pattern = colors(charts[owner][0], marks)
        check(marginal(pattern, factor, weights, budget) == observed, "wrong unconditional projection")
        matched = historical(data, b, mode, budget, raw)
        if (b, mode) in panels:
            limit, prior = panels[b, mode]
            check(budget > limit and prior == Counter({k: v for k, v in full.items() if k[-1] <= limit}),
                  "inconsistent price limits")
        panels[b, mode] = budget, full
        print(job, len(full), "full cells,", len(expected), "compressed cells,", len(observed),
              "unconditional bins,", matched, "A22 cells", flush=True)
        reports.append([job, *weights, len(full), len(expected), len(observed), matched, sum(full.values())])
    tables.mkdir(parents=True, exist_ok=True)
    table(tables/"d2-counts.tsv", "case m1 m2 full compressed unconditional matched_A22 total", reports)
    table(tables/"d2-work.tsv", "case arm junction marked arity events top terms joins discarded roots "
          "derivatives crisp combinations work peak_bytes", work)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("data", type=Path)
    p.add_argument("run", type=Path)
    p.add_argument("tables", type=Path)
    args = p.parse_args()
    audit(args.data, args.run, args.tables)
