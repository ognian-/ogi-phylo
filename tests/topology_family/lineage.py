#!/usr/bin/env python3
"""Intersect the d10 A6 and exhaustive A7 families at the conditional target 628.

python3 -B tests/topology_family/lineage.py A4_RUN A6_TARGET_DIR A7_TARGET_DIR OUT_DIR
[--control A6_ADAPTIVE_DIR]

Both target directories contain frontier.json. Verify their individual proof
premises with pairs.py and profiles.py. Here each intersection is recounted
in named coordinates. The A6 and A7 partition numbers are local to each run.
An optimizer tree's label describes its displayed clades, even on polytomies.
Counts concern candidate binary refinements, not proven attainable scores.
In support.tsv every column is restricted to the original A6 leaf 11.
Subsequent stages intersect that leaf with the exhaustive priced family
(a7), the adaptive A6 control or the adaptive exhaustive family.
"""

import argparse
import csv
from collections import Counter
from dataclasses import dataclass
from itertools import combinations
from pathlib import Path

from campaign import data, table
from independent import dataset
from optimal import check
from pairs import crosses
from intersections import residual
from profiles import masks
from signals import audit, partitions


@dataclass
class Family:
    need: set
    ban: set
    size: int
    rejected: bool


def count(n, need, ban):
    """Count refinements of the union of positive and negative requirements."""
    if need & ban or any(crosses(x, y) for x, y in combinations(need, 2)):
        return 0
    return residual(n, need, ban)


def load(path, n):
    meta = data(path / "frontier.json")
    check(meta["conditional"] and meta["ceiling"] == 628, "wrong target")
    full = (1 << n) - 1
    groups = {}
    with (path / "partitions.tsv").open() as partition, (path / "prices.tsv").open() as prices:
        for i, (leaf, price) in enumerate(zip(csv.DictReader(partition, delimiter="\t"),
                                               csv.DictReader(prices, delimiter="\t"), strict=True), 1):
            check(leaf["leaf"] == str(i) and price["record"] == "partition" and price["target"] == "628"
                  and price["rejected"] in ("0", "1"), "wrong partition record")
            need, ban = masks(leaf["required"], n) | {full}, masks(leaf["forbidden"], n)
            size = count(n, need, ban)
            check(size and size == int(leaf["mass"]), "partition count mismatch")
            groups[i] = Family(need, ban, size, price["rejected"] == "1")
    check(len(groups) == meta["partition_count"] and
          sum(f.rejected for f in groups.values()) == meta["partitions_rejected"], "leaf ledger mismatch")
    check(sum(f.size for f in groups.values()) == int(meta["closed_residual"]) and
          sum(f.size for f in groups.values() if not f.rejected) == int(meta["priced_residual"]),
          "frontier count mismatch")
    for x, y in combinations(groups.values(), 2):
        check(not count(n, x.need | y.need, x.ban | y.ban), "overlapping leaves")
    return groups


def compare_inputs(old, new):
    # The larger pass must contain all earlier pair decisions. Closure and
    # leaf pricing are checked separately and need not be nested.
    for name in ("RESULT.json", "hierarchy.tsv", "binary.tsv", "joint.tsv"):
        check((old / name).read_bytes() == (new / name).read_bytes(), f"changed A5 premise {name}")
    with (old / "masses.tsv").open() as a, (new / "masses.tsv").open() as b:
        previous = list(csv.DictReader(a, delimiter="\t"))
        current = list(csv.DictReader(b, delimiter="\t"))
    check(len(previous) == 1024 and current[:1024] == previous, "changed A6 pair decisions")
    pairs = {(int(row["first"]), int(row["second"])) for row in current}
    sites = sorted(set().union(*pairs))
    check(len(current) == len(pairs) == 4186 and pairs == set(combinations(sites, 2)),
          "expected all 4186 distinct pairs")
    return sites


def overlaps(n, old, new):
    matrix = {}
    for i, a in old.items():
        for j, b in new.items():
            overlap = count(n, a.need | b.need, a.ban | b.ban)
            if overlap:
                matrix[i, j] = overlap
    return matrix


def intersections(n, old, new, output):
    matrix = overlaps(n, old, new)
    table(output / "lineage.tsv", "a6_leaf a7_leaf a6_rejected a7_rejected intersection",
          [(i, j, int(old[i].rejected), int(new[j].rejected), k) for (i, j), k in matrix.items()])
    # Check every row and column separately. A surviving A7 leaf may include
    # material rejected by an earlier price test, or span several A6 leaves.
    records = []
    for stage, source, target in (("A6", old, new), ("A7", new, old)):
        for i, f in source.items():
            entries = {j: matrix.get((i, j) if stage == "A6" else (j, i), 0) for j in target}
            matched = sum(entries.values())
            retained = sum(m for j, m in entries.items() if not target[j].rejected)
            check(0 <= retained <= matched <= f.size, "invalid intersection sum")
            records.append([stage, i, int(f.rejected), f.size, matched, retained, f.size - matched])
    table(output / "families.tsv", "stage leaf rejected mass overlap_other overlap_other_unrejected outside_other",
          records)
    for priced in (False, True):
        left = {i for i in old if not priced or not old[i].rejected}
        right = {j for j in new if not priced or not new[j].rejected}
        a, b = sum(old[i].size for i in left), sum(new[j].size for j in right)
        both = sum(k for (i, j), k in matrix.items() if i in left and j in right)
        inside = sum(k for (i, j), k in matrix.items() if i == 11 and j in right)
        print("After prices" if priced else "Before prices",
              "A6 share retained", both / a, "A7 share in A6", both / b if b else "-",
              "A6 leaf 11 share retained", inside / old[11].size, "A7 share from 11", inside / b if b else "-")
        print("A7 leaves intersecting 11", [j for j in sorted(right) if (11, j) in matrix])
    return matrix


def support(n, sites, columns, old, new, stages, output):
    """Count the perfect side of each binary test within A6 leaf 11."""
    patterns = partitions(columns)
    a = old[11]
    check(not a.rejected, "expected A6 leaf 11 to survive")

    def clip(nodes, rejected=False):
        parts = []
        for b in nodes.values():
            if b.rejected != rejected:
                continue
            need, ban = a.need | b.need, a.ban | b.ban
            size = count(n, need, ban)
            if size:
                parts.append(Family(need, ban, size, False))
        return parts

    def size(parts):
        return sum(f.size for f in parts)

    def present(parts, mask):
        return sum(f.size if mask in f.need else count(n, f.need | {mask}, f.ban) for f in parts)

    def state(region, mask):
        plus, minus = region
        total = size(plus) - size(minus)
        value = present(plus, mask) - present(minus, mask)
        check(0 <= value <= total <= a.size, "impossible clade count")
        status = "empty" if not total else "required" if value == total else "forbidden" if not value else "variable"
        return status, value

    regions = {"a6_11": ([a], []), "a7": (clip(new), [])}
    for label, (nodes, _) in stages.items():
        # Adaptive leaves partition the original priced roots. Many more
        # leaves may be open than rejected. Use the smaller disjoint sum.
        roots = regions["a6_11" if label == "control" else "a7"][0]
        opened, rejected = clip(nodes), clip(nodes, True)
        check(size(opened) + size(rejected) == size(roots), "missing mass inside A6 leaf 11")
        regions[label] = (roots, rejected) if len(roots) + len(rejected) < len(opened) else (opened, [])
    records = []
    for s in sites:
        blocks, _ = patterns[s]
        check(len(blocks) == 2, "foreign binary site")
        mask, = (m >> 1 for m in blocks if not m & 1)
        states, counts = zip(*(state(region, mask) for region in regions.values()))
        records.append([s, f"{mask:x}", *states, *counts])
        if len(set(states)) > 1:
            print("A6 leaf 11", s, dict(zip(regions, states)))
    header = "site mask" + "".join(f" {label}_{k}" for k in ("state", "present") for label in regions)
    table(output / "support.tsv", header, records)
    print("A6 leaf 11 site transitions", Counter(tuple(x[2:2 + len(regions)]) for x in records))


def adaptive(path, n, columns, roots):
    """Check that the terminal nodes exactly partition the priced family."""
    nodes, leaves, splits, branches, children = {}, {}, {}, {}, Counter()
    seen = set()
    with (path / "adaptive.tsv").open() as stream:
        for i, row in enumerate(csv.DictReader(stream, delimiter="\t"), 1):
            leaf, parent, site, split = (int(row[k]) for k in ("leaf", "parent", "site", "split"))
            branch = row["branch"]
            need, ban = masks(row["required"], n) | {(1 << n) - 1}, masks(row["forbidden"], n)
            check(int(row["node"]) == i and leaf in roots and not roots[leaf].rejected, "unknown adaptive root")
            if parent:
                check(parent in nodes and splits[parent] == site and leaf == leaves[parent]
                      and branch in ("perfect", "positive") and branch not in branches[parent], "invalid split")
                branches[parent].add(branch)
                col = columns[site - 1]
                check(len(set(col)) == 2, "nonbinary split")
                mask = sum(1 << j for j, state in enumerate(col[1:]) if state != col[0])
                a = nodes[parent]
                check(need == a.need | ({mask} if branch == "perfect" else set()) and
                      ban == a.ban | ({mask} if branch == "positive" else set()), "wrong branch clades")
            else:
                check(not site and branch == "root" and leaf not in seen and need == roots[leaf].need
                      and ban == roots[leaf].ban, "wrong or repeated adaptive root")
                seen.add(leaf)
            size = count(n, need, ban)
            check(size > 0 and size == int(row["mass"]), "adaptive count mismatch")
            rejected = bool(int(row["lp_rejected"]) or int(row["projection_rejected"]))
            check(not (rejected and split) and 0 <= split <= len(columns)
                  and row["status"] == ("rejected" if rejected else "split" if split else "open"), "node status")
            nodes[i] = Family(need, ban, size, rejected)
            leaves[i], splits[i], branches[i] = leaf, split, set()
            children[parent] += size
    check(seen == {i for i in roots if not roots[i].rejected}, "missing adaptive root")
    for i, site in splits.items():
        check((not site and not branches[i]) or
              (site and len(branches[i]) == 2 and children[i] == nodes[i].size), "incomplete adaptive split")
    terminal = {i: node for i, node in nodes.items() if not splits[i]}
    info = data(path / "adaptive.json")
    check(info["source_sha256"] == data(path / "RESULT.json")["source_sha256"]
          and info["conditional"] and info["ceiling"] == 628
          and info["roots"] == len(seen) and info["nodes"] == len(nodes)
          and info["splits"] == len(nodes) - len(terminal)
          and info["open"] == sum(not x.rejected for x in terminal.values())
          and info["rejected"] == sum(x.rejected for x in terminal.values())
          and int(info["residual"]) == sum(x.size for x in terminal.values() if not x.rejected),
          "adaptive report mismatch")
    return terminal, leaves


def compare_stages(n, old, new, baseline, stages, output):
    """Track every terminal against A6 leaf 11, and compare the two open sets."""
    a = old[11]
    records, totals = [], []

    def compare(first, second, left, right, common):
        check(0 <= common <= min(left, right), "invalid common mass")
        totals.append([first, second, left, right, common, left - common, right - common])

    sizes = {k: sum(f.size for f in nodes.values() if not f.rejected)
             for k, nodes in (("A6", old), ("A7", new))}
    compare("A6", "A7", sizes["A6"], sizes["A7"],
            sum(v for (i, j), v in baseline.items() if not old[i].rejected and not new[j].rejected))
    compare("A6_11", "A7", a.size, sizes["A7"],
            sum(v for (i, j), v in baseline.items() if i == 11 and not new[j].rejected))
    for label, (nodes, leaves) in stages.items():
        opened = inside = 0
        for i, node in nodes.items():
            overlap = count(n, a.need | node.need, a.ban | node.ban)
            records.append([label, i, leaves[i], int(node.rejected), node.size, overlap])
            if not node.rejected:
                opened += node.size
                inside += overlap
        print(label, "terminal nodes", len(nodes), "open", sum(not x.rejected for x in nodes.values()),
              "retained fraction of A6 leaf 11", inside / a.size)
        sizes[label] = opened
        compare("A6_11", label, a.size, opened, inside)
    if stages:
        table(output / "adaptive.tsv", "stage node leaf rejected mass a6_11_intersection", records)
    if "control" in stages and "exhaustive" in stages:
        left, right = stages["control"][0], stages["exhaustive"][0]
        matrix = overlaps(n, left, right)
        table(output / "adaptive-lineage.tsv", "control_node exhaustive_node control_rejected "
              "exhaustive_rejected intersection",
              [(i, j, int(left[i].rejected), int(right[j].rejected), v) for (i, j), v in matrix.items()])
        both = sum(v for (i, j), v in matrix.items() if not left[i].rejected and not right[j].rejected)
        compare("control", "exhaustive", sizes["control"], sizes["exhaustive"], both)
    table(output / "comparison.tsv", "first second first_mass second_mass intersection first_only second_only",
          totals)


def terminal(stage, present, record):
    nodes, leaves = stage
    matches = [i for i, node in nodes.items() if node.need <= present and node.ban.isdisjoint(present)]
    inside = bool(record["frontier_leaf"]) and not record["price_rejected"]
    check(len(matches) == int(inside) and (not matches or leaves[matches[0]] == record["frontier_leaf"]),
          "adaptive label disagrees with partition")
    if not matches:
        return ["", ""]
    i, = matches
    return [i, "rejected" if nodes[i].rejected else "open"]


def observations(run, old, new, matrix, stages, output):
    memo = {}
    before = audit(run, None, old, memo=memo)
    after = audit(run, None, new, memo=memo)
    clades = {pin: tree[2] for (_, pin), tree in memo.items()}
    records = []
    keys = ("case", "seed", "mode", "phase", "score", "sha256")
    for a, b in zip(before, after, strict=True):
        check(all(a[k] == b[k] for k in keys), "different optimizer trials")
        i, j = a["frontier_leaf"], b["frontier_leaf"]
        if i and j:
            check((i, j) in matrix, "displayed clades match a disjoint pair")
        records.append([*(a[k] for k in keys[:-1]), i, a["price_rejected"], j, b["price_rejected"],
                        b["pair_failures"], b["closure_failures"], b["partition_mismatches"]])
        for label, stage in stages.items():
            records[-1].extend(terminal(stage, clades[a["sha256"]], a if label == "control" else b))
        records[-1].append(a["sha256"])
    extra = "".join(f" {label}_node {label}_status" for label in stages)
    table(output / "trials.tsv", "case seed mode phase score a6_leaf a6_rejected a7_leaf a7_rejected "
          "a7_pair_failures a7_closure_failures a7_mismatches" + extra + " sha256", records)
    for phase in ("before", "after"):
        subset = [r for r in records if r[3] == phase]
        print(phase, "leaf labels", Counter((r[5], r[7]) for r in subset))
        print(phase, "pair, closure, price failures", [sum(bool(r[k]) for r in subset) for k in (9, 10, 8)])
    best = [(a, b) for a, b in zip(records[::2], records[1::2]) if b[4] == 629]
    print("629 outcomes by A7 start and final leaf", Counter((a[7], b[7]) for a, b in best))
    for j, label in enumerate(stages):
        k = 12 + 2 * j
        print(label, "terminal labels", Counter((r[3], r[k], r[k + 1]) for r in records))
        print(label, "629 outcomes by start and final node", Counter((a[k], b[k]) for a, b in best))
        nodes = stages[label][0]
        total = sum(v.size for v in nodes.values() if not v.rejected)
        reached = {r[k] for r in records if r[k + 1] == "open"}
        print(label, "shares of open mass for observed nodes",
              {i: nodes[i].size / total for i in sorted(reached)})


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("run", type=Path)
    parser.add_argument("old", type=Path)
    parser.add_argument("new", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--control", type=Path)
    args = parser.parse_args()
    sites = compare_inputs(args.old, args.new)
    names, columns, _, _, _ = dataset(args.run / "search/warm/original/search/source.pb", args.old)
    n = len(names)
    old, new = load(args.old, n), load(args.new, n)
    args.output.mkdir()
    matrix = intersections(n, old, new, args.output)
    stages = {}
    if args.control:
        for name in ("RESULT.json", "masses.tsv", "joint.tsv"):
            check((args.control / name).read_bytes() == (args.old / name).read_bytes(), f"changed control {name}")
        check(load(args.control, n) == old, "control differs from the original A6 frontier")
        stages["control"] = adaptive(args.control, n, columns, old)
    if (args.new / "adaptive.tsv").is_file():
        stages["exhaustive"] = adaptive(args.new, n, columns, new)
    compare_stages(n, old, new, matrix, stages, args.output)
    observations(args.run, args.old, args.new, matrix, stages, args.output)
    support(n, sites, columns, old, new, stages, args.output)


if __name__ == "__main__":
    main()
