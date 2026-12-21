"""Independently compare pooled prices on the two A14 leading d6 interiors."""

from argparse import ArgumentParser
from collections import Counter
from itertools import combinations
from pathlib import Path

from a13_disjunction import rows
from a13_weighted import resolve_banned
from a15_events_check import profiles
from boxes import constraints
from independent import hierarchy
from optimal import check
from strassen_regions import inputs
from strassen_regions_check import bits, select


def audit(prior, out, data):
    n, cols, boxes, _, cut = inputs(data / "larch3-r21.e5SIe8JE", data / "larch3-A13-B13.Qmik1IPg/run/all")
    keys = {int(r["class"]): (int(r["price"]), [int(x, 16) for x in r["joint_masks"]])
            for r in rows(prior / "pool.tsv") if int(r["class"])}
    sites = [s + 1 for s, m in enumerate(zip(*(m for _, m in keys.values()), strict=True)) if len(set(m)) > 1]
    check(len(sites) == 34 and len(keys) == 18, "different pooled panel")
    views = profiles(prior, n, cols, sites)
    expected = {int(r["box"]): int(r["cut_kept"]) for r in rows(prior / "regions.tsv")}
    receipts = iter(rows(out / "stem-prices.tsv"))
    labels = Counter()
    seen = {}
    for box in (3, 6):
        a, b = map(frozenset, constraints(boxes[box], n))
        need, ban = (frozenset(x for x in group if x & cut == x) for group in (a, b))
        parts = hierarchy(n, sorted(need | {(1 << n) - 1}))
        local = {m: views[a, b, m] for m in select(cut, need)}
        basis = need, ban, tuple((m, tuple(sorted(hist.items()))) for m, hist in sorted(local.items()))
        if basis not in seen:
            sums = {i: cost * expected[box] for i, (cost, _) in keys.items()}
            support = {}
            for j, site in enumerate(sites):
                tree = {t: {cols[site - 1][t.bit_length()]: 1} for t in bits(cut)}
                for m, children in parts.items():
                    if m & cut != m:
                        continue
                    if m in local:
                        hist = Counter()
                        for masks, ways in local[m].items():
                            hist[masks[j]] += ways
                        tree[m] = hist
                    elif not any(w & m == m for w in local):
                        excluded = frozenset(x for x in ban if m & x == x and all(x & v in (0, v) for v in children))
                        tree[m] = resolve_banned(children, tree, excluded)
                check(sum(tree[cut].values()) == expected[box], "wrong total mask mass")
                for i, (_, masks) in keys.items():
                    sums[i] += sum(w for state, w in tree[cut].items() if not state & masks[site - 1])
                support[site] = tuple(m for m, w in tree[cut].items() if w)
                if site == 636:
                    check(support[site] == (4,), "site 636 can distinguish G from AG")
            seen[basis] = sums, support
        sums, support = seen[basis]
        for i, j in combinations(sorted(keys), 2):
            r = next(receipts)
            check(tuple(map(int, (r["box"], r["left"], r["right"]))) == (box, i, j), "bad pair order")
            x, y = sums[i], sums[j]
            check(x == int(r["left_sum"]) and y == int(r["right_sum"]), "wrong marginal sum")
            lo, hi = (int(r[k]) - int(r["offset"]) for k in ("lo", "hi"))
            check(lo * expected[box] <= x - y <= hi * expected[box], "invalid extremum")
            if x != y:
                check(r["decision"] == "separate", "missed strict separation in mean")
            else:
                check(lo == hi == 0 and r["decision"] == "equal", "unproved equal mean")
                # Direct proof in the original site order, without grouping.
                ci, mi = keys[i]
                cj, mj = keys[j]
                check(ci == cj, "offset in claimed equality")
                for s in sites:
                    if mi[s-1] != mj[s-1]:
                        check(all(bool(mi[s - 1] & m) == bool(mj[s - 1] & m) for m in support[s]),
                              "counterexample to equality")
            labels[r["decision"]] += 1
    check(next(receipts, None) is None, "additional receipts")
    print(dict(labels))


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("prior", type=Path)
    p.add_argument("out", type=Path)
    p.add_argument("--data", type=Path, default=Path(__file__).resolve().parents[3] / "ogi-phylo-results")
    args = p.parse_args()
    audit(args.prior, args.out, args.data)
