"""Reconstruct all native-work cuts from replay receipts, including discarded owners."""

import argparse
from collections import defaultdict
from functools import cache
from pathlib import Path

from bundles_panel_grade import order
from construct_panel_donors import seal
from frontier_actions import digest, read, require, table
from preserve_panel_starts import CAPS, METHODS
from reach_panel_runs import pin
from survive_predict import read_rows


@cache
def credential(path, alignment, reference):
    receipt = path.parent.parent.parent / "check.stdout"
    result = read(receipt)
    require(
        result["observations_sha256"] == alignment
        and result["reference_sha256"] == reference
        and result["scope"] == "all_topologies",
        "wrong observations",
    )
    evidence = next(e for e in result["evidence"] if e["dir"] == path.parent.name)
    require(digest(path) == evidence["proof_sha256"], "changed proof")
    return evidence["lower_bound"], evidence["proof_sha256"]


def inspect(r, spec, limit, lookup, stamp, earned, score, proof):
    c = spec["case"]
    work = int(spec["work"])
    prefix, retained = (r[key].split(",") for key in ("prefix", "continuation"))
    active = work <= limit
    floor = int(spec["floor"] or 0) if active else 0
    kept = best = int(spec["admission"])
    available = owned = floor
    jobs = opened = 0
    for s, a in order(prefix, retained, r["method"] == "shared-20"):
        states = lookup[c, a, s]
        for state in states:
            if work + int(state["work"]) > limit:
                break
            value = int(state["lower"] or 0)
            price = int(state["price"])
            best = min(best, price)
            owned = max(owned, value)
            if a in retained:
                available = max(available, value)
                kept = min(kept, price)
            if state["reason"] == "search":
                jobs += 2
                opened += s == "step0"
        work += int(states[-1]["work"])
    require(
        work == int(r["work"])
        and earned == owned <= best == score
        and available <= owned
        and best <= kept,
        "changed owner or upper",
    )
    require(bool(proof) == bool(earned), "unbacked lower")
    if proof:
        proof_value, sha = credential(Path(proof), spec["alignment"], spec["reference"])
        require(proof_value == earned, "owner receipt")
    return {
        "case": c,
        "method": r["method"],
        "endpoint": stamp,
        "jobs": jobs,
        "opened": opened,
        "score": best,
        "retained_upper": kept,
        "saved": kept - best,
        "lower": owned or "",
        "retained_lower": available or "",
        "strict": int(bool(available) and available < owned),
        "recovered": int(not available and bool(owned)),
        "gain": owned - available if available else 0,
        "proof": proof,
        "proof_sha": sha if proof else "",
    }


def run(q, long, check):
    root = q / "panel"
    label = "long-" if long else ""
    lock = root / (label + "grade.json")
    pin(lock)
    specs = {r["case"]: r for r in read_rows(root / "roster.tsv")}
    lookup = defaultdict(list)
    for r in read_rows(root / (label + "checkpoints.tsv")):
        lookup[r["case"], r["arm"], r["segment"]].append(r)
    decisions = {
        (r["case"], r["method"], r["cap"]): r
        for r in read_rows(root / (label + "schedules.tsv"))
    }
    rows = []
    for r in read_rows(root / (label + "results.tsv")):
        c, m = r["case"], r["method"]
        for cap in (*CAPS, None):
            stamp = str(cap or "complete")
            route = decisions[c, m, stamp] if cap and m in METHODS else r
            limit = cap * 1000000 if cap else int(route["work"])
            tag = "score" + str(cap)
            lower = r[tag + "_lower" if cap else "lower"]
            owner = r[f"proof{cap}" if cap else "proof"]
            row = inspect(
                route,
                specs[c],
                limit,
                lookup,
                stamp,
                int(lower or 0),
                int(r[tag if cap else "score"]),
                owner,
            )
            require(
                row["jobs"] == int(r[tag + "_jobs" if cap else "jobs"]),
                "wrong affordable jobs",
            )
            rows.append(row)
    path = root / (label + "owners.tsv")
    table(path, rows, check=check or path.exists())
    seal(root / (label + "owners.json"), [lock, path, Path(__file__)], check)
    print(path, len(rows), digest(path))


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("q", type=Path)
    p.add_argument("--long", action="store_true")
    p.add_argument("--check", action="store_true")
    a = p.parse_args()
    run(a.q.resolve(), a.long, a.check)
