#!/usr/bin/env python3
"""Compare endpoint, cost and first differing stage after the paired checks."""

import argparse
import csv
import sys
from itertools import zip_longest
from pathlib import Path

HERE = Path(__file__).resolve().parent
CASES = tuple(f"d{i}" for i in range(1, 11))


def read(path):
    with path.open(newline="") as stream:
        return list(csv.DictReader(stream, delimiter="\t"))


def panel(mode, name, archive):
    prefix = "R19" if mode == "R19" else "R20-" + mode
    def report(kind):
        if archive and mode != "R19":
            return archive / mode / f"{name}-report" / f"{kind}.tsv"
        return HERE / f"{prefix}-{name}-{kind}.tsv"

    stem = report("runs")
    runs = [r for r in read(stem) if r["case"] in CASES]
    table = {r["case"]: (r, []) for r in runs}
    if set(table) != set(CASES) or len(table) != len(runs):
        raise ValueError(f"{stem} requires ten distinct cases")
    for step in read(report("stages")):
        if step["case"] in table:
            run, trace = table[step["case"]]
            if step["trial"] != run["trial"]:
                raise ValueError(f"unmatched trial {step['trial']}")
            trace.append(step)
    return table


def divergence(left, right):
    a, x = left
    b, y = right
    if a["status"] not in ("bounded", "optimal") or b["status"] not in ("bounded", "optimal"):
        return "launch", "status", a["status"], b["status"]
    for field in ("pilot_limited", "tree", "UA", "witness_sha256"):
        if a[field] != b[field]:
            return "pilot" if field == "pilot_limited" else "optimization", field, a[field], b[field]
    for i, (p, q) in enumerate(zip_longest(x, y)):
        if p is None or q is None:
            return i, "policy", (p or {}).get("policy", "end"), (q or {}).get("policy", "end")
        for field in ("pilot_lower", "stage", "policy", "parent", "lower", "pack_n", "pack_d",
                      "rows", "saved", "restored", "limited", "productive", "repeated"):
            if p[field] != q[field]:
                return "pilot" if field == "pilot_lower" else i, field, p[field], q[field]
    for field in ("lower", "upper", "lower_owner", "upper_owner"):
        if a[field] != b[field]:
            return "selection", field, a[field], b[field]
    return "same", "-", "-", "-"


def delta(a, b, field):
    if a[field].isdigit() and b[field].isdigit():
        return int(b[field]) - int(a[field])
    return "-"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--archive", type=Path, help="read both modes from fresh R20 panel reports")
    args = parser.parse_args()
    writer = csv.writer(sys.stdout, delimiter="\t", lineterminator="\n")
    writer.writerow(("case", "from", "to", "first_change", "field", "before", "after",
                     "tree_before", "tree_after", "lower_before", "lower_after",
                     "tree_delta", "lower_delta", "work_delta", "checks_delta",
                     "solve_ns_delta", "replay_ns_delta", "peak_kib_delta", "to_trial"))
    data = {f"{m}-{n}": panel(m, n, args.archive) for m in ("R19", "comparison", "public")
            for n in ("cold", "repeat")}
    pairs = [(f"{a}-{n}", f"{b}-{n}") for n in ("cold", "repeat")
             for a, b in (("R19", "comparison"), ("comparison", "public"))]
    pairs.extend((f"{m}-cold", f"{m}-repeat") for m in ("comparison", "public"))
    for source, target in pairs:
        for case in CASES:
            left, right = data[source][case], data[target][case]
            a, b = left[0], right[0]
            for field in ("source_sha256", "observations_sha256", "reference_sha256"):
                if len(a[field]) == len(b[field]) == 64 and a[field] != b[field]:
                    raise ValueError(f"changed {field} for {case}")
            if source.startswith("R19"):
                for field in ("seconds", "threads", "cpus", "memory_mib", "work_limit", "verify_limit", "seed"):
                    if a[field] != b[field]:
                        raise ValueError(f"comparison changed {case} {field}")
            elif a["binary_sha256"] != b["binary_sha256"]:
                raise ValueError("two different candidate binaries")
            writer.writerow((case, source, target, *divergence(left, right),
                             a["tree"], b["tree"], a["lower"], b["lower"],
                             *(delta(a, b, f) for f in ("tree", "lower", "work", "verify_work",
                                                        "solve_wall_ns", "replay_wall_ns", "solve_rss_kib")),
                             b["trial"]))


if __name__ == "__main__":
    main()
