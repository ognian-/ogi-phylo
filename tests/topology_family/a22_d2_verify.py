#!/usr/bin/env python3
"""Check all pair marginals and compare common cells to independent A21 tables."""
import argparse
from collections import Counter
import json
from pathlib import Path

from a15_d2_report import table
from a21_joint import check, colors, trees
from a21_joint_profiles import response, BITS, STATES, join
from a22_d2 import encode, setup, text

JOBS = ("3-1243", "3-1224", "5-1233", "5-1233-full", "53-1243", "52-1243", "91-2343", "91-2352")


def read(path):
    records = json.loads(path.read_text())
    values = Counter({(c, i, j): v for c, i, j, v in records})
    check(len(records) == len(values) and min(values.values()) > 0, "invalid count")
    return values


def compare(values, reference, cap, hi, hj):
    aggregated = Counter()
    for (c, a, b), v in values.items():
        if a <= hi and b <= hj:
            aggregated[min(cap, c), a, b] += v
    check(reference == aggregated, "different credit bins")
    return len(aggregated)


def audit(data, run, tables):
    a19 = data/"larch3-A19-B19.eMcgLgLA/d2"
    a21 = data/"larch3-A21-B21.zMYXFzug/joint"
    inputs = json.loads((a19/"anchors.json").read_text())
    aggregate, reports, workload = {}, [], []
    for job in JOBS:
        prune = not job.endswith("-full")
        b, mode = job.removesuffix("-full").split("-")
        x, y, hi, hj = map(int, mode)
        row = inputs[b]
        labels = json.loads((a19/f"oracle/{b}.json").read_text())["stages"]
        first, second = [labels[i-1]["mark"] for i in (x, y)]
        root = first[0]
        marks = first[1:], second[1:]
        values = read(run/f"{job}.json")
        aggregate[job] = values
        work = json.loads((run/f"{job}-work.json").read_text())
        factor = row["factor"]
        charts = setup(row)
        check(len(charts) == len(work), "missing junction")
        for j, (part, junction) in enumerate(charts.items()):
            marked = root == part
            encoded = encode(junction, marks if marked else None)
            raw = text(*encoded, hi if marked else 0, hj if marked else 0, len(row["probes"]), prune)
            check((run/f"{job}-{j}.in").read_text() == raw, "different native input")
            if not marked:
                factor *= trees(junction[0])
            r = work[j]
            check(r["marked"] == marked and r["junction"] == j and r["work"] > 0 and
                  0 < r["peak"] <= 8192 << 20, "bad work report")
            workload.append([job, *[r[k] for k in ("junction", "marked", "arity", "grants", "top",
                            "terms", "joins", "discarded", "roots", "derivatives", "crisp",
                            "combinations", "work", "peak", "elapsed_ns")]])
        # Summing over credit cancels every optional edge. Use the original
        # exterior and an unconditional Python profile with no contractions.
        pattern = colors(charts[root][0], marks)
        code = sum(BITS[k] for k in pattern[:-1])
        want = Counter()
        for state, i, j, count in response(code, hi, hj):
            _, u, v = join(STATES[state], STATES[pattern[-1]])
            if i+u <= hi and j+v <= hj:
                want[i+u, j+v] += factor*count
        observed = Counter()
        for (c, i, j), v in values.items():
            check(0 <= c <= len(row["probes"]) and 1 <= i <= hi and 1 <= j <= hj,
                  "outside histogram support")
            observed[i, j] += v
        check(want == observed, "wrong unconditional projection")
        matched = 0
        if b in ("3", "5"):
            prior = read(a21/f"{b}-{hi}-{hj}.json")
            matched = compare(values, prior, row["target"]+6, hi, hj)
            if job == "3-1243":
                compare(values, read(a21/"3-3-3.json"), row["target"]+6, 3, 3)
        print(job, len(values), "credit cells,", len(want), "unconditional bins,", matched,
              "pinned A21 cells", flush=True)
        reports.append([job, len(values), len(want), matched, sum(values.values())])
    check(aggregate["5-1233-full"] == aggregate["5-1233"], "pruning changed box five")
    for large, small in (("3-1243", "3-1224"), ("91-2343", "91-2352")):
        i, j = [min(int(large[t]), int(small[t])) for t in (-2, -1)]
        shared = Counter({k: v for k, v in aggregate[small].items() if k[1] <= i and k[2] <= j})
        check(compare(aggregate[large], shared, 255, i, j) > 0, "empty comparison")
        print(large, small, len(shared), "shared cells")
    tables.mkdir(parents=True, exist_ok=True)
    table(tables/"d2-counts.tsv", "case cells unconditional matched_A21 total", reports)
    table(tables/"d2-work.tsv", "case junction marked arity events top terms joins discarded roots "
          "derivatives crisp combinations work peak_bytes elapsed_ns", workload)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("data", type=Path)
    p.add_argument("run", type=Path)
    p.add_argument("tables", type=Path)
    args = p.parse_args()
    audit(args.data, args.run, args.tables)
