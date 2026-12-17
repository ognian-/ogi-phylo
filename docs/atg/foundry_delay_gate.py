"""Retrospective attribution of late gains to stored literal and joint prices."""

import argparse
from pathlib import Path

from construct_panel_donors import seal
from frontier_actions import digest, require, table
from reach_panel_runs import pin
from survive_predict import read_rows


def run(q, check):
    root = q / "delay"
    lock = root / "audit.json"
    pin(lock)
    offers = {
        r["case"]: r
        for r in read_rows(q / "policy/offers.tsv")
        if r["method"] == "compensation"
    }
    earlier = {(r["case"], r["arm"]): r for r in read_rows(q / "panel/results.tsv")}
    previous = {
        (r["case"], r["segment"], r["job"]): r
        for r in read_rows(q / "panel/jobs.tsv")
        if r["arm"] == "path-first"
    }
    changed = set()
    for r in read_rows(root / "jobs.tsv"):
        if r["end"] != previous[r["case"], r["segment"], r["job"]]["end"]:
            changed.add(r["case"])
    out = []
    for r in read_rows(root / "results.tsv"):
        c = r["case"]
        current = int(r["score2"])
        observed = int(r["both_admission"])
        literal = int(offers[c]["price"])
        bundle = int(offers[c]["admission"])
        require(
            bundle == int(earlier[c, "compensation"]["arrival"])
            and int(earlier[c, "path-first"]["score2"]) == current,
            "different checkpoint",
        )
        out.append(
            {
                "case": c,
                "current": current,
                "literal": literal,
                "bundle": bundle,
                "literal_strict": int(literal < current),
                "bundle_strict": int(bundle < current),
                "actual": observed,
                "observed_strict": int(observed < current),
                "extra_recombination": min(current, bundle) - observed,
                "changed": int(c in changed),
                "no_donor": earlier[c, "path-first"]["score"],
                "delayed": r["score"],
                "immediate": earlier[c, "compensation"]["score"],
                "gain": r["none_score"],
            }
        )
    path = root / "headroom.tsv"
    table(path, out, check=check or path.exists())
    seal(
        root / "headroom.json",
        [
            lock,
            path,
            Path(__file__),
            root / "single/results.tsv",
            q / "policy/offers.tsv",
            q / "panel/jobs.tsv",
            q / "panel/results.tsv",
        ],
        check,
    )
    print(len(out), digest(path))


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("q", type=Path)
    p.add_argument("--check", action="store_true")
    a = p.parse_args()
    run(a.q.resolve(), a.check)
