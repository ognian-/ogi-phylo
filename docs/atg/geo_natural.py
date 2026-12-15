"""Common root-support probes on historical Startmat contact panels.

Prepare uses original donor files only and prices optional opportunities through
degree two, per-root, plus a bounded exact forced-singleton panel. Grade compares
forecasts with the previous fixed-grammar census. Run from repository root.
"""

import argparse
import json
from itertools import combinations
from pathlib import Path
from time import process_time

import numpy as np
from d1_contacts import dump
from d2_frozen import local
from retention_frozen import forced, history, menu_for, price, sources

CASES = ("FH", "FB", "FHB", "HB")


def prepare(out):
    start = process_time()
    out.mkdir(exist_ok=True, parents=True)
    names = {}
    identity = None
    prior = set()
    for case in CASES:
        menu = menu_for(sources(case) if case != "HB" else sources("FHB")[1:])
        u = menu.u
        if identity is None:
            identity = u.identity
        assert u.identity == identity
        # Exact equality of named partitions (same ordered dictionary of tips).
        parts = {p: names.setdefault(u.partitions[p], len(names)) for p in menu.rank}
        edges = [(parts[p], j, parts[c]) for p, j, c in menu.contact]
        assert len(edges) == len(set(edges))
        known = {
            (parts[p], j, parts[c])
            for p, slots in menu.slots.items()
            for j, slot in enumerate(slots)
            for c, k in slot
            if k is None and c in parts
        }
        assert not known.intersection(edges)
        roots, stats = local(menu, range(len(menu.ref)), 2)
        rows = {}
        selected = set()
        for r, prices in roots:
            base = prices[()][0]
            strict = [
                [list(s), v]
                for s, (v, _) in sorted(prices.items())
                if not s
                or v
                < min(
                    [base] + [prices[t,][0] for t in s if (t,) in prices and len(s) > 1]
                )
            ]
            rows[parts[r]] = {"rank": menu.rank[r], "prices": strict}
            selected.update(s[0] for s, _ in strict if len(s) == 1)
        if case == "FHB":
            selected.update(i for i, e in enumerate(edges) if e in prior)
        prior.update(edges[i] for i in selected)
        print(
            case, len(edges), len(selected), stats, process_time() - start, flush=True
        )
        costs = forced(menu, selected)
        assert set(costs) == selected | {None}
        assert costs.pop(None) == min(row["prices"][0][1] for row in rows.values())
        dump(
            out / (case + ".json"),
            {
                "case": case,
                "stats": stats,
                "roots": rows,
                "edges": edges,
                "installed": sorted(known),
                "forced": costs,
            },
        )
        print("prepared", case, process_time() - start, flush=True)
        del menu, u, roots


def link(src, dst):
    direct = {tuple(e): k for k, e in enumerate(dst["edges"])}
    old = {tuple(e) for e in src["edges"]}
    new = set(direct) - old
    installed = set(map(tuple, dst["installed"]))
    assert not old - set(direct) - installed
    same = {
        k: direct[tuple(e)] for k, e in enumerate(src["edges"]) if tuple(e) in direct
    }
    return same, {direct[e] for e in new}


def unpack(x):
    return {
        int(i): {tuple(s): v for s, v in row["prices"]} for i, row in x["roots"].items()
    }


def consensus(x):
    return round(float(x.mean()), 12)


def minimum(rows):
    if len(rows) == 2:
        return np.minimum(rows[0], rows[1])
    return np.minimum(np.minimum(rows[0], rows[1]), rows[2])


def ids(t):
    return ",".join(map(str, t))


def common_mask(rows, gaps):
    """Count common positive pair responses, and distinct root debit levels."""
    mask = np.logical_and.reduce([row > 0 for row in rows])
    return mask, int(mask.sum()), len(set(gaps[mask]))


def test_controls():
    # Three roots, two distinct debit levels. Pair-specific votes need not intersect.
    gaps = np.array([0, 2, 2])
    left = np.array([1, 1, 0])
    right = np.array([0, 0, 1])
    assert common_mask([left, right], gaps)[1:] == (0, 0)
    assert common_mask([left, left], gaps)[1:] == (2, 2)
    assert common_mask([left + right], gaps)[1:] == (3, 2)
    # Pair C=10 on both roots, singles C=10,11 respectively. Global price flat.
    v = [{(): 10}, {(): 12, (0,): 11, (1,): 11, (0, 1): 10}]
    delta = np.array(
        [min(price(r, (0,)), price(r, (1,))) - price(r, (0, 1)) for r in v]
    )
    assert list(delta) == [0, 1]
    assert common_mask([delta], np.array([0, 2]))[1:] == (1, 1)
    assert min(price(r, ()) for r in v) == min(price(r, (0, 1)) for r in v)
    # A single common root makes the direction irrelevant to a forced gain.
    assert gaussian(np.array([0]), np.array([0])) == 0
    assert gaussian(np.array([0, -1]), np.array([0, 0])) > 0
    assert expected([{"extensions": 1}, {"extensions": 0}], [])["at1"] == 0.5


def gaussian(before, after):
    """E[max(after+g) - max(before+g)] by 1-dimensional CDF quadrature."""
    from scipy.special import ndtr

    assert before.max() == after.max() == 0
    t = np.linspace(-12, 12, 2401)[:, None]
    return round(
        float(
            np.trapezoid(
                np.prod(ndtr(t - before), axis=1) - np.prod(ndtr(t - after), axis=1),
                dx=0.01,
            )
        ),
        8,
    )


def forecasts(source, common, probes):
    roots = unpack(source)
    offsets = np.array([v[()] for v in roots.values()])
    base = int(offsets.min())
    gaps = offsets - base
    panel = {s[0] for v in roots.values() for s in v if len(s) == 1}
    gain = {}
    responses = {}
    z = np.stack([probes[k] for k in roots])
    default = (z - gaps[:, None]).max(axis=0)
    rng = np.random.default_rng(1977002)
    shuffled = {}
    burden = {int(i): c - base for i, c in source["forced"].items()}
    assert panel <= burden.keys()
    for a in sorted(panel):
        g = np.array([v[()] - v.get((a,), v[()]) for v in roots.values()])
        assert int((g - gaps).max()) == max(0, -burden[a])
        gain[a] = g
        responses[a] = (z + (g - gaps)[:, None]).max(axis=0) - default
        shuffled[a] = rng.permutation(responses[a])
    flat = sorted(a for a in panel if a in common and burden[a] >= 0)
    pairs = {}
    deltas = {}
    mixed = {}
    integral = {}
    for i, j in combinations(flat, 2):
        u = (i, j)
        pair = np.array([v[()] - price(v, u) for v in roots.values()])
        if (pair - gaps).max() != 0:
            continue
        pairs[u] = pair
        delta = pair - np.maximum(gain[i], gain[j])
        assert delta.min() >= 0
        deltas[u] = delta
        integral[u] = gaussian(pair - gaps - delta, pair - gaps)
        mixed[u] = (
            (z + (pair - gaps)[:, None]).max(axis=0)
            - default
            - np.maximum(responses[i], responses[j])
        )
        assert mixed[u].min() >= -1e-8
    for degree in [2, 3]:
        for t in combinations(flat, degree):
            children = list(combinations(t, 2))
            if not all(u in pairs for u in children):
                continue
            add = sum(gain[i] for i in t) - gaps
            # Every pair must beat both of its singletons on the SAME root.
            ok, breadth, levels = common_mask([deltas[u] for u in children], gaps)
            active = ok & np.logical_and.reduce([gain[i] > 0 for i in t])
            yield (
                t,
                {
                    "case": source["case"],
                    "size": degree,
                    "marks": ids(t),
                    "dest": ids(sorted(common[i] for i in t)),
                    "forced": -sum(burden[i] for i in t),
                    "neutral": sum(burden[i] == 0 for i in t),
                    "additive": int(add.max()),
                    "joint": int(add[active].max()) if active.any() else -99999,
                    "conditional": int(
                        (sum(pairs[u] for u in children) - (degree - 1) * gaps).max()
                    ),
                    "integrated": min(integral[u] for u in children),
                    "barrier": int(
                        np.minimum.reduce([pairs[u] - gaps for u in children])[ok].max()
                    )
                    if ok.any()
                    else -99999,
                    "breadth": breadth,
                    "levels": levels,
                    "margin": max(
                        [
                            int(min(deltas[u][k] for u in children) - gaps[k])
                            for k in range(len(roots))
                        ]
                    ),
                    "separate": min(consensus(responses[i]) for i in t),
                    "shared": consensus(minimum([responses[i] for i in t])),
                    "scramble": consensus(minimum([shuffled[i] for i in t])),
                    "step": consensus(minimum([mixed[u] for u in children]))
                    if degree == 3
                    else consensus(mixed[t]),
                },
            )


def expected(group, order):
    """Expected top-k under uniform ties and Mann-Whitney concordance."""
    from collections import Counter

    key = lambda row: tuple(row[f] for f in order)
    counts = Counter(map(key, group))
    positive = Counter(key(row) for row in group if row["extensions"])
    p = positive.total()
    n = counts.total() - p
    budget = [1, 5, 10, 20, 64]
    totals = {k: 0 for k in budget}
    seen = 0
    below = n
    concord = 0
    for value, num in sorted(counts.items(), reverse=True):
        hits = positive[value]
        neg = num - hits
        below -= neg
        concord += hits * (below + neg / 2)
        for k in budget:
            totals[k] += hits * min(num, max(0, k - seen)) / num
        seen += num
    return dict(
        control="+".join(order) or "flat",
        n=len(group),
        positive=p,
        levels=len(counts),
        auc=round(concord / p / n, 6) if p * n else None,
        **{f"at{k}": round(totals[k], 6) if k <= len(group) else None for k in budget},
    )


def rebase(out, src, dst, hidden):
    """What if source opportunities are already directly profitable?"""
    from qualify_joint import table

    same, _ = link(src, dst)
    rows = list(unpack(src).values())
    anchor = min(v[()] for v in rows)
    panel = sorted(
        {
            t[0]
            for v in rows
            for t, c in v.items()
            if len(t) == 1 and t[0] in same and c < anchor
        }
    )
    g = {i: [v[()] - price(v, (i,)) for v in rows] for i in panel}
    paid = {p: [v[()] - price(v, p) for v in rows] for p in combinations(panel, 2)}
    costs = [v[()] - anchor for v in rows]
    offers = []
    for t in combinations(panel, 3):
        pairs = list(combinations(t, 2))
        dest = tuple(sorted(same[a] for a in t))
        offers.append(
            {
                "marks": ids(t),
                "dest": ids(dest),
                "extensions": int(dest in hidden),
                "direct": sum(
                    max(v - d for v, d in zip(g[i], costs, strict=True)) for i in t
                ),
                "additive": max(
                    sum(g[i][r] for i in t) - d for r, d in enumerate(costs)
                ),
                "conditional": max(
                    sum(paid[p][r] for p in pairs) - 2 * d for r, d in enumerate(costs)
                ),
                "breadth": sum(
                    all(paid[i, j][r] > max(g[i][r], g[j][r]) for i, j in pairs)
                    for r in range(len(rows))
                ),
            }
        )
    table(out / "rebase.tsv", offers)
    table(
        out / "rebase_rank.tsv",
        [
            expected(offers, [q])
            for q in ["direct", "additive", "conditional", "breadth"]
        ],
    )


def grade(out):
    from collections import Counter, defaultdict

    from qualify_joint import table

    panels = {case: json.loads((out / (case + ".json")).read_text()) for case in CASES}
    dst = panels["FHB"]
    rng = np.random.default_rng(1977001)
    probes = {k: rng.standard_normal(4096) for k in sorted(unpack(dst))}
    # No higher-degree prices enter the predictors.
    all_rows = {}
    for case, src in panels.items():
        same, novel = link(src, dst)
        assert set(unpack(src)) <= probes.keys()
        all_rows[case] = list(forecasts(src, same, probes))
    archive = history()[0]
    target = archive["FHB"][0]
    b = target[()]
    hidden = {
        t
        for t, c in target.items()
        if len(t) == 3
        and c < b
        and all(price(target, v) == b for v in combinations(t, 2))
    }
    assert len(hidden) == 68
    rebase(out, panels["HB"], dst, hidden)
    ranks = []
    coverage = []
    mask = []
    fate = []
    proposals = []
    for case, src in panels.items():
        old = archive[case][0] if case != "HB" else {}
        same, novel = link(src, dst)
        shared = set(same.values())
        live = {s[0] for v in unpack(src).values() for s in v if len(s) == 1}
        sparse = unpack(src)
        if case == "HB":
            # This extra donor subset had no separate historical grade.
            old = {
                s: min(price(row, s) for row in sparse.values())
                for s in set().union(*(set(row) for row in sparse.values()))
            }
        base = old[()]
        # Check both directions of the sparse, degree <=2 optional census.
        sparse = unpack(src)
        for s in set().union(
            *(set(row) for row in sparse.values()), {s for s in old if len(s) <= 2}
        ):
            assert min(price(row, s) for row in sparse.values()) == price(old, s)
        for k, e in enumerate(src["edges"]):
            q = same.get(k)
            ff = src["forced"].get(str(k))
            fx = dst["forced"].get(str(q))
            mask.append(
                {
                    "case": case,
                    "source": k,
                    "destination": q if q is not None else "installed",
                    "locally_positive": int(k in live),
                    "source_forced": ff,
                    "target_forced": fx,
                    "source_optional": price(old, (k,)),
                    "target_optional": price(target, (q,)) if q is not None else None,
                }
            )
        useful = Counter(len(shared & set(t)) for t in hidden)
        ext = defaultdict(set)
        for t in hidden:
            for a in t:
                if case == "FHB" or a in novel:
                    ext[tuple(i for i in t if i != a)].add(a)
            if case == "FHB" or set(t) <= shared:
                ext[t].add(None)
            fate.append(
                {
                    "case": case,
                    "target": ids(t),
                    "matched": ids(sorted(shared & set(t))),
                    "new": ids(sorted(novel & set(t))),
                }
            )
        groups = {2: [], 3: []}
        for t, row in all_rows[case]:
            assert all(price(old, u) == base for u in combinations(t, 2))
            dest = tuple(sorted(same[a] for a in t))
            row["target_pairs_flat"] = int(
                all(price(target, u) == b for u in combinations(dest, 2))
            )
            row["extensions"] = len(ext.get(dest, ()))
            row["partners"] = ids(sorted(ext[dest])) if len(t) == 2 else ""
            groups[len(t)].append(row)
            proposals.append(row)
        coverage.append(
            {
                "case": case,
                "marks": len(src["edges"]),
                "same": len(same),
                "installed": len(src["edges"]) - len(same),
                "novel": len(novel),
                "live": len(live),
                "transported_live": len(live & same.keys()),
                "from_old_0": useful[0],
                "from_old_1": useful[1],
                "from_old_2": useful[2],
                "from_old_3": useful[3],
                "extensions": sum(r["extensions"] for r in groups[2]),
                "flat_dest": sum(r["target_pairs_flat"] for r in groups[2]),
            }
        )
        for d, rows in groups.items():
            for control in [
                "",
                "forced",
                "additive",
                "joint",
                "conditional",
                "integrated",
                "barrier",
                "breadth",
                "breadth barrier",
                "levels",
                "margin",
                "separate",
                "shared",
                "scramble",
                "step",
                "additive shared",
                "forced shared",
                "joint shared",
                "joint step",
                "conditional step",
            ]:
                ranks.append(dict(case=case, size=d, **expected(rows, control.split())))
    for name, rows in {
        "masks": mask,
        "coverage": coverage,
        "predictions": proposals,
        "ranking": ranks,
        "triples": fate,
    }.items():
        table(out / (name + ".tsv"), rows)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("stage", choices=["prepare", "grade", "test"])
    parser.add_argument("out", type=Path, nargs="?")
    args = parser.parse_args()
    if args.stage == "test":
        return test_controls()
    if args.out is None:
        parser.error("output directory needed")
    if args.stage == "prepare":
        prepare(args.out)
    else:
        grade(args.out)


if __name__ == "__main__":
    main()
