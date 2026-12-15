"""Small-panel family deletion at fixed coherent price thresholds.

Run directed_families.py STUDY > families.tsv. Each eligibility decision uses
a complete support. Equivalent neutral requirements are collapsed, so counts
represent distinct ways to retain the opportunity, not numbers of trees.
"""

import argparse
import csv
import json
import sys
from itertools import combinations
from pathlib import Path

from directed_oracle import Exact, digest, neutral, read, require
from directed_trials import validate
from wait_oracle import PANEL, SEED, archive, panels, restore, select_hub


def deletion(rows, limit):
    """Minimal neutral sets in qualifying derivations and all single deletions."""
    qualifying = {s for s, price in rows.items() if price <= limit}
    require(qualifying and frozenset() not in qualifying, "invalid family threshold")
    # At most three non-hub permissions, regardless of the total catalog size.
    minimal = [
        s
        for s in qualifying
        if not any(
            frozenset(t) in qualifying
            for k in range(1, len(s))
            for t in combinations(s, k)
        )
    ]
    used = frozenset.union(*minimal)
    required = frozenset.intersection(*minimal)
    for i in used:
        require(
            (i in required) == (min(v for s, v in rows.items() if i not in s) > limit),
            "withdrawal mismatch",
        )
    return {
        "minimal": len(minimal),
        "participants": len(used),
        "essential": len(required),
        "all_single_deletions_survive": int(not required),
        "needs_bundle": int(all(len(s) > 1 for s in minimal)),
        "joint_options": sum(len(s) > 1 for s in minimal),
        "minimal_sets": "|".join(
            ",".join(map(str, sorted(s)))
            for s in sorted(minimal, key=lambda s: tuple(sorted(s)))
        ),
    }


def scan(case, o, ids):
    h = select_hub(o)
    if h is None:
        return
    positive, _, zero = panels(o, ids, h, PANEL, "positive", SEED)
    common = {h, *positive}
    family = {i for i in zero if ids[i][0] == ids[h][0]}
    allowed = family | common
    by_support = {frozenset(): min(v for s, v in o.exact.items() if len(s) <= 2)}
    for support, cost in o.exact.items():
        marks = set(support)
        if len(marks - {h}) > 3 or not marks <= allowed:
            continue
        necessary = frozenset(marks & family)
        by_support[necessary] = min(cost, by_support.get(necessary, cost))
    best = min(by_support.values())
    fallback = by_support[frozenset()]
    if best >= fallback:
        return
    for target, limit in (("minimum", best), ("strict", fallback - 1)):
        yield {
            "case": case,
            "target": target,
            "hub": h,
            "family": len(family),
            "with_family": best,
            "without_family": fallback,
            "loss": fallback - best,
            **deletion(by_support, limit),
        }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("study", type=Path)
    folder = parser.parse_args().study.resolve()
    # Pure substitution, pure complementarity and a shared failure point.
    empty = frozenset()
    a, b, c = (frozenset([x]) for x in range(3))
    require(
        deletion({empty: 5, a: 4, b: 4}, 4)["all_single_deletions_survive"],
        "substitutes",
    )
    require(deletion({empty: 5, a | b: 3}, 3)["essential"] == 2, "complements")
    require(
        deletion({empty: 5, a | b: 2, b | c: 3}, 3)["essential"] == 1,
        "shared requirement",
    )
    rows = []
    for case in validate(folder)["cases"]:
        base = folder / "runs" / case / "context"
        events = [
            json.loads(line)
            for line in (base / "LEDGER.jsonl").read_text().splitlines()
        ]
        first = next(e for e in events if e["event"] == "root_repair")
        snap = next(
            e
            for e in events
            if e["event"] == "commit" and e["snapshot"] == first["snapshot"]
        )
        src = base / snap["snapshot"] / "source.pb"
        require(digest(src) == snap["source_sha256"], "commit")
        prof = {e["index"]: Path(e["file"]) for e in events if e["event"] == "profile"}
        paths = [prof[first["candidate"]], src, prof[1], prof[2]]
        o = Exact(paths)
        neutral(o, first, read(base / "RESULT.json")["settings"])
        rows.extend(scan(case, o, o.menu.contact))
    for entry in archive():
        _, _, o, ids = restore(entry)
        rows.extend(scan(entry[0], o, ids))
    out = csv.DictWriter(
        sys.stdout, fieldnames=rows[0], delimiter="\t", lineterminator="\n"
    )
    out.writeheader()
    out.writerows(rows)


if __name__ == "__main__":
    main()
