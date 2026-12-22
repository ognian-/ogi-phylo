#!/usr/bin/env python3
"""Replay the price-domain control using A22 rectangular charts."""
import argparse
from collections import Counter
import json
from pathlib import Path
import shutil
import subprocess

from a15_d2_report import table
from a22_d2 import solve, text
from a23_d2 import check, encode, inputs, setup
from a23_d2_verify import read

CASES = ("1252", "1243", "1234", "1225", "1255")
FIELDS = ("top", "terms", "joins", "roots", "combinations", "work", "peak")


def audit(data, run, boxes):
    row, owner, marks, weights = inputs(data, 5, "12")
    cap = len(row["probes"])
    check(weights == (1, 1), "different site weights")
    charts = setup(row)
    full = read(run/"5-12-3-full.json")
    exact = Counter({(t, i, j): v for (t, i, j, p), v in full.items()})
    check(all(p == max(i-2, 0)+max(j-2, 0) <= 3 for t, i, j, p in full), "wrong prices")
    reports = []
    combined = Counter()
    seen = set()
    for mode in CASES:
        case = f"5-{mode}"
        hi, hj = map(int, mode[-2:])
        actual = read(boxes/f"{case}.json")
        if mode == "1255":
            retained = Counter({k: v for k, v in actual.items()
                                if max(k[1]-2, 0)+max(k[2]-2, 0) <= 3})
            check(retained == exact, "enclosing rectangle mismatch")
        else:
            target = Counter({k: v for k, v in exact.items() if k[1] <= hi and k[2] <= hj})
            check(actual == target, "affordable rectangle mismatch")
            seen.update(target)
        work = json.loads((boxes/f"{case}-work.json").read_text())
        check(len(work) == len(charts), "missing junction")
        for j, (part, junction) in enumerate(charts.items()):
            marked = owner == part
            encoded = encode(junction, marks if marked else None)
            raw = text(*encoded, hi if marked else 0, hj if marked else 0, cap, True)
            check((boxes/f"{case}-{j}.in").read_text() == raw, "different native input")
            check(work[j]["marked"] == marked and work[j]["junction"] == j, "wrong junction")
            if marked:
                reports.append([case, len(actual), *[work[j][k] for k in FIELDS]])
                if mode != "1255":
                    for k in FIELDS:
                        if k == "peak":
                            combined[k] = max(combined[k], work[j][k])
                        else:
                            combined[k] += work[j][k]
    check(seen == set(exact), "missing affordable cell")
    reports.append(["union", len(seen), *[combined[k] for k in FIELDS]])
    for tag in ("-full", "", "-forced"):
        job = "5-12-3"+tag
        work = json.loads((run/f"{job}-work.json").read_text())
        r = next(k for k in work if k["marked"])
        reports.append([job, len(read(run/f"{job}.json")), *[r[k] for k in FIELDS]])
    table(boxes/"d2-rectangles.tsv", "case cells top terms joins roots combinations work peak_bytes",
          reports)
    print("verified both rectangular controls at", len(exact), "affordable cells")


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("tool", type=Path, help="A22 test_topology_family_joint_scores executable")
    p.add_argument("data", type=Path)
    p.add_argument("d2", type=Path, help="verified A23 d2 directory")
    p.add_argument("out", type=Path)
    p.add_argument("--frozen", type=Path)
    args = p.parse_args()
    args.out.mkdir(parents=True)
    for mode in CASES:
        if args.frozen:
            for f in args.frozen.glob(f"5-{mode}*"):
                shutil.copyfile(f, args.out/f.name)
        else:
            solve(args.tool.resolve(), args.data, args.out, 5, mode)
    audit(args.data, args.d2, args.out)
    pins = Path(__file__).resolve().parents[2]/"publication/A23-B23/d2-rectangles.sha256"
    subprocess.run(["sha256sum", "--quiet", "-c", pins], cwd=args.out, check=True)
