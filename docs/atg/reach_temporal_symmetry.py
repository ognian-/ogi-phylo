"""Exploratory audit of repeated tip observations in local profile collisions."""

import argparse
from collections import defaultdict
from itertools import permutations, product
from math import factorial, prod
from pathlib import Path

import frontier_trials as ft
from frontier_actions import digest, require, table
from phase_tie_repair import snapshot
from reach_temporal_alias import group_by, paired
from reach_temporal_validate import encode, unique
from survive_predict import read_rows


def colored(t, colors, contract=False):
    """Forget names for this diagnostic. Never use as a grammar equivalence."""
    if isinstance(t, str):
        return colors[t]
    left, right = sorted((colored(v, colors, contract) for v in t), key=repr)
    if contract and isinstance(left, str) and left == right:
        return left
    return left, right


def relabelings(labels, original):
    """Small panels only. Mark which actions also fix the incumbent topology."""
    groups = defaultdict(list)
    for tip, seq in labels.items():
        groups[seq].append(tip)
    twins = [names for names in groups.values() if len(names) > 1]
    require(prod(factorial(len(group)) for group in twins) <= 4096, "large orbit")
    for bundle in product(*(permutations(names) for names in twins)):
        names = {tip: tip for tip in labels}
        for src, dst in zip(twins, bundle, strict=True):
            names.update(zip(src, dst, strict=True))
        yield names, colored(original, names) == original


def orbit(actions, trees):
    codes = [
        (encode(tuple(colored(t, names) for t in trees)), fixed)
        for names, fixed in actions
    ]
    return min(d for d, _ in codes), min(d for d, fixed in codes if fixed)


def diagnose(q, check):
    root = q / "temporal"
    props = unique(read_rows(root / "fresh/parents.tsv"), "case", "parent")
    history = unique(
        [r for r in read_rows(q / "panel/history.tsv") if r["neutral_sha"]],
        "case",
        "parent",
    )
    rows = read_rows(root / "escape.tsv")
    specs = unique(read_rows(q / "policy/roster.tsv"), "case")
    cached = {}
    for s in rows:
        key = s["case"], s["parent"]
        row = props.pop(key)
        h = history.pop(key)
        if s["case"] not in cached:
            x = ft.data(f"literal-7719317/{s['case']}")
            spec = specs[(s["case"],)]
            src = Path(spec["snapshot"]) / "witness.pb"
            require(digest(src) == spec["literal"], "witness")
            cached[s["case"]] = x, list(relabelings(x["leaves"], snapshot(src)[0]))
        x, actions = cached[s["case"]]
        trees = []
        for tag in ("neutral", "child"):
            path = Path(row[tag])
            require(digest(path) == row[tag + "_sha"] == h[tag + "_sha"], "proposal")
            tree = snapshot(path)[0]
            trees.append(tree)
            s[tag + "_color"] = encode(colored(tree, x["leaves"]))
            s[tag + "_contract"] = encode(colored(tree, x["leaves"], True))
        s["joint"], s["fixed"] = orbit(actions, trees)
        s["both"] = (s["neutral_color"], s["child_color"])
        s["score"] = h["score"]
        s["work"] = h["work"]
    out = []
    for level in ("price", "split", "full", "direct", "escape", "child"):
        pairs = paired(group_by(rows, level))
        for mode in ("color", "contract"):
            for tag in ("neutral", "child", "both"):
                tags = ("neutral", "child") if tag == "both" else (tag,)
                subset = [
                    (a, b)
                    for a, b in pairs
                    if all(a[k + "_" + mode] == b[k + "_" + mode] for k in tags)
                ]
                out.append(
                    {
                        "profile": level,
                        "mode": mode,
                        "tag": tag,
                        "pairs": len(pairs),
                        "equal": len(subset),
                        "founders": len({z["case"] for z, _ in subset}),
                        "different_score": sum(
                            a["score"] != b["score"] for a, b in subset
                        ),
                        "different_work": sum(
                            a["work"] != b["work"] for a, b in subset
                        ),
                    }
                )
    path = root / "symmetry.tsv"
    table(path, out, check or path.exists())
    counts = []
    for name in ("child_contract", "child_color", "both", "joint", "fixed"):
        groups = group_by(rows, name)
        pairs = paired(groups)
        counts.append(
            {
                "profile": name,
                "classes": len(groups),
                "pairs": len(pairs),
                "founders": len({a["case"] for a, _ in pairs}),
                "different_direct": sum(a["direct"] != b["direct"] for a, b in pairs),
                "different_score": sum(a["score"] != b["score"] for a, b in pairs),
                "different_work": sum(a["work"] != b["work"] for a, b in pairs),
                "max_work_gap": max(
                    (abs(int(a["work"]) - int(b["work"])) for a, b in pairs),
                    default=0,
                ),
            }
        )
    table(root / "symmetry-joint.tsv", counts, check)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("q", type=Path)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    diagnose(args.q, args.check)
