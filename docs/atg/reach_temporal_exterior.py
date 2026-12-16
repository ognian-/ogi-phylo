"""Exploratory exterior contact states and local reply overlap on frozen menus."""

import argparse
from collections import defaultdict
from pathlib import Path

import frontier_trials as ft
from construct_spectral_graph import Landscape
from frontier_actions import digest, read, require, table
from phase_tie_repair import snapshot
from reach_temporal_validate import Check, unique
from survive_predict import read_rows


def exposure(xs):
    union = set().union(*xs)
    for i, local in enumerate(xs):
        rest = xs[:i] + xs[i + 1 :]
        peers = set().union(*rest)
        shared = len(local & peers) / max(len(local), 1)
        jaccard = sum(
            len(local & x) / len(local | x) if (local or x) else 1 for x in rest
        ) / max(1, len(rest))
        yield len(union), shared, jaccard


def extra(q, phase, check):
    root = q / "temporal"
    props = read_rows(root / phase / "parents.tsv")
    offers = unique(read_rows(root / phase / "arcs.tsv"), "case", "parent", "split")
    replies = defaultdict(set)
    for r in read_rows(root / phase / "replies.tsv"):
        replies[r["case"], r["parent"], r["split"]].add(int(r["reply_split"]))
    groups = defaultdict(list)
    seed = 7719316 + (phase == "fresh")
    for row in props:
        case, parent = row["case"], row["parent"]
        x = ft.data(f"literal-{seed}/{case}")
        g = Landscape(x)
        c = Check(x)
        path = Path(row["neutral"])
        require(digest(path) == row["neutral_sha"], "changed parent")
        tree = snapshot(path)[0]
        for key, (gain, u) in g.moves(tree).items():
            idx = case, parent, str(key)
            branch = offers.pop(idx)
            v = replies.pop(idx, set())
            require(
                len(v) == int(branch["reply_count"]) and gain == int(branch["gain"]),
                "reply count or gain",
            )
            inner, (r, a) = c.boundary(u, key)
            require(
                inner == (int(branch["mask_ref"]), int(branch["mask_alt"])), "inside"
            )
            groups[case, key].append((parent, r, a, v))
    require(not offers and not replies, "extra row")
    out = []
    for (case, key), vals in sorted(groups.items()):
        stats = exposure([v for _, _, _, v in vals])
        for (parent, r, a, _), (union, shared, jaccard) in zip(
            vals, stats, strict=True
        ):
            out.append(
                {
                    "case": case,
                    "parent": parent,
                    "split": key,
                    "out_ref": r,
                    "out_alt": a,
                    "reply_union_count": union,
                    "reply_shared_fraction": shared,
                    "reply_jaccard": jaccard,
                }
            )
    table(root / f"{phase}-outside.tsv", out, check)
    print(phase, len(out), flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("q", type=Path)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    for path, pin in read(args.q / "temporal/lock.json").items():
        require(digest(Path(path)) == pin, "changed " + path)
    for cohort in ["prior", "fresh"]:
        extra(args.q, cohort, args.check)
