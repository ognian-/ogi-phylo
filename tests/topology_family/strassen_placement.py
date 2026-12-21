"""d6 exploratory bounds, conditional on A13 and its independently verified cross-box keys.

python3 -B tests/topology_family/strassen_placement.py R21_ARCHIVE A13_RUN/all CROSS_DIR OUT_DIR
The files from a13_cross.py can also be regenerated following publication/A13-cross.md.
"""

import argparse
from collections import Counter, defaultdict
from hashlib import sha256
from math import prod
from pathlib import Path

from a6_report import ratio
from a13_cross import feasible
from a13_disjunction import EVENTS, RIVAL, TARGETS, rows
from a13_response_junction import recount
from a13_weighted import resolve_banned
from campaign import table
from independent import hierarchy
from optimal import check
from strassen_regions import inputs, regions


K = 0x34108000000
PINS = {"keys": "e716e26fee90c9771c6304a04d951270bd6f50f89c9bbb9ac75c98c4fe6ac260",
        "sites": "bfd01d9ec3617e0f090b2d19c6cbc0543a5b1527e1bd2955f5d9d514fb7b2b27"}


def read_cross(cross):
    for name, pin in PINS.items():
        check(sha256((cross / f"d6-cross-{name}.tsv").read_bytes()).hexdigest() == pin,
              "different A13 response panel")
    sites = [int(r["site"]) for r in rows(cross / "d6-cross-sites.tsv")]
    classes = {}
    weights = defaultdict(dict)
    for r in rows(cross / "d6-cross-keys.tsv"):
        i = int(r["class"])
        data = int(r["score"]), tuple(int(x, 16) for x in r["states"])
        check(data == classes.setdefault(i, data) and len(data[1]) == len(sites), "different key")
        if int(r["combined"]):
            weights[int(r["box"])][i] = int(r["ways"]), int(r["cut_trees"])
    # The only difference in each comparison is C versus C/T at site 166.
    for i, j in ((1, 3), (2, 4)):
        price, a = classes[i]
        other, b = classes[j]
        diff = [(s, x, y) for s, x, y in zip(sites, a, b, strict=True) if x != y]
        check(price == other and diff == [(166, 2, 10)], "changed C condition")
    return sites, classes, weights


def prove(n, columns, cut, need, sites, classes):
    """Prove the two covers by maximizing the stem saving after their events fail."""
    tips = [1 << i for i in range(n) if cut >> i & 1]
    sig = [tuple(columns[s-1][t.bit_length()] for t in tips) for s in sites]
    check(K in need and K.bit_count() == 5, "missing five-tip clade")
    price, rival = classes[RIVAL]
    for placed in (False, True):
        roots = need | {cut ^ K} if placed else need
        domains = feasible(n, cut, tips, roots, sig)
        if placed:
            check(set(domains[sites.index(1692)]) <= EVENTS[1692], "placement does not imply E4")
        for _, cls in TARGETS:
            cost, target = classes[cls]
            saving = 0
            for site, a, b, masks in zip(sites, target, rival, domains, strict=True):
                allowed = set(masks)
                if not placed or site != 1692:
                    allowed -= EVENTS.get(site, set())
                check(allowed, "unexpected empty domain")
                saving += max(int(not m & b) - int(not m & a) for m in allowed)
            check(saving == 0 < cost - price == 1, "failed strict dominance")


def frequency(n, columns, cut, need, ban, local, site):
    """Lift one event to the filtered hierarchy using actual unnormalized root masks."""
    states = {1 << i: {columns[site - 1][i + 1]: 1} for i in range(n) if cut >> i & 1}
    for r, children in hierarchy(n, sorted(need | {(1 << n) - 1})).items():
        if r & cut != r:
            continue
        if r in local:
            # Descendant bans were checked in the local named-subset chart.
            ban = frozenset(b for b in ban if b & r != b)
            dist = local[r].roots.get(site)
            if dist is None:
                constant, = {columns[site - 1][i + 1] for i in range(n) if r >> i & 1}
                dist = {constant: local[r].kept}
            states[r] = dist
        elif not any(r & w == r for w in local):
            here = frozenset(b for b in ban if b & r == b)
            ban -= here
            states[r] = resolve_banned(children, states, here)
    check(not ban, "unprocessed ban")
    return states[cut]


def placement(n, cut, need, ban, local):
    """H constrains the contracted skeleton and leaves all local choices free."""
    complement = cut ^ K
    check(complement not in ban and K in local and
          all(w == K or w & K == 0 for w in local), "placement splits a local region")
    placed = recount(cut, need | {complement}, ban)
    outside, remainder = divmod(placed, prod(t.total for t in local.values()))
    check(not remainder, "placement does not factor")
    return placed, outside * prod(t.kept for t in local.values())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("archive", "current", "cross", "out"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)
    data = inputs(args.archive, args.current)
    n, columns, boxes, opt, cut = data
    check({columns[165][i+1] for i in range(n) if cut >> i & 1} == {2, 8}, "site 166 palette")
    sites, classes, weights = read_cross(args.cross)
    total = sum(int(r["mass"]) for r in boxes.values())
    published = Path(__file__).resolve().parents[2] / "publication/A13-B13"
    pilot = {r["test"]: int(r["count"]) for r in rows(published / "d6-disjunction.tsv")}
    prior = {r["stage"]: int(r["upper"]) for r in rows(published / "d6-cross.tsv")}
    sums, events, cache = Counter(), [], {}
    for box, need, ban, local, trees, kept in regions(*data):
        t = opt[box]
        joint = int(t["joint_kept"])
        check(trees * joint == int(t["upper"]) and trees * int(t["joint_all"]) == int(boxes[box]["mass"]),
              "A13 cut multiplicities disagree")
        sums["regions_only"] += int(t["joint_all"]) * kept
        sums["native_regions"] += joint * kept
        sums["native"] += joint * trees
        if (need, ban) not in cache:
            dist = frequency(n, columns, cut, need, ban, local, 166)
            check(sum(dist.values()) == kept, "site 166 count failed")
            cache[need, ban] = sum(w for m, w in dist.items() if m & 2)
        c = cache[need, ban]
        panel = weights[box]
        check(sum(w for w, _ in panel.values()) <= joint, "too many outer responses")
        for cls, (ways, count) in panel.items():
            check(count == trees, "cut count changed")
            sums["combined"] += ways * trees
            sums["combined_regions"] += ways * kept
            sums["site166"] += ways * (c if cls in (1, 2) else kept)
        if box not in (4, 7):
            events.append([box, c, *(["-"] * 5)])
            continue
        cls, = panel
        check((box, cls) in TARGETS, "different four-event target")
        ways, _ = panel[cls]
        prove(n, columns, cut, need, sites, classes)
        before, h = placement(n, cut, need, ban, local)
        marginals = {}
        for site, allowed in EVENTS.items():
            # The two A13 targets have identical projected constraints.
            key = need, ban, site
            if key not in cache:
                dist = frequency(n, columns, cut, need, ban, local, site)
                check(sum(dist.values()) == kept, "wrong filtered marginal count")
                cache[key] = sum(dist.get(m, 0) for m in allowed)
            marginals[site] = cache[key]
        bound = sum(marginals.values())
        check(0 < h <= marginals[1692] and bound <= kept and 0 < before <= pilot["1692"],
              "invalid event or placement count")
        events.append([box, c, *marginals.values(), h])
        sums["placement_saved"] += ways * before
        sums["union_saved"] += ways * (kept - bound)
        sums["filtered_placement_saved"] += ways * h
        print("Box", box, "placement fraction", ratio(before, trees), "filtered", ratio(h, kept))

    for stage in ("native", "combined"):
        check(sums[stage] == prior[stage], "A13 total changed")
    sums["a13_pilot"] = pilot["pilot"]
    sums["handoff"] = pilot["pilot"] - sums["placement_saved"]
    sums["events"] = sums["site166"] - sums["union_saved"]
    sums["placement"] = sums["events"] - sums["filtered_placement_saved"]
    order = ("native", "combined", "a13_pilot", "handoff", "regions_only",
             "native_regions", "combined_regions", "site166", "events", "placement")
    check(all(0 < sums[k] <= total for k in order), "invalid panel upper bound")
    table(args.out / "d6-events.tsv", "box 166 735 891 1170 1692 H", events)
    table(args.out / "d6-uppers.tsv", "method upper denominator fraction",
          [[stage, sums[stage], total, ratio(sums[stage], total)] for stage in order])
    for stage in order:
        print(stage, ratio(sums[stage], total))


if __name__ == "__main__":
    main()
