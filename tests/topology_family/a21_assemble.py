"""Combine replayed exclusions and whole first-present partitions by signed address."""
from argparse import ArgumentParser
from pathlib import Path

from a19_binary import independent, recount
from a19_repack import ARCHIVES, Proof, check, masks, pin, records, table
from a19_repack_branch import CHILD, ledger
from a20_continue import excluded, describe
from a21_continue import WAVE, selected
from a21_inputs import predecessor


def partitions(root, arm, base):
    header = "box piece path available paid tests pivots children prior mass"
    stats, children = {}, {}
    for r in records(root/f"parts-{arm}.tsv", header.split()):
        k = int(r["box"]), int(r["piece"]), r["path"]
        check(k not in stats and k in base and int(r["prior"]) == base[k][2], "foreign source")
        stats[k] = {field: int(r[field]) for field in header.split()[3:]}
        children[k] = {}
    leaves = ledger(root, arm)
    check(sum(1 for _ in records(root/f"leaves-{arm}.tsv")) == len(leaves), "duplicate child")
    for x, v in leaves.items():
        parent = (*x[:2], x[2].rsplit(".", 1)[0])
        if x in children:
            check(v == base[x] and (x == parent or parent not in children), "ambiguous carry")
            parent = x
        check(parent in children and all(base[parent][i] <= v[i] for i in (0, 1)), "lost premise")
        children[parent][x] = v
    for k, s in stats.items():
        check(s["children"] == len(children[k]) and
              sum(v[2] for v in children[k].values()) == s["mass"] <= s["prior"], "bad subtotal")
    return children, stats


def apply(panel, plans):
    out = dict(panel)
    for k, children in plans.items():
        if k in panel:
            out.pop(k)
            check(not out.keys() & children.keys(), "child collision")
            out.update(children)
    return out


def key(partition):
    _, n, _, width, mass = describe("", partition)
    return mass, width, n


def intersect(proof, k, direct, reuse):
    """Intersect two complete covers of the same surviving cost sublevel set.

    Each product cell has one parent from each disjoint partition, so
    the nonempty intersections are still disjoint. Never splice prices.
    """
    out = {}
    for i, x in enumerate(sorted(direct)):
        for j, y in enumerate(sorted(reuse)):
            need = direct[x][0] | reuse[y][0]
            ban = direct[x][1] | reuse[y][1]
            mass, width = proof.size(need, ban)
            check(independent(proof.n, need, ban) == mass, "cross count")
            if mass:
                out[(*k[:2], f"{k[2]}~{i}-{j}")] = need, ban, mass, width
    check(key(out)[0] <= min(key(direct)[0], key(reuse)[0]), "invalid intersection")
    return out


def assemble(root, data):
    pin(root/"leaves-10.tsv", WAVE)
    panel = ledger(root, 10)
    frontier = [describe("A20", predecessor(data)), describe("wave10", panel)]
    live = dict(panel)
    forecast = root.parent/"forecast"
    primary = excluded(forecast/"excluded.tsv")
    after = excluded(forecast/"after-excluded.tsv")
    check(not primary & after, "overlapping forecast arms")
    coverage = []
    for arm, keys in [("forecast", primary), ("rerank", after)] + [
            (a, excluded(root/f"{a}-excluded.tsv"))
            for a in ("adaptive", "integer-base", "integer-pairs", "integer")]:
        check(keys <= panel.keys(), "unknown exclusion")
        fresh = keys & live.keys()
        coverage.append((arm, len(keys), len(fresh), sum(panel[k][2] for k in keys),
                         sum(panel[k][2] for k in fresh)))
        for k in fresh:
            del live[k]
        frontier.append(describe(arm, live))
    left, direct = partitions(root, "direct", panel)
    right, reuse = partitions(root, "reuse", panel)
    check(right.keys() <= left.keys() == selected(panel).keys(), "different branch panels")
    choices = dict(left)
    matched = []
    for k in sorted(right):
        win = key(right[k]) < key(left[k])
        if win:
            choices[k] = right[k]
        matched.append((*k, int(k in live), "reuse" if win else "direct", panel[k][2],
                        *(s[k][name] for name in ("tests", "pivots", "mass") for s in (direct, reuse))))
    frontier += [describe("direct", apply(live, left)), describe("selected", apply(live, choices))]
    proof = Proof(data)
    meet, overlaps = dict(choices), []
    for k in sorted(right):
        common = intersect(proof, k, left[k], right[k])
        if key(common)[0] < key(choices[k])[0]:
            meet[k] = common
        overlaps.append((*k, int(k in live), len(left[k])*len(right[k]), len(common),
                         key(choices[k])[0], key(common)[0]))
    final = apply(live, meet)
    frontier.append(describe("intersection", final))
    table(root/"d10-overlap.tsv", "box piece path eligible products live best mass", overlaps)
    comparison = [describe("direct_only", apply(panel, left)), describe("with_exclusions", apply(live, left)),
                  describe("select", apply(live, choices)), describe("intersect", final)]
    table(root/"d10-margins.tsv", "arm domains boxes max_cells mass", comparison)
    check(all(a[-1] >= b[-1] for a, b in zip(frontier, frontier[1:])), "increasing bound")
    table(root/"d10-selection.tsv", "box piece path eligible selected prior direct_tests reuse_tests "
          "direct_pivots reuse_pivots direct_mass reuse_mass", matched)
    table(root/"d10-exclusions.tsv", "arm strict new mass new_mass", coverage)
    table(root/"d10-frontier.tsv", "stage domains boxes max_cells mass", frontier)
    table(root/"leaves-11.tsv", CHILD, ((*k, m, c, masks(need), masks(ban))
          for k, (need, ban, m, c) in sorted(final.items())))
    check(ledger(root, 11) == final, "changed union")
    check(recount(root/"leaves-11.tsv") == frontier[-1][-1], "complete recount")
    for name, n, boxes, peak, m in frontier:
        print(name, n, boxes, peak, m/frontier[0][-1])


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("work", type=Path)
    p.add_argument("--data", type=Path, default=ARCHIVES)
    args = p.parse_args()
    assemble(args.work, args.data)
