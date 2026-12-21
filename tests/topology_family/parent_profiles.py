"""Certify which local responses can win for *some* concrete parent sequence.

An incoming base in a profile's Fitch set costs zero, any other costs one.
For each retained profile give an explicit parent attaining a tie or win.
For each discarded profile give one competitor that is strictly cheaper
even under the largest stem advantage possible against that competitor.
The parent sequences need not be realized by the exterior hierarchy.
"""

from itertools import product

from a6_report import records, ratio
from boxes import constraints
from campaign import check, data, table
from pair_residual import count
from resumed import terminals


def certify(entries, profile, varying):
    cost, _, masks = entries[profile]
    rivals = {j: (cost - score, other) for j, (score, _, other) in entries.items() if score < cost}
    for j, (gap, other) in rivals.items():
        advantage = sum(bool(masks[s] & ~other[s]) for s in varying)
        if advantage < gap:
            return ["dominated", j, gap, advantage, "-"]

    # Changing a mismatching parent to any matching base can only improve
    # this profile's relative standing. For matching parents, a rival with
    # a lower inside score must pay its score gap on the stem. Prefer bases
    # forcing a superset of the same rivals to pay. Keep one per tied set.
    choices = []
    for s in varying:
        cuts = {frozenset(j for j, (_, other) in rivals.items() if not other[s] & bit): bit
                for bit in (8, 4, 2, 1) if masks[s] & bit}
        choices.append([bit for cut, bit in cuts.items() if not any(cut < alt for alt in cuts)])
    for selected in product(*choices):
        if all(sum(not (other[s] & bit) for s, bit in zip(varying, selected)) >= gap
               for gap, other in rivals.values()):
            edits = [f"{s+1}/{bit}" for s, bit in zip(varying, selected)
                     if bit != masks[s] & -masks[s]]
            return ["attained", "-", "-", "-", ",".join(edits) or "-"]
    raise ValueError(f"profile {profile} has neither a winning parent nor a single strict dominator")


def write_profiles(folder, dest):
    groups = {}
    for row in records(folder / "inside.tsv"):
        entries = groups.setdefault(row["source"], {})
        profile = int(row["profile"])
        check(profile == len(entries) + 1, "wrong local profile order")
        entries[profile] = (int(row["score"]), int(row["trees"]), bytes(int(x, 16) for x in row["states"]))
    rows = []
    for box, entries in groups.items():
        columns = zip(*(masks for _, _, masks in entries.values()), strict=True)
        varying = [i for i, col in enumerate(columns) if len(set(col)) > 1]
        for i, (cost, count, _) in entries.items():
            rows.append([box, i, cost, count, *certify(entries, i, varying)])
    table(dest / "parents.tsv", "source profile score trees status dominator gap max_advantage parent_edits",
          rows)
    return {box: sum(r[3] for r in rows if r[0] == box and r[4] == "attained") for box in groups}


def exterior(n, region, row):
    """Contract a required subtree to one leaf and recount exterior choices."""
    need, ban = constraints(row, n)
    check(region in need and region not in ban, "expected a required local region")
    leaves = [1 << i for i in range(n) if not region & (1 << i)] + [region]

    def project(masks, required):
        for m in masks:
            if m & region == m:
                continue  # entirely internal, including the attachment clade
            if m & region and m & region != region:
                check(not required, "nonlaminar required region")
                continue  # a crossing ban is automatic
            yield sum(1 << i for i, leaf in enumerate(leaves) if leaf & m)

    return count(len(leaves), set(project(need, True)), set(project(ban, False)))


def optimization_bound(folder, dest):
    """Replace one inside factor per targeted terminal without changing the box ledger."""
    winners = write_profiles(folder, dest)
    plan = data(folder / "RESULT.json")
    check(plan["certificate"]["lower"] == plan["upper"], "expected a certified optimum")
    live = terminals(folder)
    by_seed = {b["seed"]: b for b in live.values()}
    check(len(live) == len(by_seed), "expected unsplit d6 boxes")
    total = sum(int(row["mass"]) for row in live.values())
    kept = untouched = total
    result = []
    charts = records(folder / "conditional.tsv")
    for chart, local in zip(charts, records(folder / "local.tsv"), strict=True):
        box = local["box"]
        check(chart["box"] == box and chart["mask"] == local["mask"], "misaligned local charts")
        row = by_seed.pop(box)
        outside = exterior(plan["leaves"], int(local["mask"], 16), row)
        original, allowed = int(local["refinements"]), winners[chart["source"]]
        mass = int(row["mass"])
        check(outside * original == mass and 0 < allowed <= original, "invalid inside factor")
        result.append([box, row["id"], outside, original, allowed, mass, outside * allowed, ratio(allowed, original)])
        untouched -= mass
        kept -= mass - outside * allowed
    check(untouched == sum(int(b["mass"]) for b in by_seed.values()), "invalid untouched mass")
    result.extend([["other", "-", "-", "-", "-", untouched, untouched, "1"],
                   ["total", "-", "-", "-", "-", total, kept, ratio(kept, total)]])
    table(dest / "optimization.tsv", "a11_box a12_box exterior inside possible_inside candidates upper retained",
          result)
