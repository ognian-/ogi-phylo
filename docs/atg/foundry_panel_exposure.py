"""Descriptive decomposition by realized completion at a common work budget."""

import argparse
from collections import defaultdict
from pathlib import Path

from construct_panel_donors import seal
from foundry_panel_grade import ARMS, CAPS, EXPOSE
from frontier_actions import table
from reach_panel_runs import pin
from survive_predict import read_rows


def exposure(rows, left, right, policy, cap):
    values = defaultdict(list)
    for case in rows[left]:
        a = rows[left][case]
        b = rows[right][case]
        key = policy + "_jobs" + str(cap)
        counts = int(a[key]), int(b[key])
        x, y = counts
        category = "more" if x < y else "less" if x > y else "same" if x else "none"
        values[category].append((a, b))
    result = []
    for category, pairs in sorted(values.items()):
        r = {
            "left": left,
            "right": right,
            "budget": cap,
            "policy": policy,
            "count": category,
            "n": len(pairs),
        }
        for name, field in (
            ("cap", policy + str(cap)),
            ("jobs", policy + "_jobs" + str(cap)),
            ("final", "score"),
            ("work", "work"),
            ("verify", "verify_work"),
        ):
            r[name] = sum(int(a[field]) - int(b[field]) for a, b in pairs)
        result.append(r)
    return result


def main(q, check):
    root = q / "panel"
    pin(root / "audit.json")
    rows = defaultdict(dict)
    for r in read_rows(root / "results.tsv"):
        rows[r["arm"]][r["case"]] = r
    out = []
    for left in ("ordinary", "path-first", "direct", "greedy"):
        for right in ARMS:
            if right == left or right in EXPOSE:
                continue
            for policy in ("score", "funded", "full"):
                for cap in CAPS:
                    out.extend(exposure(rows, left, right, policy, cap))
    path = root / "exposure.tsv"
    table(path, out, check=check or path.exists())
    seal(root / "exposure.json", [root / "audit.json", path, Path(__file__)], check)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("q", type=Path)
    p.add_argument("--check", action="store_true")
    a = p.parse_args()
    main(a.q.resolve(), a.check)
