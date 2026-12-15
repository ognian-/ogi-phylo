"""Reconstruct and freeze E4 prefix-only selected topology predictions.

This script never reads the branch results, grade or continuation donor.
"""

import argparse
import hashlib
import json
from pathlib import Path

import diverge_labels_prefix as predict
import geo_panel as ep
import geo_work as g

FRESH = 7719306
FLOW = "atg-flow.32u9r9gL"
ACTIONS = g.ACTION[3:] + g.ACTION[1:3] + ["hold"]


def prior(run):
    folder = run.parent / FLOW / "panel"
    source = folder / "prefix.jsonl"
    g.require(
        g.digest(source) == g.read(folder / "manifest.json")["files"]["prefix.jsonl"],
        "old prefixes",
    )
    with source.open() as stream:
        for line in stream:
            rec = json.loads(line)
            if rec["uid"].split("/")[0] in ("7719303", "7719304"):
                yield rec


def fresh(run):
    folder = run / "fresh/physical"
    with (folder / "test.jsonl").open() as stream:
        for line in stream:
            yield ep.capture((folder, FRESH, json.loads(line)))


def measure(records):
    rows = []
    pin = hashlib.sha256()
    for rec in records:
        # Hash all named observations and literal inputs, independently of
        # the chosen train or test role attributed by the E0 capture code.
        pin.update(ep.encode({k: v for k, v in rec.items() if k != "role"}))
        actions = predict.forecast(rec)
        for action in ACTIONS:
            p = actions[action]
            rows.append(
                {
                    "uid": rec["uid"],
                    "candidate_id": action,
                    "action": p["cost"],
                    "topology": p["topology"],
                    "code": p["code"],
                    "rule": p["rule"],
                    "count": len(p["optimal"]),
                    "optimal": ",".join(map(str, p["optimal"])),
                    "optimal_topologies": ",".join(
                        predict.named_topology(rec["data"], k) for k in p["optimal"]
                    ),
                }
            )
    return rows, pin.hexdigest()


def lock(root, check):
    out = root / "labels"
    if not check:
        out.mkdir(exist_ok=True)
    spec = {"inputs": {}, "files": {}, "source": {}}
    for path in (
        Path(__file__),
        Path(predict.__file__),
        Path(ep.__file__),
        Path(g.__file__),
    ):
        spec["source"][path.name] = g.digest(path)
    for split, n, rec in (("train", 180, prior), ("test", 240, fresh)):
        rows, spec["inputs"][split] = measure(rec(root))
        g.require(
            len(rows) == len({(r["uid"], r["candidate_id"]) for r in rows}) == 12 * n,
            "complete roster",
        )
        p = out / f"{split}_prefix.tsv"
        g.store(p, g.table(rows), check)
        spec["files"][p.name] = g.digest(p)
        print(
            split,
            len(rows),
            sum(r["count"] > 1 for r in rows),
            spec["files"][p.name],
            flush=True,
        )
    spec["diagnostic"] = (
        "Check exact topology agreement and coverage by all optima. Pair equally-priced sibling branches before arrival. Track topology divergence after arrival, terminal score disagreement and failure to preserve the menu minimum under one branch per predicted action topology. Keep hold first then the candidate order."
    )
    g.store(out / "prefix_lock.json", g.encode(spec), check)
    print(g.digest(out / "prefix_lock.json"))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("--check", action="store_true")
    a = parser.parse_args()
    lock(a.archive.resolve(), a.check)
