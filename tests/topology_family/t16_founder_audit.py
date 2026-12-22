"""Cross-check supplementary scans, omitted far strata and holdout support."""

import argparse
from collections import Counter
from pathlib import Path

from a15_founder import Experiment, check, parse, table
from a15_founder_native import read
from t16_founder_predict import check_lock


def audit(source, root, publish):
    check_lock(root)
    cases = read(root / "starts.tsv")
    e = Experiment(source)
    missing = {r["lineage"] for r in read(root / "skipped.tsv") if r["reason"] == "IndexError"}
    nomination = []
    for r in cases:
        if r["radius"] != "anchor" or r["score"] != "629":
            continue
        name = r["lineage"]
        clades = parse(r["clades"])
        far = alt = 0
        # These are precisely A15's two +9 displacement tests. The sister
        # of the NNI graft was the parent removed from the original tree.
        for option in read(root / "paid" / "menus" / (r["start"] + ".tsv")):
            if int(option["score"]) != 638:
                continue
            cut, graft, parent = (int(option[k], 16) for k in ("cut", "graft", "parent"))
            removed = parent ^ graft
            b, k = e.labels((clades - {removed}) | {cut | graft})
            if b == 42 and removed in e.boxes[38][1]:
                far += 1
            elif (b, k) == (42, 8):
                alt += 1
        check((name in missing) == (min(far, alt) < 2), "unexplained omitted replication")
        nomination.append([name, alt, far, sum(s["lineage"] == name and s["radius"] == "far" for s in cases)])
    table(publish / "t16-founders-far.tsv", "lineage other_nine box38_nine far", nomination)

    # Recompute the exploratory menu scores from the complete tail ledger.
    folder = root / "bridge-replay"
    complete = {r["start"]: r for r in read(folder / "search.tsv")}
    probe = {r["start"]: r for r in read(publish / "t16-founders-bridge-replay.tsv")}
    outcomes = {(r["start"], r["a"], r["b"]): r for r in read(folder / "orders.tsv") if r["after_ab"]}
    for choice in read(folder / "decisions.tsv"):
        n = choice["start"]
        paid = outcomes[n, choice["a"], choice["b"]]
        check(choice["key"] == paid["key"] and choice["quote"] == paid["after_ab"], "different prefix")
        check(min(int(choice["floor"]), int(paid["best_ab"])) == int(probe[n][choice["policy"]]),
              "different tail result")
    check(set(complete) == set(probe), "lost supplementary case")
    table(publish / "t16-founders-bridge-optima.tsv", "start best ties probes joins reference",
          ([n, r["best"], r["ties"], r["probes"], r["joins"], r["reference"]] for n, r in complete.items()))

    strict = read(root / "strict.tsv")
    wins = {(r["start"], r["a"], r["b"]) for r in strict}
    opt = {(r["start"], r["a"], r["b"]) for r in strict if r["actual"] == r["oracle"]}
    nonzero = {(r["start"], r["a"], r["b"]) for r in read(root / "persistence.tsv")}
    summary = []
    for file, fields in (("cost", "probes illegal joins reference"),
                         ("search", "probes illegal joins reference verified"),
                         ("training-work", "legal nonzero transitions positive"),
                         ("prediction-features", "legal nonzero transitions positive")):
        path = (root / "paid" if file == "cost" else root) / (file + ".tsv")
        rows = read(path)
        summary.extend([file, k, sum(int(r[k]) for r in rows)] for k in fields.split())
    summary.extend([["pairs", "strict", len(wins)], ["pairs", "strict_best", len(opt)],
                    ["cycles", "nonzero_strict", len(wins & nonzero)],
                    ["cycles", "nonzero_best", len(opt & nonzero)]])
    for key in ("strict", "strict_best"):
        by_class = Counter(x["class"] for x in strict if key == "strict" or x["oracle"] == x["actual"])
        summary.extend([key, k, v] for k, v in sorted(by_class.items()))
    table(publish / "t16-founders-audit.tsv", "panel metric value", summary)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("source", type=Path)
    p.add_argument("out", type=Path)
    p.add_argument("publish", type=Path)
    a = p.parse_args()
    audit(a.source, a.out, a.publish)
