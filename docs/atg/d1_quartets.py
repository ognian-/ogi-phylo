"""Audit four-contact enabled prices against the earlier D1 run."""

import argparse
import json
from collections import Counter
from pathlib import Path
from time import process_time

from d1_contacts import DIGESTS, Menu, digest, dump, load
from d1_grade import effects, price_subsets, value
from d1_pivots import nominations, read


def replay(root, pair, scores, minima):
    proposed = nominations(pair)
    centers = set().union(*(row["release"] for row in proposed))
    leaves = set().union(*(row["open"] for row in proposed))
    assert len(centers) == 1 and len(leaves) == 6 and centers.isdisjoint(leaves)
    ids = tuple(sorted(centers | leaves))
    menu = Menu(load())
    start = process_time()
    direct, work = price_subsets(menu, ids, scores)
    for s, c in direct.items():
        if len(s) <= 4:
            assert value(scores, s) == c
    recovered = {
        tuple(sorted(centers.union(row["open"])))
        for row in proposed
        if direct[row["open"]] < direct[()]
    }
    optimum = min(direct.values())
    assert (
        recovered
        == set(minima)
        == {s for s, c in direct.items() if c == optimum and len(s) == 4}
    )
    print("Direct", len(direct), "solver CPU", process_time() - start, "work", work)
    print("Optimum quartets matching pair-only nominations", sorted(recovered))
    dump(
        root / "center-replay.json",
        {
            "work": work,
            "direct": [{"enabled": s, "score": c} for s, c in sorted(direct.items())],
        },
    )


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("original", type=Path)
    parser.add_argument("owner", type=Path)
    args = parser.parse_args()
    old = args.original
    root = args.owner
    path = root / "frontier-4.json"
    previous = old / "frontier-3.json"
    grade = json.loads((old / "grade.json").read_text())
    manifest = json.loads((root / "pilot/sealed.json").read_text())
    assert tuple(manifest["inputs"]) == DIGESTS
    assert (
        digest(root / "pilot/catalog.json")
        == manifest["catalog_sha256"]
        == grade["catalog_sha256"]
    )
    assert (
        digest(root / "pilot/nominations.json")
        == grade["nominations_sha256"]
        == json.loads(path.read_text())["seal"]
    )
    scores = read(path, 4)
    assert read(previous, 3) == {s: c for s, c in scores.items() if len(s) < 4}
    base = scores[()]
    for row in grade["historical_grades"]:
        opened = tuple(
            a for i, a in enumerate(grade["historical"]) if row["mask"] & (1 << i)
        )
        assert base - value(scores, opened) == row["gain"]
    assert scores[tuple(grade["witness"])] == grade["expanded"] == min(scores.values())
    support = Counter(base - c for s, c in scores.items() if len(s) == 4)
    active = len(set().union(*scores))
    print("Strict supports by gain", support, "active", active, flush=True)
    stats = effects(scores, manifest["contacts"], 4)
    assert json.loads(json.dumps(stats[:3])) == grade["effects"]
    quartets = stats[-1]
    minima = [s for s, c in scores.items() if c == grade["expanded"]]
    pilots = json.loads((root / "pilot/nominations.json").read_text())
    seen = set(pilots["seen_contacts"])
    coverage = Counter(len(seen.intersection(s)) for s in minima)
    flat_coverage = Counter(len(seen.intersection(s)) for s in quartets["flat_proper"])
    print(
        "Quartet gains",
        quartets["gains"],
        "mixed",
        quartets["mixed"],
        "flat proper subsets",
        len(quartets["flat_proper"]),
    )
    print("Matching the unrestricted optimum", len(minima), "pilot coverage", coverage)
    dump(
        root / "quartets.json",
        {
            "frontier_sha256": digest(path),
            "prior_sha256": digest(previous),
            "strict_supports": support,
            "distinct_active": active,
            "minima": minima,
            "pilot_coverage": coverage,
            "pilot_flat_coverage": flat_coverage,
            **quartets,
        },
    )
    replay(root, read(old / "frontier-2.json", 2), scores, minima)


if __name__ == "__main__":
    main()
