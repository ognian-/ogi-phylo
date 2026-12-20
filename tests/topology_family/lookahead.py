#!/usr/bin/env python3
"""Replay the adaptive choice of partitions and binary sites.

Run python3 -B tests/topology_family/lookahead.py R21_ARCHIVE A7_RUN [--case d2].
The six cases use target-d10 for d10. Add --case control-d10 in a separate
invocation for the d10 control with the smaller pair budget.
Start with the separately audited partition prices and node rejections. Check
every eligible candidate, including both profile sizes for unchosen sites,
against the original observations and the pinned joint fixed point.
"""

import argparse
from collections import Counter
from dataclasses import dataclass
from pathlib import Path

from intersections import residual
from joint import read, records
from optimal import check
from pairs import PRICE_FIELDS, crosses
from profiles import CASES, LEAF_FIELDS, compare, masks
from projections import ADAPTIVE, load, records as table
from target import number


def candidates(folder, panel):
    # The final round of the pinned joint trace retests both branches
    # of each remaining representative without adding any commitments.
    probes = list(records(folder / "joint.tsv"))
    check(probes and probes[-1]["record"] == "summary" and not probes[-1]["rejected"],
          "missing joint fixed point")
    last = probes[-1]["round"]
    sites = {}
    for row in probes:
        if row["round"] == last and row["states"] == 2 and row["record"] == "perfect":
            site = row["site"]
            check(not row["rejected"] and site not in sites and site in panel.binary,
                  f"invalid unresolved binary site {site}")
            sites[site] = panel.binary[site]
    check(len(sites) == len(set(sites.values())), "duplicate binary representatives")
    return sites


@dataclass
class Node:
    index: int
    leaf: int
    need: set
    ban: set
    mass: int
    cells: int
    split: int
    status: str


def options(panel, sites, node):
    """Condition the parent on each still feasible clade independently."""
    for site, mask in sites.items():
        if mask in node.need or mask in node.ban or any(crosses(mask, x) for x in node.need):
            continue
        need = node.need | {mask}
        perfect = residual(panel.n, need, node.ban)
        check(0 <= perfect <= node.mass, f"invalid marginal at node {node.index} site {site}")
        # A collection of bans may settle this clade even if no single
        # mask decides it. Only a genuine two-way split is eligible.
        if 0 < perfect < node.mass:
            a = panel.profile(need, node.ban).max_cells
            b = panel.profile(node.need, node.ban | {mask}).max_cells
            # The clade unites k of m pure child blocks with 2 <= k < m.
            # At reference input their star costs min(k, m-k+1) >= 2,
            # but a binary refinement can pay one. This active site
            # already distinguishes the blocks inside from those outside,
            # so banning the clade cannot further subdivide any group.
            check(b == node.cells, f"binary ban changed box at node {node.index} site {site}")
            yield site, perfect, a, b


def audit(archive, root, case):
    if case == "control-d10":
        folder = root / case
    else:
        folder = root / ("target-d10" if case == "d10" else f"plan-{case}")
    plan, panel = load(archive, folder, folder, case.removeprefix("control-"))
    sites = candidates(folder, panel)
    frontier = read(folder / "frontier.json")
    report = read(folder / "adaptive.json")
    budget = report["split_budget"]
    check(type(budget) is int and 0 < budget < 1 << 64, "invalid split budget")
    compare(frontier, dict(source_sha256=plan["source_sha256"], candidates=len(sites),
                           adaptive_budget=budget), "frontier")

    # Entries follow the order of the joint trace within each chosen node.
    listed = table(folder / "lookahead.tsv", "node site perfect positive".split())
    rows = table(folder / "adaptive.tsv", ADAPTIVE)
    nodes, pending = [], []

    def enter(leaf, parent, site, branch, need, ban, mass, cells):
        i = len(nodes) + 1
        row = next(rows, None)
        check(row is not None, f"missing adaptive node {i}")
        compare(row, dict(node=str(i), leaf=str(leaf), parent=str(parent), site=str(site),
                          branch=branch, mass=str(mass), max_cells=str(cells)), f"node {i}")
        check(masks(row["required"], panel.n) | {panel.full} == need and
              masks(row["forbidden"], panel.n) == ban, f"wrong inherited conditions at node {i}")
        flags = row["lp_rejected"], row["projection_rejected"]
        check(set(flags) <= {"0", "1"}, f"wrong rejection flags at node {i}")
        split = number(row["split"])
        rejected = "1" in flags
        status = "rejected" if rejected else "split" if split else "open"
        check(row["status"] == status and not (rejected and split), f"invalid status at node {i}")
        node = Node(i, leaf, need, ban, mass, cells, split, status)
        nodes.append(node)
        if not rejected:
            pending.append(node)

    partitions = table(folder / "partitions.tsv", LEAF_FIELDS)
    prices = table(folder / "prices.tsv", PRICE_FIELDS)
    for leaf, (part, price) in enumerate(zip(partitions, prices, strict=True), 1):
        check(part["leaf"] == str(leaf) and price["record"] == "partition" and
              price["rejected"] in ("0", "1"), f"invalid partition {leaf}")
        if price["rejected"] == "1":
            continue
        need = masks(part["required"], panel.n) | {panel.full}
        ban = masks(part["forbidden"], panel.n)
        check(not need & ban, f"conflicting conditions in partition {leaf}")
        mass = residual(panel.n, need, ban)
        cells = panel.profile(need, ban).max_cells
        check(mass > 0, f"empty root for partition {leaf}")
        compare(part, dict(mass=str(mass), max_cells=str(cells)), f"partition {leaf}")
        enter(leaf, 0, 0, "root", need, ban, mass, cells)
    roots = len(nodes)
    total = sum(v.mass for v in nodes)
    check(str(total) == frontier["priced_residual"], "wrong initial mass")

    splits = count = 0
    while pending and splits < budget:
        node = min(pending, key=lambda v: (-v.cells, -v.mass, v.index))
        pending.remove(node)
        best = None
        for site, mass, a, b in options(panel, sites, node):
            count += 1
            compare(next(listed, {}), dict(node=str(node.index), site=str(site),
                                           perfect=str(a), positive=str(b)), f"candidate {count}")
            rank = max(a, b), min(a, b), site
            if best is None or rank < best[0]:
                best = rank, mass, a, b
        if best is None:
            check(node.status == "open", f"no eligible split at node {node.index}")
            continue
        (_, _, site), mass, a, b = best
        check(node.split == site, f"expected site {site} at node {node.index}, got {node.split}")
        mask = sites[site]
        enter(node.leaf, node.index, site, "perfect", node.need | {mask}, node.ban, mass, a)
        enter(node.leaf, node.index, site, "positive", node.need, node.ban | {mask}, node.mass - mass, b)
        splits += 1

    check(next(rows, None) is None and next(listed, None) is None, "surplus node or lookahead candidate")
    check(all(v.status == "open" for v in pending), "split beyond the budget")
    statuses = Counter(v.status for v in nodes)
    remaining = sum(v.mass for v in nodes if v.status == "open")
    check(remaining + sum(v.mass for v in nodes if v.status == "rejected") == total,
          "unaccounted root mass")
    compare(report, dict(schema="larch3.adaptive.v1", source_sha256=plan["source_sha256"],
                         ceiling=plan.get("conditional_upper", plan["upper"]),
                         conditional="conditional_upper" in plan, roots=roots, nodes=len(nodes),
                         candidates=count, splits=splits,
                         max_cells=str(max((v.cells for v in nodes if v.status == "open"), default=0)),
                         open=statuses["open"], rejected=statuses["rejected"], residual=str(remaining)),
            "adaptive summary")
    print(f"{case} verified {splits} splits from {roots} roots and {2 * count} candidate profiles", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("run", type=Path)
    parser.add_argument("--case", choices=(*CASES, "control-d10"))
    args = parser.parse_args()
    for case in [args.case] if args.case else CASES:
        audit(args.archive, args.run, case)


if __name__ == "__main__":
    main()
